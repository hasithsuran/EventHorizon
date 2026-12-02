project(logging)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core)
# spdlog 1.10 (Debian 12), using the system fmt
find_package(spdlog REQUIRED)

# EvH::Logging: module-tagged spdlog logging for every EventHorizon module (see docs/architecture.md)
add_library(${PROJECT_NAME} STATIC
    include/EvH/Log.h
    src/Log.cpp
)
add_library(EvH::Logging ALIAS ${PROJECT_NAME})

target_include_directories(${PROJECT_NAME} PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(${PROJECT_NAME} PUBLIC
    Qt6::Core
    spdlog::spdlog
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    EVENTHORIZON_VERSION="${CMAKE_PROJECT_VERSION}"
)

# Builds target logging-docs (see cmake/DocsGenerator.cmake)
add_component_docs(${PROJECT_NAME})
