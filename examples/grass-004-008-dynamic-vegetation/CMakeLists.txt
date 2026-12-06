cmake_minimum_required(VERSION 3.26)
project(LinkSpanGrassPhaseV LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(OOT_NATIVE_SDK "" CACHE FILEPATH "OotNativeSdk.cmake gerado pelo host OoT")
if(NOT EXISTS "${OOT_NATIVE_SDK}")
    message(FATAL_ERROR "Informe -DOOT_NATIVE_SDK=<build-do-host>/native-sdk/Release/OotNativeSdk.cmake")
endif()
include("${OOT_NATIVE_SDK}")

add_library(linkspan_grass_phase_v SHARED grass_phase_v_provider.cpp grass_bend_field.cpp grass_mesh_backend.cpp)
target_include_directories(linkspan_grass_phase_v PRIVATE ${OOT_NATIVE_INCLUDE_DIRS})
target_compile_definitions(linkspan_grass_phase_v PRIVATE ${OOT_NATIVE_COMPILE_DEFINITIONS})
if(MSVC)
    target_compile_options(linkspan_grass_phase_v PRIVATE /utf-8 /Zc:preprocessor)
endif()

set(provider_dir "${CMAKE_BINARY_DIR}/mod/provider")
set_target_properties(linkspan_grass_phase_v PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${provider_dir}"
    LIBRARY_OUTPUT_DIRECTORY "${provider_dir}")
foreach(config Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER "${config}" upper)
    set_target_properties(linkspan_grass_phase_v PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY_${upper} "${provider_dir}"
        LIBRARY_OUTPUT_DIRECTORY_${upper} "${provider_dir}")
endforeach()

add_executable(grass_phase_v_tests grass_phase_v_tests.cpp grass_bend_field.cpp)
set(WIND_FIELD_HOST_DIR "" CACHE PATH "Diretório que contém wind_field.h do host para testar paridade")
if(WIND_FIELD_HOST_DIR)
    target_compile_definitions(grass_phase_v_tests PRIVATE GRASS_WIND_HOST_PARITY)
    target_include_directories(grass_phase_v_tests PRIVATE "${WIND_FIELD_HOST_DIR}")
endif()
if(MSVC)
    target_compile_options(grass_phase_v_tests PRIVATE /utf-8 /Zc:preprocessor)
endif()
enable_testing()
add_test(NAME grass_phase_v_core COMMAND grass_phase_v_tests)

add_executable(grass_status_tests grass_status_tests.cpp grass_bend_field.cpp grass_mesh_backend.cpp)
target_include_directories(grass_status_tests PRIVATE ${OOT_NATIVE_INCLUDE_DIRS})
target_compile_definitions(grass_status_tests PRIVATE ${OOT_NATIVE_COMPILE_DEFINITIONS})
if(MSVC)
    target_compile_options(grass_status_tests PRIVATE /utf-8 /Zc:preprocessor)
endif()
add_test(NAME grass_status_scene_transition COMMAND grass_status_tests)

configure_file(manifest.toml "${CMAKE_BINARY_DIR}/mod/manifest.toml" COPYONLY)
configure_file(main.lua "${CMAKE_BINARY_DIR}/mod/main.lua" COPYONLY)
configure_file(README.md "${CMAKE_BINARY_DIR}/mod/README.md" COPYONLY)
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/config" DESTINATION "${CMAKE_BINARY_DIR}/mod")
