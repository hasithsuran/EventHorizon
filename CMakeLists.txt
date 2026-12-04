cmake_minimum_required(VERSION 3.20)
project(EventHorizon VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(${CMAKE_SOURCE_DIR}/cmake/SourceFormatter.cmake)

# Doxygen must be found before the subdirectories so components can
# register their own docs targets via add_component_docs().
find_package(Doxygen OPTIONAL_COMPONENTS dot)
set(DOXYGEN_OUTPUT_DIR ${CMAKE_BINARY_DIR}/docs)
include(${CMAKE_SOURCE_DIR}/cmake/DocsGenerator.cmake)

add_subdirectory(libs)
add_subdirectory(services) # before apps: apps link service API libraries
add_subdirectory(apps)

if(DOXYGEN_FOUND)
    # Collect component tag files so the root pages link into component docs
    get_property(COMPONENT_DOC_TARGETS  GLOBAL PROPERTY COMPONENT_DOC_TARGETS)
    get_property(COMPONENT_DOC_TAGFILES GLOBAL PROPERTY COMPONENT_DOC_TAGFILES)
    list(JOIN COMPONENT_DOC_TAGFILES " " COMPONENT_DOC_TAGFILES)

    configure_file(
        ${CMAKE_SOURCE_DIR}/Doxyfile.in
        ${CMAKE_BINARY_DIR}/Doxyfile
        @ONLY
    )

    add_custom_target(docs
        COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_BINARY_DIR}/Doxyfile
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Generating EventHorizon documentation"
        VERBATIM
    )
    if(COMPONENT_DOC_TARGETS)
        add_dependencies(docs ${COMPONENT_DOC_TARGETS})
    endif()

    # Serve the whole docs tree so relative links between components work
    add_custom_target(docs-serve
        COMMAND python3 -m http.server 8080
        WORKING_DIRECTORY ${DOXYGEN_OUTPUT_DIR}
        COMMENT "Serving docs at http://localhost:8080/html/"
    )
else()
    message(STATUS "Doxygen not found — docs target unavailable")
endif()
