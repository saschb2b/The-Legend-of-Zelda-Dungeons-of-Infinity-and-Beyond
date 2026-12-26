// SDL's own main(), but the program gets the folder that the app Files shows.
#import <Foundation/Foundation.h>
#include <SDL_main.h>
#undef main

#include <string>
#include <vector>

int main(int count, char** arguments) {
    @autoreleasepool {
        NSString* const place = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
        static std::string option = "--data", folder = place.UTF8String;
        std::vector<char*> all(arguments, arguments + count);
        all.insert(all.begin() + 1, {option.data(), folder.data()});
        all.push_back(nullptr);
        return SDL_UIKitRunApp(static_cast<int>(all.size() - 1), all.data(), SDL_main);
    }
}
