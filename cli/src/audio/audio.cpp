#include "moonshine/audio.hpp"

#include <cmath>

namespace moonshine {

double AudioBuffer::StartSeconds() const {
    if (sample_rate <= 0) return 0.0;
    return static_cast<double>(first_sample) / sample_rate;
}

double AudioBuffer::EndSeconds() const {
    if (sample_rate <= 0) return 0.0;
    return static_cast<double>(first_sample + sample_count) /
           static_cast<double>(sample_rate);
}

double AudioBuffer::DurationSeconds() const {
    if (sample_rate <= 0) return 0.0;
    return static_cast<double>(sample_count) / static_cast<double>(sample_rate);
}

bool AudioBuffer::Validate() const {
    if (sample_rate < 8000 || sample_rate > 192000) return false;
    if (channels < 1 || channels > 8) return false;
    return SamplesAreValid(samples);
}

std::vector<float> MixToMono(const std::vector<float> &interleaved,
                             int32_t channels) {
    if (channels <= 1) return interleaved;
    const size_t frames = interleaved.size() / static_cast<size_t>(channels);
    std::vector<float> mono(frames, 0.0f);
    for (size_t frame = 0; frame < frames; ++frame) {
        double sum = 0.0;
        for (int32_t channel = 0; channel < channels; ++channel) {
            sum += interleaved[frame * static_cast<size_t>(channels) +
                               static_cast<size_t>(channel)];
        }
        mono[frame] = static_cast<float>(sum / channels);
    }
    return mono;
}

bool SamplesAreValid(const std::vector<float> &samples) {
    for (float sample : samples) {
        if (!std::isfinite(sample)) return false;
        if (sample < -1.0f || sample > 1.0f) return false;
    }
    return true;
}

}  // namespace moonshine
