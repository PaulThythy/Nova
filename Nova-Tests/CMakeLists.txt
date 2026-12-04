## NOVA-TESTS ##
# Unit tests (doctest). Run with: ctest --test-dir Build -C Debug

include(FetchContent)
FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.4.11
    GIT_SHALLOW TRUE
)
set(DOCTEST_NO_INSTALL ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(doctest)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
file(GLOB_RECURSE HEADERS CONFIGURE_DEPENDS src/*.h)

add_executable(Nova-Tests ${SOURCES} ${HEADERS})

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${SOURCES} ${HEADERS})

target_link_libraries(Nova-Tests PRIVATE Nova-Core Nova-EditorLib doctest::doctest)
target_include_directories(Nova-Tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

set_target_properties(Nova-Tests PROPERTIES FOLDER "Tests")
nova_set_runtime_output(Nova-Tests)
nova_configure_target(Nova-Tests)

include("${doctest_SOURCE_DIR}/scripts/cmake/doctest.cmake")
doctest_discover_tests(Nova-Tests)
