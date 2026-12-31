#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace vrpc::core
{
    enum class PerformancePresetKind
    {
        Low,
        Medium,
        High,
        Ultra,
        Custom
    };

    struct PerformancePreset
    {
        PerformancePresetKind kind =
            PerformancePresetKind::Low;

        std::string name =
            "Low";

        std::optional<double>
            fixedInternalTargetFps;

        std::optional<double>
            fixedShownTargetFps;

        std::optional<std::uint32_t>
            minimumResolutionHeight;

        std::optional<std::uint32_t>
            maximumResolutionHeight;

        std::uint32_t targetResolutionHeight =
            1200;

        double targetRefreshMultiplier =
            1.15;

        double shownTargetRefreshMultiplier =
            1.0;
    };

    [[nodiscard]]
    PerformancePreset makePreset(
        PerformancePresetKind kind);

    [[nodiscard]]
    PerformancePreset readPreset(
        const std::filesystem::path& path);

    [[nodiscard]]
    const char* presetKindToString(
        PerformancePresetKind kind);
}