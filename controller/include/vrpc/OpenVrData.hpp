#pragma once

#include <cstdint>
#include <string>

namespace vrpc
{
    struct OpenVrData
    {
        bool connected =
            false;

        std::uint32_t recommendedWidth =
            0;

        std::uint32_t recommendedHeight =
            0;

        double refreshRateHz =
            0.0;

        std::string message;
    };

    OpenVrData readOpenVrData();
}