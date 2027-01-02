// moonshine/version.hpp
//
// Single source of truth for the CLI version. The component version in
// package.json must stay aligned with this value.
#pragma once

#define MOONSHINE_VERSION "21.0.2"
#define MOONSHINE_PROTOCOL 1
#define MOONSHINE_ENGINE "sherpa-onnx"

// The engine version is compiled in from the pinned sherpa-onnx revision.
#ifndef MOONSHINE_ENGINE_VERSION
#define MOONSHINE_ENGINE_VERSION "2.0.4"
#endif

namespace moonshine {

inline const char *VersionString() { return MOONSHINE_VERSION; }
inline constexpr int kProtocolVersion = MOONSHINE_PROTOCOL;
inline const char *EngineName() { return MOONSHINE_ENGINE; }
inline const char *EngineVersion() { return MOONSHINE_ENGINE_VERSION; }

}  // namespace moonshine
