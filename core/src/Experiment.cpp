#include <vrpc/core/Experiment.hpp>

#include <cmath>

namespace vrpc::core
{
    void beginExperiment(
        ResolutionExperiment& experiment,
        double previousScale,
        double appliedScale,
        double baselineGpuMs,
        double baselineCpuMs,
        double baselineEstimatedFps,
        ExperimentClock::time_point now)
    {
        experiment.status =
            ExperimentStatus::
                WaitingForFreshSamples;

        experiment.previousScale =
            previousScale;

        experiment.appliedScale =
            appliedScale;

        experiment.baselineGpuMs =
            baselineGpuMs;

        experiment.baselineCpuMs =
            baselineCpuMs;

        experiment.baselineEstimatedFps =
            baselineEstimatedFps;

        experiment.appliedAt =
            now;

        experiment.result =
            "Waiting for fresh timing samples.";
    }

    ExperimentEvaluation evaluateExperiment(
        ResolutionExperiment& experiment,
        double currentGpuMs,
        double currentCpuMs,
        double currentEstimatedFps,
        double targetFps,
        bool timingWindowReady,
        ExperimentClock::time_point now)
    {
        ExperimentEvaluation result;

        // Preserve compatibility with the existing API.
        // These values are no longer used for rejection.
        (void)currentCpuMs;
        (void)currentEstimatedFps;
        (void)targetFps;

        // Ignore inactive or completed experiments.
        if (
            experiment.status == ExperimentStatus::Idle ||
            experiment.status == ExperimentStatus::Accepted ||
            experiment.status ==
                ExperimentStatus::RollbackRequested)
        {
            return result;
        }

        // Allow SteamVR to settle after a resolution change.
        constexpr auto minimumSettleTime =
            std::chrono::seconds(1);

        if (
            now - experiment.appliedAt <
            minimumSettleTime)
        {
            experiment.status =
                ExperimentStatus::WaitingForFreshSamples;

            experiment.result =
                "Waiting for the resolution change to settle.";

            return result;
        }

        // Wait until fresh timing measurements are available.
        if (!timingWindowReady)
        {
            experiment.status =
                ExperimentStatus::WaitingForFreshSamples;

            experiment.result =
                "Waiting for fresh timing measurements.";

            return result;
        }

        // Do not train using invalid GPU measurements.
        if (
            !std::isfinite(currentGpuMs) ||
            currentGpuMs <= 0.0)
        {
            experiment.status =
                ExperimentStatus::WaitingForFreshSamples;

            experiment.result =
                "Waiting for valid GPU timing measurements.";

            return result;
        }

        // The resolution change has now been measured.
        // No automatic rollback is performed.
        experiment.status =
            ExperimentStatus::Accepted;

        experiment.result =
            "Resolution change measured successfully.";

        result.complete = true;
        result.accepted = true;
        result.requestRollback = false;
        result.reason = experiment.result;

        return result;
    }

    const char* experimentStatusToString(
        ExperimentStatus status)
    {
        switch (status)
        {
            case ExperimentStatus::
                WaitingForFreshSamples:
                return "WAITING";

            case ExperimentStatus::Evaluating:
                return "EVALUATING";

            case ExperimentStatus::Accepted:
                return "ACCEPTED";

            case ExperimentStatus::
                RollbackRequested:
                return "ROLLBACK";

            case ExperimentStatus::Idle:
            default:
                return "IDLE";
        }
    }
}