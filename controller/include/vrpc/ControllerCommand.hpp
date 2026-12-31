#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace vrpc
{
    enum class ControllerCommandKind
    {
        None,
        SetScale,
        Restore,
        Pause,
        Resume,
        Stop,
        SetAutoLaunch,
        SetMotionSmoothing
    };

    struct ControllerCommand
    {
        ControllerCommandKind kind =
            ControllerCommandKind::None;

        std::optional<double> scalePercent;

        std::string requestId;

        std::optional<bool> enabled;
    };

    ControllerCommand readControllerCommand(
        const std::filesystem::path& path,
        std::string& errorMessage);
}