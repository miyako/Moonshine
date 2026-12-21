// moonshine/audio_decoder.hpp
//
// WAV decoder (DESIGN.md section 8.14): PCM16/PCM24/PCM32 and float32.
#pragma once

#include <string>

#include "moonshine/audio.hpp"
#include "moonshine/error.hpp"
#include "moonshine/result.hpp"

namespace moonshine {

struct DecodedAudio {
    std::vector<float> interleaved;
    int32_t sample_rate = 16000;
    int32_t channels = 1;
    int32_t bits_per_sample = 16;
    int32_t format_tag = 1;  // 1 = PCM, 3 = IEEE float
    uint64_t frames = 0;
};

class AudioDecoder {
public:
    // Decodes a RIFF/WAVE file. Corrupt headers, truncated data, unsupported
    // sample rates and non-finite samples are rejected.
    static Result<DecodedAudio, Error> DecodeFile(const std::string &path);

    // Same, from a memory image (used by tests).
    static Result<DecodedAudio, Error> DecodeMemory(const uint8_t *data,
                                                    size_t size);
};

}  // namespace moonshine
