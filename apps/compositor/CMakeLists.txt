project(compositor)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 WaylandCompositor)

set(CMAKE_AUTOMOC ON)

file(GLOB_RECURSE HEADERS include/*.h include/*.hpp)
file(GLOB_RECURSE SOURCES src/*.cpp)

add_executable(${PROJECT_NAME}
    ${SOURCES}
    ${HEADERS}
)

qt_add_resources(${PROJECT_NAME} "compositor_qml"
    PREFIX "/"
    FILES
        qml/qmldir
        qml/main.qml
        qml/Theme.qml
        qml/NavigationBar.qml
        qml/NavigationBarItem.qml
        qml/M3Button.qml
        qml/HomeView.qml
        qml/RecentProjectItem.qml
        qml/NewProjectDialog.qml
        qml/PlaceholderView.qml
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::WaylandCompositor
    EvH::Logging
)

# The compositor launches the client apps from their build locations
target_compile_definitions(${PROJECT_NAME} PRIVATE
    EVENTHORIZON_MCM_EXECUTABLE="$<TARGET_FILE:master-control-module>"
    EVENTHORIZON_SIMFY_EXECUTABLE="$<TARGET_FILE:SimFy>"
)
add_dependencies(${PROJECT_NAME} master-control-module SimFy)

# Builds target compositor-docs (see cmake/DocsGenerator.cmake)
add_component_docs(${PROJECT_NAME})
