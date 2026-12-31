#include <vrpc/Platform.hpp>

#include <cstdlib>

namespace vrpc
{
    PlatformInformation getPlatformInformation()
    {
        std::filesystem::path runtimeDirectory;

        if (
            const char* localAppData =
                std::getenv("LOCALAPPDATA")
        )
        {
            runtimeDirectory =
                std::filesystem::path(localAppData) /
                "VRPC" /
                "runtime";
        }
        else
        {
            runtimeDirectory =
                std::filesystem::current_path() /
                "runtime";
        }

        return PlatformInformation
        {
            .kind =
                PlatformKind::Windows,

            .name =
                "Windows",

            .runtimeDirectory =
                runtimeDirectory
        };
    }
}