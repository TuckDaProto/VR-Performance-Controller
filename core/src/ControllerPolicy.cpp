#include <vrpc/core/ControllerPolicy.hpp>

#include <vrpc/core/ResolutionMath.hpp>

#include <algorithm>
#include <cmath>

namespace
{
    bool elapsed(
        vrpc::core::Clock::time_point start,
        vrpc::core::Clock::time_point now,
        std::chrono::milliseconds duration)
    {
        return
            start !=
                vrpc::core::Clock::
                    time_point::min() &&
            now - start >= duration;
    }

    void clearCondition(
        vrpc::core::ControllerState& state)
    {
        state.conditionActive =
            false;

        state.conditionStartedAt =
            vrpc::core::Clock::
                time_point::min();
    }

    void beginCondition(
        vrpc::core::ControllerState& state,
        vrpc::core::Clock::time_point now)
    {
        if (!state.conditionActive)
        {
            state.conditionActive =
                true;

            state.conditionStartedAt =
                now;
        }
    }
}

namespace vrpc::core
{
    ControllerOutput updateController(
        ControllerState& state,
        const ControllerConfiguration&
            configuration,
        const ControllerMetrics& metrics,
        const BottleneckState& bottleneck,
        bool measurementWindowReady,
        bool controllerPaused,
        bool aggressiveMode,
        Clock::time_point now)
    {
        ControllerOutput output;

        output.requestedScale =
            metrics.currentScale;

        const auto gpuTolerance =
            getGpuTolerance(aggressiveMode);

        if (controllerPaused)
        {
            clearCondition(state);

            state.phase =
                ControllerPhase::Observe;

            state.reason =
                "Automatic control is paused.";

            output.reason =
                state.reason;

            return output;
        }

        if (metrics.dashboardVisible)
        {
            clearCondition(state);

            state.phase =
                ControllerPhase::Observe;

            state.reason =
                "SteamVR dashboard is visible.";

            output.action =
                ControllerAction::Suspend;

            output.reason =
                state.reason;

            return output;
        }

        if (!metrics.vrGameActive)
        {
            clearCondition(state);

            state.phase =
                ControllerPhase::Observe;

            state.reason =
                "Waiting for a VR application.";

            output.reason =
                state.reason;

            return output;
        }

        if (
            now - state.startedAt <
                configuration.warmupDuration
        )
        {
            clearCondition(state);

            state.phase =
                ControllerPhase::Warmup;

            state.reason =
                "Collecting initial timing data.";

            output.reason =
                state.reason;

            return output;
        }

        if (!measurementWindowReady)
        {
            clearCondition(state);

            state.phase =
                ControllerPhase::Warmup;

            state.reason =
                "Waiting for the timing window to fill.";

            output.reason =
                state.reason;

            return output;
        }

        if (
            configuration.targetFps <= 0.0 ||
            metrics.totalGpuMs <= 0.0 ||
            metrics.currentScale <= 0.0
        )
        {
            clearCondition(state);

            state.phase =
                ControllerPhase::Observe;

            state.reason =
                "Timing or resolution data is unavailable.";

            output.reason =
                state.reason;

            return output;
        }

        const double targetFrameTimeMs =
            1000.0 /
            configuration.targetFps;

        const double gpuBudgetRatio =
            metrics.totalGpuMs /
            targetFrameTimeMs;

        const bool cooldownActive =
            state.lastActionAt !=
                Clock::time_point::min() &&
            now - state.lastActionAt <
                configuration.actionCooldown;

        if (cooldownActive)
        {
            clearCondition(state);

            state.phase =
                ControllerPhase::Settle;

            state.reason =
                "Waiting for the action cooldown.";

            output.reason =
                state.reason;

            return output;
        }

        /*
            GPU load is above the accepted stability band.
            Aggressive Mode uses a narrower tolerance.
        */
        if (
            gpuBudgetRatio >
                gpuTolerance.decreaseAbove
        )
        {
            if (
                metrics.currentScale <=
                    configuration.minimumScale +
                    0.001
            )
            {
                clearCondition(state);

                state.phase =
                    ControllerPhase::
                        MinimumScaleReached;

                state.reason =
                    "Minimum scale reached while GPU time remains over budget.";

                output.action =
                    ControllerAction::Suspend;

                output.reason =
                    state.reason;

                return output;
            }

            beginCondition(
                state,
                now);

            state.phase =
                ControllerPhase::
                    ConfirmGpuLimit;

            state.reason =
                "GPU time is above the stable frame-budget band.";

            if (
                elapsed(
                    state.conditionStartedAt,
                    now,
                    configuration.
                        decreaseConfirmationDuration)
            )
            {
                double requestedScale =
                    calculatePredictedDecreaseScale(
                        metrics.currentScale,
                        metrics.totalGpuMs,
                        targetFrameTimeMs,
                        configuration.minimumScale);

                /*
                    Require at least a five-point decrease,
                    but do not remove more than 60% of the
                    current area scale in one ordinary step.
                */
                const double highestScale =
                    std::max(
                        configuration.minimumScale,
                        metrics.currentScale - 0.05);

                const double lowestScale =
                    std::max(
                        configuration.minimumScale,
                        metrics.currentScale * 0.40);

                requestedScale =
                    std::clamp(
                        requestedScale,
                        lowestScale,
                        highestScale);

                if (
                    requestedScale <
                        metrics.currentScale -
                        0.0001
                )
                {
                    output.action =
                        ControllerAction::Decrease;

                    output.issueAction =
                        true;

                    output.requestedScale =
                        requestedScale;

                    output.reason =
                        "Sustained GPU overload produced a resolution-decrease proposal.";

                    state.lastActionAt =
                        now;
                }

                clearCondition(state);
            }

            return output;
        }

        // ============================================================
        // CPU Bottleneck handling
        // ============================================================

        const bool cpuBottleneckActive =
            bottleneck.kind ==
                BottleneckKind::GameCpuOrEngine;

        if (cpuBottleneckActive)
        {
            state.phase =
                ControllerPhase::CpuLimited;

            state.reason =
                "CPU bottleneck detected. GPU headroom "
                "may still permit resolution increases.";
        }

        // Do not return here.
        // Continue evaluating GPU headroom.

        const bool cpuHasHeadroom =
            metrics.appRenderCpuMs <= 0.0 ||
            metrics.appRenderCpuMs <=
                targetFrameTimeMs * 0.90;

        const bool gpuHasHeadroom =
            gpuBudgetRatio <
                gpuTolerance.increaseBelow;

        // ============================================================
        // Allow resolution increases during CPU bottlenecks
        // when GPU headroom is available.
        // ============================================================

        const bool canIncrease =
            gpuHasHeadroom &&
            (
                cpuHasHeadroom ||
                cpuBottleneckActive
            ) &&
            metrics.currentScale <
                configuration.maximumScale - 0.001;

        if (canIncrease)
        {
            beginCondition(
                state,
                now);

            state.phase =
                ControllerPhase::Observe;

            state.reason =
                cpuBottleneckActive
                    ? "CPU bottleneck detected. Sustained GPU "
                    "headroom permits a resolution increase."
                    : "Sustained GPU and CPU headroom detected.";

            if (
                elapsed(
                    state.conditionStartedAt,
                    now,
                    configuration.
                        increaseConfirmationDuration)
            )
            {
                double requestedScale =
                    calculatePredictedIncreaseScale(
                        metrics.currentScale,
                        metrics.totalGpuMs,
                        targetFrameTimeMs,
                        configuration.minimumScale,
                        configuration.maximumScale);

                /*
                    Limit the first simulation policy to
                    reasonably small upward steps.
                */
                const double minimumIncrease =
                    std::min(
                        configuration.maximumScale,
                        metrics.currentScale + 0.05);

                const double maximumIncrease =
                    std::min(
                        configuration.maximumScale,
                        metrics.currentScale + 0.25);

                requestedScale =
                    std::clamp(
                        requestedScale,
                        minimumIncrease,
                        maximumIncrease);

                if (
                    requestedScale >
                        metrics.currentScale +
                        0.0001
                )
                {
                    output.action =
                        ControllerAction::Increase;

                    output.issueAction =
                        true;

                    output.requestedScale =
                        requestedScale;

                    output.reason =
                        cpuBottleneckActive
                            ? "CPU Bottleneck mode is using available "
                            "GPU headroom to improve visual quality."
                            : "Sustained performance headroom produced "
                            "a resolution-increase proposal.";

                    state.lastActionAt =
                        now;
                }

                clearCondition(state);
            }

            return output;
        }

        clearCondition(state);

        state.phase =
            ControllerPhase::Steady;

        state.reason =
            "Frame timing remains inside the stable operating range.";

        output.action =
            ControllerAction::Hold;

        output.reason =
            state.reason;

        return output;
    }

    void resetController(
        ControllerState& state,
        Clock::time_point now)
    {
        state =
            ControllerState {};

        state.startedAt =
            now;

        state.conditionStartedAt =
            Clock::time_point::min();

        state.lastActionAt =
            Clock::time_point::min();

        state.conditionActive =
            false;

        state.phase =
            ControllerPhase::Warmup;

        state.reason =
            "Collecting initial timing data.";
    }

    const char* actionToString(
        ControllerAction action)
    {
        switch (action)
        {
            case ControllerAction::Increase:
                return "INCREASE";

            case ControllerAction::Decrease:
                return "DECREASE";

            case ControllerAction::Suspend:
                return "SUSPEND";

            case ControllerAction::Hold:
            default:
                return "HOLD";
        }
    }

    const char* phaseToString(
        ControllerPhase phase)
    {
        switch (phase)
        {
            case ControllerPhase::Warmup:
                return "WARMUP";

            case ControllerPhase::Observe:
                return "OBSERVE";

            case ControllerPhase::
                ConfirmGpuLimit:
                return "CONFIRM GPU";

            case ControllerPhase::Settle:
                return "SETTLE";

            case ControllerPhase::CpuLimited:
                return "CPU LIMIT";

            case ControllerPhase::
                MinimumScaleReached:
                return "MIN SCALE";

            case ControllerPhase::Steady:
                return "STEADY";

            default:
                return "UNKNOWN";
        }
    }
}