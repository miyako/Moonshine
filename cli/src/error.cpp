#include "moonshine/error.hpp"

namespace moonshine {

const char *ErrorCodeName(ErrorCode code) {
    switch (code) {
        case ErrorCode::InvalidArguments:
            return "invalid_arguments";
        case ErrorCode::ManifestInvalid:
            return "manifest_invalid";
        case ErrorCode::ModelMissing:
            return "model_missing";
        case ErrorCode::ModelChecksumFailed:
            return "model_checksum_failed";
        case ErrorCode::ModelIncompatible:
            return "model_incompatible";
        case ErrorCode::ModelLoadFailed:
            return "model_load_failed";
        case ErrorCode::UnsupportedLanguage:
            return "unsupported_language";
        case ErrorCode::UnsupportedBackend:
            return "unsupported_backend";
        case ErrorCode::UnsupportedCapability:
            return "unsupported_capability";
        case ErrorCode::AudioDeviceNotFound:
            return "audio_device_not_found";
        case ErrorCode::AudioPermissionDenied:
            return "audio_permission_denied";
        case ErrorCode::AudioInitializationFailed:
            return "audio_initialization_failed";
        case ErrorCode::AudioDecodeFailed:
            return "audio_decode_failed";
        case ErrorCode::AudioOverrun:
            return "audio_overrun";
        case ErrorCode::InferenceFailed:
            return "inference_failed";
        case ErrorCode::ProtocolInvalid:
            return "protocol_invalid";
        case ErrorCode::OutputFailed:
            return "output_failed";
        case ErrorCode::InternalError:
        default:
            return "internal_error";
    }
}

int ExitCodeFor(ErrorCode code) {
    switch (code) {
        case ErrorCode::InvalidArguments:
        case ErrorCode::ManifestInvalid:
        case ErrorCode::UnsupportedLanguage:
        case ErrorCode::UnsupportedCapability:
            return 2;
        case ErrorCode::ModelMissing:
        case ErrorCode::ModelChecksumFailed:
        case ErrorCode::ModelIncompatible:
        case ErrorCode::ModelLoadFailed:
        case ErrorCode::UnsupportedBackend:
            return 3;
        case ErrorCode::AudioDeviceNotFound:
        case ErrorCode::AudioPermissionDenied:
        case ErrorCode::AudioInitializationFailed:
        case ErrorCode::AudioDecodeFailed:
        case ErrorCode::AudioOverrun:
            return 4;
        case ErrorCode::InferenceFailed:
            return 5;
        case ErrorCode::ProtocolInvalid:
            return 6;
        case ErrorCode::OutputFailed:
            return 7;
        case ErrorCode::InternalError:
        default:
            return 1;
    }
}

}  // namespace moonshine
