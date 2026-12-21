#include "moonshine/cli.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "moonshine/audio.hpp"
#include "moonshine/audio_capture.hpp"
#include "moonshine/audio_decoder.hpp"
#include "moonshine/audio_resampler.hpp"
#include "moonshine/audio_segmenter.hpp"
#include "moonshine/jsonl_writer.hpp"
#include "moonshine/manifest.hpp"
#include "moonshine/model_registry.hpp"
#include "moonshine/platform.hpp"
#include "moonshine/protocol.hpp"
#include "moonshine/recognizer.hpp"
#include "moonshine/statistics.hpp"
#include "moonshine/version.hpp"

namespace moonshine {
namespace {

void PrintDocument(const Json &document, const Config &config);
int Fail(const Error &error);

int FailWithReport(const Json &report, const Config &config,
                   const Error &error) {
    if (!report.is_null()) PrintDocument(report, config);
    return Fail(error);
}

Json ErrorJson(const Error &error) {
    Json value = Json::object();
    value["code"] = ErrorCodeName(error.code);
    value["message"] = error.message;
    if (!error.details.empty()) value["details"] = error.details;
    return value;
}

int Fail(const Error &error) {
    Json value = Json::object();
    value["protocol"] = kProtocolVersion;
    value["kind"] = "error";
    value["error"] = ErrorJson(error);
    std::cerr << SerializeJsonLine(value) << "\n";
    std::cerr.flush();
    return ExitCodeFor(error.code);
}

void PrintDocument(const Json &document, const Config &config) {
    const std::string serialized = SerializeJsonLine(document);
    if (!config.output.empty()) {
        if (!WriteFileContents(config.output, serialized + "\n")) {
            std::cerr << "cannot write output file: " << config.output << "\n";
        }
        return;
    }
    std::cout << serialized << "\n";
    std::cout.flush();
}

std::string RegistryPath(const Config &config) {
    if (!config.registry.empty()) return config.registry;
    const char *environment = std::getenv("MOONSHINE_REGISTRY");
    if (environment != nullptr && environment[0] != '\0') {
        return std::string(environment);
    }
    return std::string();
}

Result<ModelManifest, Error> ResolveModel(const Config &config,
                                          ModelRegistry &registry) {
    std::string directory = config.model;
    if (directory.empty()) {
        if (registry.has_registry()) {
            auto entry = registry.FindModel(config.model_id);
            if (!entry.has_value()) {
                return MakeError(ErrorCode::ModelMissing,
                                 "unknown model id: " + config.model_id,
                                 "registry: " + registry.registry_path());
            }
            directory = ParentPath(entry->manifest);
        } else {
            return MakeError(ErrorCode::InvalidArguments,
                             "a model is required: pass --model PATH");
        }
    }
    auto manifest = registry.LoadManifest(directory);
    if (!manifest.ok()) return manifest.error();

    ModelManifest value = manifest.value();
    if (!config.encoder.empty()) value.encoder.path = config.encoder;
    if (!config.decoder.empty()) value.merged_decoder.path = config.decoder;
    if (!config.tokens.empty()) value.tokens.path = config.tokens;
    if (!config.language.empty()) value.language = config.language;
    if (config.model_type != "auto" && !config.model_type.empty() &&
        ToLower(config.model_type) != ToLower(value.family) &&
        ToLower(config.model_type) != ToLower(value.id)) {
        return MakeError(ErrorCode::ModelIncompatible,
                         "--model-type does not match the model manifest",
                         "requested: " + config.model_type + ", manifest: " +
                             value.family);
    }
    return value;
}

RecognizerOptions RecognizerOptionsFor(const Config &config,
                                       const ModelManifest &manifest) {
    RecognizerOptions options;
    options.threads = config.threads;
    options.debug = config.debug;
    options.language = config.language.empty() ? manifest.language
                                               : config.language;
    options.backend = config.backend;
    if (options.backend == "auto") options.backend = "cpu";
    return options;
}

Result<std::unique_ptr<IRecognizer>, Error> LoadedRecognizer(
    const Config &config, const ModelManifest &manifest, double *load_ms) {
    if (config.backend != "cpu" && config.backend != "auto") {
        return MakeError(ErrorCode::UnsupportedBackend,
                         "requested backend is not available in this build",
                         "backend: " + config.backend +
                             ", available: cpu");
    }
    auto recognizer = CreateRecognizer();
    const double started = MonotonicSeconds();
    auto initialized =
        recognizer->Initialize(manifest, RecognizerOptionsFor(config, manifest));
    if (!initialized.ok()) return initialized.error();
    if (load_ms != nullptr) {
        *load_ms = (MonotonicSeconds() - started) * 1000.0;
    }
    return std::unique_ptr<IRecognizer>(std::move(recognizer));
}

Json ModelJson(const ModelManifest &manifest) {
    Json value = Json::object();
    value["id"] = manifest.id;
    value["name"] = manifest.name;
    value["architecture"] = manifest.architecture;
    value["engine"] = manifest.engine;
    value["language"] = manifest.language;
    value["sampleRate"] = manifest.sample_rate;
    value["path"] = manifest.root_directory;
    return value;
}

Json StatsJson(const SessionStats &stats) {
    Json value = Json::object();
    value["audioSeconds"] = stats.audio_seconds;
    value["inferenceSeconds"] = stats.inference_seconds;
    value["realTimeFactor"] = stats.real_time_factor;
    value["completedUtterances"] = stats.completed_utterances;
    value["failedUtterances"] = stats.failed_utterances;
    value["emptyResults"] = stats.empty_results;
    value["droppedSamples"] = stats.dropped_samples;
    value["queueDepth"] = stats.queue_depth;
    value["averageInferenceMs"] = stats.average_inference_ms;
    value["peakInferenceMs"] = stats.peak_inference_ms;
    value["modelLoadMs"] = stats.model_load_ms;
    return value;
}

SegmenterOptions SegmenterOptionsFor(const Config &config) {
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

Json AudioJson() {
    Json value = Json::object();
    value["sampleRate"] = 16000;
    value["channels"] = 1;
    value["format"] = "pcm-f32";
    return value;
}

}  // namespace

int RunCommand(const Config &config) {
    switch (config.command) {
        case Command::Help:
            std::cout << HelpText();
            return 0;
        case Command::Version:
            return RunVersion(config);
        case Command::Devices:
            return RunDevices(config);
        case Command::Permission:
            return RunPermission(config);
        case Command::Backends:
            return RunBackends(config);
        case Command::ModelsList:
        case Command::ModelsInfo:
        case Command::ModelsValidate:
            return RunModels(config);
        case Command::Check:
            return RunCheck(config);
        case Command::Transcribe:
            return RunTranscribe(config);
        case Command::Serve:
            return RunServe(config);
        case Command::Doctor:
            return RunDoctor(config);
    }
    return 1;
}

int RunVersion(const Config &config) {
    if (config.json) {
        Json value = Json::object();
        value["name"] = "moonshine-cli";
        value["version"] = VersionString();
        value["protocol"] = kProtocolVersion;
        value["engine"] = EngineName();
        value["engineVersion"] = EngineVersion();
        value["platform"] = PlatformName();
        value["architecture"] = ArchitectureName();
        std::cout << SerializeJsonLine(value) << "\n";
    } else {
        std::cout << "moonshine-cli " << VersionString() << "\n"
                  << "protocol " << kProtocolVersion << "\n"
                  << EngineName() << " " << EngineVersion() << "\n";
    }
    return 0;
}

int RunDevices(const Config &config) {
    auto capture = CreateAudioCapture();
    std::vector<AudioDevice> devices = capture->EnumerateDevices();
    if (config.json) {
        Json value = Json::object();
        value["devices"] = Json::array();
        for (const auto &device : devices) {
            Json item = Json::object();
            item["id"] = device.id;
            item["name"] = device.name;
            item["channels"] = device.channels;
            item["sampleRate"] = device.sample_rate;
            item["isDefault"] = device.is_default;
            value["devices"].push_back(item);
        }
        std::cout << SerializeJsonLine(value) << "\n";
        return 0;
    }
    if (devices.empty()) {
        std::cout << "(no audio input devices)\n";
        return 0;
    }
    for (const auto &device : devices) {
        std::cout << (device.is_default ? "* " : "  ") << device.id << "  "
                  << device.name << "\n";
    }
    return 0;
}

int RunPermission(const Config &config) {
    std::string detail;
    PermissionState state = config.permission_request
                                ? RequestMicrophonePermission(&detail)
                                : QueryMicrophonePermission(&detail);
    if (config.json) {
        Json value = Json::object();
        value["permission"] = PermissionStateName(state);
        value["granted"] = state == PermissionState::Granted;
        value["requested"] = config.permission_request;
        value["detail"] = detail;
        value["platform"] = PlatformName();
        std::cout << SerializeJsonLine(value) << "\n";
    } else {
        std::cout << PermissionStateName(state) << "\n";
        if (!detail.empty()) std::cout << detail << "\n";
    }
    return state == PermissionState::Granted ? 0 : 4;
}

int RunBackends(const Config &config) {
    auto recognizer = CreateRecognizer();
    const std::vector<std::string> providers = recognizer->AvailableProviders();
    if (config.json) {
        Json value = Json::object();
        value["backends"] = Json::array();
        for (const auto &provider : providers) {
            Json item = Json::object();
            item["name"] = provider;
            item["available"] = true;
            item["default"] = provider == "cpu";
            value["backends"].push_back(item);
        }
        std::cout << SerializeJsonLine(value) << "\n";
    } else {
        for (const auto &provider : providers) {
            std::cout << provider << (provider == "cpu" ? " (default)" : "")
                      << "\n";
        }
    }
    return 0;
}

int RunModels(const Config &config) {
    ModelRegistry registry(RegistryPath(config));

    if (config.command == Command::ModelsList) {
        const auto models = registry.ListModels();
        if (config.json) {
            Json value = Json::object();
            value["registry"] = registry.registry_path();
            value["models"] = Json::array();
            for (const auto &model : models) {
                Json item = Json::object();
                item["id"] = model.id;
                item["name"] = model.name;
                item["status"] = model.status;
                item["manifest"] = model.manifest;
                value["models"].push_back(item);
            }
            std::cout << SerializeJsonLine(value) << "\n";
            return 0;
        }
        if (models.empty()) {
            std::cout << "(no models in registry: " << registry.registry_path()
                      << ")\n";
            return 0;
        }
        for (const auto &model : models) {
            std::cout << model.id << "  " << model.status << "  "
                      << model.manifest << "\n";
        }
        return 0;
    }

    auto manifest = ResolveModel(config, registry);
    if (!manifest.ok()) return Fail(manifest.error());

    if (config.command == Command::ModelsInfo) {
        PrintDocument(ManifestToJson(manifest.value()), config);
        return 0;
    }

    // models validate
    Json report = Json::object();
    report["model"] = manifest.value().id;
    report["architecture"] = manifest.value().architecture;
    report["engine"] = manifest.value().engine;
    report["path"] = manifest.value().root_directory;

    ValidationReport states;
    auto manifest_check = registry.ValidateManifest(manifest.value());
    if (!manifest_check.ok()) {
        report["valid"] = false;
        report["errors"] = Json::array();
        report["errors"].push_back(ErrorJson(manifest_check.error()));
        return FailWithReport(report, config, manifest_check.error());
    }
    report["valid"] = true;
    auto checksum = registry.VerifyChecksums(manifest.value());
    report["verified"] = checksum.ok();
    report["errors"] = Json::array();
    if (!checksum.ok()) {
        report["errors"].push_back(ErrorJson(checksum.error()));
        report["loadable"] = false;
        return FailWithReport(report, config, checksum.error());
    }

    double load_ms = 0.0;
    auto loaded = LoadedRecognizer(config, manifest.value(), &load_ms);
    if (!loaded.ok()) {
        report["loadable"] = false;
        report["errors"].push_back(ErrorJson(loaded.error()));
        return FailWithReport(report, config, loaded.error());
    }
    loaded.value()->Shutdown();
    report["loadable"] = true;
    report["loadMs"] = load_ms;
    PrintDocument(report, config);
    return 0;
}

int RunCheck(const Config &config) {
    ModelRegistry registry(RegistryPath(config));
    Json report = Json::object();
    report["schemaVersion"] = 1;
    report["valid"] = false;
    report["loadable"] = false;
    report["verified"] = false;
    report["errors"] = Json::array();

    auto manifest = ResolveModel(config, registry);
    if (!manifest.ok()) {
        report["model"] = config.model.empty() ? config.model_id : config.model;
        report["errors"].push_back(ErrorJson(manifest.error()));
        return FailWithReport(report, config, manifest.error());
    }
    const ModelManifest &value = manifest.value();
    report["model"] = value.id;
    report["architecture"] = value.architecture;
    report["engine"] = value.engine;
    report["language"] = value.language;
    report["path"] = value.root_directory;

    auto manifest_check = registry.ValidateManifest(value);
    if (!manifest_check.ok()) {
        report["errors"].push_back(ErrorJson(manifest_check.error()));
        return FailWithReport(report, config, manifest_check.error());
    }
    report["valid"] = true;

    auto checksum = registry.VerifyChecksums(value);
    report["verified"] = checksum.ok();
    if (!checksum.ok()) {
        report["errors"].push_back(ErrorJson(checksum.error()));
        return FailWithReport(report, config, checksum.error());
    }

    double load_ms = 0.0;
    auto loaded = LoadedRecognizer(config, value, &load_ms);
    if (!loaded.ok()) {
        report["errors"].push_back(ErrorJson(loaded.error()));
        return FailWithReport(report, config, loaded.error());
    }
    loaded.value()->Shutdown();
    report["loadable"] = true;
    report["loadMs"] = load_ms;
    PrintDocument(report, config);
    return 0;
}

int RunDoctor(const Config &config) {
    std::string detail;
    const PermissionState permission = QueryMicrophonePermission(&detail);
    auto capture = CreateAudioCapture();
    const auto devices = capture->EnumerateDevices();

    Json value = Json::object();
    value["schemaVersion"] = 1;
    value["platform"] = PlatformName();
    value["architecture"] = ArchitectureName();
    value["executable"] = ExecutablePath();
    value["cli"] = Json::object();
    value["cli"]["version"] = VersionString();
    value["cli"]["protocol"] = kProtocolVersion;
    value["engine"] = Json::object();
    value["engine"]["name"] = EngineName();
    value["engine"]["version"] = EngineVersion();
    value["engine"]["api"] = "offline-recognizer";
    value["engine"]["backends"] = Json::array({"cpu"});
    value["modelsDirectory"] = DefaultModelsDirectory();
    value["registry"] = RegistryPath(config);
    value["microphone"] = Json::object();
    value["microphone"]["permission"] = PermissionStateName(permission);
    value["microphone"]["detail"] = detail;
    value["microphone"]["devices"] = static_cast<int>(devices.size());
    value["offline"] = true;
    PrintDocument(value, config);
    return 0;
}

int RunTranscribe(const Config &config) {
    ModelRegistry registry(RegistryPath(config));
    auto manifest = ResolveModel(config, registry);
    if (!manifest.ok()) return Fail(manifest.error());

    auto validation = registry.ValidateModel(manifest.value());
    if (!validation.ok()) return Fail(validation.error());

    double load_ms = 0.0;
    auto recognizer = LoadedRecognizer(config, manifest.value(), &load_ms);
    if (!recognizer.ok()) return Fail(recognizer.error());

    const std::string input = config.input;
    if (input.empty()) {
        return Fail(MakeError(ErrorCode::InvalidArguments,
                              "transcribe requires --input FILE"));
    }
    auto decoded = AudioDecoder::DecodeFile(input);
    if (!decoded.ok()) return Fail(decoded.error());

    std::vector<float> samples =
        MixToMono(decoded.value().interleaved, decoded.value().channels);
    const int32_t source_rate = decoded.value().sample_rate;
    const double source_seconds =
        static_cast<double>(samples.size()) / source_rate;

    samples = Resample(samples, source_rate, 16000);
    ClampSamples(samples);

    EventWriter writer(NewSessionId(), VersionString(), EngineName(),
                       EngineVersion());
    if (config.format == "jsonl") {
        auto switched = writer.SetOutputFile(config.output, config.overwrite);
        if (!switched.ok()) return Fail(switched.error());
        writer.EnableDocument(false);
    } else {
        writer.DiscardStream(true);
        writer.EnableDocument(true);
    }

    Statistics statistics;
    statistics.SetModelLoadMs(load_ms);

    Json ready = Json::object();
    ready["model"] = ModelJson(manifest.value());
    ready["model"]["loadedMs"] = load_ms;
    ready["audio"] = AudioJson();
    ready["source"] = Json::object();
    ready["source"]["type"] = "file";
    ready["source"]["path"] = input;
    ready["source"]["sampleRate"] = source_rate;
    ready["source"]["channels"] = decoded.value().channels;
    ready["source"]["durationSeconds"] = source_seconds;
    ready["formats"] = Json::array({"jsonl", "json", "text"});
    ready["capabilities"] = Json::object();
    ready["capabilities"]["offline"] = true;
    ready["capabilities"]["utterance"] = true;
    ready["capabilities"]["segmentTimestamps"] = true;
    ready["capabilities"]["nativeStreaming"] = false;
    ready["capabilities"]["partialResults"] = false;
    ready["capabilities"]["wordTimestamps"] = false;
    ready["capabilities"]["diarization"] = false;
    auto emitted = writer.EmitReady(ready);
    if (!emitted.ok()) return Fail(emitted.error());

    std::vector<Transcript> transcripts;
    int64_t next_start_ms = 0;

    AudioSegmenter segmenter(SegmenterOptionsFor(config));
    segmenter.SetOnSpeechStart([&](int64_t start_ms) {
        next_start_ms = start_ms;
        if (config.format != "jsonl") return;
        Json body = Json::object();
        body["state"] = "start";
        body["start"] = start_ms;
        (void)writer.Emit("speech", body);
    });

    Error inference_error;
    bool inference_failed = false;

    segmenter.SetOnSpeechEnd([&](AudioSegment segment) {
        const double started = MonotonicSeconds();
        auto result = recognizer.value()->Transcribe(segment);
        const double elapsed = MonotonicSeconds() - started;
        statistics.AddInference(elapsed);
        if (!result.ok()) {
            inference_failed = true;
            inference_error = result.error();
            statistics.AddFailed();
            return;
        }
        Transcript transcript = result.value();
        statistics.AddCompleted(transcript.text.empty());
        transcripts.push_back(transcript);

        if (config.format != "jsonl") return;
        Json body = Json::object();
        body["text"] = transcript.text;
        body["language"] = transcript.language;
        body["start"] = transcript.start_ms;
        body["end"] = transcript.end_ms;
        body["segmentId"] = transcript.id;
        body["final"] = true;
        body["rtf"] = segment.DurationMs() > 0
                          ? elapsed / (segment.DurationMs() / 1000.0)
                          : 0.0;
        (void)writer.Emit("final", body);
    });

    const size_t block =
        static_cast<size_t>(std::max(1600, config.chunk_ms * 16000 / 1000));
    size_t processed = 0;
    double last_progress = 0.0;
    while (processed < samples.size()) {
        const size_t count = std::min(block, samples.size() - processed);
        segmenter.Push(samples.data() + processed, count, processed);
        processed += count;
        statistics.AddAudioSamples(count, 16000);
        const double audio_seconds = static_cast<double>(processed) / 16000.0;
        if (!config.no_progress && config.format == "jsonl" &&
            audio_seconds - last_progress >= 5.0) {
            last_progress = audio_seconds;
            Json body = Json::object();
            body["audioSeconds"] = audio_seconds;
            body["totalSeconds"] = source_seconds;
            (void)writer.Emit("progress", body);
        }
    }
    segmenter.Flush();
    if (inference_failed) return Fail(inference_error);

    const SessionStats snapshot = statistics.Snapshot();
    if (config.format != "jsonl") {
        // Build the document: transcript text plus the streamed events.
        Json document = writer.Document();
        Json result = Json::object();
        result["protocol"] = kProtocolVersion;
        result["document"] = "transcription";
        result["session"] = document.value("session", std::string());
        result["version"] = VersionString();
        result["model"] = ModelJson(manifest.value());
        result["source"] = Json::object();
        result["source"]["type"] = "file";
        result["source"]["path"] = input;
        result["source"]["durationSeconds"] = source_seconds;
        result["text"] = Json::array();
        for (const auto &transcript : transcripts) {
            result["text"].push_back(transcript.text);
        }
        std::string joined;
        for (size_t i = 0; i < transcripts.size(); ++i) {
            if (i > 0) joined += " ";
            joined += transcripts[i].text;
        }
        result["transcript"] = joined;
        result["transcripts"] = Json::array();
        for (const auto &transcript : transcripts) {
            Json item = Json::object();
            item["text"] = transcript.text;
            item["language"] = transcript.language;
            item["start"] = transcript.start_ms;
            item["end"] = transcript.end_ms;
            item["segmentId"] = transcript.id;
            result["transcripts"].push_back(item);
        }
        result["stats"] = StatsJson(snapshot);
        result["events"] = document.value("events", Json::array());
        if (config.format == "text") {
            std::string text;
            for (size_t i = 0; i < transcripts.size(); ++i) {
                if (i > 0) text += "\n";
                text += transcripts[i].text;
            }
            if (text.empty()) text = "\n";
            if (!config.output.empty()) {
                if (!WriteFileContents(config.output, text + "\n")) {
                    return Fail(MakeError(ErrorCode::OutputFailed,
                                          "cannot write output file: " +
                                              config.output));
                }
            } else {
                std::cout << text << "\n" << std::flush;
            }
        } else {
            PrintDocument(result, config);
        }
        return 0;
    }

    Json stats_body = StatsJson(snapshot);
    (void)writer.Emit("stats", stats_body);
    auto stopped = writer.EmitStopped("end_of_input", snapshot.audio_seconds,
                                      MonotonicSeconds(),
                                      snapshot.completed_utterances);
    if (!stopped.ok()) return Fail(stopped.error());
    return 0;
}

}  // namespace moonshine
