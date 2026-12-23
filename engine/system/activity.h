// The app's activity on Android (android/GameActivity.java), whose functions are looked up by their names.
#pragma once

#include <SDL.h>
#include <jni.h>

namespace beyond {

struct Activity {
    JNIEnv* const java = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    const jobject self = static_cast<jobject>(SDL_AndroidGetActivity());
    const jclass type = java->GetObjectClass(self);

    Activity() = default;
    Activity(const Activity&) = delete;
    Activity& operator=(const Activity&) = delete;
    ~Activity() {
        java->ExceptionClear();
        java->DeleteLocalRef(type);
        java->DeleteLocalRef(self);
    }
    jmethodID find(const char* name, const char* form) const { return java->GetMethodID(type, name, form); }  // nullptr if there is none
};

}  // namespace beyond
