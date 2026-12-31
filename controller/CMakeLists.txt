add_executable(
    vrpc-controller
)

if(UNIX AND NOT APPLE)
    set_target_properties(
        vrpc-controller
        PROPERTIES
            BUILD_RPATH "$ORIGIN"
            INSTALL_RPATH "$ORIGIN"
    )
endif()

target_sources(
    vrpc-controller
    PRIVATE
        src/Main.cpp
        src/ControllerCommand.cpp
        src/OpenVrSession.cpp
        src/OpenVrTimingReader.cpp
        src/ResolutionReader.cpp
        src/ResolutionBackend.cpp
        src/Telemetry.cpp
        src/GpuMemoryReader.cpp
)

target_include_directories(
    vrpc-controller
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/openvr/headers
)

target_link_libraries(
    vrpc-controller
    PRIVATE
        vrpc-core
        nlohmann_json::nlohmann_json
)

if(WIN32)

    target_sources(
        vrpc-controller
        PRIVATE
            src/platform/WindowsPlatform.cpp
    )

    target_link_directories(
        vrpc-controller
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/openvr/lib/win64
    )

    target_link_libraries(
        vrpc-controller
        PRIVATE
            openvr_api
    )
    
    target_compile_definitions(
        vrpc-controller
        PRIVATE
            NOMINMAX
            WIN32_LEAN_AND_MEAN
    )

    add_custom_command(
        TARGET vrpc-controller
        POST_BUILD
        COMMAND
            ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/openvr/bin/win64/openvr_api.dll
            $<TARGET_FILE_DIR:vrpc-controller>
    )

elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")

    target_sources(
        vrpc-controller
        PRIVATE
            src/platform/LinuxPlatform.cpp
    )

    target_compile_definitions(
        vrpc-controller
        PRIVATE
            VRPC_LINUX=1
    )

    target_link_directories(
        vrpc-controller
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/openvr/lib/linux64
    )

    target_link_libraries(
        vrpc-controller
        PRIVATE
            openvr_api
            ${CMAKE_DL_LIBS}
            pthread
    )

    set_target_properties(
        vrpc-controller
        PROPERTIES
            BUILD_RPATH "$ORIGIN"
            INSTALL_RPATH "$ORIGIN"
    )

    add_custom_command(
        TARGET vrpc-controller
        POST_BUILD
        COMMAND
            ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/openvr/bin/linux64/libopenvr_api.so
            $<TARGET_FILE_DIR:vrpc-controller>
    )

else()

    message(
        FATAL_ERROR
        "VRPC currently supports Windows and Linux."
    )

endif()