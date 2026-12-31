// The Xbox app only gets the first-start package. The SDL loading thread owns the WinRT apartment.
#if defined(BEYOND_XBOX)

#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.Web.h>
#include <winrt/Windows.Web.Http.h>
#include <winrt/Windows.Web.Http.Filters.h>
#include <winrt/Windows.Web.Http.Headers.h>

#include <memory>
#include <string>
#include <string_view>

#define SDL_MAIN_HANDLED
#include "system/loading_thread.h"
#include "system/portmaster.h"

namespace beyond {

namespace {

using System = Download::Connection::System;
using Problem = Download::Problem;
using winrt::Windows::Foundation::Uri;
namespace http = winrt::Windows::Web::Http;
namespace filters = http::Filters;
namespace streams = winrt::Windows::Storage::Streams;

constexpr uint32_t kPiece = 64 * 1024;
constexpr uint64_t kMost = 64 * 1024 * 1024;  // either ZIP, including room for changes

// Only one operation at a time. On cancellation the callback may outlive the thread, so all it keeps is the event.
class Pending {
public:
    explicit Pending(System& system)
        : system_(system), event_(std::make_shared<winrt::handle>(CreateEventExW(nullptr, nullptr, 0, EVENT_MODIFY_STATE | SYNCHRONIZE))) {
        if (!*event_) winrt::throw_last_error();
    }

    template<class Operation>
    auto wait(const Operation& operation) const {
        operation.Completed([event = event_](auto const&, auto) noexcept { SetEvent(event->get()); });
        while (system_.is_wanted()) {
            const DWORD result = WaitForSingleObjectEx(event_->get(), 100, FALSE);
            if (result == WAIT_OBJECT_0) return operation.GetResults();
            if (result != WAIT_TIMEOUT) winrt::throw_last_error();
        }
        operation.Cancel();
        throw winrt::hresult_canceled();
    }

private:
    System& system_;
    std::shared_ptr<winrt::handle> event_;
};

// GitHub sends a signed address for the asset. Do not follow an arbitrary Location, even on HTTPS.
bool is_asset(const Uri& uri) {
    if (!uri) return false;
    const auto address = uri.AbsoluteUri();
    const std::wstring_view url = address;
    return url.starts_with(L"https://release-assets.githubusercontent.com/") || url.starts_with(L"https://objects.githubusercontent.com/") ||
           url.starts_with(L"https://github-releases.githubusercontent.com/");
}

Problem receive(System& system, const Pending& pending, const http::HttpResponseMessage& response) {
    Answer answer;
    answer.status = static_cast<int>(response.StatusCode());
    if (answer.status != 200 && answer.status != 206) {
        system.say(answer);
        return Problem::kNotThere;
    }
    const auto content = response.Content();
    const auto headers = content.Headers();
    const auto length = headers.ContentLength();
    uint64_t end = 0;  // exclusive end of this response, even if it is only part of the file
    if (answer.status == 206) {
        const auto range = headers.ContentRange();
        if (!range || range.Unit() != L"bytes" || !range.FirstBytePosition() || !range.LastBytePosition()) return Problem::kNotThere;
        answer.first = range.FirstBytePosition().Value();
        const uint64_t last = range.LastBytePosition().Value();
        if (range.Length()) answer.size = range.Length().Value();
        if (answer.first != system.request.from || last < answer.first || last >= kMost || (answer.size && last >= answer.size) ||
            (length && length.Value() != last - answer.first + 1)) return Problem::kNotThere;
        end = last + 1;
    } else if (length) {
        end = answer.size = length.Value();  // A server may ignore Range. Download::take skips the bytes we have.
    }
    if (answer.size > kMost) return Problem::kNotThere;
    system.say(answer);

    const auto input = pending.wait(content.ReadAsInputStreamAsync());
    const streams::Buffer buffer(kPiece);
    uint64_t at = answer.first;
    while (system.is_wanted()) {
        const auto piece = pending.wait(input.ReadAsync(buffer, kPiece, streams::InputStreamOptions::Partial));
        const uint32_t count = piece.Length();
        if (!count) return end && at < end ? Problem::kBrokenOff : Problem::kNone;
        at += count;
        if (at > kMost || (end && at > end)) return Problem::kNotThere;
        if (!system.put(piece.data(), count)) break;
    }
    return Problem::kBrokenOff;
}

Problem get(System& system) {
    const filters::HttpBaseProtocolFilter filter;
    filter.AllowAutoRedirect(false);
    filter.AllowUI(false);
    filter.AutomaticDecompression(false);
    filter.CookieUsageBehavior(filters::HttpCookieUsageBehavior::NoCookies);
    filter.CacheControl().ReadBehavior(filters::HttpCacheReadBehavior::NoCache);
    filter.CacheControl().WriteBehavior(filters::HttpCacheWriteBehavior::NoCache);
    const http::HttpClient client(filter);
    const Pending pending(system);
    Uri uri(winrt::to_hstring(system.request.address));
    for (int redirects = 0; redirects <= 5 && system.is_wanted(); ++redirects) {
        const http::HttpRequestMessage request(http::HttpMethod::Get(), uri);
        if (system.request.from && !request.Headers().TryAppendWithoutValidation(L"Range", L"bytes=" + std::to_wstring(system.request.from) + L"-")) {
            return Problem::kNoWay;
        }
        const auto response = pending.wait(client.SendRequestAsync(request, http::HttpCompletionOption::ResponseHeadersRead));
        switch (static_cast<int>(response.StatusCode())) {
            case 301: case 302: case 303: case 307: case 308:
                uri = response.Headers().Location();
                response.Close();
                if (!is_asset(uri)) return Problem::kNotThere;
                break;
            default: return receive(system, pending, response);
        }
    }
    return Problem::kNotThere;
}

Problem problem_of(winrt::hresult code) {
    using Error = winrt::Windows::Web::WebErrorStatus;
    switch (winrt::Windows::Web::WebError::GetStatus(code)) {
        case Error::HostNameNotResolved: return Problem::kNoNetwork;
        case Error::CertificateCommonNameIsIncorrect:
        case Error::CertificateExpired:
        case Error::CertificateContainsErrors:
        case Error::CertificateRevoked:
        case Error::CertificateIsInvalid: return Problem::kCertificate;
        case Error::Disconnected: return Problem::kBrokenOff;
        default: return Problem::kNoAnswer;
    }
}

}  // namespace

Download::Problem load(Download::Connection::System& system) {
    const Request& request = system.request;
    if (request.sends() || !request.checked || (request.address != portmaster::kAddress && request.address != portmaster::kSecond)) return Problem::kNoWay;
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        struct Apartment {
            ~Apartment() { winrt::uninit_apartment(); }
        } apartment;
        try {
            return get(system);
        } catch (const winrt::hresult_error& error) {
            return problem_of(error.code());
        }
    } catch (...) {
        return Problem::kNoWay;  // No exceptions may escape to the engine.
    }
}

}  // namespace beyond

#endif
