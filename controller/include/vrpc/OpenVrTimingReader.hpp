#pragma once

#include <vrpc/FrameMetrics.hpp>

#include <openvr.h>

namespace vrpc
{
    class OpenVrTimingReader
    {
    public:
        explicit OpenVrTimingReader(
            vr::IVRCompositor* compositor);

        FrameMetrics read();

    private:
        vr::IVRCompositor* compositor_ =
            nullptr;
    };
}