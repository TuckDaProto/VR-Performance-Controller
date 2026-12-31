#pragma once

#include <cstdint>

namespace vrpc
{
    struct FrameMetrics
    {
        bool available =
            false;

        std::uint32_t frameIndex =
            0;

        double systemTimeSeconds =
            0.0;

        double clientFrameIntervalMs =
            0.0;

        double totalGpuMs =
            0.0;

        double sceneGpuMs =
            0.0;

        double appRenderCpuMs =
            0.0;

        double compositorCpuMs =
            0.0;

        double compositorIdleCpuMs =
            0.0;

        double presentCallCpuMs =
            0.0;

        double submitFrameMs =
            0.0;

        std::uint32_t droppedFrames =
            0;

        std::uint32_t misPresentedFrames =
            0;

        std::uint32_t framePresents =
            0;

        std::uint32_t reprojectionFlags =
            0;
    };
}