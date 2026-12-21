// moonshine/platform.hpp
//
// Platform helpers shared by the CLI (DESIGN.md sections 8.1, 8.15).
#pragma once

#include <cstdint>
#include <string>

namespace moonshine {

// Monotonic seconds.
double MonotonicSeconds();

std::string PlatformName();  // "macOS", "Windows", "Linux"

std::string ArchitectureName();  // "arm64", "x86_64"

std::string ExecutablePath();

std::string HomeDirectory();

// Directory of the model store used by `models` commands, resolving the
// environment overrides (MOONSHINE_MODELS) and the platform default.
std::string DefaultModelsDirectory();

bool FileExists(const std::string &path);

bool DirectoryExists(const std::string &path);

bool IsRegularFile(const std::string &path);

bool IsExecutableFile(const std::string &path);

bool MakeDirectories(const std::string &path);

std::string JoinPath(const std::string &a, const std::string &b);

std::string ParentPath(const std::string &path);

std::string Basename(const std::string &path);

std::string NormalizePath(const std::string &path);

// Resolves `.`/`..` lexically and reports whether `candidate` stays inside
// `root`.
bool IsPathInside(const std::string &root, const std::string &candidate);

std::string ReadFileContents(const std::string &path, bool *ok = nullptr);

bool WriteFileContents(const std::string &path, const std::string &contents);

std::string FormatDouble(double value, int precision);

}  // namespace moonshine
