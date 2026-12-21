// `serve`: persistent process, one loaded recognizer, NDJSON events on stdout.
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "moonshine/audio_capture.hpp"
#include "moonshine/audio_decoder.hpp"
#include "moonshine/audio_resampler.hpp"
#include "moonshine/audio_segmenter.hpp"
#include "moonshine/cli.hpp"
#include "moonshine/command.hpp"
#include "moonshine/jsonl_reader.hpp"
#include "moonshine/jsonl_writer.hpp"
#include "moonshine/model_registry.hpp"
#include "moonshine/platform.hpp"
#include "moonshine/protocol.hpp"
#include "moonshine/recognizer.hpp"
#include "moonshine/statistics.hpp"
#include "moonshine/version.hpp"

namespace moonshine {
namespace {

Json ErrorJsonFor(const Error &error) {
    Json value = Json::object();
    value["protocol"] = kProtocolVersion;
    value["kind"] = "error";
    value["error"] = Json::object();
    value["error"]["code"] = ErrorCodeName(error.code);
    value["error"]["message"] = error.message;
    if (!error.details.empty()) value["error"]["details"] = error.details;
    return value;
}

std::string RegistryPathFor(const Config &config) {
    if (!config.registry.empty()) return config.registry;
    const char *environment = std::getenv("MOONSHINE_REGISTRY");
    if (environment != nullptr && environment[0] != '\0') {
        return std::string(environment);
    }
    return std::string();
}

SegmenterOptions SegmenterOptionsForConfig(const Config &config) {
    SegmenterOptions options;
    options.enabled = config.vad != "off";
    options.threshold_db = static_cast<float>(config.vad_threshold_db);
    options.chunk_ms = config.chunk_ms;
    options.hangover_ms = config.vad_hangover_ms;
    options.pre_roll_ms = config.pre_roll_ms;
    options.min_utterance_ms = config.min_utterance_ms;
    options.max_utterance_ms = config.max_utterance_ms;
    options.sample_rate = 16000;
    return options;
}

struct Completed {
    Transcript transcript;
    double elapsed = 0.0;
    bool ok = false;
    Error error;
};

class InferenceWorker {
public:
    InferenceWorker(IRecognizer *recognizer, size_t max_queued_samples)
        : recognizer_(recognizer), max_queued_samples_(max_queued_samples) {}

    ~InferenceWorker() { Stop(); }

    void Start() {
        thread_ = std::thread([this] { Loop(); });
    }

    bool Submit(AudioSegment segment) {
        std::lock_guard<std::mutex> lock(mutex_);
        const size_t queued = queued_samples_;
        if (max_queued_samples_ > 0 &&
            queued + segment.audio.samples.size() > max_queued_samples_) {
            return false;
        }
        queued_samples_ += segment.audio.samples.size();
        queue_.push_back(std::move(segment));
        has_job_.notify_one();
        return true;
    }

    void Close() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            closing_ = true;
        }
        has_job_.notify_all();
    }

    bool Drain(std::vector<Completed> *results) {
        std::lock_guard<std::mutex> lock(results_mutex_);
        if (results_.empty()) return false;
        for (auto &result : results_) results->push_back(std::move(result));
        results_.clear();
        return true;
    }

    void Stop() {
        Close();
        if (thread_.joinable()) thread_.join();
    }

    size_t Depth() {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }

private:
    void Loop() {
        while (true) {
            AudioSegment segment;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                has_job_.wait(lock, [this] {
                    return closing_ || !queue_.empty();
                });
                if (queue_.empty()) {
                    if (closing_) return;
                    continue;
                }
                segment = std::move(queue_.front());
                queue_.pop_front();
                queued_samples_ -= segment.audio.samples.size();
            }
            Completed completed;
            const double started = MonotonicSeconds();
            auto result = recognizer_->Transcribe(segment);
            completed.elapsed = MonotonicSeconds() - started;
            if (result.ok()) {
                completed.ok = true;
                completed.transcript = result.value();
            } else {
                completed.error = result.error();
            }
            {
                std::lock_guard<std::mutex> lock(results_mutex_);
                results_.push_back(std::move(completed));
            }
        }
    }

    IRecognizer *recognizer_;
    size_t max_queued_samples_;

    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable has_job_;
    std::deque<AudioSegment> queue_;
    size_t queued_samples_ = 0;
    bool closing_ = false;

    std::mutex results_mutex_;
    std::vector<Completed> results_;
};

using Clock = std::chrono::steady_clock;

}  // namespace

int RunServe(const Config &config) {
    ModelRegistry registry(RegistryPathFor(config));
    // Resolve the model exactly as the one-shot commands do.
    std::string directory = config.model;
    if (directory.empty()) {
        if (registry.has_registry()) {
            auto entry = registry.FindModel(config.model_id);
            if (!entry.has_value()) {
                Error error = MakeError(ErrorCode::ModelMissing,
                                        "unknown model id: " + config.model_id);
                std::cerr << SerializeJsonLine(ErrorJsonFor(error)) << "\n";
                return ExitCodeFor(error.code);
            }
            directory = ParentPath(entry->manifest);
        }
    }
    if (directory.empty()) {
        Error error = MakeError(ErrorCode::InvalidArguments,
                                "serve requires --model DIR");
        std::cerr << SerializeJsonLine(ErrorJsonFor(error)) << "\n";
        return ExitCodeFor(error.code);
    }
    auto manifest = registry.LoadManifest(directory);
    if (!manifest.ok()) {
        std::cerr << SerializeJsonLine(ErrorJsonFor(manifest.error())) << "\n";
        return ExitCodeFor(manifest.error().code);
    }
    if (!config.encoder.empty()) manifest.value().encoder.path = config.encoder;
    if (!config.decoder.empty()) {
        manifest.value().merged_decoder.path = config.decoder;
    }
    if (!config.tokens.empty()) manifest.value().tokens.path = config.tokens;

    auto validation = registry.ValidateModel(manifest.value());
    if (!validation.ok()) {
        std::cerr << SerializeJsonLine(ErrorJsonFor(validation.error())) << "\n";
        return ExitCodeFor(validation.error().code);
    }

    EventWriter writer(NewSessionId(), VersionString(), EngineName(),
                       EngineVersion());
    auto sink = writer.SetOutputFile(config.output, config.overwrite);
    if (!sink.ok()) {
        std::cerr << SerializeJsonLine(ErrorJsonFor(sink.error())) << "\n";
        return ExitCodeFor(sink.error().code);
    }
    writer.EnableDocument(false);

    if (config.backend != "cpu" && config.backend != "auto") {
        Error error = MakeError(ErrorCode::UnsupportedBackend,
                                "requested backend is not available in this "
                                "build",
                                "backend: " + config.backend +
                                    ", available: cpu");
        (void)writer.EmitError(error);
        return ExitCodeFor(error.code);
    }

    auto recognizer = CreateRecognizer();
    RecognizerOptions options;
    options.threads = config.threads;
    options.debug = config.debug;
    options.backend = "cpu";
    options.language =
        config.language.empty() ? manifest.value().language : config.language;
    const double load_started = MonotonicSeconds();
    auto initialized = recognizer->Initialize(manifest.value(), options);
    const double load_ms = (MonotonicSeconds() - load_started) * 1000.0;
    if (!initialized.ok()) {
        (void)writer.EmitError(initialized.error());
        return ExitCodeFor(initialized.error().code);
    }

    Json ready = Json::object();
    ready["model"] = Json::object();
    ready["model"]["id"] = manifest.value().id;
    ready["model"]["name"] = manifest.value().name;
    ready["model"]["architecture"] = manifest.value().architecture;
    ready["model"]["engine"] = manifest.value().engine;
    ready["model"]["language"] = manifest.value().language;
    ready["model"]["path"] = manifest.value().root_directory;
    ready["model"]["loadedMs"] = load_ms;
    ready["audio"] = Json::object();
    ready["audio"]["sampleRate"] = 16000;
    ready["audio"]["channels"] = 1;
    ready["audio"]["format"] = "pcm-f32";
    const bool use_microphone = config.source != "file";
    ready["source"] = Json::object();
    ready["source"]["type"] = use_microphone ? "microphone" : "file";
    ready["source"]["device"] = use_microphone ? config.device : "";
    ready["formats"] = Json::array({"jsonl"});
    auto ready_event = writer.EmitReady(ready);
    if (!ready_event.ok()) return ExitCodeFor(ready_event.error().code);

    std::unique_ptr<IAudioCapture> capture = CreateAudioCapture();
    std::vector<float> file_samples;

    // Audio source: live microphone or a decoded file replayed through the same
    // pipeline (deterministic protocol tests and 4D host fixtures).
    if (use_microphone) {
        std::string permission_detail;
        const PermissionState permission =
            RequestMicrophonePermission(&permission_detail);
        if (permission == PermissionState::Denied) {
            Error error = MakeError(ErrorCode::AudioPermissionDenied,
                                    "microphone permission is denied",
                                    permission_detail);
            (void)writer.EmitError(error);
            return ExitCodeFor(error.code);
        }

        auto capture_initialized = capture->Initialize(config.device);
        if (!capture_initialized.ok()) {
            (void)writer.EmitError(capture_initialized.error());
            return ExitCodeFor(capture_initialized.error().code);
        }
        auto started = capture->Start();
        if (!started.ok()) {
            (void)writer.EmitError(started.error());
            return ExitCodeFor(started.error().code);
        }
    } else {
        auto decoded = AudioDecoder::DecodeFile(config.input);
        if (!decoded.ok()) {
            (void)writer.EmitError(decoded.error());
            return ExitCodeFor(decoded.error().code);
        }
        file_samples = MixToMono(decoded.value().interleaved,
                                 decoded.value().channels);
        file_samples = Resample(file_samples, decoded.value().sample_rate,
                                16000);
        ClampSamples(file_samples);
        ready["source"]["path"] = config.input;
        ready["source"]["durationSeconds"] =
            static_cast<double>(file_samples.size()) / 16000.0;
    }

    Json listening = Json::object();
    listening["state"] = "listening";
    listening["device"] = use_microphone ? capture->DeviceName() : "file";
    listening["sampleRate"] = use_microphone ? capture->SampleRate() : 16000;
    (void)writer.Emit("status", listening);

    Statistics statistics;
    statistics.SetModelLoadMs(load_ms);

    const size_t max_queued_samples =
        config.max_queue_ms > 0
            ? static_cast<size_t>(config.max_queue_ms) * 16
            : 0;

    InferenceWorker worker(recognizer.get(), max_queued_samples);
    worker.Start();

    AudioSegmenter segmenter(SegmenterOptionsForConfig(config));
    std::atomic<bool> overrun_reported{false};

    segmenter.SetOnSpeechStart([&](int64_t start_ms) {
        Json body = Json::object();
        body["state"] = "start";
        body["start"] = start_ms;
        (void)writer.Emit("speech", body);
    });
    segmenter.SetOnSpeechEnd([&](AudioSegment segment) {
        if (!worker.Submit(std::move(segment))) {
            statistics.AddFailed();
            if (!overrun_reported.exchange(true)) {
                WarningEvent warning;
                warning.code = "audio_overrun";
                warning.message =
                    "utterance queue is full; audio was dropped";
                warning.fatal = false;
                (void)writer.EmitWarning(warning);
            }
        }
    });

    JsonlReader reader;
    reader.Start();

    bool paused = false;
    bool stopping = false;
    size_t file_position = 0;
    std::string stop_reason = "stop_command";
    uint64_t total_samples = 0;
    double last_stats = MonotonicSeconds();
    int exit_code = 0;

    std::vector<float> buffer(3200, 0.0f);

    while (!stopping) {
        while (true) {
            std::string line;
            if (!reader.Pop(&line)) break;
            const CommandParseResult parsed = ParseCommand(line);
            if (!parsed.ok) {
                (void)writer.EmitError(parsed.error);
                continue;
            }
            switch (parsed.command.type) {
                case CommandType::Pause:
                    if (!paused) {
                        capture->Pause();
                        paused = true;
                        (void)writer.EmitStatus("paused");
                    }
                    break;
                case CommandType::Resume:
                    if (paused) {
                        capture->Resume();
                        paused = false;
                        (void)writer.EmitStatus("listening");
                    }
                    break;
                case CommandType::Flush:
                    segmenter.Flush();
                    (void)writer.EmitStatus("listening");
                    break;
                case CommandType::GetStats: {
                    const SessionStats snapshot = statistics.Snapshot();
                    statistics.SetQueueDepth(worker.Depth());
                    Json body = Json::object();
                    body["audioSeconds"] = snapshot.audio_seconds;
                    body["inferenceSeconds"] = snapshot.inference_seconds;
                    body["realTimeFactor"] = snapshot.real_time_factor;
                    body["completedUtterances"] =
                        snapshot.completed_utterances;
                    body["failedUtterances"] = snapshot.failed_utterances;
                    body["droppedSamples"] =
                        snapshot.dropped_samples +
                        static_cast<uint64_t>(capture->DroppedSamples());
                    body["queueDepth"] = static_cast<int64_t>(worker.Depth());
                    body["modelLoadMs"] = snapshot.model_load_ms;
                    (void)writer.Emit("stats", body);
                    break;
                }
                case CommandType::Stop:
                    stopping = true;
                    stop_reason = "stop_command";
                    break;
                case CommandType::Unknown:
                    break;
            }
            if (parsed.command.type == CommandType::Stop) break;
        }
        if (stopping) break;

        if (reader.closed()) {
            stopping = true;
            stop_reason = "stdin_closed";
            break;
        }

        bool produced = false;
        if (!paused && use_microphone) {
            while (true) {
                const size_t read =
                    capture->Read(buffer.data(), buffer.size());
                if (read == 0) break;
                segmenter.Push(buffer.data(), read, total_samples);
                total_samples += read;
                statistics.AddAudioSamples(read, 16000);
                produced = true;
                if (read < buffer.size()) break;
            }
        } else if (!paused) {
            const size_t remaining = file_samples.size() - file_position;
            const size_t read = std::min(buffer.size(), remaining);
            if (read > 0) {
                std::memcpy(buffer.data(), file_samples.data() + file_position,
                            read * sizeof(float));
                file_position += read;
                segmenter.Push(buffer.data(), read, total_samples);
                total_samples += read;
                statistics.AddAudioSamples(read, 16000);
                produced = true;
            }
            if (file_position >= file_samples.size()) {
                stopping = true;
                stop_reason = "end_of_input";
                break;
            }
        }

        std::vector<Completed> completed;
        if (worker.Drain(&completed)) {
            for (auto &result : completed) {
                if (!result.ok) {
                    statistics.AddFailed();
                    Error error = result.error;
                    error.fatal = false;
                    (void)writer.EmitError(error);
                    continue;
                }
                statistics.AddInference(result.elapsed);
                statistics.AddCompleted(result.transcript.text.empty());
                Json body = Json::object();
                body["text"] = result.transcript.text;
                body["language"] = result.transcript.language;
                body["start"] = result.transcript.start_ms;
                body["end"] = result.transcript.end_ms;
                body["segmentId"] = result.transcript.id;
                body["final"] = true;
                const int64_t duration_ms =
                    result.transcript.end_ms - result.transcript.start_ms;
                body["rtf"] = duration_ms > 0
                                  ? result.elapsed / (duration_ms / 1000.0)
                                  : 0.0;
                (void)writer.Emit("final", body);
            }
        }

        if (config.stats_interval_ms > 0 &&
            (MonotonicSeconds() - last_stats) * 1000.0 >=
                config.stats_interval_ms) {
            last_stats = MonotonicSeconds();
            const SessionStats snapshot = statistics.Snapshot();
            Json body = Json::object();
            body["audioSeconds"] = snapshot.audio_seconds;
            body["inferenceSeconds"] = snapshot.inference_seconds;
            body["realTimeFactor"] = snapshot.real_time_factor;
            body["completedUtterances"] = snapshot.completed_utterances;
            body["failedUtterances"] = snapshot.failed_utterances;
            body["droppedSamples"] =
                snapshot.dropped_samples +
                (use_microphone
                     ? static_cast<uint64_t>(capture->DroppedSamples())
                     : 0u);
            body["queueDepth"] = static_cast<int64_t>(worker.Depth());
            body["modelLoadMs"] = snapshot.model_load_ms;
            (void)writer.Emit("stats", body);
        }

        if (!produced) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        } else if (!use_microphone) {
            // Replay a little faster than real time so a test finishes quickly.
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }

    (void)writer.EmitStatus("stopping");
    if (use_microphone) capture->Stop();
    segmenter.Flush();
    worker.Close();
    worker.Stop();

    std::vector<Completed> drained;
    if (worker.Drain(&drained)) {
        for (auto &result : drained) {
            if (!result.ok) continue;
            statistics.AddCompleted(result.transcript.text.empty());
            Json body = Json::object();
            body["text"] = result.transcript.text;
            body["language"] = result.transcript.language;
            body["start"] = result.transcript.start_ms;
            body["end"] = result.transcript.end_ms;
            body["segmentId"] = result.transcript.id;
            body["final"] = true;
            (void)writer.Emit("final", body);
        }
    }

    statistics.SetDroppedSamples(
        statistics.Snapshot().dropped_samples +
        (use_microphone ? static_cast<uint64_t>(capture->DroppedSamples()) : 0u));
    const SessionStats snapshot = statistics.Snapshot();

    Json stats_body = Json::object();
    stats_body["audioSeconds"] = snapshot.audio_seconds;
    stats_body["inferenceSeconds"] = snapshot.inference_seconds;
    stats_body["realTimeFactor"] = snapshot.real_time_factor;
    stats_body["completedUtterances"] = snapshot.completed_utterances;
    stats_body["failedUtterances"] = snapshot.failed_utterances;
    stats_body["emptyResults"] = snapshot.empty_results;
    stats_body["droppedSamples"] = snapshot.dropped_samples;
    stats_body["queueDepth"] = 0;
    stats_body["averageInferenceMs"] = snapshot.average_inference_ms;
    stats_body["peakInferenceMs"] = snapshot.peak_inference_ms;
    stats_body["modelLoadMs"] = snapshot.model_load_ms;
    (void)writer.Emit("stats", stats_body);
    (void)writer.EmitStopped(stop_reason, snapshot.audio_seconds,
                             MonotonicSeconds(),
                             snapshot.completed_utterances);

    recognizer->Shutdown();
    writer.Close();
    reader.Stop();
    return exit_code;
}

}  // namespace moonshine
