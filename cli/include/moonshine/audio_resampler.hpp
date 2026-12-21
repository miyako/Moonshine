// moonshine/audio_resampler.hpp
//
// Windowed-sinc resampling to the canonical 16 kHz rate (DESIGN.md 12.3).
#pragma once

#include <vector>

namespace moonshine {

std::vector<float> ResampleLinear(const std::vector<float> &input,
                                  int32_t input_rate, int32_t output_rate);

// Band-limited (Kaiser-windowed sinc) resampler. Used for every rate
// conversion so the recognised timeline is preserved.
std::vector<float> Resample(const std::vector<float> &input, int32_t input_rate,
                            int32_t output_rate);

// Clamps every sample into [-1, 1]; non-finite samples are replaced by zero.
size_t ClampSamples(std::vector<float> &samples);

}  // namespace moonshine
