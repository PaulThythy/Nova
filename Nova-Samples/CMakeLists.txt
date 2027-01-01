## NOVA-SAMPLES ##

# Shared sample assets (NOVA_SAMPLES_RESOURCES_DIR, set by the root CMakeLists) are mounted as
# `Samples://` by the samples that need them.

# nova_add_sample(<Name> [CONSOLE])
# Creates the Nova-Samples-<Name> executable from the .cpp/.h files of the calling directory.
# Defines NOVA_SAMPLES_RESOURCES_DIR and, when <dir>/Resources exists, NOVA_SAMPLE_RESOURCES_DIR
# (mount it as `Sample://` for the sample's own shaders/assets).
function(nova_add_sample name)
    cmake_parse_arguments(ARG "CONSOLE" "" "" ${ARGN})
    set(target Nova-Samples-${name})

    file(GLOB_RECURSE sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
    file(GLOB_RECURSE headers CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.h ${CMAKE_CURRENT_SOURCE_DIR}/*.hpp)

    add_executable(${target} ${sources} ${headers})
    source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${sources} ${headers})

    target_link_libraries(${target} PRIVATE Nova-Core)
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(${target} PRIVATE NOVA_SAMPLES_RESOURCES_DIR=\"${NOVA_SAMPLES_RESOURCES_DIR}\")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Resources")
        target_compile_definitions(${target} PRIVATE NOVA_SAMPLE_RESOURCES_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/Resources\")
    endif()

    set_target_properties(${target} PROPERTIES FOLDER "Samples")
    nova_set_runtime_output(${target})
    nova_configure_target(${target})
    if(NOT ARG_CONSOLE)
        nova_set_app_subsystem(${target})
    endif()
endfunction()

add_subdirectory(GraphicLayers)
add_subdirectory(BuildTypes)
add_subdirectory(AssimpObjectLoading)
add_subdirectory(GPUInstancing)
add_subdirectory(Particles)
