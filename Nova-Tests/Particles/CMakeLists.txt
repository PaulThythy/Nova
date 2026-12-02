## NOVA-TESTS / Particles ##

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS *.cpp)
file(GLOB_RECURSE HEADERS CONFIGURE_DEPENDS *.h *.hpp)

add_executable(Nova-Tests-Particles ${SOURCES} ${HEADERS})

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${SOURCES} ${HEADERS})

target_link_libraries(Nova-Tests-Particles PRIVATE Nova-Core)

target_include_directories(Nova-Tests-Particles PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

nova_set_runtime_output(Nova-Tests-Particles)
nova_configure_target(Nova-Tests-Particles)
nova_set_app_subsystem(Nova-Tests-Particles)

add_test(NAME Particles COMMAND Nova-Tests-Particles)