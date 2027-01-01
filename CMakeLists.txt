## NOVA ##

cmake_minimum_required(VERSION 3.22)

set(CMAKE_CONFIGURATION_TYPES "Debug;Release;RelWithDebInfo;MinSizeRel;Dist" CACHE STRING "Build configurations" FORCE)
set_property(CACHE CMAKE_CONFIGURATION_TYPES PROPERTY STRINGS "Debug;Release;RelWithDebInfo;MinSizeRel;Dist")

project(Nova)

set(CMAKE_CXX_STANDARD 23)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Choose the type of build." FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "RelWithDebInfo" "MinSizeRel" "Dist")
endif()

# Dist mirrors Release flags (optimizations + NDEBUG). Must be set after project().
foreach(_nova_lang C CXX)
    if(NOT CMAKE_${_nova_lang}_FLAGS_DIST)
        set(CMAKE_${_nova_lang}_FLAGS_DIST "${CMAKE_${_nova_lang}_FLAGS_RELEASE}"
            CACHE STRING "Flags used by the ${_nova_lang} compiler during Dist builds." FORCE)
    endif()
endforeach()
foreach(_nova_linker EXE SHARED STATIC MODULE)
    if(NOT CMAKE_${_nova_linker}_LINKER_FLAGS_DIST)
        set(CMAKE_${_nova_linker}_LINKER_FLAGS_DIST "${CMAKE_${_nova_linker}_LINKER_FLAGS_RELEASE}"
            CACHE STRING "Flags used by the linker during Dist ${_nova_linker} builds." FORCE)
    endif()
endforeach()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

option(NOVA_BUILD_SAMPLES "Build the Nova-Samples demo executables" OFF)
option(NOVA_BUILD_TESTS "Build Nova-Tests (EditorLib/engine integration tests; also pulls in doctest)" OFF)

# Shared sample assets (`Samples://`), also used by the editor's demo scene.
set(NOVA_SAMPLES_RESOURCES_DIR "${PROJECT_SOURCE_DIR}/Nova-Samples/Resources/Samples")

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/NovaCompileOptions.cmake")

# Compile artifacts: Build/ (or Build/<Config>/ with single-config presets)
# Executables: Bin/<Platform>-<Arch>/<Config>/  e.g. Bin/Windows-x86_64/Debug/Nova-Editor
set(NOVA_BIN_DIR "${PROJECT_SOURCE_DIR}/Bin/${NOVA_TARGET_ID}")

# Dependency rule: Nova-Core <- Nova-EditorLib <- Nova-Editor
#                  Nova-Core <- Nova-Runtime / Nova-Samples / Nova-Tests
# Nova-Core applies its own platform/build definitions (autonomous submodule).
add_subdirectory(Nova-Core)
nova_apply_optimization_options(Nova-Core)
nova_group_vendor_targets("${CMAKE_CURRENT_SOURCE_DIR}/Nova-Core/vendors")

add_subdirectory(Nova-EditorLib)
add_subdirectory(Nova-Editor)
add_subdirectory(Nova-Runtime)

# The editor can ship any Nova configuration; keep a matching runtime next to it as a fallback.
add_dependencies(Nova-Editor Nova-Runtime)

set_target_properties(Nova-Core Nova-EditorLib PROPERTIES FOLDER "Engine")
set_target_properties(Nova-Editor Nova-Runtime PROPERTIES FOLDER "Apps")

if(NOVA_BUILD_SAMPLES)
    add_subdirectory(Nova-Samples)
endif()

if(NOVA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(Nova-Tests)
endif()

set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT Nova-Editor)