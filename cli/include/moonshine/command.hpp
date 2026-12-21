// moonshine/command.hpp
//
// Control commands accepted on stdin while `serve` runs (DESIGN.md 7).
#pragma once

#include <string>

#include "moonshine/protocol.hpp"

namespace moonshine {

enum class CommandType {
    Pause,
    Resume,
    Flush,
    GetStats,
    Stop,
    Unknown,
};

struct CommandMessage {
    CommandType type = CommandType::Unknown;
    std::string request_id;
    std::string raw;
};

struct CommandParseResult {
    bool ok = false;
    CommandMessage command;
    Error error;
};

CommandParseResult ParseCommand(const std::string &line);

const char *CommandTypeName(CommandType type);

}  // namespace moonshine
