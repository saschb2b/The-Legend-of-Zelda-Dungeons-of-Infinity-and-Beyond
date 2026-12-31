#include "app/arrival.h"

#include <algorithm>
#include <ctime>
#include <string_view>
#include <utility>

#include "core/log.h"
#include "system/clock.h"
#include "system/files.h"

namespace beyond {

namespace {

constexpr size_t kPiece = 64 * 1024;

std::string display_folder(const std::string& folder) {
#if defined(__WIIU__)
    constexpr std::string_view root = "fs:/vol/external01";
    if (folder.compare(0, root.size(), root) == 0) return "SD:" + folder.substr(root.size());
#endif
    return folder;
}

// "3 January 2021", as the device sees it.
std::string today() {
    constexpr const char* kMonths[] = {"January", "February", "March",     "April",   "May",      "June",
                                       "July",    "August",   "September", "October", "November", "December"};
    const time_t now = time(nullptr);
    const tm* const date = localtime(&now);
    return date ? std::to_string(date->tm_mday) + " " + kMonths[date->tm_mon] + " " + std::to_string(date->tm_year + 1900) : "nothing";
}

}  // namespace

Arrival::Arrival(const Texts& texts, Request request)
    : texts_(&texts), request_(std::move(request)), start_(texts, {display_folder(request_.folder), request_.fingers}), since_(Clock::now()) {}

Arrival::Story Arrival::story() const { return {package_.empty(), done_, Clock::now() - since_, start_.trouble()}; }

bool Arrival::is_there(const Request& request) {
    const auto size = file_size(request.folder + "/" + Files::kPackage);
    return size == request.original.size || size == kNewer.size;
}

bool Arrival::is_right(const Request& request) {
    FileReader file;
    if (!file.open(request.folder + "/" + Files::kPackage)) return false;
    Sha256 checksum;
    std::vector<uint8_t> piece(kPiece);
    for (uint64_t at = 0; at < file.size(); at += piece.size()) {
        piece.resize(static_cast<size_t>(std::min<uint64_t>(kPiece, file.size() - at)));
        if (!file.read(at, piece.data(), piece.size())) return false;
        checksum.add({piece.data(), piece.size()});
    }
    return checksum.finish() == (file.size() == kNewer.size ? kNewer.checksum : request.original.checksum);
}

void Arrival::press() { start_.pressed(Clock::now()); }

bool Arrival::work(double seconds) {
    const double end = Clock::now() + seconds;
    switch (start_.next(Clock::now())) {
        case FirstStart::kBegin: begin(); break;
        case FirstStart::kContinue: load(setup_->received()); break;
        case FirstStart::kNothing: break;
    }
    while (loads_ && Clock::now() < end && take()) {
    }
    return !done_;
}

// A package that lies there already.
std::string Arrival::find_package() const {
    for (const std::string& folder : {request_.folder, request_.beside_program}) {
        const std::string place = folder + "/zeldadoi.zip";
        if (!folder.empty() && !refused_ && file_size(place) > 0) return place;
    }
    return {};
}

void Arrival::begin() {
    std::string error;
    setup_.reset();
    make_folder(request_.folder, error);
    if (!lock_.take(request_.folder)) return start_.failed(FirstStart::Failure::kBusy, Clock::now());
    if (is_there(request_)) {  // the other program has brought it
        done_ = true;
        return;
    }
    remove_file(request_.folder + "/" + Files::kPackage + ".new");  // of an earlier start that ended early
    package_ = find_package();
    if (package_.empty() && request_.address.empty()) return start_.wait_for_package();
    const uint64_t free = free_space(request_.folder);
    if (free < request_.original.size) return start_.failed(FirstStart::Failure::kNoSpace, Clock::now(), {}, free);
    start_.takes(package_.empty() ? FirstStart::kNetwork : FirstStart::kFile);
    setup_.emplace(request_.original);
    if (!setup_->start(request_.folder, error)) return fail(error);
    if (package_.empty()) return load(0);
    if (!file_.open(package_)) return fail(package_ + " cannot be read");
    loads_ = true;
}

void Arrival::load(uint64_t from) {
    download_.start(second_ ? request_.second : request_.address, from, start_.needs_certificate() ? Download::Proof::kCertificate : Download::Proof::kChecksum);
    loads_ = true;
}

// A byte range in one package means nothing in the other. Start with a new writer, keeping the
// lock and the page. A retry after both failed will begin at the first address again.
bool Arrival::try_second() {
    if (second_ || request_.second.empty() || !package_.empty()) return false;
    download_.stop();
    second_ = true;
    setup_.emplace(request_.original);
    start_ = FirstStart(*texts_, {request_.folder, request_.fingers});
    start_.next(Clock::now());
    std::string error;
    if (setup_->start(request_.folder, error)) load(0);
    else fail(error);
    return true;
}

// The next piece. False if there is none at the moment, or no more.
bool Arrival::take() {
    Bytes bytes;
    bool ended = false;
    if (package_.empty()) {
        bytes = download_.take(kPiece);
        ended = !download_.running();
    } else {
        const uint64_t at = setup_->received();
        piece_.resize(static_cast<size_t>(std::min<uint64_t>(kPiece, file_.size() - at)));
        ended = piece_.empty() || !file_.read(at, piece_.data(), piece_.size());
        if (!ended) bytes = {piece_.data(), piece_.size()};
    }
    std::string error;
    if (bytes.size > 0 && !setup_->put(bytes, error)) {
        fail(error);
        return false;
    }
    start_.arrived(setup_->received(), setup_->expected());
    const Download::Problem problem = package_.empty() ? download_.problem() : Download::Problem::kNone;
    if (setup_->progress() >= 1 || (ended && problem == Download::Problem::kNone)) {
        finish();
    } else if (ended) {
        loads_ = false;
        if (problem == Download::Problem::kCertificate) {
#if defined(BEYOND_XBOX)
            log_line("The certificate of the server is not valid on this device, which says that it is %s.", today().c_str());
#else
            log_line("The certificate of the server is not valid on this device, which says that it is %s. The checksum of the file is enough.", today().c_str());
#endif
        }
        if ((problem == Download::Problem::kNotThere || problem == Download::Problem::kNoAnswer) && try_second()) return false;
        start_.broke_off(problem, Clock::now());
        if (start_.page().stands && problem != Download::Problem::kNoWay) {
            if (try_second()) return false;
            if (second_) {
                start_.show_folder();
                if (setup_->received() == 0) second_ = false;
            }
        }
    }
    return loads_ && bytes.size > 0;
}

void Arrival::finish() {
    std::string error;
    if (!setup_->finish(error)) return fail(error);
    loads_ = false;
    done_ = true;
    setup_.reset();
    download_.stop();
    file_.close();
    lock_.let_go();
    // Keep an offline installer and anything beside the program for the player.
    if (!request_.address.empty() && package_.compare(0, request_.folder.size() + 1, request_.folder + "/") == 0) remove_file(package_);
}

void Arrival::fail(const std::string& error) {
    constexpr uint64_t kLittle = 1024 * 1024;
    log_line("%s", error.c_str());
    const bool cannot_write = setup_->cannot_write();
    if (!cannot_write && try_second()) return;
    setup_.reset();  // and with it what it has written
    loads_ = false;
    download_.stop();
    refused_ = refused_ || (!cannot_write && !package_.empty());
    if (!cannot_write) {
        if (request_.address.empty()) {
            file_.close();
            refused_ = false;  // a button looks again on the card
            return start_.wait_for_package(true);
        }
        start_.failed(FirstStart::Failure::kWrongFile, Clock::now());
        if (second_ || !package_.empty()) start_.show_folder();
        second_ = false;
        return;
    }
    const uint64_t free = free_space(request_.folder);
    if (free < request_.original.size + kLittle) return start_.failed(FirstStart::Failure::kNoSpace, Clock::now(), {}, free);
    start_.failed(FirstStart::Failure::kNoWriting, Clock::now(), error.substr(error.rfind(": ") == error.npos ? 0 : error.rfind(": ") + 2));
}

}  // namespace beyond
