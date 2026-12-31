#pragma once

#include <vrpc/core/Metrics.hpp>

#include <string>

namespace vrpc::core
{
    enum class BottleneckKind
    {
        None,
        GameGpu,
        GameCpuOrEngine,
        Unknown
    };

    struct BottleneckState
    {
        BottleneckKind kind =
            BottleneckKind::Unknown;

        double confidence =
            0.0;

        bool targetMissed =
            false;

        bool resolutionMayHelp =
            false;

        std::string explanation;
    };

    [[nodiscard]]
    BottleneckState classifyBottleneck(
        const ControllerMetrics& metrics,
        double effectiveTargetFps,
        bool cpuBottleneckedMode);

    [[nodiscard]]
    const char* bottleneckToString(
        BottleneckKind kind);
}