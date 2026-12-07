project(SimFy)

# Off by default: compiles in GpuProfiler, which times each render pass on the
# GPU and logs the averages once per second (see docs/architecture.md)
option(SIMFY_GPU_PROFILER "SimFy: log the GPU time of each render pass" OFF)

# Qt 6.4 is the oldest supported version (Debian 12 dev container)
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Concurrent OpenGL Qml Quick)
find_package(assimp REQUIRED)

set(CMAKE_AUTOMOC ON)

# Lay the QML module out by URI (EvH/SimFy) in the build dir so qmllint/qmlls
# can resolve it.
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/qml)

qt_add_executable(${PROJECT_NAME}
    src/main.cpp
)

# EvH.SimFy: SceneView item (C++, OpenGL renderer) + the scene window
set_source_files_properties(qml/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml)

qt_add_qml_module(${PROJECT_NAME}
    URI EvH.SimFy
    VERSION 1.0
    # Explicit so the resource path is identical on Qt 6.4 and 6.5+ (QTP0001)
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/Main.qml
    SOURCES
        include/SceneView.h                 src/SceneView.cpp
        include/renderer/SceneRenderer.h    src/renderer/SceneRenderer.cpp
        include/renderer/Model.h            src/renderer/Model.cpp
        include/renderer/ModelData.h        src/renderer/ModelData.cpp
        include/renderer/Shaders.h          src/renderer/Shaders.cpp
        include/renderer/DustParticles.h    src/renderer/DustParticles.cpp
        include/renderer/GpuProfiler.h
        include/renderer/ShadowMap.h        src/renderer/ShadowMap.cpp
        include/renderer/Terrain.h          src/renderer/Terrain.cpp
        include/renderer/TerrainData.h      src/renderer/TerrainData.cpp
        include/renderer/Material.h
        include/renderer/Mesh.h
    # Tooling only (qmllint, qmlcachegen); runtime resolution is via import paths
    DEPENDENCIES
        QtQuick
)

# GLSL sources, read at runtime from :/simfy/shaders/<file> (see Shaders.cpp)
qt_add_resources(${PROJECT_NAME} "simfy_shaders"
    PREFIX /simfy/shaders
    BASE src/renderer/shaders
    FILES
        src/renderer/shaders/lighting.glsl
        src/renderer/shaders/shadow.glsl
        src/renderer/shaders/terrain_common.glsl
        src/renderer/shaders/dust_shape.glsl
        src/renderer/shaders/model.vert
        src/renderer/shaders/model.frag
        src/renderer/shaders/model_shadow.frag
        src/renderer/shaders/depth_only.frag
        src/renderer/shaders/terrain.vert
        src/renderer/shaders/terrain.frag
        src/renderer/shaders/dust.vert
        src/renderer/shaders/dust.frag
        src/renderer/shaders/dust_shadow.frag
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(SIMFY_GPU_PROFILER)
    target_sources(${PROJECT_NAME} PRIVATE src/renderer/GpuProfiler.cpp)
    target_compile_definitions(${PROJECT_NAME} PRIVATE SIMFY_GPU_PROFILER)
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Concurrent
    Qt6::OpenGL
    Qt6::Qml
    Qt6::Quick
    assimp::assimp
    EvH::Logging
)

# The .glb model is too large to embed via rcc; ship it next to the binary.
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:${PROJECT_NAME}>/assets
    COMMENT "Copying SimFy assets"
    VERBATIM
)

# Builds target SimFy-docs (see cmake/DocsGenerator.cmake)
add_component_docs(${PROJECT_NAME})
