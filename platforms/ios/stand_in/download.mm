// iPhone and iPad load with NSURLSession. What has arrived waits in memory until somebody takes it, and with more than a few megabytes the server waits.
#import <Foundation/Foundation.h>

#include <algorithm>
#include <condition_variable>
#include <cstring>
#include <mutex>

#include "core/log.h"
#include "system/connection.h"

using beyond::Download;

struct Download::Connection::System {
    std::mutex lock;
    std::condition_variable room;
    std::vector<uint8_t> bytes;  // from `taken` on nobody has had them
    size_t taken = 0;
    Answer answer;
    bool over = false, left = false;
    std::string wrong;
    Problem problem = Problem::kNone;
    bool checked = true;
    NSURLSession* session = nil;
};

using System = Download::Connection::System;

static Download::Problem problem_of(NSError* error) {
    using Problem = Download::Problem;
    if (![error.domain isEqualToString:NSURLErrorDomain]) return Problem::kNoAnswer;
    switch (error.code) {
        case NSURLErrorNotConnectedToInternet: case NSURLErrorCannotFindHost: case NSURLErrorDNSLookupFailed: case NSURLErrorDataNotAllowed: return Problem::kNoNetwork;
        case NSURLErrorNetworkConnectionLost: return Problem::kBrokenOff;
        case NSURLErrorSecureConnectionFailed: case NSURLErrorServerCertificateHasBadDate: case NSURLErrorServerCertificateUntrusted:
        case NSURLErrorServerCertificateHasUnknownRoot: case NSURLErrorServerCertificateNotYetValid: return Problem::kCertificate;
        default: return Problem::kNoAnswer;
    }
}

@interface BeyondLoader : NSObject <NSURLSessionDataDelegate>
- (instancetype)initWith:(std::shared_ptr<System>)system;
@end

@implementation BeyondLoader {
    std::shared_ptr<System> _system;
}

- (instancetype)initWith:(std::shared_ptr<System>)system {
    if ((self = [super init])) _system = std::move(system);
    return self;
}

- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task willPerformHTTPRedirection:(NSHTTPURLResponse*)response
        newRequest:(NSURLRequest*)request completionHandler:(void (^)(NSURLRequest*))go {
    if ([request.URL.scheme isEqualToString:@"https"]) return go(request);
    const std::lock_guard<std::mutex> guard(_system->lock);
    _system->answer.leaves_https = true;
    go(nil);
}

- (void)URLSession:(NSURLSession*)session didReceiveChallenge:(NSURLAuthenticationChallenge*)challenge
        completionHandler:(void (^)(NSURLSessionAuthChallengeDisposition, NSURLCredential*))go {
    const SecTrustRef trust = challenge.protectionSpace.serverTrust;
    if (!_system->checked && trust) return go(NSURLSessionAuthChallengeUseCredential, [NSURLCredential credentialForTrust:trust]);
    go(NSURLSessionAuthChallengePerformDefaultHandling, nil);
}

- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task didReceiveResponse:(NSURLResponse*)response
        completionHandler:(void (^)(NSURLSessionResponseDisposition))go {
    NSHTTPURLResponse* const said = (NSHTTPURLResponse*)response;
    const auto text = [&](NSString* name) {
        NSString* const value = [said valueForHTTPHeaderField:name];
        return std::string(value ? value.UTF8String : "");
    };
    {
        const std::lock_guard<std::mutex> guard(_system->lock);
        _system->answer.status = static_cast<int>(said.statusCode);
        _system->answer.read_length(text(@"Content-Length"));
        _system->answer.read_range(text(@"Content-Range"));
    }
    go(NSURLSessionResponseAllow);
}

- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task didReceiveData:(NSData*)data {
    constexpr size_t kMost = 4 << 20;
    System* const own = _system.get();
    [data enumerateByteRangesUsingBlock:^(const void* bytes, NSRange range, BOOL* stop) {
        std::unique_lock<std::mutex> guard(own->lock);
        own->room.wait(guard, [&] { return own->left || own->bytes.size() - own->taken < kMost; });
        if (own->left) *stop = YES;
        else own->bytes.insert(own->bytes.end(), static_cast<const uint8_t*>(bytes), static_cast<const uint8_t*>(bytes) + range.length);
    }];
}

- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error {
    const std::lock_guard<std::mutex> guard(_system->lock);
    _system->over = true;
    if (!error) return;
    _system->problem = problem_of(error);
    _system->wrong = error.localizedDescription.UTF8String;
}

@end

namespace beyond {

bool can_send() { return true; }

Download::Connection::Connection() : system(std::make_shared<System>()) {}

Download::Connection::~Connection() {
    {
        const std::lock_guard<std::mutex> guard(system->lock);
        system->left = true;
    }
    system->room.notify_all();
    [system->session invalidateAndCancel];
    system->session = nil;
}

void Download::Connection::start(const Request& request) {
    const auto text = [](const std::string& words) { return [NSString stringWithUTF8String:words.c_str()]; };
    NSMutableURLRequest* const asked = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:text(request.address)]];
    asked.timeoutInterval = 30;
    [asked setValue:@"identity" forHTTPHeaderField:@"Accept-Encoding"];
    if (request.from > 0) [asked setValue:[NSString stringWithFormat:@"bytes=%llu-", request.from] forHTTPHeaderField:@"Range"];
    const auto add = [&](const std::string& line) {
        const size_t colon = line.find(": ");
        if (colon != line.npos) [asked setValue:text(line.substr(colon + 2)) forHTTPHeaderField:text(line.substr(0, colon))];
    };
    if (request.sends()) {
        asked.HTTPMethod = @"POST";
        asked.HTTPBody = [NSData dataWithBytes:request.message.json.data() length:request.message.json.size()];
        add(Request::kKind);
        [asked setValue:text(request.message.agent) forHTTPHeaderField:@"User-Agent"];
    }
    add(request.message.header);
    system->checked = request.checked;
    NSOperationQueue* const queue = [NSOperationQueue new];
    queue.maxConcurrentOperationCount = 1;
    system->session = [NSURLSession sessionWithConfiguration:NSURLSessionConfiguration.ephemeralSessionConfiguration delegate:[[BeyondLoader alloc] initWith:system] delegateQueue:queue];
    [[system->session dataTaskWithRequest:asked] resume];
}

size_t Download::Connection::read(uint8_t* to, size_t most) {
    if (ended) return 0;
    std::unique_lock<std::mutex> guard(system->lock);
    answer = system->answer;
    const size_t count = std::min(most, system->bytes.size() - system->taken);
    memcpy(to, system->bytes.data() + system->taken, count);
    system->taken += count;
    if (system->taken == system->bytes.size()) {
        system->bytes.clear();
        system->taken = 0;
    }
    if (count > 0) {
        guard.unlock();
        system->room.notify_all();
        return count;
    }
    if (!system->over) return 0;
    ended = true;
    problem = system->problem;
    if (problem != Problem::kNone) log_line("%s", system->wrong.c_str());
    return 0;
}

}  // namespace beyond
