cmake_minimum_required(VERSION 3.24)

# The CLI is a standalone CMake project: scripts/build_cli.py configures this
# directory directly so a hosted runner builds the same executable the
# component bundles. Repository-level cmake/ modules are included next to it.
project(
    moonshine
    VERSION 21.0.2
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MOONSHINE_STATIC "Build static dependency configuration" ON)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

# Pinned sherpa-onnx revision. Release builds must not float on a branch.
set(SHERPA_ONNX_GIT_TAG
    "4d40f91e0ddedf4bc7937aee5a2ca5862785a745"
    CACHE STRING "Pinned sherpa-onnx commit")
set(SHERPA_ONNX_SOURCE_DIR
    ""
    CACHE PATH "Use an existing sherpa-onnx checkout instead of downloading it")

# CPU-only product configuration (see DESIGN.md section 9.2).
set(SHERPA_ONNX_ENABLE_PYTHON OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_PORTAUDIO OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_JNI OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_WEBSOCKET OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_GPU OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_DIRECTML OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_TTS OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_SPEAKER_DIARIZATION OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_LINK_D3D OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_BINARY OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_C_API OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_RKNN OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_AXERA OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_AXCL OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_ASCEND_NPU OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_ENABLE_QNN OFF CACHE BOOL "" FORCE)
set(SHERPA_ONNX_USE_PRE_INSTALLED_ONNXRUNTIME_IF_AVAILABLE OFF CACHE BOOL "" FORCE)

if(WIN32)
    set(SHERPA_ONNX_USE_STATIC_CRT ON CACHE BOOL "" FORCE)
endif()


# Prefer a local checkout for offline development; release builds fetch the
# pinned revision instead.
if(NOT SHERPA_ONNX_SOURCE_DIR
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/sherpa-onnx/sherpa-onnx/csrc/offline-recognizer.h")
    set(SHERPA_ONNX_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/sherpa-onnx")
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/Platform.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/Dependencies.cmake")

add_executable(moonshine-cli
    src/main.cpp
    src/cli.cpp
    src/error.cpp
    src/config.cpp
    src/manifest.cpp
    src/model_registry.cpp
    src/session.cpp
    src/statistics.cpp

    src/audio/audio.cpp
    src/audio/audio_capture.cpp
    src/audio/audio_decoder.cpp
    src/audio/audio_resampler.cpp
    src/audio/audio_segmenter.cpp

    src/inference/sherpa_recognizer.cpp

    src/protocol/event.cpp
    src/protocol/command.cpp
    src/protocol/jsonl_reader.cpp
    src/protocol/jsonl_writer.cpp

    src/platform/platform.cpp
)

if(APPLE)
    target_sources(moonshine-cli PRIVATE src/platform/permission_macos.mm)
else()
    target_sources(moonshine-cli PRIVATE src/platform/permission_stub.cpp)
endif()

target_include_directories(
    moonshine-cli
    PRIVATE
    include
    "${CMAKE_CURRENT_SOURCE_DIR}/../third_party"
    "${MOONSHINE_SHERPA_SOURCE_DIR}"
)

target_link_libraries(
    moonshine-cli
    PRIVATE
    sherpa-onnx-core
)

set_target_properties(moonshine-cli PROPERTIES
    OUTPUT_NAME moonshine-cli
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)

if(WIN32)
    target_compile_definitions(
        moonshine-cli
        PRIVATE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
    )
    target_link_libraries(moonshine-cli PRIVATE ole32 uuid)
endif()

if(APPLE)
    target_link_libraries(
        moonshine-cli
        PRIVATE
        "-framework CoreFoundation"
        "-framework CoreAudio"
        "-framework AudioToolbox"
        "-framework CoreGraphics"
        "-framework AVFoundation"
        "-framework Foundation"
    )
endif()
