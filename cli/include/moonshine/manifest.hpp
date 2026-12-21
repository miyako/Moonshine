// moonshine/manifest.hpp
//
// Model manifest structures (DESIGN.md sections 4.3, 8.4).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "moonshine/error.hpp"
#include "moonshine/result.hpp"

namespace moonshine {

struct ModelFile {
    std::string path;
    std::string sha256;
    uint64_t size = 0;
    bool required = true;
};

struct ModelCapabilities {
    bool offline = true;
    bool utterance = true;
    bool native_streaming = false;
    bool partial_results = false;
    bool segment_timestamps = false;
    bool word_timestamps = false;
    bool diarization = false;
    bool language_detection = false;
};

struct ModelLicense {
    std::string name;
    std::string url;
    bool redistribution_allowed = false;
};

struct ModelManifest {
    int schema_version = 1;

    std::string id;
    std::string name;
    std::string family;
    std::string architecture;
    std::string engine;
    std::string engine_api;

    std::string language;
    std::vector<std::string> languages;

    ModelFile encoder;
    ModelFile merged_decoder;
    ModelFile tokens;

    ModelCapabilities capabilities;

    ModelLicense license;
    std::string upstream_repository;
    std::string upstream_revision;

    int32_t sample_rate = 16000;
    int32_t channels = 1;
    std::string status = "experimental";

    std::string root_directory;

    // Absolute paths resolved against root_directory.
    std::string EncoderPath() const;
    std::string MergedDecoderPath() const;
    std::string TokensPath() const;
};

// Parses the normative manifest schema (DESIGN.md 4.3) and rejects unknown
// schema versions, wrong architecture and v1-only decoder layouts.
Result<ModelManifest, Error> ParseManifest(const nlohmann::ordered_json &value,
                                           const std::string &root_directory);

// Serialises the public model description used by `models info`.
nlohmann::ordered_json ManifestToJson(const ModelManifest &manifest);

}  // namespace moonshine
