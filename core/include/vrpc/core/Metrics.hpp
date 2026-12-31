#pragma once

#include <cstddef>
#include <cstdint>

namespace vrpc::core
{
    struct ControllerMetrics
    {
        bool vrGameActive =
            false;

        bool dashboardVisible =
            false;

        double refreshRateHz =
            0.0;

        double totalGpuMs =
            0.0;

        double sceneGpuMs =
            0.0;

        double appRenderCpuMs =
            0.0;

        double currentScale =
            1.0;

        std::uint32_t baseRenderWidth =
            0;

        std::uint32_t baseRenderHeight =
            0;

        std::size_t totalGpuSampleCount =
            0;

        bool dashboardRecoveryActive =
            false;

        bool loadingScreenActive =
            false;

        bool loadingScreenRecoveryActive =
            false;

        bool vramAvailable =
            false;

        double vramUsedPercent =
            0.0;

        double vramUsedGiB =
            0.0;

        double vramTotalGiB =
            0.0;
    };
}