// Energy VAD plus utterance segmentation.
//
// The segmenter receives mono float samples at the model sample rate and
// emits non-overlapping utterances. Pre-roll samples are only taken from
// idle audio, so consecutive segments never duplicate samples.
#include "moonshine/audio_segmenter.hpp"

#include <algorithm>
#include <cmath>

namespace moonshine {
namespace {
constexpr float kFloorDb = -120.0f;
}

AudioSegmenter::AudioSegmenter(const SegmenterOptions &options)
    : options_(options) {
    if (options_.sample_rate <= 0) options_.sample_rate = 16000;
    if (options_.chunk_ms < 10) options_.chunk_ms = 10;
    if (options_.chunk_ms > 1000) options_.chunk_ms = 1000;
    if (options_.max_utterance_ms <= options_.min_utterance_ms) {
        options_.max_utterance_ms = options_.min_utterance_ms + 1000;
    }

    const int64_t rate = options_.sample_rate;
    chunk_samples_ = static_cast<size_t>(rate * options_.chunk_ms / 1000);
    if (chunk_samples_ == 0) chunk_samples_ = 1;
    pre_roll_capacity_ =
        static_cast<uint64_t>(rate * options_.pre_roll_ms / 1000);
    hangover_samples_ = rate * options_.hangover_ms / 1000;
    min_utterance_samples_ = rate * options_.min_utterance_ms / 1000;
    max_utterance_samples_ = rate * options_.max_utterance_ms / 1000;
    pre_roll_.reserve(pre_roll_capacity_);
    segment_.reserve(static_cast<size_t>(max_utterance_samples_));
}

void AudioSegmenter::SetOnSpeechStart(std::function<void(int64_t)> callback) {
    on_speech_start_ = std::move(callback);
}

void AudioSegmenter::SetOnSpeechEnd(std::function<void(AudioSegment)> callback) {
    on_speech_end_ = std::move(callback);
}

float AudioSegmenter::ChunkDb(const float *samples, size_t count) const {
    if (count == 0) return kFloorDb;
    double sum = 0.0;
    for (size_t i = 0; i < count; ++i) {
        sum += static_cast<double>(samples[i]) * samples[i];
    }
    const double mean_square = sum / static_cast<double>(count);
    if (mean_square <= 0.0) return kFloorDb;
    const double db = 10.0 * std::log10(mean_square);
    return static_cast<float>(std::max<double>(db, kFloorDb));
}

void AudioSegmenter::StartSegment(uint64_t start_sample) {
    segment_.clear();
    segment_t0_sample_ = start_sample;
    active_ = true;
    silence_samples_ = 0;
    if (on_speech_start_) {
        on_speech_start_(static_cast<int64_t>(start_sample * 1000 /
                                              options_.sample_rate));
    }
}

void AudioSegmenter::CloseSegment(bool forced) {
    const uint64_t length = segment_.size();
    const uint64_t end_sample = segment_t0_sample_ + length;
    const bool long_enough =
        length >= static_cast<uint64_t>(min_utterance_samples_);

    if (length > 0 && (long_enough || forced)) {
        AudioSegment segment;
        segment.id = next_id_++;
        segment.audio.samples = segment_;
        segment.audio.sample_rate = options_.sample_rate;
        segment.audio.channels = 1;
        segment.audio.first_sample = segment_t0_sample_;
        segment.audio.sample_count = length;
        segment.start_ms = static_cast<int64_t>(segment_t0_sample_ * 1000 /
                                                options_.sample_rate);
        segment.end_ms =
            static_cast<int64_t>(end_sample * 1000 / options_.sample_rate);
        segment.forced_boundary = forced;
        if (on_speech_end_) on_speech_end_(std::move(segment));
    } else if (length > 0) {
        ++discarded_;
    }

    segment_.clear();
    segment_t0_sample_ = end_sample;
}

void AudioSegmenter::Push(const float *samples, size_t count,
                          uint64_t first_sample) {
    if (samples == nullptr || count == 0) return;

    if (pending_.empty()) {
        pending_first_sample_ = first_sample;
    }
    pending_.insert(pending_.end(), samples, samples + count);

    size_t consumed = 0;
    while (pending_.size() - consumed >= chunk_samples_) {
        const float *chunk = pending_.data() + consumed;
        const uint64_t chunk_start = pending_first_sample_ + consumed;
        consumed += chunk_samples_;

        if (!active_) {
            if (!options_.enabled) {
                StartSegment(chunk_start);
                segment_.assign(chunk, chunk + chunk_samples_);
                continue;
            }
            if (ChunkDb(chunk, chunk_samples_) > options_.threshold_db) {
                const uint64_t pre_roll_start =
                    pre_roll_.empty()
                        ? chunk_start
                        : chunk_start - pre_roll_.size();
                std::vector<float> carry;
                carry.swap(pre_roll_);
                StartSegment(pre_roll_start);
                segment_.insert(segment_.end(), carry.begin(), carry.end());
                segment_.insert(segment_.end(), chunk, chunk + chunk_samples_);
            } else {
                pre_roll_.insert(pre_roll_.end(), chunk,
                                 chunk + chunk_samples_);
                if (pre_roll_.size() > pre_roll_capacity_) {
                    const size_t excess = pre_roll_.size() - pre_roll_capacity_;
                    pre_roll_.erase(pre_roll_.begin(),
                                    pre_roll_.begin() +
                                        static_cast<std::ptrdiff_t>(excess));
                }
            }
            continue;
        }

        segment_.insert(segment_.end(), chunk, chunk + chunk_samples_);
        const float db = options_.enabled
                             ? ChunkDb(chunk, chunk_samples_)
                             : options_.threshold_db + 1.0f;
        if (db > options_.threshold_db) {
            silence_samples_ = 0;
        } else {
            silence_samples_ += static_cast<int64_t>(chunk_samples_);
        }

        if (segment_.size() >= static_cast<size_t>(max_utterance_samples_)) {
            CloseSegment(true);
            // Keep the stream active: speech continues across the boundary.
            StartSegment(segment_t0_sample_);
            continue;
        }

        if (options_.enabled && silence_samples_ >= hangover_samples_) {
            CloseSegment(false);
            active_ = false;
            pre_roll_.clear();
            silence_samples_ = 0;
        }
    }

    if (consumed > 0) {
        pending_.erase(pending_.begin(),
                       pending_.begin() + static_cast<std::ptrdiff_t>(consumed));
        pending_first_sample_ += consumed;
    }
}

void AudioSegmenter::Flush() {
    if (!pending_.empty()) {
        std::vector<float> remainder;
        remainder.swap(pending_);
        const uint64_t start = pending_first_sample_;
        Push(remainder.data(), remainder.size(), start);
        // A tail shorter than one chunk never reaches the chunk loop.
        const size_t tail = pending_.size();
        if (tail > 0) {
            if (active_) {
                segment_.insert(segment_.end(), pending_.begin(), pending_.end());
            } else if (!options_.enabled) {
                StartSegment(pending_first_sample_);
                segment_.assign(pending_.begin(), pending_.end());
            }
            pending_.clear();
        }
    }
    if (active_) {
        if (!segment_.empty()) CloseSegment(true);
        active_ = false;
        pre_roll_.clear();
        silence_samples_ = 0;
    }
}

void AudioSegmenter::Reset() {
    pre_roll_.clear();
    segment_.clear();
    pending_.clear();
    active_ = false;
    silence_samples_ = 0;
    segment_t0_sample_ = 0;
    pending_first_sample_ = 0;
    next_id_ = 1;
    discarded_ = 0;
}

}  // namespace moonshine
