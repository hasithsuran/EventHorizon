project(ipc)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core)
# cppzmq 4.9 (header-only C++ binding) and libzmq 4.3 (Debian 12)
find_package(cppzmq REQUIRED)

# EvH::Ipc: ZeroMQ messaging between EventHorizon processes (see docs/architecture.md)
add_library(${PROJECT_NAME} STATIC
    include/EvH/Ipc.h
    src/Ipc.cpp
)
add_library(EvH::Ipc ALIAS ${PROJECT_NAME})

set_target_properties(${PROJECT_NAME} PROPERTIES AUTOMOC ON)

target_include_directories(${PROJECT_NAME} PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(${PROJECT_NAME}
    PUBLIC
        Qt6::Core
    PRIVATE
        cppzmq
        EvH::Logging
)

# Builds target ipc-docs (see cmake/DocsGenerator.cmake)
add_component_docs(${PROJECT_NAME})
