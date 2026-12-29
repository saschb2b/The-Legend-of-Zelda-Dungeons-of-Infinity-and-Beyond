// Let the system ask for access to this one service. The name changes at every invitation.
#import <Foundation/Foundation.h>
#include <arpa/inet.h>
#include <dns_sd.h>
#include <SDL_platform.h>
#include "net/nearby.h"

@interface BeyondFriends : NSObject <NSNetServiceBrowserDelegate, NSNetServiceDelegate>
@property(nonatomic) BOOL denied;
@property(nonatomic, strong) NSNetService* own;
@property(nonatomic, strong) NSNetServiceBrowser* browser;
@property(nonatomic, strong) NSMutableArray<NSNetService*>* found;
@property(nonatomic, strong) NSMutableArray<NSNumber*>* hosts;
@end

@implementation BeyondFriends
- (void)netService:(NSNetService*)service didNotPublish:(NSDictionary*)error {
    if ([error[NSNetServicesErrorCode] intValue] == kDNSServiceErr_PolicyDenied) self.denied = YES;
}
- (void)netServiceBrowser:(NSNetServiceBrowser*)browser didNotSearch:(NSDictionary*)error {
    if ([error[NSNetServicesErrorCode] intValue] == kDNSServiceErr_PolicyDenied) self.denied = YES;
}
- (void)netServiceBrowser:(NSNetServiceBrowser*)browser didFindService:(NSNetService*)service moreComing:(BOOL)more {
    if (![service.name hasPrefix:@"H-"] || self.found.count >= 16) return;
    [self.found addObject:service];
    service.delegate = self;
    [service resolveWithTimeout:3];
}
- (void)netServiceDidResolveAddress:(NSNetService*)service {
    if (service.port != beyond::home::kPort) return;
    for (NSData* data in service.addresses) {
        if (data.length < sizeof(sockaddr_in)) continue;
        const auto* address = static_cast<const sockaddr_in*>(data.bytes);
        if (address->sin_family == AF_INET) [self.hosts addObject:@(ntohl(address->sin_addr.s_addr))];
    }
}
@end

namespace beyond::home {

class AppleFriends final : public Bonjour {
    BeyondFriends* friends_ = [BeyondFriends new];
    NSUInteger at_ = 0;

public:
    explicit AppleFriends(bool host) {
        NSString* type = @"_beyond._udp.";
        NSString* number = [NSUUID.UUID.UUIDString stringByReplacingOccurrencesOfString:@"-" withString:@""];
        NSString* name = [(host ? @"H-" : @"G-") stringByAppendingString:number];
        friends_.own = [[NSNetService alloc] initWithDomain:@"local." type:type name:name port:(host ? kPort : kVisitor)];
        [friends_.own publish];
        if (host) return;
        friends_.found = [NSMutableArray array];
        friends_.hosts = [NSMutableArray array];
        friends_.browser = [NSNetServiceBrowser new];
        friends_.browser.delegate = friends_;
        [friends_.browser searchForServicesOfType:type inDomain:@"local."];
    }
    ~AppleFriends() override {
        [friends_.browser stop];
        [friends_.own stop];
        for (NSNetService* service in friends_.found) [service stop];
    }
    bool denied() const override { return friends_.denied; }
    uint32_t next() override {
        if (!friends_.hosts.count) return 0;
        return friends_.hosts[at_++ % friends_.hosts.count].unsignedIntValue;
    }
};

std::unique_ptr<Bonjour> publish(bool host) { return std::make_unique<AppleFriends>(host); }

}  // namespace beyond::home
