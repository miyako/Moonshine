#include "moonshine/protocol.hpp"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <random>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

#include "moonshine/jsonl_writer.hpp"
#include "moonshine/platform.hpp"
#include "moonshine/version.hpp"

namespace moonshine {

const char *EventKindName(EventKind kind) {
    switch (kind) {
        case EventKind::Ready:
            return "ready";
        case EventKind::Status:
            return "status";
        case EventKind::Speech:
            return "speech";
        case EventKind::Final:
            return "final";
        case EventKind::Progress:
            return "progress";
        case EventKind::Stats:
            return "stats";
        case EventKind::Warning:
            return "warning";
        case EventKind::Error:
            return "error";
        case EventKind::Stopped:
            return "stopped";
    }
    return "unknown";
}

std::string IsoTimestamp() {
    using namespace std::chrono;
    const auto now = system_clock::now();
    const std::time_t seconds = system_clock::to_time_t(now);
    const auto fraction_ms =
        duration_cast<std::chrono::milliseconds>(now.time_since_epoch())
            .count() %
        1000;

    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &seconds);
#else
    localtime_r(&seconds, &local);
#endif

    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02dT%02d:%02d:%02d",
                  local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                  local.tm_hour, local.tm_min, local.tm_sec);

#ifdef _WIN32
    TIME_ZONE_INFORMATION zone{};
    const DWORD zone_id = GetTimeZoneInformation(&zone);
    const long bias = zone.Bias +
                      (zone_id == TIME_ZONE_ID_DAYLIGHT ? zone.DaylightBias
                                                        : zone.StandardBias);
    long offset_seconds = -bias * 60;
#else
    long offset_seconds = local.tm_gmtoff;
#endif
    const char sign = offset_seconds < 0 ? '-' : '+';
    offset_seconds = offset_seconds < 0 ? -offset_seconds : offset_seconds;
    const long offset_hours = offset_seconds / 3600;
    const long offset_minutes = (offset_seconds % 3600) / 60;

    char offset[8];
    std::snprintf(offset, sizeof(offset), "%c%02ld:%02ld", sign, offset_hours,
                  offset_minutes);
    (void)fraction_ms;
    return std::string(buffer) + offset;
}

std::string NewSessionId() {
    std::random_device device;
    std::mt19937_64 generator((static_cast<uint64_t>(device()) << 32) ^
                              static_cast<uint64_t>(MonotonicSeconds() * 1e9) ^
                              static_cast<uint64_t>(std::time(nullptr)));
    static const char *hex = "0123456789abcdef";
    std::string id;
    id.reserve(32);
    for (int block = 0; block < 4; ++block) {
        const uint64_t value = generator();
        for (int shift = 60; shift >= 0; shift -= 4) {
            id.push_back(hex[(value >> shift) & 0xF]);
        }
    }
    return id;
}

EventWriter::EventWriter(std::string session, std::string version,
                         std::string engine, std::string engine_version)
    : session_(std::move(session)),
      version_(std::move(version)),
      engine_(std::move(engine)),
      engine_version_(std::move(engine_version)) {
    start_time_ = MonotonicSeconds();
    file_ = new LineSink();
    document_["protocol"] = kProtocolVersion;
    document_["document"] = "moonshine-events";
    document_["session"] = session_;
    document_["version"] = version_;
    document_["events"] = Json::array();
    document_enabled_ = false;
}

Result<void, Error> EventWriter::SetOutputFile(const std::string &path,
                                               bool overwrite) {
    auto *sink = static_cast<LineSink *>(file_);
    if (sink == nullptr) {
        return MakeError(ErrorCode::OutputFailed, "output writer is closed");
    }
    auto result = sink->SetFile(path, overwrite);
    if (!result.ok()) return result.error();
    document_enabled_ = path.empty();
    return Ok();
}

void EventWriter::DiscardStream(bool discard) {
    auto *sink = static_cast<LineSink *>(file_);
    if (sink != nullptr) sink->SetDiscard(discard);
}

Result<void, Error> EventWriter::Emit(const std::string &kind, Json body) {
    Json event = Json::object();
    event["protocol"] = kProtocolVersion;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        event["seq"] = ++seq_;
    }
    event["kind"] = kind;
    event["session"] = session_;
    event["version"] = version_;
    event["engine"] = engine_;
    event["engineVersion"] = engine_version_;
    event["timestamp"] = IsoTimestamp();
    for (auto it = body.begin(); it != body.end(); ++it) {
        event[it.key()] = it.value();
    }

    std::string line = SerializeJsonLine(event);
    if (line.size() + 1 > kMaxEventBytes) {
        // Truncate a text payload at a UTF-8 boundary rather than emitting an
        // oversized event (DESIGN.md 6.1).
        if (event.contains("text") && event["text"].is_string()) {
            std::string text = event["text"].get<std::string>();
            size_t budget = kMaxEventBytes > 8192 ? kMaxEventBytes - 8192 : 1024;
            if (text.size() > budget) {
                text.resize(budget);
                while (!text.empty() &&
                       (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) {
                    text.pop_back();
                }
                while (!text.empty() &&
                       (static_cast<unsigned char>(text.back()) & 0x80) != 0) {
                    text.pop_back();
                }
            }
            event["text"] = text;
            event["truncated"] = true;
            line = SerializeJsonLine(event);
        }
    }
    line.push_back('\n');

    auto *sink = static_cast<LineSink *>(file_);
    if (sink == nullptr) {
        return MakeError(ErrorCode::OutputFailed, "output writer is closed");
    }
    auto written = sink->Write(line);
    if (!written.ok()) return written.error();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (document_enabled_) {
            document_["events"].push_back(event);
        }
    }
    return Ok();
}

Result<void, Error> EventWriter::EmitReady(Json body) {
    body["state"] = "ready";
    if (!body.contains("capabilities")) {
        body["capabilities"] = Json::object();
        body["capabilities"]["offline"] = true;
        body["capabilities"]["utterance"] = true;
        body["capabilities"]["vad"] = true;
        body["capabilities"]["nativeStreaming"] = false;
        body["capabilities"]["partialResults"] = false;
        body["capabilities"]["wordTimestamps"] = false;
        body["capabilities"]["diarization"] = false;
    }
    return Emit(EventKindName(EventKind::Ready), std::move(body));
}

Result<void, Error> EventWriter::EmitStatus(const std::string &state) {
    Json body = Json::object();
    body["state"] = state;
    return Emit(EventKindName(EventKind::Status), std::move(body));
}

Result<void, Error> EventWriter::EmitError(const Error &error) {
    Json body = Json::object();
    body["code"] = ErrorCodeName(error.code);
    body["message"] = error.message;
    if (!error.details.empty()) body["details"] = error.details;
    body["fatal"] = error.fatal;
    return Emit(EventKindName(EventKind::Error), std::move(body));
}

Result<void, Error> EventWriter::EmitWarning(const WarningEvent &warning) {
    Json body = Json::object();
    body["code"] = warning.code;
    body["message"] = warning.message;
    body["fatal"] = warning.fatal;
    return Emit(EventKindName(EventKind::Warning), std::move(body));
}

Result<void, Error> EventWriter::EmitStopped(const std::string &reason,
                                             double audio_seconds,
                                             double wall_seconds,
                                             uint64_t completed_utterances) {
    Json body = Json::object();
    body["reason"] = reason;
    body["audioSeconds"] = audio_seconds;
    body["wallSeconds"] = wall_seconds;
    body["completedUtterances"] = completed_utterances;
    return Emit(EventKindName(EventKind::Stopped), std::move(body));
}

Json EventWriter::Document() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return document_;
}

void EventWriter::Close() {
    auto *sink = static_cast<LineSink *>(file_);
    if (sink != nullptr) {
        sink->Close();
        delete sink;
        file_ = nullptr;
    }
}

}  // namespace moonshine
