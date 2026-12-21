#include "moonshine/model_registry.hpp"

#include <array>
#include <cstdio>
#include <filesystem>
#include <system_error>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "moonshine/platform.hpp"

namespace moonshine {
namespace {

// Minimal SHA-256 (FIPS 180-4) used for model checksum verification.
class Sha256 {
public:
    Sha256() { Reset(); }

    void Reset() {
        state_ = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                  0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
        bit_length_ = 0;
        buffer_length_ = 0;
    }

    void Update(const uint8_t *data, size_t length) {
        for (size_t i = 0; i < length; ++i) {
            buffer_[buffer_length_++] = data[i];
            if (buffer_length_ == 64) {
                Transform(buffer_.data());
                bit_length_ += 512;
                buffer_length_ = 0;
            }
        }
    }

    std::string HexDigest() {
        const uint64_t bit_length = bit_length_ + buffer_length_ * 8;
        uint8_t padding = 0x80;
        Update(&padding, 1);
        uint8_t zero = 0x00;
        while (buffer_length_ != 56) Update(&zero, 1);
        uint8_t length_bytes[8];
        for (int i = 7; i >= 0; --i) {
            length_bytes[7 - i] = static_cast<uint8_t>((bit_length >> (i * 8)) & 0xFF);
        }
        Update(length_bytes, 8);

        static const char *hex = "0123456789abcdef";
        std::string digest;
        digest.reserve(64);
        for (uint32_t word : state_) {
            for (int shift = 28; shift >= 0; shift -= 4) {
                digest.push_back(hex[(word >> shift) & 0xF]);
            }
        }
        return digest;
    }

private:
    static uint32_t RotateRight(uint32_t value, uint32_t count) {
        return (value >> count) | (value << (32 - count));
    }

    void Transform(const uint8_t *block) {
        static const std::array<uint32_t, 64> k = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu,
            0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u,
            0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u,
            0xc19bf174u, 0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
            0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau, 0x983e5152u,
            0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
            0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu,
            0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
            0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u,
            0xd6990624u, 0xf40e3585u, 0x106aa070u, 0x19a4c116u, 0x1e376c08u,
            0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu,
            0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
            0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<uint32_t>(block[i * 4]) << 24) |
                   (static_cast<uint32_t>(block[i * 4 + 1]) << 16) |
                   (static_cast<uint32_t>(block[i * 4 + 2]) << 8) |
                   static_cast<uint32_t>(block[i * 4 + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = RotateRight(w[i - 15], 7) ^
                                RotateRight(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = RotateRight(w[i - 2], 17) ^
                                RotateRight(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        uint32_t a = state_[0];
        uint32_t b = state_[1];
        uint32_t c = state_[2];
        uint32_t d = state_[3];
        uint32_t e = state_[4];
        uint32_t f = state_[5];
        uint32_t g = state_[6];
        uint32_t h = state_[7];

        for (int i = 0; i < 64; ++i) {
            const uint32_t s1 =
                RotateRight(e, 6) ^ RotateRight(e, 11) ^ RotateRight(e, 25);
            const uint32_t ch = (e & f) ^ ((~e) & g);
            const uint32_t temp1 = h + s1 + ch + k[i] + w[i];
            const uint32_t s0 =
                RotateRight(a, 2) ^ RotateRight(a, 13) ^ RotateRight(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t temp2 = s0 + maj;
            h = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }

        state_[0] += a;
        state_[1] += b;
        state_[2] += c;
        state_[3] += d;
        state_[4] += e;
        state_[5] += f;
        state_[6] += g;
        state_[7] += h;
    }

    std::array<uint32_t, 8> state_{};
    std::array<uint8_t, 64> buffer_{};
    uint64_t bit_length_ = 0;
    size_t buffer_length_ = 0;
};

bool IsSafeRelativePath(const std::string &path) {
    if (path.empty()) return false;
    if (path.find('\0') != std::string::npos) return false;
    const std::string normalized = NormalizePath(path);
    if (normalized.empty()) return false;
    if (normalized == "..") return false;
    if (normalized.rfind("..", 0) == 0 &&
        (normalized.size() == 2 || normalized[2] == '/' || normalized[2] == '\\')) {
        return false;
    }
    if (normalized[0] == '/') return false;
    if (normalized.size() > 1 && normalized[1] == ':') return false;
    return true;
}

}  // namespace

std::string ToLower(std::string value) {
    for (char &character : value) {
        if (character >= 'A' && character <= 'Z') {
            character = static_cast<char>(character - 'A' + 'a');
        }
    }
    return value;
}

std::string FileSha256(const std::string &path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return std::string();
    Sha256 sha;
    std::vector<uint8_t> buffer(65536);
    while (stream) {
        stream.read(reinterpret_cast<char *>(buffer.data()),
                    static_cast<std::streamsize>(buffer.size()));
        const std::streamsize read = stream.gcount();
        if (read > 0) {
            sha.Update(buffer.data(), static_cast<size_t>(read));
        }
    }
    if (stream.bad()) return std::string();
    return sha.HexDigest();
}

ModelRegistry::ModelRegistry(std::string registry_path)
    : registry_path_(std::move(registry_path)) {
    if (registry_path_.empty()) return;
    bool ok = false;
    const std::string contents = ReadFileContents(registry_path_, &ok);
    if (!ok) {
        load_error_ = "cannot read model registry: " + registry_path_;
        loaded_ = true;
        return;
    }
    nlohmann::ordered_json value = nlohmann::ordered_json::parse(
        contents, nullptr, false);
    if (value.is_discarded() || !value.is_object()) {
        load_error_ = "model registry is not valid JSON: " + registry_path_;
        loaded_ = true;
        return;
    }
    if (!value.contains("models") || !value["models"].is_array()) {
        load_error_ = "model registry has no models array: " + registry_path_;
        loaded_ = true;
        return;
    }
    const std::string base = ParentPath(registry_path_);
    for (const auto &entry : value["models"]) {
        if (!entry.is_object() || !entry.contains("id") ||
            !entry["id"].is_string()) {
            continue;
        }
        RegistryEntry item;
        item.id = entry["id"].get<std::string>();
        if (entry.contains("name") && entry["name"].is_string()) {
            item.name = entry["name"].get<std::string>();
        }
        if (entry.contains("manifest") && entry["manifest"].is_string()) {
            item.manifest = JoinPath(base, entry["manifest"].get<std::string>());
        }
        if (entry.contains("status") && entry["status"].is_string()) {
            item.status = entry["status"].get<std::string>();
        }
        entries_.push_back(item);
    }
    loaded_ = true;
}

std::vector<RegistryEntry> ModelRegistry::ListModels() const {
    return entries_;
}

std::optional<RegistryEntry> ModelRegistry::FindModel(
    const std::string &model_id) const {
    for (const auto &entry : entries_) {
        if (entry.id == model_id) return entry;
    }
    return std::nullopt;
}

Result<ModelManifest, Error> ModelRegistry::LoadManifest(
    const std::string &model_directory) {
    if (model_directory.empty()) {
        return MakeError(ErrorCode::InvalidArguments,
                         "model directory must not be empty");
    }
    if (!DirectoryExists(model_directory)) {
        return MakeError(ErrorCode::ModelMissing,
                         "model directory does not exist: " + model_directory);
    }
    const std::string manifest_path = JoinPath(model_directory, "model.json");
    bool ok = false;
    const std::string contents = ReadFileContents(manifest_path, &ok);
    if (!ok) {
        return MakeError(ErrorCode::ManifestInvalid,
                         "model manifest is missing: " + manifest_path);
    }
    nlohmann::ordered_json value =
        nlohmann::ordered_json::parse(contents, nullptr, false);
    if (value.is_discarded()) {
        return MakeError(ErrorCode::ManifestInvalid,
                         "model manifest is not valid JSON: " + manifest_path);
    }
    auto parsed = ParseManifest(value, NormalizePath(model_directory));
    if (!parsed.ok()) return parsed.error();
    return parsed.value();
}

Result<void, Error> ModelRegistry::ValidateManifest(
    const ModelManifest &manifest) {
    struct Entry {
        const char *name;
        const ModelFile *file;
    };
    const Entry entries[] = {{"encoder", &manifest.encoder},
                             {"merged_decoder", &manifest.merged_decoder},
                             {"tokens", &manifest.tokens}};

    for (const auto &entry : entries) {
        if (!IsSafeRelativePath(entry.file->path)) {
            return MakeError(ErrorCode::ManifestInvalid,
                             std::string("model manifest file path escapes the "
                                         "model directory: ") +
                                 entry.name,
                             entry.file->path);
        }
        const std::string full = JoinPath(manifest.root_directory,
                                          entry.file->path);
        if (!IsPathInside(manifest.root_directory, full)) {
            return MakeError(ErrorCode::ManifestInvalid,
                             std::string("model file path escapes the model "
                                         "directory: ") +
                                 entry.name,
                             full);
        }
        if (!IsRegularFile(full)) {
            return MakeError(ErrorCode::ModelMissing,
                             std::string("model file is missing: ") + entry.name,
                             full);
        }
        if (entry.file->size > 0) {
            std::error_code file_error;
            const auto size = std::filesystem::file_size(full, file_error);
            if (!file_error &&
                static_cast<uint64_t>(size) != entry.file->size) {
                return MakeError(ErrorCode::ModelChecksumFailed,
                                 std::string("model file size mismatch: ") +
                                     entry.name,
                                 full);
            }
        }
    }
    return Ok();
}

Result<void, Error> ModelRegistry::VerifyChecksums(
    const ModelManifest &manifest) {
    struct Entry {
        const char *name;
        const ModelFile *file;
    };
    const Entry entries[] = {{"encoder", &manifest.encoder},
                             {"merged_decoder", &manifest.merged_decoder},
                             {"tokens", &manifest.tokens}};

    for (const auto &entry : entries) {
        if (entry.file->sha256.empty()) continue;
        const std::string full = JoinPath(manifest.root_directory,
                                          entry.file->path);
        const std::string actual = FileSha256(full);
        if (actual.empty()) {
            return MakeError(ErrorCode::ModelChecksumFailed,
                             std::string("cannot hash model file: ") +
                                 entry.name,
                             full);
        }
        if (ToLower(actual) != ToLower(entry.file->sha256)) {
            return MakeError(ErrorCode::ModelChecksumFailed,
                             std::string("model file checksum mismatch: ") +
                                 entry.name,
                             "expected " + entry.file->sha256 + ", actual " +
                                 actual);
        }
    }
    return Ok();
}

Result<void, Error> ModelRegistry::ValidateModel(const ModelManifest &manifest) {
    auto manifest_check = ValidateManifest(manifest);
    if (!manifest_check.ok()) return manifest_check;
    return VerifyChecksums(manifest);
}

}  // namespace moonshine
