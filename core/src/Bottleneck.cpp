#include <vrpc/core/Bottleneck.hpp>

#include <cmath>

namespace vrpc::core
{
    BottleneckState classifyBottleneck(
        const ControllerMetrics& metrics,
        double effectiveTargetFps,
        bool cpuBottleneckedMode)
    {
        BottleneckState result;

        if (
            !metrics.vrGameActive ||
            effectiveTargetFps <= 0.0 ||
            !std::isfinite(metrics.totalGpuMs) ||
            metrics.totalGpuMs <= 0.0
        )
        {
            result.kind =
                BottleneckKind::Unknown;

            result.explanation =
                "Waiting for stable VR timing data.";

            return result;
        }

        const double targetFrameTimeMs =
            1000.0 /
            effectiveTargetFps;

        const double gpuBudgetRatio =
            metrics.totalGpuMs /
            targetFrameTimeMs;

        const bool gpuOverBudget =
            gpuBudgetRatio > 1.0;

        const bool gpuNearBudget =
            gpuBudgetRatio >= 0.93;

        const bool gpuComfortable =
            gpuBudgetRatio < 0.75;

        const bool cpuTimingValid =
            std::isfinite(
                metrics.appRenderCpuMs) &&
            metrics.appRenderCpuMs > 0.0;

        constexpr double
            cpuGpuFrameTimeTolerance =
                1.10;

        const bool gpuTooFarAboveCpu =
            cpuTimingValid &&
            metrics.totalGpuMs >
                metrics.appRenderCpuMs *
                cpuGpuFrameTimeTolerance;

        const bool cpuPressure =
            cpuBottleneckedMode &&
            cpuTimingValid &&
            !gpuTooFarAboveCpu;

        result.targetMissed =
            gpuOverBudget;

        if (gpuNearBudget)
        {
            result.kind =
                BottleneckKind::GameGpu;

            result.confidence =
                gpuOverBudget
                    ? 0.95
                    : 0.85;

            result.resolutionMayHelp =
                true;

            result.explanation =
                gpuOverBudget
                    ? "Total GPU time is above the configured frame budget."
                    : "Total GPU time is approaching the configured frame budget.";

            return result;
        }

        if (
            gpuComfortable &&
            cpuPressure
        )
        {
            result.kind =
                BottleneckKind::
                    GameCpuOrEngine;

            result.confidence =
                0.65;

            result.resolutionMayHelp =
                false;

            result.explanation =
                "GPU timing has headroom, but application CPU timing is limiting throughput.";

            return result;
        }

        result.kind =
            BottleneckKind::None;

        result.confidence =
            0.90;

        result.resolutionMayHelp =
            false;

        result.explanation =
            "Total GPU time is within the configured frame budget.";

        return result;
    }

    const char* bottleneckToString(
        BottleneckKind kind)
    {
        switch (kind)
        {
            case BottleneckKind::None:
                return "TARGET MET";

            case BottleneckKind::GameGpu:
                return "GAME GPU";

            case BottleneckKind::
                GameCpuOrEngine:
                return "CPU / ENGINE";

            case BottleneckKind::Unknown:
            default:
                return "UNKNOWN";
        }
    }
}