// Band-limited resampling to the canonical 16 kHz inference rate.
#include "moonshine/audio_resampler.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace moonshine {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kTaps = 24;

double BesselI0(double x) {
    double sum = 1.0;
    double term = 1.0;
    const double half = x / 2.0;
    for (int k = 1; k < 32; ++k) {
        term *= (half / k) * (half / k);
        sum += term;
        if (term < 1e-12 * sum) break;
    }
    return sum;
}

double Kaiser(double t, double beta) {
    // t in [-1, 1]
    if (std::fabs(t) >= 1.0) return 0.0;
    return BesselI0(beta * std::sqrt(1.0 - t * t)) / BesselI0(beta);
}

}  // namespace

std::vector<float> ResampleLinear(const std::vector<float> &input,
                                  int32_t input_rate, int32_t output_rate) {
    if (input_rate == output_rate || input.empty()) return input;
    const double ratio = static_cast<double>(output_rate) /
                         static_cast<double>(input_rate);
    const size_t output_size = static_cast<size_t>(
        std::llround(static_cast<double>(input.size()) * ratio));
    std::vector<float> output(output_size, 0.0f);
    for (size_t i = 0; i < output_size; ++i) {
        const double position = static_cast<double>(i) / ratio;
        const size_t left = static_cast<size_t>(position);
        const double fraction = position - static_cast<double>(left);
        const float a = input[std::min(left, input.size() - 1)];
        const float b = input[std::min(left + 1, input.size() - 1)];
        output[i] = static_cast<float>(a + (b - a) * fraction);
    }
    return output;
}

std::vector<float> Resample(const std::vector<float> &input, int32_t input_rate,
                            int32_t output_rate) {
    if (input.empty() || input_rate == output_rate || input_rate <= 0 ||
        output_rate <= 0) {
        return input;
    }

    const double ratio = static_cast<double>(output_rate) /
                         static_cast<double>(input_rate);
    // Relative cutoff: never upsample content above either rate's Nyquist.
    const double cutoff = std::min(1.0, ratio) * 0.95;
    const double beta = 8.0;
    const size_t output_size = static_cast<size_t>(
        std::llround(static_cast<double>(input.size()) * ratio));
    std::vector<float> output(output_size, 0.0f);

    const double half_width = kTaps / 2.0;  // in input samples
    for (size_t i = 0; i < output_size; ++i) {
        const double center = static_cast<double>(i) / ratio;
        const int64_t first = static_cast<int64_t>(
            std::ceil(center - half_width));
        const int64_t last =
            static_cast<int64_t>(std::floor(center + half_width));
        double accumulator = 0.0;
        double weight_sum = 0.0;
        for (int64_t j = first; j <= last; ++j) {
            const double distance = static_cast<double>(j) - center;
            const double normalized = distance / half_width;
            if (std::fabs(normalized) >= 1.0) continue;
            const double sinc_argument = cutoff * distance;
            const double sinc = (std::fabs(sinc_argument) < 1e-12)
                                    ? 1.0
                                    : std::sin(kPi * sinc_argument) /
                                          (kPi * sinc_argument);
            const double weight = cutoff * sinc * Kaiser(normalized, beta);
            const size_t index =
                static_cast<size_t>(std::min<int64_t>(
                    std::max<int64_t>(j, 0),
                    static_cast<int64_t>(input.size()) - 1));
            accumulator += weight * input[index];
            weight_sum += weight;
        }
        output[i] = weight_sum != 0.0
                        ? static_cast<float>(accumulator / weight_sum)
                        : 0.0f;
    }
    return output;
}

size_t ClampSamples(std::vector<float> &samples) {
    size_t clamped = 0;
    for (float &sample : samples) {
        if (!std::isfinite(sample)) {
            sample = 0.0f;
            ++clamped;
            continue;
        }
        if (sample > 1.0f) {
            sample = 1.0f;
            ++clamped;
        } else if (sample < -1.0f) {
            sample = -1.0f;
            ++clamped;
        }
    }
    return clamped;
}

}  // namespace moonshine
