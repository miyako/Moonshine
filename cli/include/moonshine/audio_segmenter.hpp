// moonshine/audio_segmenter.hpp
//
// Energy Voice Activity Detection plus utterance segmentation
// (DESIGN.md sections 8.11 and 12.4).
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "moonshine/audio.hpp"

namespace moonshine {

struct SegmenterOptions {
    bool enabled = true;
    float threshold_db = -45.0f;

    int32_t chunk_ms = 100;
    int32_t hangover_ms = 600;
    int32_t pre_roll_ms = 300;

    int32_t min_utterance_ms = 200;
    int32_t max_utterance_ms = 20000;

    int32_t sample_rate = 16000;
};

class AudioSegmenter {
public:
    explicit AudioSegmenter(const SegmenterOptions &options);

    void Push(const float *samples, size_t count, uint64_t first_sample);

    void Flush();

    void Reset();

    void SetOnSpeechStart(std::function<void(int64_t)> callback);

    void SetOnSpeechEnd(std::function<void(AudioSegment)> callback);

    // Number of segments still below the minimum utterance length that were
    // discarded. Reported through statistics.
    uint64_t DiscardedSegments() const { return discarded_; }

private:
    void StartSegment(uint64_t start_sample);
    void CloseSegment(bool forced);
    float ChunkDb(const float *samples, size_t count) const;

    SegmenterOptions options_;

    std::function<void(int64_t)> on_speech_start_;
    std::function<void(AudioSegment)> on_speech_end_;

    std::vector<float> pre_roll_;
    std::vector<float> segment_;
    std::vector<float> pending_;
    size_t chunk_samples_;

    bool active_ = false;
    int64_t silence_samples_ = 0;
    uint64_t segment_t0_sample_ = 0;
    uint64_t pending_first_sample_ = 0;
    uint64_t next_id_ = 1;
    uint64_t discarded_ = 0;

    uint64_t pre_roll_capacity_;
    int64_t hangover_samples_;
    int64_t min_utterance_samples_;
    int64_t max_utterance_samples_;
};

}  // namespace moonshine
