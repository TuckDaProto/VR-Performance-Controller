#include <vrpc/core/Preset.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>

namespace
{
    using json =
        nlohmann::json;

    // ============================================================
    // Shared default Target Resolution
    // ============================================================

    constexpr std::uint32_t defaultTargetResolutionHeight =
        1200;
        
    std::uint32_t readHeight(
        const json& document,
        const char* name,
        std::uint32_t fallback,
        std::uint32_t minimum,
        std::uint32_t maximum)
    {
        if (
            !document.contains(name) ||
            !document[name].is_number()
        )
        {
            return fallback;
        }

        const double value =
            document[name]
                .get<double>();

        if (!std::isfinite(value))
        {
            return fallback;
        }

        return
            static_cast<std::uint32_t>(
                std::clamp(
                    std::lround(value),
                    static_cast<long>(minimum),
                    static_cast<long>(maximum)));
    }

    double readNumber(
        const json& document,
        const char* name,
        double fallback,
        double minimum,
        double maximum)
    {
        if (
            !document.contains(name) ||
            !document[name].is_number()
        )
        {
            return fallback;
        }

        const double value =
            document[name]
                .get<double>();

        if (!std::isfinite(value))
        {
            return fallback;
        }

        return
            std::clamp(
                value,
                minimum,
                maximum);
    }

    vrpc::core::PerformancePresetKind
        parsePresetKind(
            const std::string& value)
    {
        if (value == "medium")
        {
            return
                vrpc::core::
                    PerformancePresetKind::Medium;
        }

        if (value == "high")
        {
            return
                vrpc::core::
                    PerformancePresetKind::High;
        }

        if (value == "ultra")
        {
            return
                vrpc::core::
                    PerformancePresetKind::Ultra;
        }

        if (value == "custom")
        {
            return
                vrpc::core::
                    PerformancePresetKind::Custom;
        }

        return
            vrpc::core::
                PerformancePresetKind::Low;
    }
}

namespace vrpc::core
{
    PerformancePreset makePreset(
        PerformancePresetKind kind)
    {
        switch (kind)
        {
            case PerformancePresetKind::Medium:
                return PerformancePreset
                {
                    .kind =
                        PerformancePresetKind::Medium,

                    .name =
                        "Medium",

                    .fixedInternalTargetFps =
                        69.0,

                    .fixedShownTargetFps =
                        60.0,

                    .minimumResolutionHeight =
                        800,

                    .maximumResolutionHeight =
                        4000,

                    .targetResolutionHeight =
                        defaultTargetResolutionHeight,

                    .targetRefreshMultiplier =
                        1.15,

                    .shownTargetRefreshMultiplier =
                        1.0,
                };

            case PerformancePresetKind::High:
                return PerformancePreset
                {
                    .kind =
                        PerformancePresetKind::High,

                    .name =
                        "High",

                    .fixedInternalTargetFps =
                        52.0,

                    .fixedShownTargetFps =
                        45.0,

                    .minimumResolutionHeight =
                        800,

                    .maximumResolutionHeight =
                        5000,

                    .targetResolutionHeight =
                        defaultTargetResolutionHeight,

                    .targetRefreshMultiplier =
                        1.15,

                    .shownTargetRefreshMultiplier =
                        1.0,
                };

            case PerformancePresetKind::Ultra:
                return PerformancePreset
                {
                    .kind =
                        PerformancePresetKind::Ultra,

                    .name =
                        "Ultra",

                    .fixedInternalTargetFps =
                        35.0,

                    .fixedShownTargetFps =
                        30.0,

                    .minimumResolutionHeight =
                        800,

                    .maximumResolutionHeight =
                        6000,

                    .targetResolutionHeight =
                        defaultTargetResolutionHeight,

                    .targetRefreshMultiplier =
                        1.15,

                    .shownTargetRefreshMultiplier =
                        1.0,
                };

            case PerformancePresetKind::Custom:
                return PerformancePreset
                {
                    .kind =
                        PerformancePresetKind::Custom,

                    .name =
                        "Custom",

                    .fixedInternalTargetFps =
                        69.0,

                    .fixedShownTargetFps =
                        60.0,

                    .minimumResolutionHeight =
                        800,

                    .maximumResolutionHeight =
                        2500,

                    .targetResolutionHeight =
                        defaultTargetResolutionHeight,

                    .targetRefreshMultiplier =
                        1.15,

                    .shownTargetRefreshMultiplier =
                        1.0,
                };

            case PerformancePresetKind::Low:
            default:
                return PerformancePreset
                {
                    .kind =
                        PerformancePresetKind::Low,

                    .name =
                        "Low",

                    .fixedInternalTargetFps =
                        std::nullopt,

                    .fixedShownTargetFps =
                        std::nullopt,

                    .minimumResolutionHeight =
                        800,

                    .maximumResolutionHeight =
                        3000,

                    .targetResolutionHeight =
                        defaultTargetResolutionHeight,

                    .targetRefreshMultiplier =
                        1.15,

                    .shownTargetRefreshMultiplier =
                        1.0,
                };
        }
    }

    PerformancePreset readPreset(
        const std::filesystem::path& path)
    {
        if (!std::filesystem::exists(path))
        {
            return
                makePreset(
                    PerformancePresetKind::Low);
        }

        try
        {
            std::ifstream input(path);

            if (!input)
            {
                return
                    makePreset(
                        PerformancePresetKind::Low);
            }

            const auto document =
                nlohmann::json::parse(input);

            const auto kind =
                parsePresetKind(
                    document.value(
                        "preset",
                        std::string("low")));

            auto result =
                makePreset(kind);

            if (
                document.contains(
                    "targetResolution") &&
                document[
                    "targetResolution"
                ].is_number()
            )
            {
                const auto minimumHeight =
                    result.minimumResolutionHeight
                        .value_or(512);

                const auto maximumHeight =
                    result.maximumResolutionHeight
                        .value_or(8000);

                const auto targetHeight =
                    std::clamp(
                        readHeight(
                            document,
                            "targetResolution",
                            result.targetResolutionHeight,
                            minimumHeight,
                            maximumHeight),
                        minimumHeight,
                        maximumHeight);

                result.targetResolutionHeight =
                    targetHeight;
            }

            if (
                kind !=
                    PerformancePresetKind::Custom
            )
            {
                return result;
            }

            const double shownTargetFps =
                readNumber(
                    document,
                    "shownTargetFps",
                    60.0,
                    10.0,
                    240.0);

            const double internalTargetFps =
                readNumber(
                    document,
                    "internalTargetFps",
                    shownTargetFps * 1.15,
                    11.5,
                    276.0);

            std::uint32_t minimumHeight =
                readHeight(
                    document,
                    "minimumResolution",
                    800,
                    512,
                    8192);

            std::uint32_t maximumHeight =
                readHeight(
                    document,
                    "maximumResolution",
                    2500,
                    512,
                    8192);

            if (minimumHeight >= maximumHeight)
            {
                minimumHeight =
                    800;

                maximumHeight =
                    2500;
            }

            const std::uint32_t targetHeight =
                std::clamp(
                    readHeight(
                        document,
                        "targetResolution",
                        defaultTargetResolutionHeight,
                        512,
                        8192),
                    minimumHeight,
                    maximumHeight);

            result.fixedShownTargetFps =
                shownTargetFps;

            result.fixedInternalTargetFps =
                internalTargetFps;

            result.minimumResolutionHeight =
                minimumHeight;

            result.maximumResolutionHeight =
                maximumHeight;

            result.targetResolutionHeight =
                targetHeight;

            return result;
        }
        catch (...)
        {
            return
                makePreset(
                    PerformancePresetKind::Low);
        }
    }

    const char* presetKindToString(
        PerformancePresetKind kind)
    {
        switch (kind)
        {
            case PerformancePresetKind::Medium:
                return "Medium";

            case PerformancePresetKind::High:
                return "High";

            case PerformancePresetKind::Ultra:
                return "Ultra";

            case PerformancePresetKind::Custom:
                return "Custom";

            case PerformancePresetKind::Low:
            default:
                return "Low";
        }
    }
}