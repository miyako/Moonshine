// moonshine/audio_capture.hpp
//
// Microphone capture backed by miniaudio, compiled into the executable
// (DESIGN.md sections 8.10 and 12.2).
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "moonshine/error.hpp"
#include "moonshine/result.hpp"

namespace moonshine {

struct AudioDevice {
    std::string id;
    std::string name;
    int32_t channels = 1;
    int32_t sample_rate = 16000;
    bool is_default = false;
};

enum class PermissionState {
    Unknown,
    Granted,
    Denied,
    Unsupported,
};

const char *PermissionStateName(PermissionState state);

class IAudioCapture {
public:
    virtual ~IAudioCapture() = default;

    virtual Result<void, Error> Initialize(const std::string &device_id) = 0;

    virtual Result<void, Error> Start() = 0;

    virtual void Pause() = 0;

    virtual void Resume() = 0;

    virtual void Stop() noexcept = 0;

    virtual std::vector<AudioDevice> EnumerateDevices() = 0;

    // Drains captured mono float samples into destination. Returns the number
    // of samples copied. Never blocks.
    virtual size_t Read(float *destination, size_t max_samples) = 0;

    virtual int32_t SampleRate() const = 0;

    virtual int32_t Channels() const = 0;

    virtual uint64_t DroppedSamples() const = 0;

    virtual std::string DeviceName() const = 0;
};

std::unique_ptr<IAudioCapture> CreateAudioCapture();

// Microphone permission query/request for the current process.
PermissionState QueryMicrophonePermission(std::string *detail = nullptr);
PermissionState RequestMicrophonePermission(std::string *detail = nullptr);

}  // namespace moonshine
