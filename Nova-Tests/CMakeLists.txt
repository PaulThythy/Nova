## NOVA-TESTS ##

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
file(GLOB_RECURSE HEADERS CONFIGURE_DEPENDS src/*.h)

add_executable(Nova-Tests ${SOURCES} ${HEADERS})

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${SOURCES} ${HEADERS})

# doctest_with_main provides the test runner (compiles the doctest static lib from vendors).
target_link_libraries(Nova-Tests PRIVATE Nova-Core Nova-EditorLib doctest::doctest_with_main)
target_include_directories(Nova-Tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

set_target_properties(Nova-Tests PROPERTIES FOLDER "Tests")
nova_set_runtime_output(Nova-Tests)
nova_configure_target(Nova-Tests)

include("${DOCTEST_CMAKE_HELPER}")
doctest_discover_tests(Nova-Tests)