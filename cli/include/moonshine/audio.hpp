// moonshine/audio.hpp
//
// Canonical audio representation (DESIGN.md sections 8.2 and 12.1).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace moonshine {

struct AudioBuffer {
    std::vector<float> samples;  // mono, [-1, 1]
    int32_t sample_rate = 16000;
    int32_t channels = 1;

    uint64_t first_sample = 0;
    uint64_t sample_count = 0;

    double StartSeconds() const;
    double EndSeconds() const;
    double DurationSeconds() const;

    bool Validate() const;
};

struct AudioSegment {
    uint64_t id = 0;
    AudioBuffer audio;

    int64_t start_ms = 0;
    int64_t end_ms = 0;

    bool forced_boundary = false;

    int64_t DurationMs() const { return end_ms - start_ms; }
};

struct Transcript {
    uint64_t id = 0;

    std::string text;
    std::string language;

    int64_t start_ms = 0;
    int64_t end_ms = 0;

    bool is_final = true;
};

// Mixes interleaved input down to mono.
std::vector<float> MixToMono(const std::vector<float> &interleaved,
                             int32_t channels);

// True when every sample is finite and inside [-1, 1] (tolerance inclusive).
bool SamplesAreValid(const std::vector<float> &samples);

}  // namespace moonshine
