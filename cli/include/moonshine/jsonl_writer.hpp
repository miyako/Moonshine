// moonshine/jsonl_writer.hpp
//
// Line-oriented JSON sink owned by the event writer (DESIGN.md 6.1, 11.1).
#pragma once

#include <cstdio>
#include <mutex>
#include <string>

#include "moonshine/error.hpp"
#include "moonshine/protocol.hpp"
#include "moonshine/result.hpp"

namespace moonshine {

bool Utf8IsValid(const std::string &value);

std::string SerializeJsonLine(const Json &value);

// Quoted, escaped JSON string literal for the few places that build a line by
// hand (parse failures and unexpected exceptions).
std::string JsonString(const std::string &value);

class LineSink {
public:
    LineSink();
    ~LineSink();

    Result<void, Error> SetFile(const std::string &path, bool overwrite);

    Result<void, Error> Write(const std::string &line);

    // Drops every subsequent line without failing (used by --format json|text).
    void SetDiscard(bool discard) { discard_ = discard; }

    void Flush();

    void Close();

private:
    std::FILE *file_ = nullptr;
    bool owns_file_ = false;
    bool failed_ = false;
    bool discard_ = false;
    std::mutex mutex_;
};

}  // namespace moonshine
