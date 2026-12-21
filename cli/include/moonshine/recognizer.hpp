// moonshine/recognizer.hpp
//
// Engine-independent recognizer interface (DESIGN.md section 8.6). The 4D
// component and the protocol never see sherpa-onnx types.
#pragma once

#include <memory>
#include <string>

#include "moonshine/audio.hpp"
#include "moonshine/error.hpp"
#include "moonshine/manifest.hpp"
#include "moonshine/result.hpp"

namespace moonshine {

struct RecognizerOptions {
    std::string backend = "cpu";
    std::string language = "en";

    int32_t threads = 2;
    bool debug = false;
};

class IRecognizer {
public:
    virtual ~IRecognizer() = default;

    virtual Result<void, Error> Initialize(const ModelManifest &manifest,
                                           const RecognizerOptions &options) = 0;

    virtual Result<Transcript, Error> Transcribe(const AudioSegment &segment) = 0;

    virtual bool IsInitialized() const noexcept = 0;

    virtual void Shutdown() noexcept = 0;

    // Providers actually available in this build.
    virtual std::vector<std::string> AvailableProviders() const = 0;
};

std::unique_ptr<IRecognizer> CreateRecognizer();

}  // namespace moonshine
