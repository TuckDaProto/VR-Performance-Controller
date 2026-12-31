#include <vrpc/core/ResolutionMath.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace vrpc::core
{
    double calculateEstimatedFps(
        double totalGpuMs,
        double appRenderCpuMs,
        double maximumDisplayedFps)
    {
        double estimatedFps =
            std::numeric_limits<double>::
                infinity();

        bool estimateAvailable =
            false;

        if (
            std::isfinite(totalGpuMs) &&
            totalGpuMs > 0.0
        )
        {
            estimatedFps =
                std::min(
                    estimatedFps,
                    900.0 / totalGpuMs);

            estimateAvailable =
                true;
        }

        if (
            std::isfinite(appRenderCpuMs) &&
            appRenderCpuMs > 0.0
        )
        {
            estimatedFps =
                std::min(
                    estimatedFps,
                    900.0 / appRenderCpuMs);

            estimateAvailable =
                true;
        }

        if (
            std::isfinite(
                maximumDisplayedFps) &&
            maximumDisplayedFps > 0.0
        )
        {
            estimatedFps =
                std::min(
                    estimatedFps,
                    maximumDisplayedFps);

            estimateAvailable =
                true;
        }

        if (
            !estimateAvailable ||
            !std::isfinite(estimatedFps) ||
            estimatedFps <= 0.0
        )
        {
            return 0.0;
        }

        return
            std::clamp(
                estimatedFps,
                1.0,
                240.0);
    }

    double calculatePredictedIncreaseScale(
        double currentScale,
        double totalGpuMs,
        double targetFrameTimeMs,
        double minimumScale,
        double maximumScale)
    {
        if (
            currentScale <= 0.0 ||
            totalGpuMs <= 0.0 ||
            targetFrameTimeMs <= 0.0
        )
        {
            return currentScale;
        }

        constexpr double targetUtilization =
            0.90;

        const double desiredGpuMs =
            targetFrameTimeMs *
            targetUtilization;

        const double multiplier =
            desiredGpuMs /
            totalGpuMs;

        return
            std::clamp(
                currentScale * multiplier,
                minimumScale,
                maximumScale);
    }

    double calculatePredictedDecreaseScale(
        double currentScale,
        double totalGpuMs,
        double targetFrameTimeMs,
        double minimumScale)
    {
        if (
            currentScale <= 0.0 ||
            totalGpuMs <= 0.0 ||
            targetFrameTimeMs <= 0.0
        )
        {
            return currentScale;
        }

        constexpr double recoveryUtilization =
            0.82;

        const double desiredGpuMs =
            targetFrameTimeMs *
            recoveryUtilization;

        const double predictedScale =
            currentScale *
            desiredGpuMs /
            totalGpuMs;

        return
            std::clamp(
                predictedScale,
                minimumScale,
                currentScale);
    }

    std::uint32_t calculateScaledDimension(
        std::uint32_t baseDimension,
        double scale)
    {
        if (
            baseDimension == 0 ||
            !std::isfinite(scale) ||
            scale <= 0.0
        )
        {
            return 0;
        }

        return
            static_cast<std::uint32_t>(
                std::lround(
                    static_cast<double>(
                        baseDimension) *
                    std::sqrt(scale)));
    }

    std::uint32_t calculateBaseDimension(
        std::uint32_t scaledDimension,
        double scale)
    {
        if (
            scaledDimension == 0 ||
            !std::isfinite(scale) ||
            scale <= 0.0
        )
        {
            return 0;
        }

        return
            static_cast<std::uint32_t>(
                std::lround(
                    static_cast<double>(
                        scaledDimension) /
                    std::sqrt(scale)));
    }

    double calculateScaleForHeight(
        std::uint32_t baseHeight,
        std::uint32_t targetHeight,
        double minimumScale,
        double maximumScale)
    {
        if (
            baseHeight == 0 ||
            targetHeight == 0
        )
        {
            return minimumScale;
        }

        const double ratio =
            static_cast<double>(
                targetHeight) /
            static_cast<double>(
                baseHeight);

        return
            std::clamp(
                ratio * ratio,
                minimumScale,
                maximumScale);
    }
}