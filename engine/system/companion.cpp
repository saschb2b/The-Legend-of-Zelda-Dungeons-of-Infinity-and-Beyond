#include "system/companion.h"

#if defined(__ANDROID__)
#include "system/activity.h"
#endif

namespace beyond {

bool Companion::available() const {
#if defined(__ANDROID__)
    Activity app;
    const auto method = app.find("hasCompanion", "()Z");
    return method && app.java->CallBooleanMethod(app.self, method);
#else
    return false;
#endif
}

void Companion::enable([[maybe_unused]] bool on) {
    texture = 0;
#if defined(__ANDROID__)
    Activity app;
    if (const auto method = app.find("setCompanion", "(Z)V")) app.java->CallVoidMethod(app.self, method, on);
#endif
}

bool Companion::next() {
#if defined(__ANDROID__)
    Activity app;
    const auto method = app.find("companionFrame", "()[I");
    if (!method) return false;
    const auto frame = static_cast<jintArray>(app.java->CallObjectMethod(app.self, method));
    if (!frame) return false;
    jint data[4]{};
    app.java->GetIntArrayRegion(frame, 0, 4, data);
    app.java->DeleteLocalRef(frame);
    width = data[0];
    height = data[1];
    x = data[2];
    y = data[3];
    return width > 0 && height > 0;
#else
    return false;
#endif
}

bool Companion::begin() const {
#if defined(__ANDROID__)
    Activity app;
    const auto method = app.find("beginCompanion", "(II)Z");
    return method && app.java->CallBooleanMethod(app.self, method, width, height);
#else
    return false;
#endif
}

void Companion::end() const {
#if defined(__ANDROID__)
    Activity app;
    if (const auto method = app.find("endCompanion", "()V")) app.java->CallVoidMethod(app.self, method);
#endif
}

}  // namespace beyond
