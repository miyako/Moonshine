#include "moonshine/jsonl_writer.hpp"

#include <cstring>

namespace moonshine {
namespace {

// Strict UTF-8 validation; overlong forms and surrogate code points are
// rejected so the component never receives an invalid Text value.
bool Validate(const std::string &value) {
    const auto *bytes = reinterpret_cast<const unsigned char *>(value.data());
    const size_t size = value.size();
    size_t i = 0;
    while (i < size) {
        const unsigned char first = bytes[i];
        if (first < 0x80) {
            ++i;
            continue;
        }
        size_t length = 0;
        uint32_t code_point = 0;
        if ((first & 0xE0) == 0xC0) {
            length = 2;
            code_point = first & 0x1F;
        } else if ((first & 0xF0) == 0xE0) {
            length = 3;
            code_point = first & 0x0F;
        } else if ((first & 0xF8) == 0xF0) {
            length = 4;
            code_point = first & 0x07;
        } else {
            return false;
        }
        if (i + length > size) return false;
        for (size_t k = 1; k < length; ++k) {
            if ((bytes[i + k] & 0xC0) != 0x80) return false;
            code_point = (code_point << 6) | (bytes[i + k] & 0x3F);
        }
        if (length == 2 && code_point < 0x80) return false;
        if (length == 3 && code_point < 0x800) return false;
        if (length == 4 && code_point < 0x10000) return false;
        if (code_point > 0x10FFFF) return false;
        if (code_point >= 0xD800 && code_point <= 0xDFFF) return false;
        i += length;
    }
    return true;
}

}  // namespace

bool Utf8IsValid(const std::string &value) { return Validate(value); }

std::string SerializeJsonLine(const Json &value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

std::string JsonString(const std::string &value) {
    return Json(value).dump(-1, ' ', false, Json::error_handler_t::replace);
}

LineSink::LineSink() : file_(stdout) {}

LineSink::~LineSink() { Close(); }

Result<void, Error> LineSink::SetFile(const std::string &path, bool overwrite) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (owns_file_ && file_ != nullptr) {
        std::fclose(file_);
        file_ = nullptr;
        owns_file_ = false;
    }
    if (path.empty()) {
        file_ = stdout;
        owns_file_ = false;
        return Ok();
    }
    file_ = std::fopen(path.c_str(), overwrite ? "wb" : "ab");
    if (file_ == nullptr) {
        return MakeError(ErrorCode::OutputFailed,
                         "cannot open output file: " + path);
    }
    owns_file_ = true;
    return Ok();
}

Result<void, Error> LineSink::Write(const std::string &line) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (file_ == nullptr) {
        return MakeError(ErrorCode::OutputFailed, "output stream is closed");
    }
    if (discard_) return Ok();
    if (failed_) {
        return MakeError(ErrorCode::OutputFailed, "output stream failed earlier");
    }
    const size_t written = std::fwrite(line.data(), 1, line.size(), file_);
    if (written != line.size()) {
        failed_ = true;
        return MakeError(ErrorCode::OutputFailed, "cannot write to output stream");
    }
    std::fflush(file_);
    return Ok();
}

void LineSink::Flush() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (file_ != nullptr) std::fflush(file_);
}

void LineSink::Close() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (owns_file_ && file_ != nullptr) {
        std::fclose(file_);
        file_ = nullptr;
        owns_file_ = false;
    }
}

}  // namespace moonshine
