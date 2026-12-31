#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace vrpc
{
    struct ControllerTelemetry
    {
        std::uint32_t schemaVersion =
            1;

        std::string controllerStatus =
            "Starting";

        std::string platform;

        bool openVrConnected =
            false;

        bool vrGameActive =
            false;

        bool dashboardVisible =
            false;

        std::uint32_t recommendedRenderWidth =
            0;

        std::uint32_t recommendedRenderHeight =
            0;

        double refreshRateHz =
            0.0;

        double totalGpuMs =
            0.0;

        double sceneGpuMs =
            0.0;

        double appRenderCpuMs =
            0.0;

        double estimatedFps =
            0.0;

        double currentScalePercent =
            0.0;

        std::uint32_t baseRenderWidth =
            0;

        std::uint32_t baseRenderHeight =
            0;

        std::uint32_t currentRenderWidth =
            0;

        std::uint32_t currentRenderHeight =
            0;

        std::uint64_t droppedFrames =
            0;

        std::uint64_t misPresentedFrames =
            0;

        bool controllerPaused =
            false;

        std::string lastCommandStatus;

        std::string lastCommandRequestId;

        bool resolutionWritesEnabled =
            false;

        std::string message;

        std::string updatedAtUtc;

        std::string automaticPhase =
            "WARMUP";

        std::string automaticAction =
            "HOLD";

        std::string automaticReason =
            "Collecting initial timing data.";

        bool automaticActionProposed =
            false;

        double proposedScalePercent =
            0.0;

        std::uint32_t proposedRenderWidth =
            0;

        std::uint32_t proposedRenderHeight =
            0;

        double targetFps =
            0.0;

        double targetBudgetMs =
            0.0;

        double gpuBudgetPercent =
            0.0;

        std::string bottleneck =
            "UNKNOWN";

        bool automaticWritesEnabled =
            false;

        std::string experimentStatus =
            "IDLE";

        std::string experimentResult;

        double experimentPreviousScalePercent =
            0.0;

        double experimentAppliedScalePercent =
            0.0;

        double effectiveGpuMs =
            0.0;

        bool sceneGpuPreferred =
            false;

        std::string gpuTimingSource =
            "TOTAL";

        std::string performancePreset =
            "Low";

        double minimumScalePercent =
            0.0;

        double maximumScalePercent =
            0.0;

        std::uint32_t minimumRenderHeight =
            0;

        std::uint32_t maximumRenderHeight =
            0;

        bool externalScaleChangeDetected =
            false;

        std::string externalScaleStatus;

        double expectedScalePercent =
            0.0;

        double observedScalePercent =
            0.0;

        std::string presetStatus;

        bool measurementWindowReady =
            false;

        bool experimentActive =
            false;

        std::string automaticWriteBlockReason;

        std::string performanceMode =
            "Normal";

        std::string performanceModeReason;

        double normalBudgetMs =
            0.0;

        double effectiveBudgetMs =
            0.0;

        double effectiveTargetFps =
            0.0;

        bool cpuBottleneckMode =
            false;

        bool visualBalanceMode =
            false;

        bool steamVrMenuMode =
            false;

        bool loadingScreenMode =
            false;

        bool vramLimitedMode =
            false;

        bool dashboardRecoveryActive =
            false;

        bool loadingScreenRecoveryActive =
            false;

        bool startWithSteamVr =
            false;

        std::string autoLaunchStatus;

        std::uint32_t targetResolutionHeight =
            0;

        bool unsafeResolutionActive =
            false;

        // Whether Resolution Boundary is actually enabled.
        bool resolutionBoundaryEnabled = false;

        double unsafeResolutionScalePercent =
            0.0;

        std::uint32_t unsafeResolutionHeight =
            0;

        double unsafeResolutionSecondsRemaining =
            0.0;

        std::uint64_t unsafeResolutionCount =
            0;

        bool gpuMemoryAvailable =
            false;

        double gpuMemoryUsedGiB =
            0.0;

        double gpuMemoryTotalGiB =
            0.0;

        double gpuMemoryUsedPercent =
            0.0;

        // Resolution-aware VRAM diagnostics.
        bool vramBudgetValid = false;

        double vramBaselineGiB = 0.0;

        double vramSafetyReserveGiB = 0.0;

        double vramSafetyReservePercent = 0.0;

        std::uint32_t vramTransitionMinimumHeight = 0;
        
        double vramMaximumPixels = 0.0;

        std::uint32_t vramMaximumRenderWidth = 0;

        std::uint32_t vramMaximumRenderHeight = 0;

        double vramLimitEnterPercent =
            90.0;

        double vramLimitExitPercent =
            82.0;

        double predictedGpuMs = 0.0;
        double predictionErrorPercent = 0.0;

        double predictionAverageErrorPercent = 0.0;

        std::uint64_t predictionObservations = 0;

        std::string predictionConfidence;

        std::string motionSmoothingState = "Unknown";

        double applicationFps = 0.0;
    };

    bool writeTelemetry(
        const std::filesystem::path& outputPath,
        const ControllerTelemetry& telemetry);
}