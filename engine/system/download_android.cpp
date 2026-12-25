// Android loads with Java, in android/Download.java.
#if defined(__ANDROID__)

#include <algorithm>

#include "core/log.h"
#include "system/activity.h"
#include "system/connection.h"

namespace beyond {

namespace {

constexpr jsize kPiece = 64 * 1024;

}  // namespace

struct Download::Connection::System {
    System() = default;
    ~System();
    System(const System&) = delete;
    System& operator=(const System&) = delete;

    bool start(const Request& request);
    std::string text(const char* name) const;

    JNIEnv* java = nullptr;
    jobject self = nullptr;  // the Download
    jbyteArray piece = nullptr;
    jmethodID take = nullptr, ended = nullptr;
};

bool Download::Connection::System::start(const Request& request) {
    const Activity activity;
    java = activity.java;
    const jmethodID load = activity.find("load", "(Ljava/lang/String;JZ[Ljava/lang/String;)Lio/github/saschb2b/beyond/Download;");
    if (!load) return false;
    const jstring text = java->NewStringUTF(request.address.c_str());
    jobjectArray sent = nullptr;
    if (request.sends()) {
        const Download::Message& message = request.message;
        const jclass type = java->GetObjectClass(text);
        sent = java->NewObjectArray(3, type, nullptr);
        jsize at = 0;
        for (const std::string* part : {&message.json, &message.agent, &message.header}) {
            const jstring one = java->NewStringUTF(part->c_str());
            java->SetObjectArrayElement(sent, at++, one);
            java->DeleteLocalRef(one);
        }
        java->DeleteLocalRef(type);
    }
    const jobject made = java->CallObjectMethod(activity.self, load, text, static_cast<jlong>(request.from), static_cast<jboolean>(request.checked), sent);
    const jbyteArray bytes = java->NewByteArray(kPiece);
    if (made && bytes) {
        const jclass type = java->GetObjectClass(made);
        self = java->NewGlobalRef(made);
        piece = static_cast<jbyteArray>(java->NewGlobalRef(bytes));
        take = java->GetMethodID(type, "take", "([BI)I");
        ended = java->GetMethodID(type, "ended", "()Z");
        java->DeleteLocalRef(type);
    }
    java->DeleteLocalRef(bytes);
    java->DeleteLocalRef(made);
    java->DeleteLocalRef(sent);
    java->DeleteLocalRef(text);
    return take && ended;
}

Download::Connection::System::~System() {
    if (!self) return;
    const jclass type = java->GetObjectClass(self);
    if (const jmethodID leave = java->GetMethodID(type, "leave", "()V")) java->CallVoidMethod(self, leave);
    java->ExceptionClear();
    java->DeleteLocalRef(type);
    java->DeleteGlobalRef(piece);
    java->DeleteGlobalRef(self);
}

// What a function without arguments gives.
std::string Download::Connection::System::text(const char* name) const {
    std::string result;
    const jclass type = java->GetObjectClass(self);
    const jmethodID method = java->GetMethodID(type, name, "()Ljava/lang/String;");
    const jstring given = method ? static_cast<jstring>(java->CallObjectMethod(self, method)) : nullptr;
    if (const char* letters = given ? java->GetStringUTFChars(given, nullptr) : nullptr) {
        result = letters;
        java->ReleaseStringUTFChars(given, letters);
    }
    java->DeleteLocalRef(given);
    java->DeleteLocalRef(type);
    return result;
}

Download::Connection::Connection() : system(std::make_shared<System>()) {}
Download::Connection::~Connection() = default;

void Download::Connection::start(const Request& request) {
    if (system->start(request)) return;
    ended = true;
    problem = Problem::kNoWay;
}

size_t Download::Connection::read(uint8_t* to, size_t most) {
    System& own = *system;
    if (ended) return 0;
    const bool over = own.java->CallBooleanMethod(own.self, own.ended);  // first, because nothing can come any more after its end
    const jint count = own.java->CallIntMethod(own.self, own.take, own.piece, static_cast<jint>(std::min<size_t>(most, kPiece)));
    if (count > 0) own.java->GetByteArrayRegion(own.piece, 0, count, reinterpret_cast<jbyte*>(to));
    if (answer.status == 0 && (count > 0 || over)) {
        const std::string text = own.text("answer");
        for (size_t at = 0; at < text.size();) {
            const size_t end = std::min(text.find('\n', at), text.size());
            answer.read_line(std::string_view(text).substr(at, end - at));
            at = end + 1;
        }
    }
    if (over && count == 0) {
        const std::string wrong = own.text("problem"), kind = wrong.substr(0, wrong.find(' '));
        if (!wrong.empty()) log_line("%s", wrong.c_str());
        problem = kind.empty() ? Problem::kNone : kind == "network" ? Problem::kNoNetwork : kind == "certificate" ? Problem::kCertificate : Problem::kNoAnswer;
        ended = true;
    }
    return static_cast<size_t>(std::max(count, 0));
}

}  // namespace beyond

#endif
