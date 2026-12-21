// moonshine/model_registry.hpp
//
// Local model discovery and validation (DESIGN.md sections 4.5, 4.6, 8.5).
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "moonshine/error.hpp"
#include "moonshine/manifest.hpp"
#include "moonshine/result.hpp"

namespace moonshine {

struct RegistryEntry {
    std::string id;
    std::string name;
    std::string manifest;  // relative to the registry file
    std::string status;
};

struct ValidationReport {
    bool valid = false;
    bool loadable = false;
    bool verified = false;
    std::string model;
    std::string architecture;
    std::string engine;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
};

class ModelRegistry {
public:
    explicit ModelRegistry(std::string registry_path);

    Result<ModelManifest, Error> LoadManifest(const std::string &model_directory);

    Result<void, Error> ValidateManifest(const ModelManifest &manifest);

    Result<void, Error> VerifyChecksums(const ModelManifest &manifest);

    Result<void, Error> ValidateModel(const ModelManifest &manifest);

    std::vector<RegistryEntry> ListModels() const;

    std::optional<RegistryEntry> FindModel(const std::string &model_id) const;

    bool has_registry() const { return !registry_path_.empty(); }

    const std::string &registry_path() const { return registry_path_; }

private:
    std::string registry_path_;
    std::vector<RegistryEntry> entries_;
    bool loaded_ = false;
    std::string load_error_;
};

// SHA256 of a file, lowercase hex. Empty on failure.
std::string FileSha256(const std::string &path);

std::string ToLower(std::string value);

}  // namespace moonshine
