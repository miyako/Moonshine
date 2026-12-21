# sherpa-onnx (static) providing the Moonshine v2 offline recognizer.
if(SHERPA_ONNX_SOURCE_DIR)
    get_filename_component(_moonshine_sherpa "${SHERPA_ONNX_SOURCE_DIR}" ABSOLUTE)
    if(NOT EXISTS "${_moonshine_sherpa}/sherpa-onnx/csrc/offline-recognizer.h")
        message(FATAL_ERROR
            "SHERPA_ONNX_SOURCE_DIR=${_moonshine_sherpa} is not a sherpa-onnx checkout")
    endif()
    add_subdirectory("${_moonshine_sherpa}" "${CMAKE_BINARY_DIR}/sherpa-onnx" EXCLUDE_FROM_ALL)
    set(MOONSHINE_SHERPA_SOURCE_DIR "${_moonshine_sherpa}")
else()
    include(FetchContent)
    FetchContent_Declare(
        sherpa-onnx
        GIT_REPOSITORY https://github.com/k2-fsa/sherpa-onnx.git
        GIT_TAG ${SHERPA_ONNX_GIT_TAG}
        GIT_SHALLOW FALSE
    )
    FetchContent_MakeAvailable(sherpa-onnx)
    set(MOONSHINE_SHERPA_SOURCE_DIR "${sherpa-onnx_SOURCE_DIR}")
endif()
