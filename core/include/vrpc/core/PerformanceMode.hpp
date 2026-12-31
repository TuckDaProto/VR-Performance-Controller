#pragma once

#include <string>

namespace vrpc::core
{
    enum class PerformanceMode
    {
        Normal,
        VisualBalance,
        CpuBottleneck,
        SteamVrMenu,
        LoadingScreen,
        VramLimited
    };

    struct PerformanceModeState
    {
        PerformanceMode active =
            PerformanceMode::Normal;

        std::string reason =
            "Normal automatic resolution control.";

        bool suspendOrdinaryControl =
            false;

        bool permitResolutionIncrease =
            true;

        bool permitResolutionDecrease =
            true;

        double effectiveBudgetMs =
            0.0;
    };

    [[nodiscard]]
    const char* performanceModeToString(
        PerformanceMode mode);

    [[nodiscard]]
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
        double cpuAdjustedBudgetMs);
}