#include <vrpc/Platform.hpp>

#include <cstdlib>
#include <string>

#include <unistd.h>

namespace
{
    std::filesystem::path getHomeDirectory()
    {
        if (
            const char* home =
                std::getenv("HOME")
        )
        {
            return home;
        }

        return
            std::filesystem::current_path();
    }
}

namespace vrpc
{
    PlatformInformation getPlatformInformation()
    {
        std::filesystem::path runtimeDirectory;

        if (
            const char* xdgRuntimeDirectory =
                std::getenv("XDG_RUNTIME_DIR")
        )
        {
            runtimeDirectory =
                std::filesystem::path(
                    xdgRuntimeDirectory) /
                "vrpc";
        }
        else
        {
            runtimeDirectory =
                std::filesystem::path("/tmp") /
                (
                    "vrpc-" +
                    std::to_string(
                        static_cast<long long>(
                            getuid()
                        )
                    )
                );
        }

        return PlatformInformation
        {
            .kind =
                PlatformKind::Linux,

            .name =
                "Linux",

            .runtimeDirectory =
                runtimeDirectory
        };
    }
}