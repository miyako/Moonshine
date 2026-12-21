// moonshine/statistics.hpp
//
// Thread-safe session counters and RTF calculation (DESIGN.md 6.8, 8.16).
#pragma once

#include <atomic>
#include <cstdint>

namespace moonshine {

struct SessionStats {
    double audio_seconds = 0.0;
    double inference_seconds = 0.0;
    double real_time_factor = 0.0;

    uint64_t completed_utterances = 0;
    uint64_t failed_utterances = 0;
    uint64_t empty_results = 0;

    uint64_t dropped_samples = 0;
    uint64_t queue_depth = 0;

    double average_inference_ms = 0.0;
    double peak_inference_ms = 0.0;

    double model_load_ms = 0.0;
};

class Statistics {
public:
    void AddAudioSamples(uint64_t samples, int32_t sample_rate);

    void AddInference(double seconds);

    void AddCompleted(bool empty);

    void AddFailed();

    void SetQueueDepth(uint64_t depth);

    void SetDroppedSamples(uint64_t dropped);

    void SetModelLoadMs(double milliseconds);

    SessionStats Snapshot() const;

private:
    std::atomic<uint64_t> audio_samples_{0};
    std::atomic<uint64_t> sample_rate_{16000};
    std::atomic<uint64_t> completed_{0};
    std::atomic<uint64_t> failed_{0};
    std::atomic<uint64_t> empty_{0};
    std::atomic<uint64_t> dropped_{0};
    std::atomic<uint64_t> queue_depth_{0};

    std::atomic<uint64_t> inference_count_{0};
    std::atomic<uint64_t> inference_us_{0};  // inference ms * 1000
    std::atomic<uint64_t> peak_inference_us_{0};
    std::atomic<uint64_t> model_load_us_{0};
};

}  // namespace moonshine
