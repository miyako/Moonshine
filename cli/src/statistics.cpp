#include "moonshine/statistics.hpp"

#include <algorithm>

namespace moonshine {

void Statistics::AddAudioSamples(uint64_t samples, int32_t sample_rate) {
    audio_samples_.fetch_add(samples, std::memory_order_relaxed);
    if (sample_rate > 0) {
        sample_rate_.store(static_cast<uint64_t>(sample_rate),
                           std::memory_order_relaxed);
    }
}

void Statistics::AddInference(double seconds) {
    if (seconds < 0.0) seconds = 0.0;
    const uint64_t micros = static_cast<uint64_t>(seconds * 1'000'000.0);
    inference_us_.fetch_add(micros, std::memory_order_relaxed);
    inference_count_.fetch_add(1, std::memory_order_relaxed);

    uint64_t peak = peak_inference_us_.load(std::memory_order_relaxed);
    while (micros > peak &&
           !peak_inference_us_.compare_exchange_weak(peak, micros,
                                                     std::memory_order_relaxed)) {
    }
}

void Statistics::AddCompleted(bool empty) {
    completed_.fetch_add(1, std::memory_order_relaxed);
    if (empty) empty_.fetch_add(1, std::memory_order_relaxed);
}

void Statistics::AddFailed() { failed_.fetch_add(1, std::memory_order_relaxed); }

void Statistics::SetQueueDepth(uint64_t depth) {
    queue_depth_.store(depth, std::memory_order_relaxed);
}

void Statistics::SetDroppedSamples(uint64_t dropped) {
    dropped_.store(dropped, std::memory_order_relaxed);
}

void Statistics::SetModelLoadMs(double milliseconds) {
    model_load_us_.store(static_cast<uint64_t>(milliseconds * 1000.0),
                         std::memory_order_relaxed);
}

SessionStats Statistics::Snapshot() const {
    SessionStats stats;
    const uint64_t samples = audio_samples_.load(std::memory_order_relaxed);
    const uint64_t rate =
        std::max<uint64_t>(1, sample_rate_.load(std::memory_order_relaxed));
    stats.audio_seconds = static_cast<double>(samples) /
                          static_cast<double>(rate);
    const uint64_t count = inference_count_.load(std::memory_order_relaxed);
    const double inference_ms =
        static_cast<double>(inference_us_.load(std::memory_order_relaxed)) /
        1000.0;
    stats.inference_seconds = inference_ms / 1000.0;
    stats.real_time_factor =
        stats.audio_seconds > 0.0 ? stats.inference_seconds / stats.audio_seconds
                                  : 0.0;
    stats.completed_utterances = completed_.load(std::memory_order_relaxed);
    stats.failed_utterances = failed_.load(std::memory_order_relaxed);
    stats.empty_results = empty_.load(std::memory_order_relaxed);
    stats.dropped_samples = dropped_.load(std::memory_order_relaxed);
    stats.queue_depth = queue_depth_.load(std::memory_order_relaxed);
    stats.average_inference_ms = count > 0 ? inference_ms / count : 0.0;
    stats.peak_inference_ms =
        static_cast<double>(peak_inference_us_.load(std::memory_order_relaxed)) /
        1000.0;
    stats.model_load_ms =
        static_cast<double>(model_load_us_.load(std::memory_order_relaxed)) /
        1000.0;
    return stats;
}

}  // namespace moonshine
