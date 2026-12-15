cmake_minimum_required(VERSION 3.28)

include(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/common/bootstrap.cmake"
    NO_POLICY_SCOPE
)

project(${_name} VERSION ${_version})

option(ENABLE_FRONTEND_API "Use obs-frontend-api for UI functionality" OFF)
option(ENABLE_QT "Use Qt functionality" OFF)
option(EMULENS_EXTERNAL_SDK "Use an explicitly provisioned OBS SDK" OFF)
if(EMULENS_EXTERNAL_SDK AND NOT EXISTS "${libobs_DIR}/libobsConfig.cmake")
    message(FATAL_ERROR "External SDK requires an explicit libobs_DIR")
endif()
option(ENABLE_TESTING "Build tests (requires OBS dev headers)" OFF)

include(compilerconfig)
include(defaults)
include(helpers)

set(CORE_SOURCES
    src/plugin-main.c
    src/lens-core.c
    src/audio-optics.cpp
    src/lens-ui.c
    src/obs-utils.c
)

set(STRATEGY_SOURCES
    src/strategies/strategies.c
    src/strategies/strategy-vidicon.c
    src/strategies/strategy-starburst.c
    src/strategies/strategy-leak.c
    src/strategies/strategy-handheld.c
    src/strategies/strategy-bokeh.c
    src/strategies/strategy-particles.c
    src/strategies/strategy-orton.c
    src/strategies/strategy-grit.c
    src/strategies/strategy-mirage.c
    src/strategies/strategy-spot.c
    src/strategies/strategy-bloom.c
    src/strategies/strategy-pinhole.c
    src/strategies/strategy-polaroid.c
    src/strategies/strategy-daguerreotype.c
    src/strategies/strategy-technicolor.c
    src/strategies/strategy-wet-lens.c
    src/strategies/strategy-phone-wet.c
    src/strategies/strategy-diffusion.c
    src/strategies/strategy-diopter.c)
add_library(${CMAKE_PROJECT_NAME} MODULE)
# Visual Studio may evaluate target-wide language expressions as C++
# for mixed-language projects. Apply C17 atomics directly to C files.
if(CMAKE_C_COMPILER_ID STREQUAL "MSVC")
    set(_emulens_c_sources ${CORE_SOURCES} ${STRATEGY_SOURCES})
    list(FILTER _emulens_c_sources INCLUDE REGEX "\\.c$")
    set_property(SOURCE ${_emulens_c_sources} APPEND PROPERTY COMPILE_OPTIONS
        /std:c17 /experimental:c11atomics)
endif()
# The user-facing OBS module reports the buildspec version, not the dev fallback.
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE PLUGIN_VERSION="${PROJECT_VERSION}")

find_package(libobs CONFIG REQUIRED)
if(NOT DEFINED libobs_VERSION OR libobs_VERSION VERSION_LESS "32.1.0")
    message(FATAL_ERROR "emulens requires libobs 32.1.0 or newer; found ${libobs_VERSION}")
endif()
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OBS::libobs)

if(ENABLE_FRONTEND_API)
    find_package(obs-frontend-api REQUIRED)
    target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OBS::obs-frontend-api)
endif()

if(ENABLE_QT)
    find_package(Qt6 REQUIRED COMPONENTS Widgets Core)
    target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE Qt6::Core Qt6::Widgets)
    target_compile_options(
        ${CMAKE_PROJECT_NAME}
        PRIVATE
            $<$<C_COMPILER_ID:Clang,AppleClang>:-Wno-quoted-include-in-framework-header
            -Wno-comma>
    )
    set_target_properties(
        ${CMAKE_PROJECT_NAME}
        PROPERTIES AUTOMOC ON AUTOUIC ON AUTORCC ON
    )
endif()

# Metal framework detection for Apple Silicon
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    find_library(METAL_FRAMEWORK Metal)
    if(METAL_FRAMEWORK)
        message(
            STATUS
            "Metal framework detected - will enable GPU optimizations"
        )
        target_compile_definitions(
            ${CMAKE_PROJECT_NAME}
            PRIVATE OBS_METAL_AVAILABLE
        )
    endif()
endif()

# ARM64 detection for NEON optimizations
if(CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64|ARM64")
    message(STATUS "Building for ARM64 - will enable NEON optimizations")
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE USE_ARM_NEON)
endif()

target_include_directories(
    ${CMAKE_PROJECT_NAME}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/src/strategies
)

target_sources(
    ${CMAKE_PROJECT_NAME}
    PRIVATE ${CORE_SOURCES} ${STRATEGY_SOURCES}
)

set_target_properties_plugin(${CMAKE_PROJECT_NAME} PROPERTIES OUTPUT_NAME "emulens")

if(ENABLE_TESTING)
    message(STATUS "Tests enabled - configuring test project")
    add_subdirectory(tests)
endif()

# Opt-in showcase utility; not part of packaged plugin.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(capture-showcase EXCLUDE_FROM_ALL tools/capture-showcase.cpp)
    target_link_libraries(capture-showcase PRIVATE OBS::libobs)
    set_target_properties(capture-showcase PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
endif()
