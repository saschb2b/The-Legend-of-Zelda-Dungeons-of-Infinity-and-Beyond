// iOS starts no other programs, so there is no curl. Its own loader brings proxies and certificates. It says what has come from a thread of its own,
// one after the other, and has to wait there while too much of it was not taken.
#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>

#include <atomic>

#include "core/log.h"
#include "system/loading_thread.h"

using beyond::Answer;
using beyond::Request;
using Problem = beyond::Download::Problem;
using System = beyond::Download::Connection::System;

static NSString* text_of(const std::string& text) { return [NSString stringWithUTF8String:text.c_str()]; }
static std::string text_of(NSString* text) { return text ? text.UTF8String : ""; }

static Problem problem_of(NSError* error) {
    if (!error) return Problem::kNone;
    switch (error.code) {
        case NSURLErrorNotConnectedToInternet:
        case NSURLErrorDataNotAllowed:  // the player has forbidden it for the mobile network
        case NSURLErrorInternationalRoamingOff:
        case NSURLErrorCannotFindHost:
        case NSURLErrorDNSLookupFailed: return Problem::kNoNetwork;
        case NSURLErrorHTTPTooManyRedirects:
        case NSURLErrorBadServerResponse: return Problem::kNotThere;
        case NSURLErrorSecureConnectionFailed:
        case NSURLErrorServerCertificateHasBadDate:
        case NSURLErrorServerCertificateUntrusted:
        case NSURLErrorServerCertificateHasUnknownRoot:
        case NSURLErrorServerCertificateNotYetValid:
        case NSURLErrorClientCertificateRejected:
        case NSURLErrorClientCertificateRequired: return Problem::kCertificate;
        case NSURLErrorNetworkConnectionLost: return Problem::kBrokenOff;
        default: return Problem::kNoAnswer;
    }
}

static NSURLRequest* request_of(const Request& wanted) {
    NSMutableURLRequest* const request = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:text_of(wanted.address)]];
    [request setValue:@"identity" forHTTPHeaderField:@"Accept-Encoding"];  // otherwise nobody knows how much comes
    [request setValue:wanted.sends() ? text_of(wanted.message.agent) : @"app" forHTTPHeaderField:@"User-Agent"];
    if (wanted.from > 0) [request setValue:text_of("bytes=" + std::to_string(wanted.from) + "-") forHTTPHeaderField:@"Range"];
    if (!wanted.sends()) return request;
    request.HTTPMethod = @"POST";
    request.HTTPBody = [NSData dataWithBytes:wanted.message.json.data() length:wanted.message.json.size()];
    for (const std::string& line : {std::string(Request::kKind), wanted.message.header}) {
        const size_t colon = line.find(": ");
        if (colon != line.npos) [request setValue:text_of(line.substr(colon + 2)) forHTTPHeaderField:text_of(line.substr(0, colon))];
    }
    return request;
}

// Hears of everything that happens.
@interface BeyondDownload : NSObject <NSURLSessionDataDelegate>
- (instancetype)initFor:(System*)system;
- (Problem)wait;  // until nothing comes any more
@end

@implementation BeyondDownload {
    System* system_;
    Answer answer_;
    Problem problem_;
    dispatch_semaphore_t over_;
}

- (instancetype)initFor:(System*)system {
    self = [super init];
    if (self) {
        system_ = system;
        problem_ = Problem::kNone;
        over_ = dispatch_semaphore_create(0);
    }
    return self;
}

- (Problem)wait {
    dispatch_semaphore_wait(over_, DISPATCH_TIME_FOREVER);
    return problem_;
}

// For a file whose checksum is known it does not matter who sends it (Download::Proof).
- (void)URLSession:(NSURLSession*)session
    didReceiveChallenge:(NSURLAuthenticationChallenge*)challenge
      completionHandler:(void (^)(NSURLSessionAuthChallengeDisposition, NSURLCredential*))answer {
    const bool is_server = [challenge.protectionSpace.authenticationMethod isEqualToString:NSURLAuthenticationMethodServerTrust];
    if (system_->request.checked || !is_server) return answer(NSURLSessionAuthChallengePerformDefaultHandling, nil);
    answer(NSURLSessionAuthChallengeUseCredential, [NSURLCredential credentialForTrust:challenge.protectionSpace.serverTrust]);
}

- (void)URLSession:(NSURLSession*)session
                          task:(NSURLSessionTask*)task
    willPerformHTTPRedirection:(NSHTTPURLResponse*)response
                    newRequest:(NSURLRequest*)request
             completionHandler:(void (^)(NSURLRequest*))go {
    answer_.leaves_https = ![request.URL.scheme isEqualToString:@"https"];
    NSMutableURLRequest* const next = [request mutableCopy];
    [next setValue:[task.originalRequest valueForHTTPHeaderField:@"Range"] forHTTPHeaderField:@"Range"];
    go(answer_.leaves_https ? nil : next);
}

- (void)URLSession:(NSURLSession*)session
              dataTask:(NSURLSessionDataTask*)task
    didReceiveResponse:(NSURLResponse*)response
     completionHandler:(void (^)(NSURLSessionResponseDisposition))go {
    NSHTTPURLResponse* const said = static_cast<NSHTTPURLResponse*>(response);
    answer_.status = static_cast<int>(said.statusCode);
    answer_.read_length(text_of([said valueForHTTPHeaderField:@"Content-Length"]));
    answer_.read_range(text_of([said valueForHTTPHeaderField:@"Content-Range"]));
    system_->say(answer_);
    go(NSURLSessionResponseAllow);
}

- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task didReceiveData:(NSData*)data {
    [data enumerateByteRangesUsingBlock:^(const void* bytes, NSRange range, BOOL* stop) {
        if (self->system_->put(static_cast<const uint8_t*>(bytes), range.length)) return;
        *stop = YES;
        [task cancel];
    }];
}

- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error {
    problem_ = problem_of(error);
    if (error && system_->is_wanted()) beyond::log_line("NSURLSession: error %ld", static_cast<long>(error.code));
    [session finishTasksAndInvalidate];
}

- (void)URLSession:(NSURLSession*)session didBecomeInvalidWithError:(NSError*)error {
    dispatch_semaphore_signal(over_);
}

@end

// iOS stops an app a few seconds after it has left the display, and what it was sending stands still with it. So a message asks for the time that it
// needs, up to stop(). iOS calls that itself when it gives no more: an app that does not give the time back is ended. Any thread may do all of it.
@interface BeyondExtraTime : NSObject
- (void)stop;
@end

@implementation BeyondExtraTime {
    std::atomic<UIBackgroundTaskIdentifier> task_;
}

- (instancetype)init {
    self = [super init];
    if (!self) return nil;
    task_ = UIBackgroundTaskInvalid;
    task_ = [UIApplication.sharedApplication beginBackgroundTaskWithExpirationHandler:^{ [self stop]; }];
    return self;
}

- (void)stop {
    const UIBackgroundTaskIdentifier task = task_.exchange(UIBackgroundTaskInvalid);
    if (task != UIBackgroundTaskInvalid) [UIApplication.sharedApplication endBackgroundTask:task];
}

@end

namespace beyond {

Problem load(System& system) {
    @autoreleasepool {
        NSURLSessionConfiguration* const how = NSURLSessionConfiguration.ephemeralSessionConfiguration;
        how.timeoutIntervalForRequest = 30;  // seconds in which nothing comes
        how.URLCache = nil;
        BeyondDownload* const download = [[BeyondDownload alloc] initFor:&system];
        // Not for the original: that goes on where it stopped when the player is back, and iOS has no time for so much.
        BeyondExtraTime* const extra = system.request.sends() ? [[BeyondExtraTime alloc] init] : nil;
        [[[NSURLSession sessionWithConfiguration:how delegate:download delegateQueue:nil] dataTaskWithRequest:request_of(system.request)] resume];
        const Problem problem = [download wait];
        [extra stop];
        return problem;
    }
}

}  // namespace beyond
