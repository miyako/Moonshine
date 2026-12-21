#include "moonshine/platform.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <mach-o/dyld.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace moonshine {

double MonotonicSeconds() {
    using clock = std::chrono::steady_clock;
    static const clock::time_point start = clock::now();
    return std::chrono::duration<double>(clock::now() - start).count();
}

std::string PlatformName() {
#if defined(__APPLE__)
    return "macOS";
#elif defined(_WIN32)
    return "Windows";
#else
    return "Linux";
#endif
}

std::string ArchitectureName() {
#if defined(__aarch64__) || defined(_M_ARM64)
    return "arm64";
#elif defined(__x86_64__) || defined(_M_X64)
    return "x86_64";
#else
    return "unknown";
#endif
}

std::string ExecutablePath() {
#ifdef _WIN32
    char buffer[MAX_PATH] = {0};
    const DWORD length = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
    if (length == 0) return std::string();
    return std::string(buffer, length);
#else
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> buffer(size + 1, '\0');
    if (_NSGetExecutablePath(buffer.data(), &size) != 0) return std::string();
    std::error_code error;
    const fs::path resolved = fs::weakly_canonical(buffer.data(), error);
    return error ? std::string(buffer.data()) : resolved.string();
#endif
}

std::string HomeDirectory() {
    const char *home = std::getenv("HOME");
    if (home == nullptr) home = std::getenv("USERPROFILE");
    return home == nullptr ? std::string() : std::string(home);
}

std::string DefaultModelsDirectory() {
    const char *override_path = std::getenv("MOONSHINE_MODELS");
    if (override_path != nullptr && override_path[0] != '\0') {
        return std::string(override_path);
    }
    const std::string home = HomeDirectory();
    if (home.empty()) return std::string("models");
    return JoinPath(home, "MoonshineModels");
}

bool FileExists(const std::string &path) {
    std::error_code error;
    return fs::exists(path, error) && !error;
}

bool DirectoryExists(const std::string &path) {
    std::error_code error;
    return fs::is_directory(path, error) && !error;
}

bool IsRegularFile(const std::string &path) {
    std::error_code error;
    return fs::is_regular_file(path, error) && !error;
}

bool IsExecutableFile(const std::string &path) {
    std::error_code error;
#ifdef _WIN32
    return fs::is_regular_file(path, error) && !error;
#else
    const fs::perms permissions = fs::status(path, error).permissions();
    if (error) return false;
    return fs::is_regular_file(path, error) &&
           (permissions & (fs::perms::owner_exec | fs::perms::group_exec |
                           fs::perms::others_exec)) != fs::perms::none;
#endif
}

bool MakeDirectories(const std::string &path) {
    std::error_code error;
    fs::create_directories(path, error);
    return !error;
}

std::string JoinPath(const std::string &a, const std::string &b) {
    return (fs::path(a) / fs::path(b)).string();
}

std::string ParentPath(const std::string &path) {
    return fs::path(path).parent_path().string();
}

std::string Basename(const std::string &path) {
    return fs::path(path).filename().string();
}

std::string NormalizePath(const std::string &path) {
    std::error_code error;
    fs::path normalized = fs::path(path).lexically_normal();
    if (normalized.empty()) return path;
    return normalized.string();
}

bool IsPathInside(const std::string &root, const std::string &candidate) {
    const fs::path root_path = fs::path(root).lexically_normal();
    const fs::path target = fs::path(candidate).lexically_normal();
    auto root_it = root_path.begin();
    auto target_it = target.begin();
    for (; root_it != root_path.end(); ++root_it, ++target_it) {
        if (target_it == target.end()) return false;
        if (*root_it != *target_it) return false;
    }
    return true;
}

std::string ReadFileContents(const std::string &path, bool *ok) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        if (ok != nullptr) *ok = false;
        return std::string();
    }
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    if (ok != nullptr) *ok = static_cast<bool>(stream) || stream.eof();
    return buffer.str();
}

bool WriteFileContents(const std::string &path, const std::string &contents) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) return false;
    stream << contents;
    return static_cast<bool>(stream);
}

std::string FormatDouble(double value, int precision) {
    std::ostringstream stream;
    stream.setf(std::ios::fixed);
    stream.precision(precision);
    stream << value;
    return stream.str();
}

}  // namespace moonshine
