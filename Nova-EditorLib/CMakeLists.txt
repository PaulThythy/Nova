## NOVA-EDITORLIB ##
# Public API: include/  |  Private headers (panels, scene factories): src/

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
file(GLOB_RECURSE HEADERS CONFIGURE_DEPENDS include/*.h src/*.h)

add_library(Nova-EditorLib STATIC ${SOURCES} ${HEADERS})

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${SOURCES} ${HEADERS})

target_include_directories(Nova-EditorLib
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(Nova-EditorLib
    PUBLIC
        Nova-Core
    PRIVATE
        imguizmo
)

file(TO_CMAKE_PATH "${CMAKE_SOURCE_DIR}" NOVA_ENGINE_ROOT_PATH)
target_compile_definitions(Nova-EditorLib
    PRIVATE
        NOVA_ENGINE_ROOT="${NOVA_ENGINE_ROOT_PATH}"
)

nova_configure_target(Nova-EditorLib)
