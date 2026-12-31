#pragma once

#include <chrono>
#include <string>

namespace vrpc::core
{
    using ExperimentClock =
        std::chrono::steady_clock;

    enum class ExperimentStatus
    {
        Idle,
        WaitingForFreshSamples,
        Evaluating,
        Accepted,
        RollbackRequested
    };

    struct ResolutionExperiment
    {
        ExperimentStatus status =
            ExperimentStatus::Idle;

        double previousScale =
            0.0;

        double appliedScale =
            0.0;

        double baselineGpuMs =
            0.0;

        double baselineCpuMs =
            0.0;

        double baselineEstimatedFps =
            0.0;

        ExperimentClock::time_point
            appliedAt =
                ExperimentClock::
                    time_point::min();

        std::string result;
    };

    struct ExperimentEvaluation
    {
        bool complete =
            false;

        bool accepted =
            false;

        bool requestRollback =
            false;

        std::string reason;
    };

    void beginExperiment(
        ResolutionExperiment& experiment,
        double previousScale,
        double appliedScale,
        double baselineGpuMs,
        double baselineCpuMs,
        double baselineEstimatedFps,
        ExperimentClock::time_point now =
            ExperimentClock::now());

    ExperimentEvaluation evaluateExperiment(
        ResolutionExperiment& experiment,
        double currentGpuMs,
        double currentCpuMs,
        double currentEstimatedFps,
        double targetFps,
        bool timingWindowReady,
        ExperimentClock::time_point now =
            ExperimentClock::now());

    const char* experimentStatusToString(
        ExperimentStatus status);
}