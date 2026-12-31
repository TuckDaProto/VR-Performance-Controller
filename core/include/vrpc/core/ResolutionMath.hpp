#pragma once

#include <cstdint>

namespace vrpc::core
{
    [[nodiscard]]
    double calculateEstimatedFps(
        double totalGpuMs,
        double appRenderCpuMs,
        double maximumDisplayedFps);

    [[nodiscard]]
    double calculatePredictedIncreaseScale(
        double currentScale,
        double totalGpuMs,
        double targetFrameTimeMs,
        double minimumScale,
        double maximumScale);

    [[nodiscard]]
    double calculatePredictedDecreaseScale(
        double currentScale,
        double totalGpuMs,
        double targetFrameTimeMs,
        double minimumScale);

    [[nodiscard]]
    std::uint32_t calculateScaledDimension(
        std::uint32_t baseDimension,
        double scale);

    [[nodiscard]]
    std::uint32_t calculateBaseDimension(
        std::uint32_t scaledDimension,
        double scale);

    [[nodiscard]]
    double calculateScaleForHeight(
        std::uint32_t baseHeight,
        std::uint32_t targetHeight,
        double minimumScale,
        double maximumScale);
}