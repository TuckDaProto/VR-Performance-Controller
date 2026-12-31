#pragma once

#include <cstdint>
#include <string>

namespace vrpc
{
    struct ResolutionState
    {
        bool scaleAvailable =
            false;

        bool manualOverride =
            false;

        double scale =
            0.0;

        double scalePercent =
            0.0;

        std::uint32_t baseWidth =
            0;

        std::uint32_t baseHeight =
            0;

        std::uint32_t currentWidth =
            0;

        std::uint32_t currentHeight =
            0;

        std::string status;
    };
}
