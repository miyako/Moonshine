// RIFF/WAVE decoding for PCM16/24/32 and IEEE float32/64.
#include "moonshine/audio_decoder.hpp"

#include <cmath>
#include <cstring>
#include <fstream>
#include <vector>

namespace moonshine {
namespace {

uint16_t ReadU16(const uint8_t *data) {
    return static_cast<uint16_t>(data[0] | (data[1] << 8));
}

uint32_t ReadU32(const uint8_t *data) {
    return static_cast<uint32_t>(data[0]) | (static_cast<uint32_t>(data[1]) << 8) |
           (static_cast<uint32_t>(data[2]) << 16) |
           (static_cast<uint32_t>(data[3]) << 24);
}

[[maybe_unused]] uint64_t ReadU64(const uint8_t *data) {
    return static_cast<uint64_t>(ReadU32(data)) |
           (static_cast<uint64_t>(ReadU32(data + 4)) << 32);
}

}  // namespace

Result<DecodedAudio, Error> AudioDecoder::DecodeMemory(const uint8_t *data,
                                                       size_t size) {
    if (data == nullptr || size < 12) {
        return MakeError(ErrorCode::AudioDecodeFailed,
                         "audio input is too short to be a RIFF/WAVE file");
    }
    if (std::memcmp(data, "RIFF", 4) != 0 || std::memcmp(data + 8, "WAVE", 4) != 0) {
        if (std::memcmp(data, "RF64", 4) == 0) {
            return MakeError(ErrorCode::AudioDecodeFailed,
                             "RF64 audio is not supported; convert to PCM WAV");
        }
        return MakeError(ErrorCode::AudioDecodeFailed,
                         "unsupported audio container: expected RIFF/WAVE");
    }

    bool have_format = false;
    uint16_t format_tag = 0;
    uint16_t channels = 0;
    uint32_t sample_rate = 0;
    uint16_t bits_per_sample = 0;
    const uint8_t *audio = nullptr;
    size_t audio_size = 0;

    size_t offset = 12;
    while (offset + 8 <= size) {
        const uint8_t *chunk = data + offset;
        const uint32_t chunk_size = ReadU32(chunk + 4);
        const size_t body = offset + 8;
        if (body > size) break;
        if (std::memcmp(chunk, "fmt ", 4) == 0) {
            if (chunk_size < 16 || body + 16 > size) {
                return MakeError(ErrorCode::AudioDecodeFailed,
                                 "corrupt WAV fmt chunk");
            }
            format_tag = ReadU16(data + body);
            channels = ReadU16(data + body + 2);
            sample_rate = ReadU32(data + body + 4);
            bits_per_sample = ReadU16(data + body + 14);
            if (format_tag == 0xFFFE) {
                if (chunk_size < 40 || body + 40 > size) {
                    return MakeError(ErrorCode::AudioDecodeFailed,
                                     "corrupt WAVE_FORMAT_EXTENSIBLE header");
                }
                format_tag = ReadU16(data + body + 24);
            }
            have_format = true;
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            if (body >= size) {
                return MakeError(ErrorCode::AudioDecodeFailed,
                                 "truncated WAV data chunk");
            }
            const size_t available = size - body;
            const size_t declared = chunk_size;
            if (declared > available) {
                // Tolerate streaming WAV writers that use 0xFFFFFFFF, but never
                // read beyond the file image.
                if (declared != 0xFFFFFFFFu) {
                    return MakeError(ErrorCode::AudioDecodeFailed,
                                     "truncated WAV data chunk");
                }
                audio_size = available;
            } else {
                audio_size = declared;
            }
            audio = data + body;
        }
        offset = body + chunk_size + (chunk_size & 1u);
        if (chunk_size == 0xFFFFFFFFu) break;
    }

    if (!have_format || audio == nullptr) {
        return MakeError(ErrorCode::AudioDecodeFailed,
                         "WAV file has no fmt or data chunk");
    }
    if (channels < 1 || channels > 8) {
        return MakeError(ErrorCode::AudioDecodeFailed,
                         "unsupported channel count: " +
                             std::to_string(channels));
    }
    if (sample_rate < 8000 || sample_rate > 192000) {
        return MakeError(ErrorCode::AudioDecodeFailed,
                         "unsupported sample rate: " +
                             std::to_string(sample_rate));
    }
    const bool is_pcm = format_tag == 1;
    const bool is_float = format_tag == 3;
    if (!is_pcm && !is_float) {
        return MakeError(ErrorCode::AudioDecodeFailed,
                         "unsupported WAV format tag: " +
                             std::to_string(format_tag));
    }
    if (is_pcm && bits_per_sample != 16 && bits_per_sample != 24 &&
        bits_per_sample != 32) {
        return MakeError(ErrorCode::AudioDecodeFailed,
                         "unsupported PCM bit depth: " +
                             std::to_string(bits_per_sample));
    }
    if (is_float && bits_per_sample != 32 && bits_per_sample != 64) {
        return MakeError(ErrorCode::AudioDecodeFailed,
                         "unsupported float bit depth: " +
                             std::to_string(bits_per_sample));
    }

    const size_t bytes_per_sample =
        static_cast<size_t>(bits_per_sample / 8);
    const size_t frame_bytes = bytes_per_sample * channels;
    if (frame_bytes == 0) {
        return MakeError(ErrorCode::AudioDecodeFailed, "invalid WAV frame size");
    }
    const size_t frames = audio_size / frame_bytes;
    if (frames == 0) {
        return MakeError(ErrorCode::AudioDecodeFailed,
                         "audio file contains no samples");
    }

    DecodedAudio decoded;
    decoded.sample_rate = static_cast<int32_t>(sample_rate);
    decoded.channels = static_cast<int32_t>(channels);
    decoded.bits_per_sample = static_cast<int32_t>(bits_per_sample);
    decoded.format_tag = static_cast<int32_t>(format_tag);
    decoded.frames = frames;
    decoded.interleaved.resize(frames * channels);

    for (size_t i = 0; i < decoded.interleaved.size(); ++i) {
        const uint8_t *sample = audio + i * bytes_per_sample;
        float value = 0.0f;
        if (is_float && bits_per_sample == 32) {
            float raw = 0.0f;
            std::memcpy(&raw, sample, sizeof(raw));
            value = raw;
        } else if (is_float && bits_per_sample == 64) {
            double raw = 0.0;
            std::memcpy(&raw, sample, sizeof(raw));
            value = static_cast<float>(raw);
        } else if (bits_per_sample == 16) {
            const int16_t raw = static_cast<int16_t>(ReadU16(sample));
            value = static_cast<float>(raw / 32768.0);
        } else if (bits_per_sample == 24) {
            int32_t raw = static_cast<int32_t>(sample[0]) |
                          (static_cast<int32_t>(sample[1]) << 8) |
                          (static_cast<int32_t>(sample[2]) << 16);
            if ((raw & 0x800000) != 0) raw |= static_cast<int32_t>(0xFF000000);
            value = static_cast<float>(raw / 8388608.0);
        } else if (bits_per_sample == 32) {
            const int32_t raw = static_cast<int32_t>(ReadU32(sample));
            value = static_cast<float>(static_cast<double>(raw) / 2147483648.0);
        }
        if (!std::isfinite(value)) {
            return MakeError(ErrorCode::AudioDecodeFailed,
                             "audio contains a non-finite sample");
        }
        decoded.interleaved[i] = value;
    }

    return decoded;
}

Result<DecodedAudio, Error> AudioDecoder::DecodeFile(const std::string &path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return MakeError(ErrorCode::AudioDecodeFailed,
                         "cannot open audio file: " + path);
    }
    std::vector<uint8_t> image((std::istreambuf_iterator<char>(stream)),
                               std::istreambuf_iterator<char>());
    if (!stream.eof() && stream.fail()) {
        return MakeError(ErrorCode::AudioDecodeFailed,
                         "cannot read audio file: " + path);
    }
    if (image.empty()) {
        return MakeError(ErrorCode::AudioDecodeFailed,
                         "audio file is empty: " + path);
    }
    auto result = DecodeMemory(image.data(), image.size());
    if (!result.ok()) {
        Error error = result.error();
        error.details = path;
        return error;
    }
    return result;
}

}  // namespace moonshine
