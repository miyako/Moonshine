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
