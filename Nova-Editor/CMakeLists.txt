## NOVA-EDITOR ##

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
file(GLOB_RECURSE HEADERS CONFIGURE_DEPENDS src/*.h)

add_executable(Nova-Editor ${SOURCES} ${HEADERS})

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${SOURCES} ${HEADERS})

target_link_libraries(Nova-Editor PRIVATE Nova-EditorLib)
target_include_directories(Nova-Editor PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)


target_compile_definitions(Nova-Editor PRIVATE
    NOVA_EDITOR_RESOURCES_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/Resources/Editor\"
    NOVA_SAMPLES_RESOURCES_DIR=\"${NOVA_SAMPLES_RESOURCES_DIR}\"
)

nova_configure_target(Nova-Editor)
nova_set_runtime_output(Nova-Editor)
nova_set_app_subsystem(Nova-Editor)
