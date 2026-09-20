cmake_minimum_required(VERSION 3.26)
project(LinkSpanGrass002StaticPatch LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(OOT_NATIVE_SDK "" CACHE FILEPATH "OotNativeSdk.cmake gerado pelo host OoT")
if(NOT EXISTS "${OOT_NATIVE_SDK}")
    message(FATAL_ERROR "Informe -DOOT_NATIVE_SDK=<build-do-host>/native-sdk/Release/OotNativeSdk.cmake")
endif()
include("${OOT_NATIVE_SDK}")

add_library(linkspan_grass_002 SHARED grass_static_patch.cpp)
target_include_directories(linkspan_grass_002 PRIVATE ${OOT_NATIVE_INCLUDE_DIRS})
target_compile_definitions(linkspan_grass_002 PRIVATE ${OOT_NATIVE_COMPILE_DEFINITIONS})
if(MSVC)
    target_compile_options(linkspan_grass_002 PRIVATE /utf-8 /Zc:preprocessor)
endif()

set(provider_dir "${CMAKE_BINARY_DIR}/mod/provider")
set_target_properties(linkspan_grass_002 PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${provider_dir}"
    LIBRARY_OUTPUT_DIRECTORY "${provider_dir}")
foreach(config Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER "${config}" upper)
    set_target_properties(linkspan_grass_002 PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY_${upper} "${provider_dir}"
        LIBRARY_OUTPUT_DIRECTORY_${upper} "${provider_dir}")
endforeach()

add_executable(grass_static_patch_tests grass_static_patch_tests.cpp)
if(MSVC)
    target_compile_options(grass_static_patch_tests PRIVATE /utf-8 /Zc:preprocessor)
endif()
enable_testing()
add_test(NAME grass_static_patch_core COMMAND grass_static_patch_tests)

configure_file(manifest.toml "${CMAKE_BINARY_DIR}/mod/manifest.toml" COPYONLY)
configure_file(main.lua "${CMAKE_BINARY_DIR}/mod/main.lua" COPYONLY)
configure_file(README.md "${CMAKE_BINARY_DIR}/mod/README.md" COPYONLY)
