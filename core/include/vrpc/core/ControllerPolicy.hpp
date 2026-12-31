#pragma once

#include <vrpc/core/Bottleneck.hpp>
#include <vrpc/core/Metrics.hpp>

#include <chrono>
#include <string>

namespace vrpc::core
{
    using Clock =
        std::chrono::steady_clock;

    enum class ControllerAction
    {
        Hold,
        Increase,
        Decrease,
        Suspend
    };

    enum class ControllerPhase
    {
        Warmup,
        Observe,
        ConfirmGpuLimit,
        Settle,
        CpuLimited,
        MinimumScaleReached,
        Steady
    };

    struct ControllerConfiguration
    {
        double targetFps =
            90.0;

        double minimumScale =
            0.10;

        double maximumScale =
            2.00;

        double stableLowerRatio =
            0.75;

        double stableUpperRatio =
            1.12;

        std::chrono::milliseconds
            warmupDuration =
                std::chrono::seconds(3);

        std::chrono::milliseconds
            decreaseConfirmationDuration =
                std::chrono::milliseconds(250);

        std::chrono::milliseconds
            increaseConfirmationDuration =
                std::chrono::milliseconds(500);

        std::chrono::milliseconds
            actionCooldown =
                std::chrono::milliseconds(500);
    };

    struct ControllerState
    {
        ControllerPhase phase =
            ControllerPhase::Warmup;

        Clock::time_point startedAt =
            Clock::now();

        Clock::time_point
            conditionStartedAt =
                Clock::time_point::min();

        Clock::time_point lastActionAt =
            Clock::time_point::min();

        bool conditionActive =
            false;

        std::string reason =
            "Collecting initial timing data.";
    };

    struct ControllerOutput
    {
        ControllerAction action =
            ControllerAction::Hold;

        bool issueAction =
            false;

        double requestedScale =
            1.0;

        std::string reason;
    };

    struct ControllerGpuTolerance
    {
        double increaseBelow = 0.75;
        double decreaseAbove = 1.10;
    };

    inline ControllerGpuTolerance getGpuTolerance(
        bool aggressiveMode)
    {
        if (aggressiveMode)
        {
            return {
                0.85,
                1.05
            };
        }

        return {
            0.75,
            1.10
        };
    }

    [[nodiscard]]
    ControllerOutput updateController(
        ControllerState& state,
        const ControllerConfiguration&
            configuration,
        const ControllerMetrics& metrics,
        const BottleneckState& bottleneck,
        bool measurementWindowReady,
        bool controllerPaused,
        bool aggressiveMode,
        Clock::time_point now =
            Clock::now());

    void resetController(
        ControllerState& state,
        Clock::time_point now =
            Clock::now());

    [[nodiscard]]
    const char* actionToString(
        ControllerAction action);

    [[nodiscard]]
    const char* phaseToString(
        ControllerPhase phase);
}