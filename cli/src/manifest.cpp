#include "moonshine/manifest.hpp"

#include <string>

#include "moonshine/platform.hpp"

namespace moonshine {
namespace {

using Json = nlohmann::ordered_json;

Error FieldError(const std::string &field, const std::string &message) {
    return MakeError(ErrorCode::ManifestInvalid, message,
                     "field: " + field);
}

bool ReadString(const Json &object, const char *key, std::string *out,
                bool required, Error *error) {
    if (!object.contains(key)) {
        if (required) {
            *error = FieldError(key, std::string("manifest is missing '") + key +
                                        "'");
            return false;
        }
        return true;
    }
    if (!object[key].is_string()) {
        *error = FieldError(key, std::string("manifest field '") + key +
                                    "' must be a string");
        return false;
    }
    *out = object[key].get<std::string>();
    return true;
}

bool ReadModelFile(const Json &files, const char *key, ModelFile *out,
                   Error *error) {
    if (!files.contains(key)) {
        *error = FieldError(std::string("files.") + key,
                            std::string("manifest is missing files.") + key);
        return false;
    }
    const Json &value = files[key];
    if (!value.is_object()) {
        *error = FieldError(std::string("files.") + key,
                            "model file entry must be an object");
        return false;
    }
    if (!ReadString(value, "path", &out->path, true, error)) return false;
    if (out->path.empty()) {
        *error = FieldError(std::string("files.") + key + ".path",
                            "model file path must not be empty");
        return false;
    }
    if (ReadString(value, "sha256", &out->sha256, false, error)) {
        // optional
    } else {
        return false;
    }
    if (value.contains("size")) {
        if (!value["size"].is_number_unsigned() &&
            !value["size"].is_number_integer()) {
            *error = FieldError(std::string("files.") + key + ".size",
                                "model file size must be a non-negative integer");
            return false;
        }
        const int64_t size = value["size"].get<int64_t>();
        if (size < 0) {
            *error = FieldError(std::string("files.") + key + ".size",
                                "model file size must be non-negative");
            return false;
        }
        out->size = static_cast<uint64_t>(size);
    }
    if (value.contains("required")) {
        if (!value["required"].is_boolean()) {
            *error = FieldError(std::string("files.") + key + ".required",
                                "model file 'required' must be a boolean");
            return false;
        }
        out->required = value["required"].get<bool>();
    }
    return true;
}

}  // namespace

std::string ModelManifest::EncoderPath() const {
    return JoinPath(root_directory, encoder.path);
}

std::string ModelManifest::MergedDecoderPath() const {
    return JoinPath(root_directory, merged_decoder.path);
}

std::string ModelManifest::TokensPath() const {
    return JoinPath(root_directory, tokens.path);
}

Result<ModelManifest, Error> ParseManifest(const Json &value,
                                           const std::string &root_directory) {
    if (!value.is_object()) {
        return MakeError(ErrorCode::ManifestInvalid,
                         "model manifest must be a JSON object");
    }

    ModelManifest manifest;
    manifest.root_directory = root_directory;

    if (!value.contains("schema_version") ||
        !value["schema_version"].is_number_integer()) {
        return FieldError("schema_version",
                          "manifest is missing an integer schema_version");
    }
    manifest.schema_version = value["schema_version"].get<int>();
    if (manifest.schema_version != 1) {
        return MakeError(ErrorCode::ManifestInvalid,
                         "unsupported manifest schema_version",
                         "schema_version: " +
                             std::to_string(manifest.schema_version));
    }

    Error error;
    if (!ReadString(value, "id", &manifest.id, true, &error) ||
        !ReadString(value, "name", &manifest.name, false, &error) ||
        !ReadString(value, "family", &manifest.family, false, &error) ||
        !ReadString(value, "architecture", &manifest.architecture, true,
                    &error) ||
        !ReadString(value, "engine", &manifest.engine, true, &error) ||
        !ReadString(value, "engine_api", &manifest.engine_api, false, &error) ||
        !ReadString(value, "language", &manifest.language, false, &error)) {
        return error;
    }

    if (manifest.id.empty()) {
        return FieldError("id", "manifest id must not be empty");
    }
    if (manifest.architecture != "moonshine-v2") {
        return MakeError(ErrorCode::ModelIncompatible,
                         "unsupported model architecture",
                         "architecture: " + manifest.architecture +
                             " (only moonshine-v2 is supported)");
    }
    if (!manifest.engine.empty() && manifest.engine != "sherpa-onnx") {
        return MakeError(ErrorCode::ModelIncompatible,
                         "unsupported model engine",
                         "engine: " + manifest.engine +
                             " (only sherpa-onnx is supported)");
    }
    if (value.contains("languages")) {
        if (!value["languages"].is_array()) {
            return FieldError("languages", "manifest languages must be an array");
        }
        for (const auto &language : value["languages"]) {
            if (!language.is_string()) {
                return FieldError("languages",
                                  "manifest languages must be strings");
            }
            manifest.languages.push_back(language.get<std::string>());
        }
    }
    if (manifest.language.empty() && !manifest.languages.empty()) {
        manifest.language = manifest.languages.front();
    }

    if (!value.contains("files") || !value["files"].is_object()) {
        return FieldError("files", "manifest is missing a files object");
    }
    const Json &files = value["files"];
    // A v1 moonshine layout has no merged decoder.
    if (files.contains("preprocessor") || files.contains("uncached_decoder") ||
        files.contains("cached_decoder")) {
        return MakeError(ErrorCode::ModelIncompatible,
                         "Moonshine v1 model layout is not supported",
                         "files: preprocessor/uncached_decoder/cached_decoder");
    }
    if (!ReadModelFile(files, "encoder", &manifest.encoder, &error) ||
        !ReadModelFile(files, "merged_decoder", &manifest.merged_decoder,
                       &error) ||
        !ReadModelFile(files, "tokens", &manifest.tokens, &error)) {
        return error;
    }

    if (value.contains("capabilities") && value["capabilities"].is_object()) {
        const Json &capabilities = value["capabilities"];
        auto read_flag = [&capabilities](const char *key, bool *target) {
            if (capabilities.contains(key) && capabilities[key].is_boolean()) {
                *target = capabilities[key].get<bool>();
            }
        };
        read_flag("offline", &manifest.capabilities.offline);
        read_flag("utterance", &manifest.capabilities.utterance);
        read_flag("native_streaming", &manifest.capabilities.native_streaming);
        read_flag("partial_results", &manifest.capabilities.partial_results);
        read_flag("segment_timestamps",
                  &manifest.capabilities.segment_timestamps);
        read_flag("word_timestamps", &manifest.capabilities.word_timestamps);
        read_flag("diarization", &manifest.capabilities.diarization);
        read_flag("language_detection",
                  &manifest.capabilities.language_detection);
    }

    if (value.contains("license") && value["license"].is_object()) {
        const Json &license = value["license"];
        if (!ReadString(license, "name", &manifest.license.name, false,
                        &error) ||
            !ReadString(license, "url", &manifest.license.url, false, &error)) {
            return error;
        }
        if (license.contains("redistribution_allowed") &&
            license["redistribution_allowed"].is_boolean()) {
            manifest.license.redistribution_allowed =
                license["redistribution_allowed"].get<bool>();
        }
    }

    if (value.contains("upstream") && value["upstream"].is_object()) {
        const Json &upstream = value["upstream"];
        if (!ReadString(upstream, "repository", &manifest.upstream_repository,
                        false, &error) ||
            !ReadString(upstream, "revision", &manifest.upstream_revision, false,
                        &error)) {
            return error;
        }
    }

    if (value.contains("sample_rate") && value["sample_rate"].is_number_integer()) {
        manifest.sample_rate = value["sample_rate"].get<int32_t>();
    }
    if (value.contains("channels") && value["channels"].is_number_integer()) {
        manifest.channels = value["channels"].get<int32_t>();
    }
    if (value.contains("status") && value["status"].is_string()) {
        manifest.status = value["status"].get<std::string>();
    }

    if (manifest.sample_rate != 16000) {
        return MakeError(ErrorCode::ModelIncompatible,
                         "only 16 kHz models are supported",
                         "sample_rate: " + std::to_string(manifest.sample_rate));
    }

    return manifest;
}

nlohmann::ordered_json ManifestToJson(const ModelManifest &manifest) {
    nlohmann::ordered_json value;
    value["schemaVersion"] = manifest.schema_version;
    value["id"] = manifest.id;
    value["name"] = manifest.name;
    value["family"] = manifest.family;
    value["architecture"] = manifest.architecture;
    value["engine"] = manifest.engine;
    value["engineApi"] = manifest.engine_api.empty() ? "offline-recognizer"
                                                     : manifest.engine_api;
    value["language"] = manifest.language.empty()
                            ? nlohmann::ordered_json(nullptr)
                            : nlohmann::ordered_json(manifest.language);
    value["languages"] = manifest.languages;
    value["sampleRate"] = manifest.sample_rate;
    value["channels"] = manifest.channels;
    value["status"] = manifest.status;
    value["directory"] = manifest.root_directory;
    value["files"] = nlohmann::ordered_json::object();
    value["files"]["encoder"] = manifest.encoder.path;
    value["files"]["mergedDecoder"] = manifest.merged_decoder.path;
    value["files"]["tokens"] = manifest.tokens.path;
    value["capabilities"] = nlohmann::ordered_json::object();
    value["capabilities"]["offline"] = manifest.capabilities.offline;
    value["capabilities"]["utterance"] = manifest.capabilities.utterance;
    value["capabilities"]["nativeStreaming"] =
        manifest.capabilities.native_streaming;
    value["capabilities"]["partialResults"] =
        manifest.capabilities.partial_results;
    value["capabilities"]["segmentTimestamps"] =
        manifest.capabilities.segment_timestamps;
    value["capabilities"]["wordTimestamps"] =
        manifest.capabilities.word_timestamps;
    value["capabilities"]["diarization"] = manifest.capabilities.diarization;
    value["capabilities"]["languageDetection"] =
        manifest.capabilities.language_detection;
    value["license"] = nlohmann::ordered_json::object();
    value["license"]["name"] = manifest.license.name;
    value["license"]["url"] = manifest.license.url;
    value["license"]["redistributionAllowed"] =
        manifest.license.redistribution_allowed;
    value["upstream"] = nlohmann::ordered_json::object();
    value["upstream"]["repository"] = manifest.upstream_repository;
    value["upstream"]["revision"] = manifest.upstream_revision;
    return value;
}

}  // namespace moonshine
