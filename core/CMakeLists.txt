add_library(
    vrpc-core
    STATIC
)

target_sources(
    vrpc-core
    PRIVATE
        src/Preset.cpp
        src/ResolutionMath.cpp
        src/Bottleneck.cpp
        src/ControllerPolicy.cpp
        src/Experiment.cpp
        src/PerformanceMode.cpp
)

target_include_directories(
    vrpc-core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(
    vrpc-core
    PUBLIC
        nlohmann_json::nlohmann_json
)

target_compile_features(
    vrpc-core
    PUBLIC
        cxx_std_20
)