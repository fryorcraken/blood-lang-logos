cmake_minimum_required(VERSION 3.14)
project(BloodCensusUiPlugin LANGUAGES CXX)

include($ENV{LOGOS_MODULE_BUILDER_ROOT}/cmake/LogosModule.cmake)

# The backend is built from metadata.json as the core module `blood_census_ui_backend`.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/metadata.json" METADATA_JSON)
string(JSON MODULE_NAME GET ${METADATA_JSON} name)

logos_module(
    NAME ${MODULE_NAME}
    REP_FILE src/blood_census_ui.rep
    SOURCES
        src/blood_census_ui_backend.h
        src/blood_census_ui_backend.cpp
    INCLUDE_DIRS
        src
)
