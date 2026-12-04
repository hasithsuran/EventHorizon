project(master-control-service)

# Qt 6.4 is the oldest supported version (Debian 12 dev container)
find_package(Qt6 6.4 REQUIRED COMPONENTS Core)

set(CMAKE_AUTOMOC ON)

# master-control-api: the service's IPC interface (endpoints, topics, JSON
# payloads). Linked by the service and by its clients.
add_library(master-control-api STATIC
    api/include/MasterControl/Api.h
    api/src/Api.cpp
)
add_library(EvH::MasterControlApi ALIAS master-control-api)
target_include_directories(master-control-api PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/api/include
)
target_link_libraries(master-control-api
    PUBLIC
        Qt6::Core
    PRIVATE
        EvH::Ipc
)

# master-control-service: headless master control ECU (CAN + register map +
# subsystem monitor + IPC)
add_executable(${PROJECT_NAME}
    src/main.cpp
    include/CanBus.h                src/CanBus.cpp
    include/MasterControlService.h  src/MasterControlService.cpp
    include/RegisterMap.h           src/RegisterMap.cpp
    include/SubsystemMonitor.h      src/SubsystemMonitor.cpp
    include/Protocol.h
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    EVENTHORIZON_VERSION="${CMAKE_PROJECT_VERSION}"
    QT_NO_CAST_FROM_ASCII
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    EvH::Logging
    EvH::Ipc
    EvH::MasterControlApi
)

# Builds target master-control-service-docs (see cmake/DocsGenerator.cmake)
add_component_docs(${PROJECT_NAME})
