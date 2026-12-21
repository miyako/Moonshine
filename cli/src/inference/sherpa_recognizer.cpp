// sherpa-onnx Moonshine v2 adapter (OfflineRecognizer).
#include "moonshine/recognizer.hpp"

#include <exception>
#include <memory>
#include <string>
#include <vector>

#include "sherpa-onnx/csrc/offline-recognizer.h"
#include "sherpa-onnx/csrc/offline-stream.h"

#include "moonshine/platform.hpp"
#include "moonshine/version.hpp"

namespace moonshine {
namespace {

class SherpaRecognizer final : public IRecognizer {
public:
    Result<void, Error> Initialize(const ModelManifest &manifest,
                                   const RecognizerOptions &options) override {
        if (initialized_) return Ok();

        sherpa_onnx::OfflineRecognizerConfig config;
        config.model_config.moonshine.encoder = manifest.EncoderPath();
        config.model_config.moonshine.merged_decoder =
            manifest.MergedDecoderPath();
        config.model_config.tokens = manifest.TokensPath();
        config.model_config.num_threads =
            options.threads > 0 ? options.threads : 2;
        config.model_config.debug = options.debug;
        config.model_config.provider =
            options.backend.empty() ? "cpu" : options.backend;
        config.feat_config.sampling_rate = manifest.sample_rate;
        config.feat_config.feature_dim = 80;

        // Moonshine uses its own greedy decoding; beam search is unavailable.
        config.decoding_method = "greedy_search";

        const std::string described = config.ToString();
        if (!config.Validate()) {
            return MakeError(ErrorCode::ModelIncompatible,
                             "Moonshine v2 recognizer configuration is invalid",
                             described);
        }

        try {
            recognizer_ = std::make_unique<sherpa_onnx::OfflineRecognizer>(
                config);
        } catch (const std::exception &exception) {
            recognizer_.reset();
            return MakeError(ErrorCode::ModelLoadFailed,
                             "cannot load the Moonshine v2 model",
                             std::string(exception.what()) + "\n" +
                                 manifest.root_directory);
        }
        if (!recognizer_) {
            return MakeError(ErrorCode::ModelLoadFailed,
                             "cannot load the Moonshine v2 model",
                             manifest.root_directory);
        }
        initialized_ = true;
        return Ok();
    }

    Result<Transcript, Error> Transcribe(const AudioSegment &segment) override {
        if (!initialized_ || !recognizer_) {
            return MakeError(ErrorCode::ModelLoadFailed,
                             "recognizer is not initialized");
        }
        if (segment.audio.samples.empty()) {
            return MakeError(ErrorCode::InferenceFailed,
                             "cannot transcribe an empty segment");
        }

        std::unique_ptr<sherpa_onnx::OfflineStream> stream =
            recognizer_->CreateStream();
        if (!stream) {
            return MakeError(ErrorCode::InferenceFailed,
                             "cannot create an offline stream");
        }
        stream->AcceptWaveform(segment.audio.sample_rate,
                               segment.audio.samples.data(),
                               static_cast<int32_t>(segment.audio.samples.size()));
        recognizer_->DecodeStream(stream.get());

        const sherpa_onnx::OfflineRecognitionResult &result =
            stream->GetResult();

        Transcript transcript;
        transcript.id = segment.id;
        transcript.text = result.text;
        transcript.language = language_;
        transcript.start_ms = segment.start_ms;
        transcript.end_ms = segment.end_ms;
        transcript.is_final = true;
        return transcript;
    }

    bool IsInitialized() const noexcept override { return initialized_; }

    void Shutdown() noexcept override {
        recognizer_.reset();
        initialized_ = false;
    }

    std::vector<std::string> AvailableProviders() const override {
        return {"cpu"};
    }

    void SetLanguage(const std::string &language) { language_ = language; }

private:
    std::unique_ptr<sherpa_onnx::OfflineRecognizer> recognizer_;
    bool initialized_ = false;
    std::string language_ = "en";
};

}  // namespace

std::unique_ptr<IRecognizer> CreateRecognizer() {
    return std::unique_ptr<IRecognizer>(new SherpaRecognizer());
}

}  // namespace moonshine
