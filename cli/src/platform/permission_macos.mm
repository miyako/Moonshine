// Microphone permission status/request through AVFoundation.
#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>

#include <string>

#include "moonshine/audio_capture.hpp"

namespace moonshine {

PermissionState QueryMicrophonePermission(std::string *detail) {
    if (@available(macOS 10.14, *)) {
        const AVAuthorizationStatus status =
            [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
        switch (status) {
            case AVAuthorizationStatusAuthorized:
                if (detail != nullptr) *detail = "AVCaptureDevice authorized";
                return PermissionState::Granted;
            case AVAuthorizationStatusNotDetermined:
                if (detail != nullptr) {
                    *detail = "microphone access has not been requested yet";
                }
                return PermissionState::Unknown;
            case AVAuthorizationStatusDenied:
                if (detail != nullptr) {
                    *detail =
                        "microphone access denied; enable it in System "
                        "Settings > Privacy & Security > Microphone";
                }
                return PermissionState::Denied;
            case AVAuthorizationStatusRestricted:
                if (detail != nullptr) *detail = "microphone access restricted";
                return PermissionState::Denied;
        }
    }
    if (detail != nullptr) *detail = "AVFoundation microphone permission unavailable";
    return PermissionState::Unsupported;
}

PermissionState RequestMicrophonePermission(std::string *detail) {
    if (@available(macOS 10.14, *)) {
        __block bool granted = false;
        dispatch_semaphore_t semaphore = dispatch_semaphore_create(0);
        [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio
                                 completionHandler:^(BOOL allowed) {
                                   granted = allowed ? true : false;
                                   dispatch_semaphore_signal(semaphore);
                                 }];
        dispatch_semaphore_wait(
            semaphore,
            dispatch_time(DISPATCH_TIME_NOW,
                          static_cast<int64_t>(30) * NSEC_PER_SEC));
        if (detail != nullptr) {
            *detail = granted ? "microphone access granted"
                              : "microphone access denied";
        }
        return granted ? PermissionState::Granted : PermissionState::Denied;
    }
    return QueryMicrophonePermission(detail);
}

}  // namespace moonshine
