#include "moonshine/command.hpp"

#include <string>

namespace moonshine {

const char *CommandTypeName(CommandType type) {
    switch (type) {
        case CommandType::Pause:
            return "pause";
        case CommandType::Resume:
            return "resume";
        case CommandType::Flush:
            return "flush";
        case CommandType::GetStats:
            return "get_stats";
        case CommandType::Stop:
            return "stop";
        case CommandType::Unknown:
        default:
            return "unknown";
    }
}

CommandParseResult ParseCommand(const std::string &line) {
    CommandParseResult result;
    if (line.empty()) {
        result.error = MakeError(ErrorCode::ProtocolInvalid,
                                 "empty command line", false);
        return result;
    }

    Json value = Json::parse(line, nullptr, false);
    if (value.is_discarded() || !value.is_object()) {
        result.error = MakeError(ErrorCode::ProtocolInvalid,
                                 "command is not a JSON object", false);
        result.error.details = line.substr(0, 200);
        return result;
    }
    if (!value.contains("type") || !value["type"].is_string()) {
        result.error = MakeError(ErrorCode::ProtocolInvalid,
                                 "command is missing a Text 'type' field", false);
        return result;
    }

    const std::string type = value["type"].get<std::string>();
    CommandMessage &command = result.command;
    command.raw = line;
    if (value.contains("requestId") && value["requestId"].is_string()) {
        command.request_id = value["requestId"].get<std::string>();
    }

    if (type == "pause") {
        command.type = CommandType::Pause;
    } else if (type == "resume") {
        command.type = CommandType::Resume;
    } else if (type == "flush") {
        command.type = CommandType::Flush;
    } else if (type == "get_stats" || type == "stats") {
        command.type = CommandType::GetStats;
    } else if (type == "stop") {
        command.type = CommandType::Stop;
    } else {
        result.error = MakeError(ErrorCode::ProtocolInvalid,
                                 "unknown command type: " + type, false);
        result.command.type = CommandType::Unknown;
        result.error.details = "accepted types: pause, resume, flush, "
                               "get_stats, stop";
        return result;
    }

    result.ok = true;
    return result;
}

}  // namespace moonshine
