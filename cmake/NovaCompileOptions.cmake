# Shared compile definitions / options for Nova monorepo targets.
# Platform / build-type macros are owned by Nova-Core (see Nova-Core/cmake/NovaCoreOptions.cmake).

include("${CMAKE_CURRENT_LIST_DIR}/../Nova-Core/cmake/NovaCoreOptions.cmake")

# ---------------------------------------------------------------------------
# Build-type macros + platform (PUBLIC so headers like Log.h / Platform.h see them)
# ---------------------------------------------------------------------------
function(nova_apply_build_definitions target)
    nova_core_apply_build_definitions(${target})
endfunction()

# ---------------------------------------------------------------------------
# Runtime-oriented optimizations per configuration (cross-compiler)
# ---------------------------------------------------------------------------
function(nova_apply_optimization_options target)
    nova_core_apply_optimization_options(${target})
endfunction()

# Executables land in Bin/<Platform>-<Arch>/<Config>/ (e.g. Bin/Windows-x86_64/Debug).
# Works for both multi-config (VS, Ninja Multi-Config) and single-config generators.
function(nova_set_runtime_output target)
    nova_core_set_runtime_output(${target})
endfunction()

# Dist (shipping): no console window on Windows (GUI / WinMain subsystem).
# Other configs keep the console for logging / debugging.
# Linux / macOS have no equivalent subsystem; Dist still uses main().
function(nova_set_app_subsystem target)
    if(WIN32)
        set_target_properties(${target} PROPERTIES
            WIN32_EXECUTABLE "$<CONFIG:Dist>"
        )
    endif()
endfunction()

function(nova_configure_target target)
    nova_apply_build_definitions(${target})
    nova_apply_optimization_options(${target})
endfunction()

# Put every target declared under `dir` (recursively) in the IDE "Vendor" folder.
function(nova_group_vendor_targets dir)
    get_property(targets DIRECTORY "${dir}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach(target IN LISTS targets)
        get_target_property(aliased ${target} ALIASED_TARGET)
        if(NOT aliased)
            set_target_properties(${target} PROPERTIES FOLDER "Vendor")
        endif()
    endforeach()

    get_property(subdirs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
    foreach(subdir IN LISTS subdirs)
        nova_group_vendor_targets("${subdir}")
    endforeach()
endfunction()