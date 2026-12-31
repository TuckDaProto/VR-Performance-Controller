#include <vrpc/OpenVrTimingReader.hpp>

#include <cmath>

namespace
{
    bool validTiming(
        double value,
        double maximum = 1000.0)
    {
        return
            std::isfinite(value) &&
            value >= 0.0 &&
            value <= maximum;
    }
}

namespace vrpc
{
    OpenVrTimingReader::OpenVrTimingReader(
        vr::IVRCompositor* compositor)
        : compositor_(
            compositor)
    {
    }

    FrameMetrics OpenVrTimingReader::read()
    {
        FrameMetrics result;

        if (compositor_ == nullptr)
        {
            return result;
        }

        vr::Compositor_FrameTiming timing {};

        timing.m_nSize =
            static_cast<std::uint32_t>(
                sizeof(
                    vr::Compositor_FrameTiming));

        if (
            !compositor_->GetFrameTiming(
                &timing,
                0)
        )
        {
            return result;
        }

        result.available =
            true;

        result.frameIndex =
            timing.m_nFrameIndex;

        result.systemTimeSeconds =
            timing.m_flSystemTimeInSeconds;

        if (
            validTiming(
                timing.m_flClientFrameIntervalMs)
        )
        {
            result.clientFrameIntervalMs =
                timing.m_flClientFrameIntervalMs;
        }

        if (
            validTiming(
                timing.m_flTotalRenderGpuMs)
        )
        {
            result.totalGpuMs =
                timing.m_flTotalRenderGpuMs;
        }

        if (
            validTiming(
                timing.m_flPreSubmitGpuMs)
        )
        {
            result.sceneGpuMs =
                timing.m_flPreSubmitGpuMs;
        }

        const double posesReadyMs =
            timing.m_flNewPosesReadyMs;

        const double frameReadyMs =
            timing.m_flNewFrameReadyMs;

        const double appCpuMs =
            frameReadyMs -
            posesReadyMs;

        if (
            validTiming(
                appCpuMs,
                500.0)
        )
        {
            result.appRenderCpuMs =
                appCpuMs;
        }

        if (
            validTiming(
                timing.m_flCompositorRenderCpuMs,
                100.0)
        )
        {
            result.compositorCpuMs =
                timing.m_flCompositorRenderCpuMs;
        }

        if (
            validTiming(
                timing.m_flCompositorIdleCpuMs)
        )
        {
            result.compositorIdleCpuMs =
                timing.m_flCompositorIdleCpuMs;
        }

        if (
            validTiming(
                timing.m_flPresentCallCpuMs,
                500.0)
        )
        {
            result.presentCallCpuMs =
                timing.m_flPresentCallCpuMs;
        }

        if (
            validTiming(
                timing.m_flSubmitFrameMs,
                500.0)
        )
        {
            result.submitFrameMs =
                timing.m_flSubmitFrameMs;
        }

        result.droppedFrames =
            timing.m_nNumDroppedFrames;

        result.misPresentedFrames =
            timing.m_nNumMisPresented;

        result.framePresents =
            timing.m_nNumFramePresents;

        result.reprojectionFlags =
            timing.m_nReprojectionFlags;

        return result;
    }
}
