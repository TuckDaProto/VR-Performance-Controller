#pragma once

#include <vrpc/ResolutionState.hpp>

#include <openvr.h>

#include <cstdint>

namespace vrpc
{
    class ResolutionReader
    {
    public:
        ResolutionReader(
            vr::IVRSettings* settings,
            std::uint32_t initialRecommendedWidth,
            std::uint32_t initialRecommendedHeight);

        [[nodiscard]]
        ResolutionState read() const;

        [[nodiscard]]
        std::uint32_t baseWidth() const;

        [[nodiscard]]
        std::uint32_t baseHeight() const;

    private:
        vr::IVRSettings* settings_ =
            nullptr;

        std::uint32_t baseWidth_ =
            0;

        std::uint32_t baseHeight_ =
            0;
    };
}