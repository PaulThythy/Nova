## NOVA-RUNTIME ##

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
file(GLOB_RECURSE HEADERS CONFIGURE_DEPENDS src/*.h)

add_executable(Nova-Runtime ${SOURCES} ${HEADERS})

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${SOURCES} ${HEADERS})

target_link_libraries(Nova-Runtime PRIVATE Nova-Core)

target_include_directories(Nova-Runtime PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

nova_configure_target(Nova-Runtime)
nova_set_runtime_output(Nova-Runtime)
nova_set_app_subsystem(Nova-Runtime)
