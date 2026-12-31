cmake_minimum_required(VERSION 3.24)

project(
    VRPCCrossPlatform
    VERSION 0.1.0
    LANGUAGES CXX
)

set(
    CMAKE_CXX_STANDARD
    20
)

set(
    CMAKE_CXX_STANDARD_REQUIRED
    ON
)

set(
    CMAKE_CXX_EXTENSIONS
    OFF
)

add_subdirectory(
    third_party/json
    ${CMAKE_BINARY_DIR}/nlohmann-json
    EXCLUDE_FROM_ALL
)

add_subdirectory(core)
add_subdirectory(controller)