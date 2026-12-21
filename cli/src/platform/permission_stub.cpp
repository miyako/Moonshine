// Non-Apple permission handling. Windows has no per-application microphone
// consent gate for a console process; capture availability is reported by the
// device initialization instead.
#include "moonshine/audio_capture.hpp"

namespace moonshine {

PermissionState QueryMicrophonePermission(std::string *detail) {
    if (detail != nullptr) {
        *detail = "per-application microphone permission is not applicable";
    }
    return PermissionState::Granted;
}

PermissionState RequestMicrophonePermission(std::string *detail) {
    return QueryMicrophonePermission(detail);
}

}  // namespace moonshine
