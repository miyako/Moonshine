// moonshine/protocol.hpp
//
// Versioned NDJSON transport (DESIGN.md sections 6 and 7).
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

#include <nlohmann/json.hpp>

#include "moonshine/error.hpp"
#include "moonshine/result.hpp"

namespace moonshine {

using Json = nlohmann::ordered_json;

// Maximum size of a single emitted event (DESIGN.md 6.1).
inline constexpr size_t kMaxEventBytes = 256u * 1024u;

enum class EventKind {
    Ready,
    Status,
    Speech,
    Final,
    Progress,
    Stats,
    Warning,
    Error,
    Stopped,
};

const char *EventKindName(EventKind kind);

struct WarningEvent {
    std::string code;
    std::string message;
    bool fatal = false;
};

// Writes NDJSON events. The writer is the sole owner of sequence allocation
// and of stdout ordering.
class EventWriter {
public:
    EventWriter(std::string session, std::string version, std::string engine,
                std::string engine_version);

    // Adds the canonical envelope and emits one LF-terminated line.
    Result<void, Error> Emit(const std::string &kind, Json body);

    Result<void, Error> EmitReady(Json body);
    Result<void, Error> EmitStatus(const std::string &state);
    Result<void, Error> EmitError(const Error &error);
    Result<void, Error> EmitWarning(const WarningEvent &warning);
    Result<void, Error> EmitStopped(const std::string &reason,
                                    double audio_seconds, double wall_seconds,
                                    uint64_t completed_utterances);

    uint64_t last_seq() const noexcept { return seq_; }
    const std::string &session() const noexcept { return session_; }

    // JSON document form for `--format json` (one consolidated document).
    Json Document() const;

    // Redirects subsequent events to a file. Empty clears the redirection.
    Result<void, Error> SetOutputFile(const std::string &path, bool overwrite);

    // Keeps (true) or discards (false) the consolidated document.
    void EnableDocument(bool enable) { document_enabled_ = enable; }

    // Suppresses the event stream while still recording the document.
    void DiscardStream(bool discard);

    void Close();

private:
    std::string session_;
    std::string version_;
    std::string engine_;
    std::string engine_version_;

    uint64_t seq_ = 0;
    double start_time_ = 0.0;

    mutable std::mutex mutex_;
    Json document_;
    bool document_enabled_ = false;
    void *file_ = nullptr;  // std::FILE*
};

std::string NewSessionId();

// ISO 8601 timestamp with the local UTC offset, e.g.
// 2026-12-21T17:00:00+09:00.
std::string IsoTimestamp();

}  // namespace moonshine
