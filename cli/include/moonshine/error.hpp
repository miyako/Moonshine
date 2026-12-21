// moonshine/error.hpp
//
// Explicit error model shared by every subsystem (DESIGN.md sections 6.10, 8.3
// and 8.5). Errors never cross subsystem boundaries as exceptions.
#pragma once

#include <string>
#include <utility>

namespace moonshine {

enum class ErrorCode {
    InvalidArguments,
    ManifestInvalid,
    ModelMissing,
    ModelChecksumFailed,
    ModelIncompatible,
    ModelLoadFailed,
    UnsupportedLanguage,
    UnsupportedBackend,
    UnsupportedCapability,
    AudioDeviceNotFound,
    AudioPermissionDenied,
    AudioInitializationFailed,
    AudioDecodeFailed,
    AudioOverrun,
    InferenceFailed,
    ProtocolInvalid,
    OutputFailed,
    InternalError
};

struct Error {
    ErrorCode code = ErrorCode::InternalError;
    std::string message;
    std::string details;
    bool fatal = true;
};

// Stable machine-readable protocol code (DESIGN.md section 6.10).
const char *ErrorCodeName(ErrorCode code);

// Process exit status (DESIGN.md section 5.8).
int ExitCodeFor(ErrorCode code);

inline Error MakeError(ErrorCode code, std::string message,
                       std::string details = std::string()) {
    Error error;
    error.code = code;
    error.message = std::move(message);
    error.details = std::move(details);
    return error;
}

inline Error MakeError(ErrorCode code, std::string message, bool fatal) {
    Error error;
    error.code = code;
    error.message = std::move(message);
    error.fatal = fatal;
    return error;
}

}  // namespace moonshine
