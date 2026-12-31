#pragma once

#include <filesystem>
#include <string>

namespace vrpc
{
    enum class PlatformKind
    {
        Windows,
        Linux
    };

    struct PlatformInformation
    {
        PlatformKind kind;
        std::string name;
        std::filesystem::path runtimeDirectory;
    };

    PlatformInformation getPlatformInformation();
}