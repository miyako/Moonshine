# Platform defaults shared by every target.
if(APPLE)
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
    endif()
    add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()

if(WIN32)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
    add_compile_options(/W3)
endif()

set(CMAKE_POSITION_INDEPENDENT_CODE OFF)
