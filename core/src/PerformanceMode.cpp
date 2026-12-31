#include <vrpc/core/PerformanceMode.hpp>

#include <algorithm>

namespace vrpc::core
{
    const char* performanceModeToString(
        PerformanceMode mode)
    {
        switch (mode)
        {
            case PerformanceMode::
                VisualBalance:
                return "Visual Balance";

            case PerformanceMode::
                CpuBottleneck:
                return "CPU Bottleneck";

            case PerformanceMode::
                SteamVrMenu:
                return "SteamVR Menu";

            case PerformanceMode::
                LoadingScreen:
                return "Loading Screen";

            case PerformanceMode::
                VramLimited:
                return "VRAM Limited";

            case PerformanceMode::Normal:
            default:
                return "Normal";
        }
    }

    PerformanceModeState selectPerformanceMode(
        bool dashboardVisible,
        bool dashboardRecoveryActive,
        bool loadingScreenActive,
        bool loadingScreenRecoveryActive,
        bool vramLimited,
        bool visualBalance,
        bool cpuBottlenecked,
        double defaultBudgetMs,
        double visualBalanceBudgetMs,
        double cpuAdjustedBudgetMs)
    {
        PerformanceModeState result;

        result.effectiveBudgetMs =
            defaultBudgetMs;

        /*
            The dashboard has highest priority because its
            timings do not represent ordinary game rendering.
        */
        if (
            dashboardVisible ||
            dashboardRecoveryActive
        )
        {
            result.active =
                PerformanceMode::SteamVrMenu;

            result.reason =
                dashboardVisible
                    ? "VRPC probably can't see the actual game's performance right now, So it's stopping resolution changes until you come back to it."
                    : "[Waiting for fresh in-game timing after closing the dashboard.]";

            result.suspendOrdinaryControl =
                true;

            result.permitResolutionIncrease =
                false;

            result.permitResolutionDecrease =
                false;

            return result;
        }

        /*
            Loading Screen mode owns resolution temporarily
            and prevents the ordinary policy from reacting to
            unusually low loading-screen timings.
        */
        if (
            loadingScreenActive ||
            loadingScreenRecoveryActive
        )
        {
            result.active =
                PerformanceMode::LoadingScreen;

            result.reason =
                loadingScreenActive
                    ? "VRPC detected unusually low CPU and GPU frame times that resemble a loading screen. To keep you from lagging when you finally load in, VRPC wants to keep the resolution at something conservative for now."
                    : "[Waiting for the new environment to stabilize.]";

            result.suspendOrdinaryControl =
                true;

            result.permitResolutionIncrease =
                false;

            result.permitResolutionDecrease =
                false;

            return result;
        }

        if (vramLimited)
        {
            result.active =
                PerformanceMode::VramLimited;

            result.reason =
                "VRPC is temporarily lowering the rendering "
                "resolution before increasing it to reduce "
                "the estimated peak VRAM requirement.";

            result.suspendOrdinaryControl = true;

            result.permitResolutionIncrease = false;
            result.permitResolutionDecrease = false;

            return result;
        }

        /*
            The larger active budget wins if Visual Balance
            and CPU Bottleneck conditions overlap.
        */
        if (
            visualBalance &&
            visualBalanceBudgetMs >=
                cpuAdjustedBudgetMs
        )
        {
            result.active =
                PerformanceMode::VisualBalance;

            result.reason =
                "VRPC thinks that your target FPS is going to be hard to keep without going under the target resolution, So it's keeping that quality as long as the game doesn't start lagging a lot because of it.";
            result.effectiveBudgetMs =
                std::max(
                    defaultBudgetMs,
                    visualBalanceBudgetMs);

            return result;
        }

        if (cpuBottlenecked)
        {
            result.active =
                PerformanceMode::CpuBottleneck;

            result.reason =
                "Seems like the game's FPS is being limited by either the CPU, Game-Engine, Or an FPS cap of some kind. VRPC is now targetting that limit instead of the current FPS target to give you some extra quality as compensation.";

            result.effectiveBudgetMs =
                std::max(
                    defaultBudgetMs,
                    cpuAdjustedBudgetMs);

            return result;
        }

        if (visualBalance)
        {
            result.active =
                PerformanceMode::VisualBalance;

            result.reason =
                "VRPC thinks that your target FPS is going to be hard to keep without going under the target resolution, So it's keeping that quality as long as the game doesn't start lagging a lot because of it.";

            result.effectiveBudgetMs =
                std::max(
                    defaultBudgetMs,
                    visualBalanceBudgetMs);

            return result;
        }

        result.active =
            PerformanceMode::Normal;

        result.reason =
            "VRPC is looking at your PC's performance to figure out the ideal quality setting for your situation. Nothing weird is happening yet, But if something does, You can check back here to see the details ^^";

        return result;
    }
}