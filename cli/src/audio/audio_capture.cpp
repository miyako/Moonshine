// Microphone capture compiled into the executable (no runtime audio DLL).
#define MA_NO_ENCODING
#define MA_NO_DECODING
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MA_NO_GENERATION
#define MA_NO_VORBIS
#define MA_NO_OPUS

#include "moonshine/audio_capture.hpp"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

// Single translation unit that compiles the miniaudio implementation.
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio/miniaudio.h"

namespace moonshine {
namespace {

constexpr size_t kRingCapacity = 1u << 19;  // 524288 mono float samples

class MiniAudioCapture final : public IAudioCapture {
public:
    MiniAudioCapture() = default;
    ~MiniAudioCapture() override { Stop(); }

    Result<void, Error> Initialize(const std::string &device_id) override {
        if (initialized_) return Ok();
        device_id_ = device_id;

        if (ma_context_init(nullptr, 0, nullptr, &context_) != MA_SUCCESS) {
            return MakeError(ErrorCode::AudioInitializationFailed,
                             "audio context initialization failed");
        }
        context_ready_ = true;

        ma_device_id selected{};
        bool have_selected = false;
        ma_device_info *playback = nullptr;
        ma_uint32 playback_count = 0;
        ma_device_info *capture = nullptr;
        ma_uint32 capture_count = 0;
        if (ma_context_get_devices(&context_, &playback, &playback_count,
                                   &capture, &capture_count) == MA_SUCCESS) {
            (void)playback;
            (void)playback_count;
            for (ma_uint32 i = 0; i < capture_count; ++i) {
                const std::string name = capture[i].name;
                const std::string id = std::to_string(i);
                const bool is_default = capture[i].isDefault != 0;
                if (!have_selected &&
                    (device_id.empty() || device_id == "default" ||
                     device_id == name || device_id == id) &&
                    (device_id != "default" || is_default)) {
                    selected = capture[i].id;
                    have_selected = true;
                    device_name_ = name;
                }
            }
            if (!have_selected) {
                for (ma_uint32 i = 0; i < capture_count; ++i) {
                    if (capture[i].isDefault != 0) {
                        selected = capture[i].id;
                        have_selected = true;
                        device_name_ = capture[i].name;
                        break;
                    }
                }
            }
            if (!have_selected && capture_count > 0) {
                selected = capture[0].id;
                have_selected = true;
                device_name_ = capture[0].name;
            }
        }

        if (device_id != "default" && !device_id.empty() && !have_selected) {
            return MakeError(ErrorCode::AudioDeviceNotFound,
                             "audio input device not found: " + device_id);
        }

        ma_device_config config = ma_device_config_init(ma_device_type_capture);
        config.capture.format = ma_format_f32;
        if (have_selected) config.capture.pDeviceID = &selected;
        config.capture.channels = 1;
        config.sampleRate = 16000;
        config.periodSizeInMilliseconds = 20;
        config.dataCallback = &MiniAudioCapture::OnData;
        config.pUserData = this;

        if (ma_device_init(&context_, &config, &device_) != MA_SUCCESS) {
            return MakeError(ErrorCode::AudioInitializationFailed,
                             "audio capture device initialization failed");
        }
        device_ready_ = true;
        sample_rate_ = static_cast<int32_t>(device_.sampleRate);
        channels_ = static_cast<int32_t>(device_.capture.channels);
        if (device_name_.empty()) {
            char name[256] = {0};
            ma_device_get_name(&device_, ma_device_type_capture, name,
                               sizeof(name), nullptr);
            device_name_ = name;
        }
        initialized_ = true;
        return Ok();
    }

    Result<void, Error> Start() override {
        if (!initialized_) {
            return MakeError(ErrorCode::AudioInitializationFailed,
                             "audio capture is not initialized");
        }
        if (running_) return Ok();
        if (ma_device_start(&device_) != MA_SUCCESS) {
            return MakeError(ErrorCode::AudioInitializationFailed,
                             "cannot start audio capture");
        }
        running_ = true;
        return Ok();
    }

    void Pause() override {
        if (running_) {
            ma_device_stop(&device_);
            running_ = false;
        }
    }

    void Resume() override { (void)Start(); }

    void Stop() noexcept override {
        if (device_ready_) {
            ma_device_stop(&device_);
            ma_device_uninit(&device_);
            device_ready_ = false;
        }
        if (context_ready_) {
            ma_context_uninit(&context_);
            context_ready_ = false;
        }
        running_ = false;
        initialized_ = false;
    }

    std::vector<AudioDevice> EnumerateDevices() override {
        std::vector<AudioDevice> devices;
        ma_context context;
        if (ma_context_init(nullptr, 0, nullptr, &context) != MA_SUCCESS) {
            return devices;
        }
        ma_device_info *playback = nullptr;
        ma_uint32 playback_count = 0;
        ma_device_info *capture = nullptr;
        ma_uint32 capture_count = 0;
        if (ma_context_get_devices(&context, &playback, &playback_count,
                                   &capture, &capture_count) == MA_SUCCESS) {
            for (ma_uint32 i = 0; i < capture_count; ++i) {
                AudioDevice device;
                device.id = std::to_string(i);
                device.name = capture[i].name;
                device.channels = 1;
                device.sample_rate = 16000;
                device.is_default = capture[i].isDefault != 0;
                devices.push_back(device);
            }
        }
        ma_context_uninit(&context);
        return devices;
    }

    size_t Read(float *destination, size_t max_samples) override {
        if (destination == nullptr || max_samples == 0) return 0;
        size_t copied = 0;
        uint64_t tail = tail_.load(std::memory_order_relaxed);
        const uint64_t head = head_.load(std::memory_order_acquire);
        while (tail < head && copied < max_samples) {
            destination[copied++] = ring_[tail % kRingCapacity];
            ++tail;
        }
        tail_.store(tail, std::memory_order_release);
        return copied;
    }

    int32_t SampleRate() const override { return sample_rate_; }

    int32_t Channels() const override { return channels_; }

    uint64_t DroppedSamples() const override {
        return dropped_.load(std::memory_order_relaxed);
    }

    std::string DeviceName() const override { return device_name_; }

private:
    static void OnData(ma_device *device, void *output, const void *input,
                       ma_uint32 frame_count) {
        (void)output;
        auto *self = static_cast<MiniAudioCapture *>(device->pUserData);
        if (self == nullptr || input == nullptr) return;
        const float *samples = static_cast<const float *>(input);
        const ma_uint32 channels =
            device->capture.channels == 0 ? 1 : device->capture.channels;
        uint64_t head = self->head_.load(std::memory_order_relaxed);
        uint64_t tail = self->tail_.load(std::memory_order_acquire);
        for (ma_uint32 frame = 0; frame < frame_count; ++frame) {
            float value = 0.0f;
            for (ma_uint32 channel = 0; channel < channels; ++channel) {
                value += samples[frame * channels + channel];
            }
            value /= static_cast<float>(channels);
            if (head - tail >= kRingCapacity) {
                // The consumer is behind; count the loss instead of blocking.
                self->dropped_.fetch_add(1, std::memory_order_relaxed);
                continue;
            }
            self->ring_[head % kRingCapacity] = value;
            ++head;
        }
        self->head_.store(head, std::memory_order_release);
    }

    ma_context context_{};
    ma_device device_{};
    bool context_ready_ = false;
    bool device_ready_ = false;
    bool initialized_ = false;
    bool running_ = false;

    std::string device_id_ = "default";
    std::string device_name_;
    int32_t sample_rate_ = 16000;
    int32_t channels_ = 1;

    std::vector<float> ring_ = std::vector<float>(kRingCapacity, 0.0f);
    std::atomic<uint64_t> head_{0};
    std::atomic<uint64_t> tail_{0};
    std::atomic<uint64_t> dropped_{0};
};

}  // namespace

std::unique_ptr<IAudioCapture> CreateAudioCapture() {
    return std::unique_ptr<IAudioCapture>(new MiniAudioCapture());
}

const char *PermissionStateName(PermissionState state) {
    switch (state) {
        case PermissionState::Granted:
            return "granted";
        case PermissionState::Denied:
            return "denied";
        case PermissionState::Unsupported:
            return "unsupported";
        case PermissionState::Unknown:
        default:
            return "unknown";
    }
}

}  // namespace moonshine
