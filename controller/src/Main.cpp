#include <vrpc/OpenVrSession.hpp>
#include <vrpc/OpenVrTimingReader.hpp>
#include <vrpc/RollingAverage.hpp>
#include <vrpc/Platform.hpp>
#include <vrpc/Telemetry.hpp>
#include <vrpc/ResolutionReader.hpp>
#include <vrpc/ResolutionBackend.hpp>
#include <vrpc/ControllerCommand.hpp>
#include <vrpc/core/Bottleneck.hpp>
#include <vrpc/core/ControllerPolicy.hpp>
#include <vrpc/core/Metrics.hpp>
#include <vrpc/core/Preset.hpp>
#include <vrpc/core/ResolutionMath.hpp>
#include <vrpc/core/Experiment.hpp>
#include <vrpc/core/ModeDetection.hpp>
#include <vrpc/core/PerformanceMode.hpp>
#include <vrpc/GpuMemoryReader.hpp>
#include <vrpc/core/AdaptivePrediction.hpp>
#include <vrpc/core/LoadingScreenDetection.hpp>
#include <nlohmann/json.hpp>

#include <openvr.h>

#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <chrono>
#include <csignal>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <thread>
#include <optional>
#include <string>
#include <string_view>
#include <stdexcept>

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif

    #ifndef NOMINMAX
        #define NOMINMAX
    #endif

    #include <Windows.h>
#else
    #include <cerrno>
    #include <csignal>
    #include <unistd.h>

    #ifdef min
        #undef min
    #endif

    #ifdef max
        #undef max
    #endif
#endif

#ifdef _WIN32
HANDLE controllerInstanceMutex = nullptr;
#endif

namespace
{
    std::atomic_bool keepRunning =
        true;

    void handleSignal(
        int)
    {
        keepRunning =
            false;
    }

    std::string currentUtcTime()
    {
        const auto now =
            std::chrono::system_clock::now();

        const std::time_t timeValue =
            std::chrono::system_clock::to_time_t(
                now);

        std::tm utcTime {};

#ifdef _WIN32
        gmtime_s(
            &utcTime,
            &timeValue);
#else
        gmtime_r(
            &timeValue,
            &utcTime);
#endif

        std::ostringstream result;

        result
            << std::put_time(
                &utcTime,
                "%Y-%m-%dT%H:%M:%SZ");

        return result.str();
    }

    std::filesystem::path getExecutableDirectory()
    {
    #ifdef _WIN32

        std::wstring buffer(
            32768,
            L'\0');

        const DWORD length =
            GetModuleFileNameW(
                nullptr,
                buffer.data(),
                static_cast<DWORD>(
                    buffer.size()));

        if (
            length == 0 ||
            length >= buffer.size())
        {
            throw std::runtime_error(
                "Could not determine controller executable path.");
        }

        buffer.resize(length);

        return
            std::filesystem::path(buffer)
                .parent_path();

    #elif defined(__linux__)

        std::error_code error;

        const auto executablePath =
            std::filesystem::read_symlink(
                "/proc/self/exe",
                error);

        if (error)
        {
            throw std::runtime_error(
                "Could not determine controller executable path.");
        }

        return
            executablePath.parent_path();

    #else

        return
            std::filesystem::current_path();

    #endif
    }

    bool isParentProcessAlive(std::uint32_t parentPid)
    {
        if (parentPid == 0)
        {
            return true;
        }

    #ifdef _WIN32

        HANDLE process =
            OpenProcess(
                SYNCHRONIZE,
                FALSE,
                parentPid);

        if (process == nullptr)
        {
            return false;
        }

        const DWORD result =
            WaitForSingleObject(
                process,
                0);

        CloseHandle(process);

        return result == WAIT_TIMEOUT;

    #elif defined(__linux__)

        if (
            kill(
                static_cast<pid_t>(parentPid),
                0) == 0)
        {
            return true;
        }

        return errno == EPERM;

    #else

        return true;

    #endif
    }

    void writeWaitingTelemetry(
        const std::filesystem::path& telemetryPath,
        const std::string& platformName,
        const std::string& connectionError)
    {
        vrpc::ControllerTelemetry telemetry;

        telemetry.platform =
            platformName;

        telemetry.openVrConnected =
            false;

        telemetry.vrGameActive =
            false;

        telemetry.controllerStatus =
            "WaitingForSteamVR";

        telemetry.message =
            connectionError.empty()
                ? "Waiting for SteamVR."
                : connectionError;

        telemetry.updatedAtUtc =
            currentUtcTime();

        if (
            !vrpc::writeTelemetry(
                telemetryPath,
                telemetry)
        )
        {
            std::cerr
                << "Could not write waiting telemetry.\n";
        }
    }

    struct ProgramOptions
    {
        bool applyResolution =
            false;

        bool applyAutomaticActions =
            false;

        std::uint32_t parentProcessId = 0;

        std::optional<double> testScale;
    };

    // ============================================================
    // SteamVR session lifecycle
    // ============================================================

    enum class SteamVrSessionResult
    {
        Disconnected,
        StopRequested,
        InitializationFailed
    };

    ProgramOptions parseOptions(
        int argc,
        char** argv)
    {
        ProgramOptions options;

        for (
            int index = 1;
            index < argc;
            ++index)
        {
            const std::string_view argument =
                argv[index];

            if (
                argument ==
                    "--apply-resolution"
            )
            {
                options.applyResolution =
                    true;
            }
            else if (
                argument ==
                    "--apply-automatic-actions"
            )
            {
                options.applyAutomaticActions =
                    true;
            }
            else if (
                argument == "--parent-pid" &&
                index + 1 < argc)
            {
                try
                {
                    const auto parsedPid =
                        std::stoul(argv[++index]);

                    if (
                        parsedPid > 0 &&
                        parsedPid <=
                            std::numeric_limits<std::uint32_t>::max())
                    {
                        options.parentProcessId =
                            static_cast<std::uint32_t>(
                                parsedPid);
                    }
                }
                catch (...)
                {
                    std::cerr
                        << "Invalid parent process ID.\n";

                    return options;
                }

                continue;
            }
            else if (
                argument ==
                    "--test-scale" &&
                index + 1 < argc
            )
            {
                try
                {
                    options.testScale =
                        std::stod(
                            argv[++index]);
                }
                catch (...)
                {
                    std::cerr
                        << "Invalid --test-scale value.\n";
                }
            }
        }

        return options;
    }

    double calculatePredictedIncreaseScale(
        double currentScale,
        double currentGpuMs,
        double targetFps,
        double maximumScale)
    {
        if (
            !std::isfinite(currentScale) ||
            !std::isfinite(currentGpuMs) ||
            !std::isfinite(targetFps) ||
            !std::isfinite(maximumScale) ||
            currentScale <= 0.0 ||
            currentGpuMs <= 0.0 ||
            targetFps <= 0.0 ||
            maximumScale <= currentScale)
        {
            return currentScale;
        }

        constexpr double fixedGpuFraction = 0.25;
        constexpr double scalableGpuFraction = 0.75;

        constexpr double targetUtilization = 0.99;

        const double targetGpuMs =
            (900.0 / targetFps) *
            targetUtilization;

        const double predictedRatio =
            (
                targetGpuMs / currentGpuMs -
                fixedGpuFraction
            ) / scalableGpuFraction;

        if (
            !std::isfinite(predictedRatio) ||
            predictedRatio <= 1.0)
        {
            return currentScale;
        }

        const double predictedScale =
            currentScale * predictedRatio;

        return std::clamp(
            predictedScale,
            currentScale,
            maximumScale);
    }

    bool significantGpuChange(
        double previousGpuMs,
        double currentGpuMs)
    {
        if (
            !std::isfinite(previousGpuMs) ||
            !std::isfinite(currentGpuMs) ||
            previousGpuMs <= 0.0 ||
            currentGpuMs <= 0.0)
        {
            return false;
        }

        const double difference =
            std::abs(
                currentGpuMs - previousGpuMs)
            / previousGpuMs;

        return difference >= 0.25;
    }

    void resetGpuTimingSelection(
        bool& sceneGpuPreferred,
        int& discrepancySamples,
        int& recoverySamples)
    {
        sceneGpuPreferred =
            false;

        discrepancySamples =
            0;

        recoverySamples =
            0;
    }

    void resetTimingState(
        vrpc::RollingAverage& totalGpu,
        vrpc::RollingAverage& sceneGpu,
        vrpc::RollingAverage& appCpu,
        bool& sceneGpuPreferred,
        int& discrepancySamples,
        int& recoverySamples,
        vrpc::core::ControllerState&
            controllerState)
    {
        totalGpu.clear();
        sceneGpu.clear();
        appCpu.clear();

        resetGpuTimingSelection(
            sceneGpuPreferred,
            discrepancySamples,
            recoverySamples);

        vrpc::core::resetController(
            controllerState);
    }

    void configureControllerForPreset(
        vrpc::core::ControllerConfiguration&
            configuration,
        const vrpc::core::PerformancePreset& preset,
        double refreshRateHz,
        std::uint32_t baseRenderHeight,
        bool motionSmoothingEnabled)
    {
        // ============================================================
        // Motion Smoothing-aware FPS targets
        // ============================================================

        double targetFps = 90.0;

        const bool validRefreshRate =
            std::isfinite(refreshRateHz) &&
            refreshRateHz > 0.0;

        if (
            motionSmoothingEnabled &&
            validRefreshRate &&
            preset.kind !=
                vrpc::core::PerformancePresetKind::Custom)
        {
            double shownTargetFps = refreshRateHz;

            switch (preset.kind)
            {
                case vrpc::core::PerformancePresetKind::Medium:
                    shownTargetFps =
                        refreshRateHz / 2.0;
                    break;

                case vrpc::core::PerformancePresetKind::High:
                    shownTargetFps =
                        refreshRateHz / 3.0;
                    break;

                case vrpc::core::PerformancePresetKind::Ultra:
                    // Compatibility fallback for an existing
                    // Ultra preset when Motion Smoothing is enabled.
                    shownTargetFps =
                        refreshRateHz / 3.0;
                    break;

                case vrpc::core::PerformancePresetKind::Low:
                default:
                    shownTargetFps = refreshRateHz;
                    break;
            }

            // Preserve VRPC's existing internal FPS margin.
            targetFps = shownTargetFps * 1.15;
        }
        else if (
            preset.fixedInternalTargetFps.has_value())
        {
            targetFps =
                *preset.fixedInternalTargetFps;
        }
        else if (validRefreshRate)
        {
            targetFps =
                refreshRateHz *
                preset.targetRefreshMultiplier;
        }

        configuration.targetFps =
            std::clamp(
                targetFps,
                11.5,
                276.0);

        double minimumScale =
            0.01;

        double maximumScale =
            100.0;

        if (
            baseRenderHeight > 0 &&
            preset.minimumResolutionHeight
                .has_value()
        )
        {
            minimumScale =
                vrpc::core::
                    calculateScaleForHeight(
                        baseRenderHeight,
                        *preset.minimumResolutionHeight,
                        0.01,
                        100.0);
        }

        if (
            baseRenderHeight > 0 &&
            preset.maximumResolutionHeight
                .has_value()
        )
        {
            maximumScale =
                vrpc::core::
                    calculateScaleForHeight(
                        baseRenderHeight,
                        *preset.maximumResolutionHeight,
                        0.01,
                        100.0);
        }

        if (minimumScale > maximumScale)
        {
            std::swap(
                minimumScale,
                maximumScale);
        }

        configuration.minimumScale =
            minimumScale;

        configuration.maximumScale =
            maximumScale;
    }

    bool scalesApproximatelyEqual(
        double first,
        double second,
        double tolerance = 0.0005)
    {
        return
            std::isfinite(first) &&
            std::isfinite(second) &&
            std::abs(
                first -
                second) <=
                    tolerance;
    }

    struct TrainingSample
    {
        double previousScale = 0.0;
        double appliedScale = 0.0;
        double observedScale = 0.0;

        double baselineGpuMs = 0.0;
        double currentGpuMs = 0.0;

        std::size_t totalGpuSamples = 0;
        std::size_t sceneGpuSamples = 0;
        std::size_t cpuSamples = 0;

        bool experimentAccepted = false;
        bool experimentCompleted = false;

        bool sameTimingSource = false;
        bool sameApplication = false;

        bool dashboardVisible = false;
        bool dashboardRecovering = false;

        bool presetChanged = false;
        bool controllerPaused = false;

        bool externalScaleChanged = false;
        bool sceneChanged = false;

        bool loadingScreenActive = false;
    };

    bool isTrainingSampleValid(
        const TrainingSample& sample)
    {
        // Experiment must have completed successfully.
        if (
            !sample.experimentCompleted ||
            !sample.experimentAccepted)
        {
            return false;
        }

        // Reject interrupted or unrelated measurements.
        if (
            !sample.sameApplication ||
            !sample.sameTimingSource ||
            sample.dashboardVisible ||
            sample.dashboardRecovering ||
            sample.presetChanged ||
            sample.controllerPaused ||
            sample.externalScaleChanged ||
            sample.loadingScreenActive ||
            sample.sceneChanged)
        {
            return false;
        }

        // Require enough fresh samples.
        constexpr std::size_t minimumSamples = 45;

        if (
            sample.totalGpuSamples < minimumSamples ||
            sample.sceneGpuSamples < minimumSamples ||
            sample.cpuSamples < minimumSamples)
        {
            return false;
        }

        // Reject nonfinite or invalid measurements.
        if (
            !std::isfinite(sample.previousScale) ||
            !std::isfinite(sample.appliedScale) ||
            !std::isfinite(sample.observedScale) ||
            !std::isfinite(sample.baselineGpuMs) ||
            !std::isfinite(sample.currentGpuMs) ||
            sample.previousScale <= 0.0 ||
            sample.appliedScale <= 0.0 ||
            sample.observedScale <= 0.0 ||
            sample.baselineGpuMs <= 0.0 ||
            sample.currentGpuMs <= 0.0)
        {
            return false;
        }

        // Confirm SteamVR reached the requested scale.
        constexpr double scaleTolerance = 0.001;

        if (
            std::abs(
                sample.observedScale -
                sample.appliedScale) > scaleTolerance)
        {
            return false;
        }

        // Ignore resolution changes too small to train on.
        constexpr double minimumScaleDifference = 0.05;

        if (
            std::abs(
                sample.appliedScale -
                sample.previousScale) <
                    minimumScaleDifference)
        {
            return false;
        }

        return true;
    }

    constexpr auto unsafeResolutionConfirmationDuration =
        std::chrono::seconds(1);

    constexpr double unsafeResolutionBudgetMultiplier =
        1.03;

    constexpr double unsafeResolutionRecoveryMultiplier =
        0.98;

    constexpr auto unsafeResolutionSceneChangeDuration =
        std::chrono::seconds(30);

    constexpr std::uint32_t unsafeResolutionPaddingHeight =
        200;

    struct UnsafeResolutionState
    {
        /*
            The lowest active unsafe boundary. This scale
            and every higher scale are blocked.
        */
        std::optional<double> lowestScale;

        std::optional<std::uint32_t> lowestHeight;

        std::chrono::steady_clock::time_point expiresAt =
            std::chrono::steady_clock::
                time_point::min();

        /*
            Confirmation of sustained overload at the
            current resolution.
        */
        bool confirmationActive =
            false;

        double confirmationScale =
            0.0;

        std::chrono::steady_clock::time_point
            confirmationStartedAt =
                std::chrono::steady_clock::
                    time_point::min();

        std::uint64_t recordedCount =
            0;

        double lastRecordedGpuMs =
            0.0;

        double lastRecordedBudgetMs =
            0.0;
    };

    void clearUnsafeConfirmation(
        UnsafeResolutionState& unsafe)
    {
        unsafe.confirmationActive =
            false;

        unsafe.confirmationScale =
            0.0;

        unsafe.confirmationStartedAt =
            std::chrono::steady_clock::
                time_point::min();
    }

    void clearUnsafeResolutionBoundary(
        UnsafeResolutionState& unsafe)
    {
        // Remove the active unsafe boundary.
        unsafe.lowestScale.reset();
        unsafe.lowestHeight.reset();

        // Cancel any scheduled expiration.
        unsafe.expiresAt =
            std::chrono::steady_clock::time_point::min();

        // Reset pending overload confirmation.
        clearUnsafeConfirmation(unsafe);
    }

    void expireUnsafeResolution(
        UnsafeResolutionState& unsafe,
        std::chrono::steady_clock::time_point now)
    {
        // No active boundary.
        if (!unsafe.lowestHeight.has_value())
        {
            return;
        }

        // No scene change has scheduled an expiration.
        if (
            unsafe.expiresAt ==
            std::chrono::steady_clock::time_point::min())
        {
            return;
        }

        // The scene-change observation period is ongoing.
        if (now < unsafe.expiresAt)
        {
            return;
        }

        /*
            The scene has had 60 seconds since the
            confirmed change without a newer unsafe
            observation canceling the expiration.
        */
        unsafe.lowestScale.reset();
        unsafe.lowestHeight.reset();

        unsafe.expiresAt =
            std::chrono::steady_clock::time_point::min();

        clearUnsafeConfirmation(unsafe);
    }

    void notifyUnsafeResolutionSceneChange(
        UnsafeResolutionState& unsafe,
        std::chrono::steady_clock::time_point now)
    {
        // No boundary means nothing needs to expire.
        if (!unsafe.lowestHeight.has_value())
        {
            return;
        }

        /*
            A significant scene change has been confirmed.

            Retain the existing boundary for another
            60 seconds before allowing it to expire.
        */
        unsafe.expiresAt =
            now + unsafeResolutionSceneChangeDuration;

        // Cancel any pending overload confirmation.
        clearUnsafeConfirmation(unsafe);
    }

    struct UnsafeBoundary
    {
        double scale =
            0.0;

        std::uint32_t height =
            0;
    };

    UnsafeBoundary calculateUnsafeBoundary(
        std::uint32_t detectedUnsafeHeight,
        std::uint32_t baseRenderHeight,
        std::uint32_t protectedTargetHeight,
        double minimumScale,
        double maximumScale)
    {
        if (
            detectedUnsafeHeight == 0 ||
            baseRenderHeight == 0
        )
        {
            return
            {
                minimumScale,
                protectedTargetHeight
            };
        }

        /*
            Move the boundary slightly below the actual
            overloaded resolution.
        */
        const std::uint32_t paddedHeight =
            detectedUnsafeHeight >
                unsafeResolutionPaddingHeight
                ? detectedUnsafeHeight -
                    unsafeResolutionPaddingHeight
                : 0;

        /*
            Do not let the unsafe boundary prevent VRPC
            from reaching the protected Target Resolution
            exit point.
        */
        const std::uint32_t minimumBoundaryHeight =
            protectedTargetHeight <
                std::numeric_limits<std::uint32_t>::max()
                    ? protectedTargetHeight + 1
                    : protectedTargetHeight;

        const std::uint32_t boundaryHeight =
            std::max(
                paddedHeight,
                minimumBoundaryHeight);

        return
        {
            vrpc::core::calculateScaleForHeight(
                baseRenderHeight,
                boundaryHeight,
                minimumScale,
                maximumScale),

            boundaryHeight
        };
    }

    void recordUnsafeResolution(
        UnsafeResolutionState& unsafe,
        std::uint32_t detectedUnsafeHeight,
        std::uint32_t baseRenderHeight,
        std::uint32_t protectedTargetHeight,
        double minimumScale,
        double maximumScale,
        double observedGpuMs,
        double effectiveBudgetMs,
        std::chrono::steady_clock::time_point now)
    {
        const auto boundary =
            calculateUnsafeBoundary(
                detectedUnsafeHeight,
                baseRenderHeight,
                protectedTargetHeight,
                minimumScale,
                maximumScale);

        /*
            Keep the lowest boundary because it is the
            most restrictive useful result.
        */
        if (
            !unsafe.lowestScale.has_value() ||
            boundary.scale <
                *unsafe.lowestScale
        )
        {
            unsafe.lowestScale =
                boundary.scale;

            unsafe.lowestHeight =
                boundary.height;
        }

        /*
            Recording an unsafe resolution does not start
            an expiration timer.

            Existing scene-change expiration deadlines
            are canceled because this is fresh evidence
            of unsafe performance.
        */
        unsafe.expiresAt =
            std::chrono::steady_clock::time_point::min();

        unsafe.lastRecordedGpuMs =
            observedGpuMs;

        unsafe.lastRecordedBudgetMs =
            effectiveBudgetMs;

        ++unsafe.recordedCount;

        clearUnsafeConfirmation(
            unsafe);
    }

    bool wouldCrossUnsafeBoundary(
        const UnsafeResolutionState& unsafe,
        double requestedScale,
        std::uint32_t baseRenderHeight,
        std::uint32_t protectedTargetHeight)
    {
        if (
            !unsafe.lowestHeight.has_value() ||
            baseRenderHeight == 0 ||
            !std::isfinite(requestedScale) ||
            requestedScale <= 0.0
        )
        {
            return false;
        }

        const std::uint32_t proposedHeight =
            vrpc::core::calculateScaledDimension(
                baseRenderHeight,
                requestedScale);

        /*
            Restoring the protected range is permitted,
            but only up to its exit height.
        */
        if (
            proposedHeight <=
                protectedTargetHeight
        )
        {
            return false;
        }

        /*
            The unsafe boundary is exclusive:
            reaching or exceeding it is blocked.
        */
        return proposedHeight >=
            *unsafe.lowestHeight;
    }

    double clampIncreaseToSafeScale(
        const UnsafeResolutionState& unsafe,
        double currentScale,
        double requestedScale,
        std::uint32_t baseRenderHeight,
        std::uint32_t protectedTargetHeight)
    {
        // Validate the requested increase.
        if (
            !std::isfinite(currentScale) ||
            !std::isfinite(requestedScale) ||
            currentScale <= 0.0 ||
            requestedScale <= currentScale ||
            baseRenderHeight == 0)
        {
            return currentScale;
        }

        // No active boundary means no additional restriction.
        if (!unsafe.lowestHeight.has_value())
        {
            return requestedScale;
        }

        // The requested destination is already safe.
        if (
            !wouldCrossUnsafeBoundary(
                unsafe,
                requestedScale,
                baseRenderHeight,
                protectedTargetHeight))
        {
            return requestedScale;
        }

        // If the current scale is already unsafe,
        // do not permit another increase.
        if (
            wouldCrossUnsafeBoundary(
                unsafe,
                currentScale,
                baseRenderHeight,
                protectedTargetHeight))
        {
            return currentScale;
        }

        /*
            Find the highest permitted scale using binary search.

            We use the existing unsafe-boundary check so all
            rounding and protected-resolution rules remain
            consistent with the rest of VRPC.
        */

        double lowerScale = currentScale;
        double upperScale = requestedScale;

        constexpr int searchIterations = 40;

        for (int i = 0; i < searchIterations; ++i)
        {
            const double middleScale =
                lowerScale +
                (upperScale - lowerScale) * 0.5;

            if (
                wouldCrossUnsafeBoundary(
                    unsafe,
                    middleScale,
                    baseRenderHeight,
                    protectedTargetHeight))
            {
                upperScale = middleScale;
            }
            else
            {
                lowerScale = middleScale;
            }
        }

        return lowerScale;
    }

    bool isMeaningfulResolutionChange(
        double currentScale,
        double requestedScale,
        std::uint32_t baseRenderHeight,
        std::uint32_t minimumChangeHeight = 20)
    {
        if (
            !std::isfinite(currentScale) ||
            !std::isfinite(requestedScale) ||
            currentScale <= 0.0 ||
            requestedScale <= 0.0 ||
            baseRenderHeight == 0)
        {
            return false;
        }

        const std::uint32_t currentHeight =
            vrpc::core::calculateScaledDimension(
                baseRenderHeight,
                currentScale);

        const std::uint32_t requestedHeight =
            vrpc::core::calculateScaledDimension(
                baseRenderHeight,
                requestedScale);

        const std::uint64_t difference =
            currentHeight > requestedHeight
                ? static_cast<std::uint64_t>(
                    currentHeight - requestedHeight)
                : static_cast<std::uint64_t>(
                    requestedHeight - currentHeight);

        return difference >= minimumChangeHeight;
    }

    constexpr double visualBalanceMaximumGpuMs =
    1000.0 / 30.0;

    constexpr double visualBalancePredictionMargin =
        1.05;

    constexpr std::uint32_t visualBalanceHeightTolerance =
        5;

    bool predictionConfirmsVisualBalanceOverload(
        const vrpc::core::AdaptivePrediction& prediction,
        double targetScale)
    {
        const auto confidence =
            prediction.confidence();

        const bool reliable =
            prediction.trained &&
            (
                confidence ==
                    vrpc::core::PredictionConfidence::Medium ||
                confidence ==
                    vrpc::core::PredictionConfidence::High
            );

        if (!reliable)
        {
            return false;
        }

        const double predictedGpuMs =
            prediction.predictGpuMs(targetScale);

        return
            std::isfinite(predictedGpuMs) &&
            predictedGpuMs >
                visualBalanceMaximumGpuMs *
                    visualBalancePredictionMargin;
    }

    bool updateUnsafeResolutionState(
        UnsafeResolutionState& unsafe,
        double currentScale,
        std::uint32_t currentHeight,
        double effectiveGpuMs,
        std::size_t gpuSampleCount,
        double effectiveBudgetMs,
        std::uint32_t baseRenderHeight,
        std::uint32_t protectedTargetHeight,
        double minimumScale,
        double maximumScale,
        std::chrono::steady_clock::time_point now)
    {
        expireUnsafeResolution(
            unsafe,
            now);

        constexpr std::size_t minimumSamples =
            45;

        const bool measurementValid =
            gpuSampleCount >= minimumSamples &&
            std::isfinite(currentScale) &&
            currentScale > 0.0 &&
            currentHeight > 0 &&
            std::isfinite(effectiveGpuMs) &&
            effectiveGpuMs > 0.0 &&
            std::isfinite(effectiveBudgetMs) &&
            effectiveBudgetMs > 0.0;

        if (!measurementValid)
        {
            clearUnsafeConfirmation(
                unsafe);

            return false;
        }

        const bool significantlyOverBudget =
            effectiveGpuMs >
                effectiveBudgetMs *
                    unsafeResolutionBudgetMultiplier;

        const bool clearlyRecovered =
            effectiveGpuMs <
                effectiveBudgetMs *
                    unsafeResolutionRecoveryMultiplier;

        if (clearlyRecovered)
        {
            clearUnsafeConfirmation(
                unsafe);

            return false;
        }

        /*
            Do not start a timer until the 1.03 threshold
            is crossed. Once started, minor movement close
            to the budget does not immediately reset it.
        */
        if (
            !unsafe.confirmationActive &&
            !significantlyOverBudget
        )
        {
            return false;
        }

        const bool sameScale =
            unsafe.confirmationActive &&
            std::abs(
                currentScale -
                unsafe.confirmationScale) <
                    0.0001;

        if (!sameScale)
        {
            unsafe.confirmationActive =
                true;

            unsafe.confirmationScale =
                currentScale;

            unsafe.confirmationStartedAt =
                now;

            return false;
        }

        if (
            now -
                unsafe.confirmationStartedAt <
            unsafeResolutionConfirmationDuration
        )
        {
            return false;
        }

        recordUnsafeResolution(
            unsafe,
            currentHeight,
            baseRenderHeight,
            protectedTargetHeight,
            minimumScale,
            maximumScale,
            effectiveGpuMs,
            effectiveBudgetMs,
            now);

        return true;
    }

    std::uint32_t calculateLoadingResolutionHeight(
        double totalVramGiB)
    {
        if (
            !std::isfinite(totalVramGiB) ||
            totalVramGiB <= 0.0)
        {
            // Conservative fallback when VRAM is unavailable.
            return 1200;
        }

        if (totalVramGiB <= 5.0)
        {
            return 1200;
        }

        if (totalVramGiB < 7.0)
        {
            return 1600;
        }

        return 1800;
    }

    int configureSteamVrAutoLaunch(bool enabled)
    {
        vr::EVRInitError initError =
            vr::VRInitError_None;

        vr::VR_Init(
            &initError,
            vr::VRApplication_Utility);

        if (initError != vr::VRInitError_None)
        {
            std::cerr
                << "OpenVR utility initialization failed: "
                << vr::VR_GetVRInitErrorAsEnglishDescription(
                    initError)
                << '\n';

            return 1;
        }

        auto* applications =
            vr::VRApplications();

        if (applications == nullptr)
        {
            std::cerr
                << "SteamVR applications interface unavailable.\n";

            vr::VR_Shutdown();
            return 1;
        }

        const auto manifestPath =
            getExecutableDirectory() /
            "vrpc.vrmanifest";

        if (!std::filesystem::exists(manifestPath))
        {
            std::cerr
                << "VRPC manifest not found.\n";

            vr::VR_Shutdown();
            return 1;
        }

        const auto manifestError =
            applications->AddApplicationManifest(
                manifestPath.string().c_str(),
                false);

        if (manifestError != vr::VRApplicationError_None)
        {
            std::cerr
                << "Manifest registration failed: "
                << applications->GetApplicationsErrorNameFromEnum(
                    manifestError)
                << '\n';

            vr::VR_Shutdown();
            return 1;
        }

        constexpr const char* applicationKey =
            "com.vrpc.performancecontroller.beta";

        const auto error =
            applications->SetApplicationAutoLaunch(
                applicationKey,
                enabled);

        if (error != vr::VRApplicationError_None)
        {
            std::cerr
                << "SteamVR auto-launch failed: "
                << applications->GetApplicationsErrorNameFromEnum(
                    error)
                << '\n';

            vr::VR_Shutdown();
            return 1;
        }

        const bool actualValue =
            applications->GetApplicationAutoLaunch(
                applicationKey);

        std::cout
            << "SteamVR auto-launch requested: "
            << (enabled ? "Enabled" : "Disabled")
            << '\n';

        std::cout
            << "SteamVR auto-launch reported: "
            << (actualValue ? "Enabled" : "Disabled")
            << '\n';

        vr::VR_Shutdown();

        return actualValue == enabled ? 0 : 1;
    }

    enum class MotionSmoothingState
    {
        Unknown,
        Disabled,
        Enabled
    };

    MotionSmoothingState readMotionSmoothing(
        vr::IVRSettings* settings)
    {
        if (settings == nullptr)
        {
            return MotionSmoothingState::Unknown;
        }

        vr::EVRSettingsError error =
            vr::VRSettingsError_None;

        const bool enabled =
            settings->GetBool(
                "steamvr",
                "motionSmoothing",
                &error);

        if (error != vr::VRSettingsError_None)
        {
            return MotionSmoothingState::Unknown;
        }

        return enabled
            ? MotionSmoothingState::Enabled
            : MotionSmoothingState::Disabled;
    }

    // ============================================================
    // Change SteamVR Motion Smoothing
    // ============================================================

    bool setMotionSmoothing(
        vr::IVRSettings* settings,
        bool enabled,
        std::string& message)
    {
        if (settings == nullptr)
        {
            message =
                "SteamVR settings are unavailable.";

            return false;
        }

        vr::EVRSettingsError error =
            vr::VRSettingsError_None;

        settings->SetBool(
            "steamvr",
            "motionSmoothing",
            enabled,
            &error);

        if (error != vr::VRSettingsError_None)
        {
            message =
                "Could not change Motion Smoothing.";

            return false;
        }

        const auto actualState =
            readMotionSmoothing(settings);

        const bool verified =
            enabled
                ? actualState == MotionSmoothingState::Enabled
                : actualState == MotionSmoothingState::Disabled;

        if (!verified)
        {
            message =
                "Motion Smoothing change could not be verified.";

            return false;
        }

        message =
            enabled
                ? "Motion Smoothing enabled successfully."
                : "Motion Smoothing disabled successfully.";

        return true;
    }

    bool disableLegacyVrpcAutoLaunch(
        vr::IVRApplications* applications)
    {
        if (applications == nullptr)
        {
            return false;
        }

        // Known VRPC application registrations.
        constexpr const char* applicationKeys[] =
        {
            "steam.overlay.3243840",
            "com.vrpc.performancecontroller",
            "com.vrpc.performancecontroller.beta"
        };

        bool allSuccessful = true;

        for (const char* applicationKey : applicationKeys)
        {
            // Skip applications that aren't registered.
            if (!applications->IsApplicationInstalled(
                    applicationKey))
            {
                continue;
            }

            // Already disabled.
            if (!applications->GetApplicationAutoLaunch(
                    applicationKey))
            {
                continue;
            }

            std::cout
                << "[VRPC Migration] Disabling auto-launch: "
                << applicationKey
                << '\n';

            const auto error =
                applications->SetApplicationAutoLaunch(
                    applicationKey,
                    false);

            if (error != vr::VRApplicationError_None)
            {
                std::cerr
                    << "[VRPC Migration] Failed: "
                    << applicationKey
                    << " ("
                    << applications
                        ->GetApplicationsErrorNameFromEnum(error)
                    << ")\n";

                allSuccessful = false;
                continue;
            }

            // Verify SteamVR accepted the change.
            if (applications->GetApplicationAutoLaunch(
                    applicationKey))
            {
                std::cerr
                    << "[VRPC Migration] Auto-launch remains enabled: "
                    << applicationKey
                    << '\n';

                allSuccessful = false;
                continue;
            }

            std::cout
                << "[VRPC Migration] Auto-launch disabled: "
                << applicationKey
                << '\n';
        }

        return allSuccessful;
    }

    void runLegacyAutoLaunchMigration(
        vr::IVRApplications* applications,
        const std::filesystem::path& runtimeDirectory)
    {
        if (applications == nullptr)
        {
            std::cerr
                << "[VRPC Migration] SteamVR applications "
                << "interface unavailable.\n";

            return;
        }

        const auto markerPath =
            runtimeDirectory /
            "legacy_autolaunch_cleanup_v1.done";

        // Migration already completed.
        std::error_code fileError;

        const bool alreadyCompleted =
            std::filesystem::exists(
                markerPath,
                fileError);

        if (fileError)
        {
            std::cerr
                << "[VRPC Migration] Could not check marker: "
                << fileError.message()
                << '\n';

            return;
        }

        if (alreadyCompleted)
        {
            std::cout
                << "[VRPC Migration] Cleanup already completed.\n";

            return;
        }

        std::cout
            << "[VRPC Migration] Running first-startup cleanup.\n";

        // Disable known legacy registrations.
        const bool success =
            disableLegacyVrpcAutoLaunch(
                applications);

        if (!success)
        {
            std::cerr
                << "[VRPC Migration] Cleanup incomplete. "
                << "Will retry on next startup.\n";

            return;
        }

        // Record successful completion.
        std::ofstream marker(markerPath);

        if (!marker)
        {
            std::cerr
                << "[VRPC Migration] Could not create "
                << "completion marker.\n";

            return;
        }

        marker
            << "Legacy auto-launch cleanup completed.\n";

        marker.flush();

        if (!marker.good())
        {
            std::cerr
                << "[VRPC Migration] Could not write "
                << "completion marker.\n";

            return;
        }

        std::cout
            << "[VRPC Migration] Cleanup completed successfully.\n";
    }

    // ============================================================
    // Resolution-aware VRAM calibration
    // ============================================================

    // Estimated VRAM used per million pixels, per eye.
    constexpr double vramGiBPerMegapixel = 0.188;

    // Minimum increase required after VRAM clamping.
    constexpr std::uint32_t vramMinimumIncreaseHeight = 50;

    // Consider the current resolution near the VRAM limit
    // when it is within this many pixels vertically.
    constexpr std::uint32_t vramNearMaximumHeight = 50;

    constexpr double pixelsPerMegapixel = 1'000'000.0;

    struct ResolutionVramBudget
    {
        bool valid = false;

        double currentPixels = 0.0;

        double baselineGiB = 0.0;

        double safetyReserveGiB = 0.0;

        double maximumPixels = 0.0;

        double maximumResolutionGiB = 0.0;
    };

    double calculatePerEyePixels(
        double width,
        double height)
    {
        if (
            !std::isfinite(width) ||
            !std::isfinite(height) ||
            width <= 0.0 ||
            height <= 0.0)
        {
            return 0.0;
        }

        return width * height;
    }

    ResolutionVramBudget calculateResolutionVramBudget(
        double currentWidth,
        double currentHeight,
        double usedGiB,
        double totalGiB,
        double safetyReservePercent)
    {
        ResolutionVramBudget result;

        if (
            !std::isfinite(usedGiB) ||
            !std::isfinite(totalGiB) ||
            usedGiB < 0.0 ||
            totalGiB <= 0.0 ||
            usedGiB > totalGiB)
        {
            return result;
        }

        const double currentPixels =
            calculatePerEyePixels(
                currentWidth,
                currentHeight);

        if (currentPixels <= 0.0)
        {
            return result;
        }

        const double currentMegapixels =
            currentPixels / pixelsPerMegapixel;

        const double estimatedResolutionGiB =
            currentMegapixels * vramGiBPerMegapixel;

        const double baselineGiB =
            std::max(
                0.0,
                usedGiB - estimatedResolutionGiB);

        // ============================================================
        // Reserve a percentage of resolution-available VRAM
        // ============================================================

        // Estimate the memory remaining after baseline usage.
        const double resolutionAvailableGiB =
            std::max(
                0.0,
                totalGiB - baselineGiB);

        // Reserve a percentage of that remaining memory,
        // rather than a percentage of total GPU VRAM.
        const double safetyReserveGiB =
            resolutionAvailableGiB *
            (safetyReservePercent / 100.0);

        // Calculate the usable resolution memory budget.
        const double availableGiB =
            std::max(
                0.0,
                resolutionAvailableGiB - safetyReserveGiB);

        const double maximumPixels =
            (availableGiB / vramGiBPerMegapixel) *
            pixelsPerMegapixel;

        result.valid = true;

        result.currentPixels = currentPixels;

        result.baselineGiB = baselineGiB;

        result.safetyReserveGiB = safetyReserveGiB;

        result.maximumPixels = maximumPixels;

        result.maximumResolutionGiB = availableGiB;

        return result;
    }

    double calculatePixelsForScale(
        std::uint32_t baseWidth,
        std::uint32_t baseHeight,
        double scale)
    {
        if (
            baseWidth == 0 ||
            baseHeight == 0 ||
            !std::isfinite(scale) ||
            scale <= 0.0)
        {
            return 0.0;
        }

        const auto width =
            vrpc::core::calculateScaledDimension(
                baseWidth,
                scale);

        const auto height =
            vrpc::core::calculateScaledDimension(
                baseHeight,
                scale);

        return calculatePerEyePixels(
            width,
            height);
    }

    struct VramResolutionLimit
    {
        std::uint32_t width = 0;
        std::uint32_t height = 0;
    };

    VramResolutionLimit calculateVramResolutionLimit(
        double maximumPixels,
        std::uint32_t baseWidth,
        std::uint32_t baseHeight)
    {
        VramResolutionLimit result;

        if (
            !std::isfinite(maximumPixels) ||
            maximumPixels <= 0.0 ||
            baseWidth == 0 ||
            baseHeight == 0)
        {
            return result;
        }

        const double basePixels =
            static_cast<double>(baseWidth) *
            static_cast<double>(baseHeight);

        const double dimensionMultiplier =
            std::sqrt(maximumPixels / basePixels);

        if (
            !std::isfinite(dimensionMultiplier) ||
            dimensionMultiplier <= 0.0)
        {
            return result;
        }

        const double width =
            static_cast<double>(baseWidth) *
            dimensionMultiplier;

        const double height =
            static_cast<double>(baseHeight) *
            dimensionMultiplier;

        if (
            width < 1.0 ||
            height < 1.0 ||
            width >
                std::numeric_limits<std::uint32_t>::max() ||
            height >
                std::numeric_limits<std::uint32_t>::max())
        {
            return result;
        }

        result.width =
            static_cast<std::uint32_t>(
                std::floor(width));

        result.height =
            static_cast<std::uint32_t>(
                std::floor(height));

        return result;
    }

    bool resolutionFitsVram(
        double proposedPixels,
        const ResolutionVramBudget& budget)
    {
        return
            budget.valid &&
            proposedPixels > 0.0 &&
            proposedPixels <= budget.maximumPixels;
    }

    double clampScaleToVramBudget(
        double requestedScale,
        double minimumScale,
        double maximumScale,
        std::uint32_t baseWidth,
        std::uint32_t baseHeight,
        const ResolutionVramBudget& budget)
    {
        if (
            !budget.valid ||
            baseWidth == 0 ||
            baseHeight == 0 ||
            !std::isfinite(requestedScale) ||
            minimumScale <= 0.0 ||
            maximumScale < minimumScale)
        {
            return minimumScale;
        }

        double low = minimumScale;

        double high =
            std::clamp(
                requestedScale,
                minimumScale,
                maximumScale);

        // Even the minimum resolution cannot fit.
        if (
            calculatePixelsForScale(
                baseWidth,
                baseHeight,
                low) > budget.maximumPixels)
        {
            return minimumScale;
        }

        // Requested resolution already fits.
        if (
            calculatePixelsForScale(
                baseWidth,
                baseHeight,
                high) <= budget.maximumPixels)
        {
            return high;
        }

        // Find the highest scale within the memory budget.
        for (int i = 0; i < 40; ++i)
        {
            const double middle =
                low + (high - low) * 0.5;

            const double pixels =
                calculatePixelsForScale(
                    baseWidth,
                    baseHeight,
                    middle);

            if (pixels <= budget.maximumPixels)
            {
                low = middle;
            }
            else
            {
                high = middle;
            }
        }

        return low;
    }

    // ============================================================
    // VRAM-aware resolution decreases
    // ============================================================

    struct VramDecreaseResult
    {
        bool valid = false;
        bool clamped = false;

        // True when normal VRAM overlap planning failed
        // and the preset minimum was selected instead.
        bool forcedMinimum = false;

        double destinationScale = 0.0;
    };

    VramDecreaseResult planVramDecrease(
        double currentScale,
        double requestedScale,
        double minimumScale,
        std::uint32_t baseWidth,
        std::uint32_t baseHeight,
        const ResolutionVramBudget& budget)
    {
        VramDecreaseResult result;

        if (
            !budget.valid ||
            baseWidth == 0 ||
            baseHeight == 0 ||
            !std::isfinite(currentScale) ||
            !std::isfinite(requestedScale) ||
            currentScale <= 0.0 ||
            requestedScale <= 0.0 ||
            requestedScale >= currentScale)
        {
            return result;
        }

        const double currentPixels =
            calculatePixelsForScale(
                baseWidth,
                baseHeight,
                currentScale);

        const double requestedPixels =
            calculatePixelsForScale(
                baseWidth,
                baseHeight,
                requestedScale);

        // ============================================================
        // Minimum resolution fallback
        // ============================================================

        // The minimum resolution must be below the current one.
        const double minimumPixels =
            calculatePixelsForScale(
                baseWidth,
                baseHeight,
                minimumScale);

        const bool minimumIndividuallyFits =
            minimumScale > 0.0 &&
            minimumScale < currentScale &&
            minimumPixels > 0.0 &&
            minimumPixels <= budget.maximumPixels;

        // Use this only when normal overlap planning fails.
        // The temporary overlap may still exceed the VRAM budget.
        const auto useMinimumFallback = [&]()
        {
            if (!minimumIndividuallyFits)
            {
                return;
            }

            result.valid = true;
            result.clamped = true;
            result.forcedMinimum = true;
            result.destinationScale = minimumScale;
        };

        if (
            currentPixels <= 0.0 ||
            requestedPixels <= 0.0)
        {
            return result;
        }

        // The requested decrease already fits.
        if (
            currentPixels + requestedPixels <=
            budget.maximumPixels)
        {
            result.valid = true;
            result.destinationScale = requestedScale;

            return result;
        }

        // Calculate how many pixels can coexist
        // with the current resolution.
        const double availablePixels =
            budget.maximumPixels - currentPixels;

        if (availablePixels <= 0.0)
        {
            // No overlap capacity remains.
            // Attempt the preset minimum instead.
            useMinimumFallback();

            return result;
        }

        ResolutionVramBudget decreaseBudget = budget;

        decreaseBudget.maximumPixels =
            availablePixels;

        // Find the highest permitted destination
        // that does not exceed the original request.
        const double safeScale =
            clampScaleToVramBudget(
                requestedScale,
                minimumScale,
                currentScale,
                baseWidth,
                baseHeight,
                decreaseBudget);

        const double safePixels =
            calculatePixelsForScale(
                baseWidth,
                baseHeight,
                safeScale);

        // ============================================================
        // Verify the final destination
        // ============================================================

        if (
            safeScale >= currentScale ||
            safePixels <= 0.0 ||
            currentPixels + safePixels >
                budget.maximumPixels)
        {
            // No valid overlapping destination exists.
            // Attempt the minimum-resolution fallback.
            useMinimumFallback();

            return result;
        }

        result.valid = true;
        result.clamped = true;
        result.destinationScale = safeScale;

        return result;
    }

    struct VramTransitionPlan
    {
        bool valid = false;

        bool requiresIntermediate = false;

        double destinationScale = 0.0;

        double intermediateScale = 0.0;
    };

    VramTransitionPlan planVramTransition(
        double currentScale,
        double proposedScale,
        double minimumScale,
        double maximumScale,
        std::uint32_t baseWidth,
        std::uint32_t baseHeight,
        const ResolutionVramBudget& budget,
        std::uint32_t transitionMinimumHeight)
    {
        VramTransitionPlan plan;

        if (
            !budget.valid ||
            baseWidth == 0 ||
            baseHeight == 0 ||
            currentScale <= 0.0 ||
            proposedScale <= currentScale)
        {
            return plan;
        }

        double destinationScale =
            clampScaleToVramBudget(
                proposedScale,
                minimumScale,
                maximumScale,
                baseWidth,
                baseHeight,
                budget);

        // ============================================================
        // Ensure the destination leaves room for a temporary
        // transition resolution when staging is required.
        // ============================================================

        const double transitionMinimumScale =
            vrpc::core::calculateScaleForHeight(
                baseHeight,
                transitionMinimumHeight,
                0.01,
                100.0);

        const double transitionMinimumPixels =
            calculatePixelsForScale(
                baseWidth,
                baseHeight,
                transitionMinimumScale);

        const double currentPixelsForPlanning =
            calculatePixelsForScale(
                baseWidth,
                baseHeight,
                currentScale);

        const double destinationPixelsForPlanning =
            calculatePixelsForScale(
                baseWidth,
                baseHeight,
                destinationScale);

        if (
            transitionMinimumPixels > 0.0 &&
            currentPixelsForPlanning + destinationPixelsForPlanning >
                budget.maximumPixels)
        {
            // Both the current-to-intermediate and
            // intermediate-to-destination transitions
            // must fit within the pixel budget.
            const double maximumStagedDestinationPixels =
                budget.maximumPixels -
                transitionMinimumPixels;

            if (
                currentPixelsForPlanning + transitionMinimumPixels >
                    budget.maximumPixels ||
                maximumStagedDestinationPixels <= 0.0)
            {
                return plan;
            }

            ResolutionVramBudget stagedBudget = budget;

            stagedBudget.maximumPixels =
                maximumStagedDestinationPixels;

            destinationScale =
                clampScaleToVramBudget(
                    destinationScale,
                    minimumScale,
                    maximumScale,
                    baseWidth,
                    baseHeight,
                    stagedBudget);
        }

        // ============================================================
        // Validate the VRAM-clamped destination
        // ============================================================

        if (
            !std::isfinite(destinationScale) ||
            destinationScale <= currentScale)
        {
            return plan;
        }

        const auto currentHeight =
            vrpc::core::calculateScaledDimension(
                baseHeight,
                currentScale);

        const auto destinationHeight =
            vrpc::core::calculateScaledDimension(
                baseHeight,
                destinationScale);

        // Reject increases that are too small to matter.
        if (
            destinationHeight <= currentHeight ||
            destinationHeight - currentHeight <
                vramMinimumIncreaseHeight)
        {
            return plan;
        }

        // ============================================================
        // Avoid repeated increases near the VRAM ceiling
        // ============================================================

        const double maximumVramScale =
            clampScaleToVramBudget(
                maximumScale,
                minimumScale,
                maximumScale,
                baseWidth,
                baseHeight,
                budget);

        const auto maximumVramHeight =
            vrpc::core::calculateScaledDimension(
                baseHeight,
                maximumVramScale);

        const bool nearVramMaximum =
            maximumVramHeight <= currentHeight ||
            maximumVramHeight - currentHeight <=
                vramNearMaximumHeight;

        if (nearVramMaximum)
        {
            return plan;
        }

        const double currentPixels =
            calculatePixelsForScale(
                baseWidth,
                baseHeight,
                currentScale);

        const double destinationPixels =
            calculatePixelsForScale(
                baseWidth,
                baseHeight,
                destinationScale);

        // Reject destinations that cannot fit the VRAM budget.
        if (
            destinationPixels <= 0.0 ||
            destinationPixels > budget.maximumPixels)
        {
            return plan;
        }

        plan.valid = true;

        plan.destinationScale = destinationScale;

        // Direct transition fits.
        if (
            currentPixels + destinationPixels <=
            budget.maximumPixels)
        {
            return plan;
        }

        // Maximum pixels permitted at the intermediate step.
        const double intermediatePixelLimit =
            std::min(
                budget.maximumPixels - currentPixels,
                budget.maximumPixels - destinationPixels);

        // ============================================================
        // Separate minimum for temporary VRAM transitions
        // ============================================================

        const double minimumPixels =
            calculatePixelsForScale(
                baseWidth,
                baseHeight,
                transitionMinimumScale);

        // A staged transition is impossible under the
        // current overlap model if even the temporary
        // minimum cannot fit alongside both resolutions.
        if (
            minimumPixels <= 0.0 ||
            intermediatePixelLimit < minimumPixels)
        {
            plan.valid = false;
            return plan;
        }

        if (intermediatePixelLimit < minimumPixels)
        {
            plan.valid = false;
            return plan;
        }

        ResolutionVramBudget intermediateBudget = budget;

        intermediateBudget.maximumPixels =
            intermediatePixelLimit;

        // Use the separate transition minimum rather
        // than the preset's normal minimum.
        const double intermediateScale =
            clampScaleToVramBudget(
                currentScale,
                transitionMinimumScale,
                currentScale,
                baseWidth,
                baseHeight,
                intermediateBudget);

        // Verify the calculated intermediate resolution.
        const double intermediatePixels =
            calculatePixelsForScale(
                baseWidth,
                baseHeight,
                intermediateScale);

        if (
            intermediatePixels <= 0.0 ||
            currentPixels + intermediatePixels >
                budget.maximumPixels ||
            destinationPixels + intermediatePixels >
                budget.maximumPixels)
        {
            plan.valid = false;
            return plan;
        }

        plan.requiresIntermediate = true;
        plan.intermediateScale = intermediateScale;

        return plan;

        plan.requiresIntermediate = true;

        plan.intermediateScale = intermediateScale;

        return plan;
    }
    
    // ============================================================
    // GPU-dependent default VRAM settings
    // ============================================================

    struct DefaultVramSettings
    {
        double safetyReservePercent = 8.0;

        std::uint32_t transitionMinimumHeight = 1400;
    };

    DefaultVramSettings calculateDefaultVramSettings(
        double totalVramGiB)
    {
        // Fallback when GPU memory is unavailable.
        if (
            !std::isfinite(totalVramGiB) ||
            totalVramGiB <= 0.0)
        {
            return {8.0, 1400};
        }

        if (totalVramGiB < 5.0)
            return {20.0, 800};

        if (totalVramGiB < 7.0)
            return {20.0, 800};

        if (totalVramGiB < 9.0)
            return {20.0, 1000};

        if (totalVramGiB < 11.0)
            return {20.0, 1200};

        if (totalVramGiB < 14.0)
            return {20.0, 1400};

        if (totalVramGiB < 18.0)
            return {24.0, 1600};

        if (totalVramGiB < 22.0)
            return {28.0, 1800};

        if (totalVramGiB < 28.0)
            return {32.0, 1800};

        if (totalVramGiB < 36.0)
            return {36.0, 1800};

        return {40.0, 1800};
    }

    struct ControllerRuntimeSettings
    {
        // Optional user overrides.
        // No value means use GPU-dependent defaults.
        std::optional<double> vramSafetyReserveOverride;

        std::optional<std::uint32_t>
            vramTransitionMinimumOverride;

        // Null means use the GPU-dependent default.
        std::optional<bool> resolutionBoundaryOverride;

        bool aggressiveModeEnabled = false;
    };

    // ============================================================
    // GPU-dependent Resolution Boundary default
    // ============================================================

    bool resolveResolutionBoundaryEnabled(
        const ControllerRuntimeSettings& settings,
        double totalVramGiB)
    {
        // Explicit user preferences take priority.
        if (settings.resolutionBoundaryOverride.has_value())
        {
            return *settings.resolutionBoundaryOverride;
        }

        // Enable automatically on GPUs with 6 GiB or less.
        return
            std::isfinite(totalVramGiB) &&
            totalVramGiB > 0.0 &&
            totalVramGiB <= 6.0;
    }

    struct EffectiveVramSettings
    {
        double safetyReservePercent = 8.0;

        std::uint32_t transitionMinimumHeight = 1400;
    };

    EffectiveVramSettings resolveVramSettings(
        const ControllerRuntimeSettings& settings,
        double totalVramGiB)
    {
        const auto defaults =
            calculateDefaultVramSettings(
                totalVramGiB);

        EffectiveVramSettings result;

        result.safetyReservePercent =
            settings.vramSafetyReserveOverride.value_or(
                defaults.safetyReservePercent);

        result.transitionMinimumHeight =
            settings.vramTransitionMinimumOverride.value_or(
                defaults.transitionMinimumHeight);

        return result;
    }

    ControllerRuntimeSettings readControllerRuntimeSettings(
        const std::filesystem::path& path)
    {
        ControllerRuntimeSettings settings;

        std::ifstream file(path);

        if (!file)
        {
            return settings;
        }

        try
        {
            const auto document =
                nlohmann::json::parse(file);

            // ============================================================
            // Optional VRAM setting overrides
            // ============================================================

            // VRAM headroom override.
            if (
                document.contains("vramSafetyReservePercent") &&
                !document["vramSafetyReservePercent"].is_null())
            {
                const auto& value =
                    document["vramSafetyReservePercent"];

                if (value.is_number())
                {
                    const double reserve =
                        value.get<double>();

                    if (std::isfinite(reserve))
                    {
                        settings.vramSafetyReserveOverride =
                            std::clamp(
                                reserve,
                                0.0,
                                50.0);
                    }
                }
            }

            // Temporary resolution override.
            if (
                document.contains("vramTransitionMinimumHeight") &&
                !document["vramTransitionMinimumHeight"].is_null())
            {
                const auto& value =
                    document["vramTransitionMinimumHeight"];

                if (value.is_number_integer())
                {
                    const auto height =
                        value.get<std::int64_t>();

                    settings.vramTransitionMinimumOverride =
                        static_cast<std::uint32_t>(
                            std::clamp<std::int64_t>(
                                height,
                                512,
                                4000));
                }
            }

            // ============================================================
            // Optional Resolution Boundary override
            // ============================================================

            if (
                document.contains("resolutionBoundaryEnabled") &&
                document["resolutionBoundaryEnabled"].is_boolean())
            {
                settings.resolutionBoundaryOverride =
                    document["resolutionBoundaryEnabled"].get<bool>();
            }

            settings.aggressiveModeEnabled =
                document.value(
                    "aggressiveModeEnabled",
                    false);
        }
        catch (const std::exception& exception)
        {
            std::cerr
                << "[VRPC Settings] Could not read settings: "
                << exception.what()
                << '\n';
        }

        return settings;
    }

    // ============================================================
    // Run one connected SteamVR controller session
    // ============================================================

    SteamVrSessionResult runConnectedSession(
        vrpc::OpenVrSession& session,
        const ProgramOptions& options,
        const std::filesystem::path& telemetryPath,
        const std::filesystem::path& commandPath,
        const std::filesystem::path& presetPath,
        const std::filesystem::path& controllerSettingsPath,
        const std::filesystem::path& runtimeDirectory,
        const std::string& platformName)
    {
        // ========================================================
        // Load settings for this SteamVR session
        // ========================================================

        auto runtimeSettings =
            readControllerRuntimeSettings(
                controllerSettingsPath);

        auto preset =
            vrpc::core::readPreset(
                presetPath);

        constexpr const char*
            vrpcApplicationKey =
                "com.vrpc.performancecontroller.beta";

        // ============================================================
        // One-time legacy auto-launch migration
        // ============================================================

        runLegacyAutoLaunchMigration(
            session.applications(),
            runtimeDirectory);

        // ============================================================
        // Motion Smoothing detection
        // ============================================================

        // SteamVR is now connected, so its settings are available.
        MotionSmoothingState motionSmoothingState =
            readMotionSmoothing(session.settings());

        // Track when the setting was last checked.
        auto lastMotionSmoothingCheck =
            std::chrono::steady_clock::now();

        if (
            motionSmoothingState ==
                MotionSmoothingState::Enabled &&
            preset.kind ==
                vrpc::core::PerformancePresetKind::Ultra)
        {
            preset =
                vrpc::core::makePreset(
                    vrpc::core::PerformancePresetKind::High);
        }

        // ============================================================
        // Register VRPC with SteamVR
        // ============================================================

        const auto manifestPath =
            getExecutableDirectory() /
            "vrpc.vrmanifest";

        if (session.applications() != nullptr)
        {
            if (std::filesystem::exists(manifestPath))
            {
                auto* applications =
                    session.applications();

                // Register the VRPC application manifest.
                const auto manifestError =
                    applications->AddApplicationManifest(
                        manifestPath.string().c_str(),
                        false);

                std::cout
                    << "[VRPC Registration] Manifest: "
                    << manifestPath.string()
                    << '\n';

                std::cout
                    << "[VRPC Registration] Result: "
                    << applications
                        ->GetApplicationsErrorNameFromEnum(
                            manifestError)
                    << '\n';

                if (applications != nullptr)
                {
                    const bool registered =
                        applications->IsApplicationInstalled(
                            vrpcApplicationKey);

                    std::cout
                        << "[VRPC Registration] Requested key: "
                        << vrpcApplicationKey
                        << '\n';

                    std::cout
                        << "[VRPC Registration] Installed: "
                        << (registered ? "Yes" : "No")
                        << '\n';
                }

                if (
                    manifestError ==
                        vr::VRApplicationError_None)
                {
                    std::cout
                        << "VRPC application manifest registered.\n";
                }
                else
                {
                    const char* errorName =
                        session.applications()
                            ->GetApplicationsErrorNameFromEnum(
                                manifestError);

                    std::cerr
                        << "Could not register VRPC manifest: "
                        << (errorName != nullptr
                            ? errorName
                            : "Unknown error")
                        << '\n';
                }
            }
            else
            {
                std::cerr
                    << "VRPC application manifest not found: "
                    << manifestPath.string()
                    << '\n';
            }
        }

        const bool vrpcApplicationInstalled =
            session.applications() != nullptr &&
            session.applications()
                ->IsApplicationInstalled(
                    vrpcApplicationKey);

        std::cout
            << "[SteamVR AutoLaunch] "
            << "Application registered: "
            << (vrpcApplicationInstalled ? "Yes" : "No")
            << '\n';

        bool startWithSteamVr =
            vrpcApplicationInstalled &&
            session.applications()
                ->GetApplicationAutoLaunch(
                    vrpcApplicationKey);

        std::cout
            << "[SteamVR AutoLaunch] "
            << "Currently enabled: "
            << (startWithSteamVr ? "Yes" : "No")
            << '\n';

        /*
            OpenVR is now connected and remains connected for the
            lifetime of this session.
        */
        vrpc::OpenVrTimingReader timingReader(
            session.compositor());

        vrpc::ResolutionBackend resolutionBackend(
            session.settings(),
            options.applyResolution);

        std::string resolutionMessage;

        if (
            !resolutionBackend.initialize(
                resolutionMessage)
        )
        {
            std::cerr
                << resolutionMessage
                << '\n';

            return SteamVrSessionResult::InitializationFailed;
        }

        std::cout
            << resolutionMessage
            << '\n'
            << "Original scale: "
            << resolutionBackend.originalScale() *
                100.0
            << "%\n";

        vrpc::RollingAverage totalGpu(
            45);

        vrpc::RollingAverage sceneGpu(
            90);

        vrpc::RollingAverage appCpu(
            90);

        // Application frame interval measurements.
        vrpc::RollingAverage appFrameInterval(90);

        // Short timing windows for emergency overload detection.
        vrpc::RollingAverage fastTotalGpu(12);
        vrpc::RollingAverage fastSceneGpu(12);

        bool sceneGpuPreferred =
            false;

        int sceneGpuDiscrepancySamples =
            0;

        int sceneGpuRecoverySamples =
            0;

        std::uint32_t previousFrameIndex =
            0;

        // Compositor timing diagnostics.
        std::uint64_t timingReadCount = 0;
        std::uint64_t freshFrameCount = 0;
        std::uint64_t duplicateFrameCount = 0;
        std::uint64_t unavailableFrameCount = 0;

        auto lastTimingDiagnostic =
            std::chrono::steady_clock::now();


        auto lastFreshFrameAt =
            std::chrono::steady_clock::now();

        bool idleTimingReset = false;

        std::uint32_t recommendedWidth =
            0;

        std::uint32_t recommendedHeight =
            0;

        session.system()
            ->GetRecommendedRenderTargetSize(
                &recommendedWidth,
                &recommendedHeight);

        vrpc::ResolutionReader resolutionReader(
            session.settings(),
            recommendedWidth,
            recommendedHeight);

        vr::ETrackedPropertyError refreshRateError =
            vr::TrackedProp_Success;

        const float reportedRefreshRate =
            session.system()
                ->GetFloatTrackedDeviceProperty(
                    vr::k_unTrackedDeviceIndex_Hmd,
                    vr::Prop_DisplayFrequency_Float,
                    &refreshRateError);

        const double refreshRateHz =
            refreshRateError ==
                vr::TrackedProp_Success &&
            std::isfinite(
                reportedRefreshRate) &&
            reportedRefreshRate > 0.0F
                ? static_cast<double>(
                    reportedRefreshRate)
                : 0.0;

        vrpc::core::ControllerConfiguration
            controllerConfiguration;

        const std::uint32_t baseRenderHeight =
            resolutionReader.baseHeight();

        configureControllerForPreset(
            controllerConfiguration,
            preset,
            refreshRateHz,
            baseRenderHeight,
            motionSmoothingState ==
                MotionSmoothingState::Enabled);

        vrpc::core::ControllerState
            automaticControllerState;

        vrpc::core::ResolutionExperiment
            resolutionExperiment;

        // Emergency GPU overload state.
        auto emergencyOverloadStartedAt =
            std::chrono::steady_clock::time_point::min();

        constexpr auto emergencyConfirmationDuration =
            std::chrono::milliseconds(400);

        constexpr double emergencyGpuBudgetMultiplier =
            1.20;

        // Prevent repeatedly applying emergency decreases
        // before SteamVR has settled.
        auto lastEmergencyDecreaseAt =
            std::chrono::steady_clock::time_point::min();

        constexpr auto emergencyDecreaseCooldown =
            std::chrono::milliseconds(250);

        vrpc::core::AdaptivePrediction adaptivePrediction;

        double previousStableGpuMs = 0.0;
        double previousStableScale = 0.0;

        int sceneChangeSamples = 0;

        bool previousTimingSourceWasScene = false;

        bool experimentUsedSceneGpu = false;

        std::uint32_t experimentSceneProcessId = 0;

        bool experimentInterrupted = false;
        bool experimentSceneChanged = false;

        double pendingPredictedGpuMs = 0.0;

        bool pendingPredictionValid = false;

        auto lastPassivePredictionCheck =
            std::chrono::steady_clock::time_point::min();

        std::uint32_t previousSceneProcessId = 0;

        auto experimentCompletedAt =
            std::chrono::steady_clock::
                time_point::min();

        constexpr auto experimentResultDisplayDuration =
            std::chrono::milliseconds(150);

        auto lastTelemetryWrite =
            std::chrono::steady_clock::time_point::min();

        // Track complete performance telemetry separately
        // from idle telemetry.
        auto lastFullTelemetryWrite =
            std::chrono::steady_clock::time_point::min();

        // Preserve the most recent complete telemetry snapshot.
        vrpc::ControllerTelemetry cachedTelemetry;

        auto lastSettingsRead =
            std::chrono::steady_clock::time_point::min();

        auto lastCpuDiagnostic =
            std::chrono::steady_clock::time_point::min();

        bool hasCachedTelemetry = false;

        std::uint64_t totalDroppedFrames =
            0;

        std::uint64_t totalMisPresentedFrames =
            0;

        bool testApplied =
            false;

        bool controllerPaused =
            false;

        std::string lastCommandStatus =
            "No command received.";

        std::string lastCommandRequestId;

        auto lastCommandCheck =
            std::chrono::steady_clock::
                time_point::min();

        double expectedSteamVrScale =
            resolutionBackend.currentScale();

        auto lastVrpcScaleWrite =
            std::chrono::steady_clock::
                time_point::min();

        constexpr auto ownWriteGracePeriod =
            std::chrono::seconds(2);

        constexpr int externalScaleConfirmationsRequired =
            2;

        int externalScaleMismatchCount =
            0;

        bool externalScaleChangeDetected =
            false;

        std::string externalScaleStatus =
            "No external scale change detected.";

        std::filesystem::file_time_type
            lastPresetWriteTime =
                std::filesystem::file_time_type::min();

        {
            std::error_code presetTimeError;

            const auto writeTime =
                std::filesystem::last_write_time(
                    presetPath,
                    presetTimeError);

            if (!presetTimeError)
            {
                lastPresetWriteTime =
                    writeTime;
            }
        }

        auto lastPresetCheck =
            std::chrono::steady_clock::
                time_point::min();

        constexpr auto presetCheckInterval =
            std::chrono::milliseconds(500);

        std::string presetStatus =
            "Preset loaded at controller startup.";

        // Remember preset changes until the next
        // normal performance-processing cycle.
        bool presetReloadPending = false;

        vrpc::core::DashboardModeState
            dashboardMode;

        constexpr auto dashboardRecoveryDuration =
            std::chrono::milliseconds(250);

        vrpc::core::CpuModeState
            cpuMode;

        // ============================================================
        // Smoothed CPU Bottleneck GPU budget
        // ============================================================

        // Persistent effective budget while CPU Bottleneck is active.
        double smoothedCpuBudgetMs = 0.0;

        // Track whether the budget has been initialized.
        bool cpuBudgetInitialized = false;

        // Increase relatively quickly when CPU frame time rises.
        constexpr double cpuBudgetIncreaseRate = 0.15;

        // Decrease slowly to avoid reacting to brief CPU timing dips.
        constexpr double cpuBudgetDecreaseRate = 0.02;

        // Track how long CPU Bottleneck mode has been active.
        auto cpuBottleneckModeStartedAt =
            std::chrono::steady_clock::time_point::min();

        // Prevent repeatedly clearing the boundary
        // during the same CPU Bottleneck activation.
        bool cpuBottleneckBoundaryCleared = false;

        // Require sustained CPU Bottleneck mode before
        // allowing an immediate boundary reset.
        constexpr auto cpuBoundaryClearDuration =
            std::chrono::seconds(5);

        // CPU frame time must exceed GPU frame time by 20%.
        constexpr double cpuBoundaryClearRatio = 1.20;

        vrpc::core::VisualBalanceState
            visualBalanceMode;

        auto visualBalanceTargetOverloadStartedAt =
            std::chrono::steady_clock::time_point::min();

        constexpr auto visualBalanceTargetOverloadDuration =
            std::chrono::milliseconds(500);

        auto visualBalanceBoundaryStartedAt =
            std::chrono::steady_clock::time_point::min();

        vrpc::core::LoadingScreenState
            loadingMode;

        vrpc::core::LoadingScreenDetection
        loadingScreenDetection;

        // ============================================================
        // Loading Screen confirmation
        // ============================================================

        auto loadingCandidateStartedAt =
            std::chrono::steady_clock::time_point::min();

        constexpr auto loadingConfirmationDuration =
            std::chrono::seconds(1);

        bool loadingResolutionApplied = false;

        bool loadingRecoveryActive = false;

        auto loadingRecoveryEndsAt =
            std::chrono::steady_clock::time_point::min();

        constexpr auto loadingRecoveryDuration =
            std::chrono::milliseconds(500);

        vrpc::core::VramModeState
            vramMode;

        struct VramTransitionState
        {
            bool active = false;

            double destinationScale = 0.0;

            double intermediateScale = 0.0;

            std::chrono::steady_clock::time_point startedAt =
                std::chrono::steady_clock::time_point::min();
        };

        VramTransitionState vramTransition;

        ResolutionVramBudget stableVramBudget;

        auto lastVramDiagnostic =
            std::chrono::steady_clock::time_point::min();

        constexpr auto vramTransitionDelay =
            std::chrono::seconds(2);

        // ============================================================
        // Cancel an active VRAM transition
        // ============================================================

        auto cancelVramTransition = [&]()
        {
            vramTransition = VramTransitionState {};

            vramMode.active = false;
        };

        vrpc::GpuMemoryReader
            gpuMemoryReader;

        vrpc::GpuMemoryMetrics
            gpuMemoryMetrics;

        const auto initialMemory =
            gpuMemoryReader.read();

        // ============================================================
        // Initialize GPU-dependent VRAM defaults
        // ============================================================

        double detectedTotalVramGiB =
            initialMemory.available &&
            std::isfinite(initialMemory.totalGiB) &&
            initialMemory.totalGiB > 0.0
                ? initialMemory.totalGiB
                : 0.0;

        // Resolve the initial Resolution Boundary setting.
        bool effectiveResolutionBoundaryEnabled =
            resolveResolutionBoundaryEnabled(
                runtimeSettings,
                detectedTotalVramGiB);

        auto effectiveVramSettings =
            resolveVramSettings(
                runtimeSettings,
                detectedTotalVramGiB);

        std::cout
            << "[VRAM Defaults] Total VRAM: "
            << detectedTotalVramGiB
            << " GiB"
            << " | Headroom: "
            << effectiveVramSettings.safetyReservePercent
            << "%"
            << " | Temporary minimum: "
            << effectiveVramSettings.transitionMinimumHeight
            << "p\n";

        if (initialMemory.available)
        {
            std::cout
                << "GPU memory monitoring enabled.\n"
                << "Total GPU memory: "
                << initialMemory.totalGiB
                << " GiB\n";
        }
        else
        {
            std::cout
                << "GPU memory monitoring unavailable.\n";
        }

        auto lastGpuMemoryRead =
            std::chrono::steady_clock::
                time_point::min();

        constexpr auto gpuMemoryReadInterval =
            std::chrono::milliseconds(500);

        UnsafeResolutionState unsafeResolution;

        if (!effectiveResolutionBoundaryEnabled)
        {
            clearUnsafeResolutionBoundary(
                unsafeResolution);
        }

        // ============================================================
        // Process UI commands independently of compositor frames.
        // ============================================================

        auto processControllerCommands =
            [&](std::chrono::steady_clock::time_point now)
        {
            const bool commandCheckDue =
                lastCommandCheck ==
                    std::chrono::steady_clock::time_point::min() ||
                now - lastCommandCheck >=
                    std::chrono::milliseconds(100);

            if (!commandCheckDue)
            {
                return;
            }

            std::string commandError;

            const auto command =
                vrpc::readControllerCommand(
                    commandPath,
                    commandError);

            if (!commandError.empty())
            {
                lastCommandStatus =
                    commandError;
            }
            else
            {
                switch (command.kind)
                {
                    case vrpc::ControllerCommandKind::SetScale:
                    {
                        cancelVramTransition();

                        if (
                            !command.scalePercent
                                .has_value()
                        )
                        {
                            lastCommandStatus =
                                "Scale command did not contain a value.";

                            break;
                        }

                        const double requestedScale =
                            std::clamp(
                                *command.scalePercent /
                                    100.0,
                                controllerConfiguration.minimumScale,
                                controllerConfiguration.maximumScale);

                        std::string applyMessage;

                        if (
                            resolutionBackend.applyScale(
                                requestedScale,
                                applyMessage)
                        )
                        {
                            controllerPaused =
                                true;

                            expectedSteamVrScale =
                                requestedScale;

                            lastVrpcScaleWrite =
                                now;

                            externalScaleMismatchCount =
                                0;

                            externalScaleChangeDetected =
                                false;

                            resolutionExperiment =
                                vrpc::core::ResolutionExperiment {};

                            pendingPredictionValid = false;
                            pendingPredictedGpuMs = 0.0;

                            experimentInterrupted = true;

                            experimentCompletedAt =
                                std::chrono::steady_clock::
                                    time_point::min();

                            resetTimingState(
                                totalGpu,
                                sceneGpu,
                                appCpu,
                                sceneGpuPreferred,
                                sceneGpuDiscrepancySamples,
                                sceneGpuRecoverySamples,
                                automaticControllerState);
                        }

                        lastCommandStatus =
                            applyMessage;

                        lastCommandRequestId =
                            command.requestId;

                        break;
                    }

                    case vrpc::ControllerCommandKind::Restore:
                    {
                        cancelVramTransition();
                        
                        std::string restoreMessage;

                        const bool restored =
                            resolutionBackend.restore(
                                restoreMessage);

                        if (restored)
                        {
                            expectedSteamVrScale =
                                resolutionBackend.currentScale();

                            lastVrpcScaleWrite =
                                now;

                            externalScaleMismatchCount =
                                0;

                            externalScaleChangeDetected =
                                false;

                            controllerPaused =
                                true;

                            resolutionExperiment =
                                vrpc::core::ResolutionExperiment {};

                            pendingPredictionValid = false;
                            pendingPredictedGpuMs = 0.0;

                            experimentInterrupted = true;

                            experimentCompletedAt =
                                std::chrono::steady_clock::
                                    time_point::min();

                            resetTimingState(
                                totalGpu,
                                sceneGpu,
                                appCpu,
                                sceneGpuPreferred,
                                sceneGpuDiscrepancySamples,
                                sceneGpuRecoverySamples,
                                automaticControllerState);
                        }

                        lastCommandStatus =
                            restoreMessage;

                        lastCommandRequestId =
                            command.requestId;

                        break;
                    }

                    case vrpc::ControllerCommandKind::Pause:
                    {
                        controllerPaused =
                            true;

                        lastCommandStatus =
                            "Automatic control paused.";

                        lastCommandRequestId =
                            command.requestId;

                        cancelVramTransition();

                        break;
                    }

                    case vrpc::ControllerCommandKind::Resume:
                    {
                        controllerPaused =
                            false;

                        externalScaleChangeDetected =
                            false;

                        externalScaleStatus =
                            "External scale change acknowledged.";

                        expectedSteamVrScale =
                            resolutionBackend.currentScale();

                        lastVrpcScaleWrite =
                            std::chrono::steady_clock::
                                time_point::min();

                        externalScaleMismatchCount =
                            0;

                        resolutionExperiment =
                            vrpc::core::ResolutionExperiment {};

                        experimentCompletedAt =
                            std::chrono::steady_clock::
                                time_point::min();

                        totalGpu.clear();
                        sceneGpu.clear();
                        appCpu.clear();

                        resetGpuTimingSelection(
                            sceneGpuPreferred,
                            sceneGpuDiscrepancySamples,
                            sceneGpuRecoverySamples);

                        vrpc::core::resetController(
                            automaticControllerState);

                        lastCommandStatus =
                            "Automatic control resumed.";

                        lastCommandRequestId =
                            command.requestId;

                        break;
                    }

                    case vrpc::ControllerCommandKind::Stop:
                    {
                        lastCommandStatus =
                            "Controller stop requested.";

                        lastCommandRequestId =
                            command.requestId;

                        keepRunning =
                            false;

                        break;
                    }

                    case vrpc::ControllerCommandKind::SetAutoLaunch:
                    {
                        if (
                            !command.enabled.has_value() ||
                            session.applications() == nullptr
                        )
                        {
                            lastCommandStatus =
                                "SteamVR auto-launch could not be changed.";

                            break;
                        }

                        if (
                            session.applications() == nullptr
                        )
                        {
                            lastCommandStatus =
                                "SteamVR applications interface is unavailable.";

                            break;
                        }

                        if (
                            !session.applications()
                                ->IsApplicationInstalled(
                                    vrpcApplicationKey)
                        )
                        {
                            lastCommandStatus =
                                "VRPC is not registered with SteamVR. "
                                "Install the application manifest first.";

                            break;
                        }

                        const auto error =
                            session.applications()
                                ->SetApplicationAutoLaunch(
                                    vrpcApplicationKey,
                                    *command.enabled);

                        if (
                            error ==
                                vr::VRApplicationError_None)
                        {
                            // Read back the actual SteamVR setting.
                            startWithSteamVr =
                                session.applications()
                                    ->GetApplicationAutoLaunch(
                                        vrpcApplicationKey);

                            if (startWithSteamVr == *command.enabled)
                            {
                                lastCommandStatus =
                                    startWithSteamVr
                                        ? "SteamVR auto-launch enabled."
                                        : "SteamVR auto-launch disabled.";
                            }
                            else
                            {
                                lastCommandStatus =
                                    "SteamVR accepted the auto-launch request, "
                                    "but the reported setting did not match.";
                            }
                        }
                        else
                        {
                            const char* errorName =
                                session.applications()
                                    ->GetApplicationsErrorNameFromEnum(
                                        error);

                            lastCommandStatus =
                                std::string(
                                    "Could not change SteamVR auto-launch: ") +
                                (
                                    errorName != nullptr
                                        ? errorName
                                        : "Unknown error"
                                );
                        }

                        lastCommandRequestId =
                            command.requestId;

                        break;
                    }

                    case vrpc::ControllerCommandKind::SetMotionSmoothing:
                    {
                        if (!command.enabled.has_value())
                        {
                            lastCommandStatus =
                                "Motion Smoothing command is missing a value.";

                            lastCommandRequestId =
                                command.requestId;

                            break;
                        }

                        std::string message;

                        const bool changed =
                            setMotionSmoothing(
                                session.settings(),
                                *command.enabled,
                                message);

                        if (changed)
                        {
                            motionSmoothingState =
                                readMotionSmoothing(
                                    session.settings());

                            configureControllerForPreset(
                                controllerConfiguration,
                                preset,
                                refreshRateHz,
                                baseRenderHeight,
                                motionSmoothingState ==
                                    MotionSmoothingState::Enabled);

                            vrpc::core::resetController(
                                automaticControllerState);

                            resolutionExperiment =
                                vrpc::core::ResolutionExperiment {};

                            pendingPredictionValid = false;
                            pendingPredictedGpuMs = 0.0;
                            experimentInterrupted = true;

                            cpuBudgetInitialized = false;
                            smoothedCpuBudgetMs = 0.0;
                            cpuMode = vrpc::core::CpuModeState {};
                        }

                        lastCommandStatus = message;
                        lastCommandRequestId = command.requestId;

                        break;
                    }

                    case vrpc::ControllerCommandKind::None:
                    default:
                        break;
                }
            }

            lastCommandCheck =
                now;
        };

        // ============================================================
        // Monitor preset changes independently of compositor frames.
        // ============================================================

        auto processPresetChanges =
            [&](std::chrono::steady_clock::time_point now)
        {
            const bool presetCheckDue =
                lastPresetCheck ==
                    std::chrono::steady_clock::time_point::min() ||
                now - lastPresetCheck >=
                    presetCheckInterval;

            if (!presetCheckDue)
            {
                return;
            }

            lastPresetCheck = now;

            std::error_code presetTimeError;

            const auto currentWriteTime =
                std::filesystem::last_write_time(
                    presetPath,
                    presetTimeError);

            if (presetTimeError)
            {
                return;
            }

            if (
                currentWriteTime ==
                lastPresetWriteTime)
            {
                return;
            }

            // Reload the updated preset.
            const auto reloadedPreset =
                vrpc::core::readPreset(
                    presetPath);

            preset =
                reloadedPreset;

            lastPresetWriteTime =
                currentWriteTime;

            // Preserve this event until performance processing resumes.
            presetReloadPending = true;

            // Reset state that depends on the previous preset.
            unsafeResolution =
                UnsafeResolutionState {};

            configureControllerForPreset(
                controllerConfiguration,
                preset,
                refreshRateHz,
                baseRenderHeight,
                motionSmoothingState ==
                    MotionSmoothingState::Enabled);

            resolutionExperiment =
                vrpc::core::ResolutionExperiment {};

            pendingPredictionValid = false;
            pendingPredictedGpuMs = 0.0;

            experimentInterrupted = true;

            experimentCompletedAt =
                std::chrono::steady_clock::time_point::min();

            presetStatus =
                "Preset changed to " +
                preset.name +
                (
                    controllerPaused
                        ? ". Automatic control remains paused."
                        : ". Automatic control remains active."
                );

            lastCommandStatus =
                presetStatus;

            resetTimingState(
                totalGpu,
                sceneGpu,
                appCpu,
                sceneGpuPreferred,
                sceneGpuDiscrepancySamples,
                sceneGpuRecoverySamples,
                automaticControllerState);
        };

        // ============================================================
        // Publish telemetry when compositor frames are unavailable.
        // ============================================================

        auto writeIdleTelemetry =
            [&](std::chrono::steady_clock::time_point now)
        {
            constexpr auto idleTelemetryInterval =
                std::chrono::milliseconds(200);

            constexpr auto idleDetectionThreshold =
                std::chrono::seconds(1);

            // Fresh compositor frames are still arriving.
            // Let normal performance telemetry handle updates.
            if (
                now - lastFreshFrameAt <
                idleDetectionThreshold)
            {
                return;
            }

            if (
                lastTelemetryWrite !=
                    std::chrono::steady_clock::
                        time_point::min() &&
                now - lastTelemetryWrite <
                    idleTelemetryInterval)
            {
                return;
            }

            // Begin with the most recent complete snapshot.
            vrpc::ControllerTelemetry telemetry =
                hasCachedTelemetry
                    ? cachedTelemetry
                    : vrpc::ControllerTelemetry {};

            // Update values that don't require new GPU frames.
            telemetry.platform =
                platformName;

            telemetry.openVrConnected =
                true;

            telemetry.controllerPaused =
                controllerPaused;

            telemetry.automaticWritesEnabled =
                options.applyResolution &&
                options.applyAutomaticActions;

            telemetry.lastCommandStatus =
                lastCommandStatus;

            telemetry.lastCommandRequestId =
                lastCommandRequestId;

            telemetry.performancePreset =
                preset.name;

            telemetry.presetStatus =
                presetStatus;

            telemetry.targetResolutionHeight =
                preset.targetResolutionHeight;

            telemetry.targetFps =
                controllerConfiguration.targetFps;

            telemetry.minimumScalePercent =
                controllerConfiguration.minimumScale * 100.0;

            telemetry.maximumScalePercent =
                controllerConfiguration.maximumScale * 100.0;

            telemetry.startWithSteamVr =
                startWithSteamVr;

            telemetry.autoLaunchStatus =
                startWithSteamVr
                    ? "SteamVR auto-launch is enabled."
                    : "SteamVR auto-launch is disabled.";

            telemetry.motionSmoothingState =
                motionSmoothingState ==
                    MotionSmoothingState::Enabled
                        ? "Enabled"
                        : motionSmoothingState ==
                            MotionSmoothingState::Disabled
                                ? "Disabled"
                                : "Unknown";

            telemetry.externalScaleChangeDetected =
                externalScaleChangeDetected;

            telemetry.externalScaleStatus =
                externalScaleStatus;

            // Refresh the observed resolution without
            // requiring compositor timing.
            const auto resolution =
                resolutionReader.read();

            telemetry.currentScalePercent =
                resolution.scaleAvailable
                    ? resolution.scalePercent
                    : resolutionBackend.currentScale() * 100.0;

            telemetry.currentRenderWidth =
                resolution.currentWidth;

            telemetry.currentRenderHeight =
                resolution.currentHeight;

            telemetry.baseRenderWidth =
                resolution.baseWidth;

            telemetry.baseRenderHeight =
                resolution.baseHeight;

            telemetry.expectedScalePercent =
                expectedSteamVrScale * 100.0;

            telemetry.observedScalePercent =
                telemetry.currentScalePercent;

            // Determine whether a scene application exists.
            std::uint32_t sceneProcessId = 0;

            if (session.applications() != nullptr)
            {
                sceneProcessId =
                    session.applications()
                        ->GetCurrentSceneProcessId();
            }

            telemetry.vrGameActive =
                sceneProcessId != 0;

            const bool recentTimingAvailable =
                sceneProcessId != 0 &&
                hasCachedTelemetry &&
                now - lastFreshFrameAt <
                    std::chrono::seconds(1);

            telemetry.controllerStatus =
                sceneProcessId == 0
                    ? "WaitingForVrApplication"
                    : recentTimingAvailable
                        ? "Running"
                        : "WaitingForTimingData";

            telemetry.message =
                sceneProcessId == 0
                    ? "Waiting for a VR scene application."
                    : recentTimingAvailable
                        ? "Using recent compositor timing."
                        : "Waiting for fresh compositor timing.";

            // Never report an old automatic action as current.
            telemetry.automaticAction =
                "HOLD";

            telemetry.automaticActionProposed =
                false;

            telemetry.automaticReason =
                "Waiting for fresh compositor timing.";

            telemetry.automaticWriteBlockReason =
                "Fresh compositor timing is unavailable.";

            telemetry.measurementWindowReady =
                false;

        // ============================================================
        // Preserve recent performance measurements during brief
        // interruptions in compositor timing.
        // ============================================================

        constexpr auto telemetryStaleThreshold =
            std::chrono::seconds(1);

        // Determine whether the last fresh frame is still recent.
        const bool recentFrameAvailable =
            now - lastFreshFrameAt <
                telemetryStaleThreshold;

        // Only preserve measurements when a VR application
        // is running and we have valid cached telemetry.
        const bool preservePerformanceMeasurements =
            sceneProcessId != 0 &&
            hasCachedTelemetry &&
            recentFrameAvailable;

        // Clear performance measurements only when they
        // have genuinely become stale.
        if (!preservePerformanceMeasurements)
        {
            telemetry.totalGpuMs = 0.0;
            telemetry.sceneGpuMs = 0.0;
            telemetry.appRenderCpuMs = 0.0;
            telemetry.effectiveGpuMs = 0.0;
            telemetry.estimatedFps = 0.0;
            telemetry.applicationFps = 0.0;
            telemetry.gpuBudgetPercent = 0.0;
        }

            telemetry.updatedAtUtc =
                currentUtcTime();

            if (
                !vrpc::writeTelemetry(
                    telemetryPath,
                    telemetry))
            {
                std::cerr
                    << "Could not write idle telemetry.\n";
            }

            lastTelemetryWrite =
                now;
        };

        auto printTimingDiagnostics = [&]()
        {
            const auto now =
                std::chrono::steady_clock::now();

            if (
                now - lastTimingDiagnostic <
                std::chrono::seconds(5))
            {
                return;
            }

            std::cout
                << "[Timing Diagnostics] "
                << "Reads: " << timingReadCount
                << " | Fresh: " << freshFrameCount
                << " | Duplicates: " << duplicateFrameCount
                << " | Unavailable: " << unavailableFrameCount
                << " | Last frame index: " << previousFrameIndex
                << '\n';

            timingReadCount = 0;
            freshFrameCount = 0;
            duplicateFrameCount = 0;
            unavailableFrameCount = 0;

            lastTimingDiagnostic = now;
        };

        while (keepRunning)
        {
            if (
                options.parentProcessId != 0 &&
                !isParentProcessAlive(
                    options.parentProcessId))
            {
                std::cout
                    << "VRPC UI closed. "
                    << "Shutting down controller.\n";

                keepRunning = false;
                break;
            }

            // ============================================================
            // Detect SteamVR shutdown events
            // ============================================================

            if (session.system() == nullptr)
            {
                std::cout
                    << "[SteamVR] System interface unavailable.\n";

                return SteamVrSessionResult::Disconnected;
            }

            vr::VREvent_t vrEvent{};

            while (
                session.system()->PollNextEvent(
                    &vrEvent,
                    sizeof(vrEvent)))
            {
                if (
                    vrEvent.eventType ==
                        vr::VREvent_Quit)
                {
                    std::cout
                        << "[SteamVR] Shutdown event received.\n";

                    return SteamVrSessionResult::Disconnected;
                }
            }

            // ============================================================
            // Complete pending VRAM transitions
            // ============================================================

            if (vramTransition.active)
            {
                const auto transitionNow =
                    std::chrono::steady_clock::now();

                const auto observedResolution =
                    resolutionReader.read();

                const bool intermediateReached =
                    observedResolution.scaleAvailable &&
                    scalesApproximatelyEqual(
                        observedResolution.scale,
                        vramTransition.intermediateScale,
                        0.001);

                // Start the hold timer once SteamVR reports
                // the intermediate resolution.
                if (
                    intermediateReached &&
                    vramTransition.startedAt ==
                        std::chrono::steady_clock::time_point::min())
                {
                    vramTransition.startedAt =
                        transitionNow;
                }

                // Cancel if SteamVR never confirms the transition.
                const bool transitionTimedOut =
                    lastVrpcScaleWrite !=
                        std::chrono::steady_clock::time_point::min() &&
                    transitionNow - lastVrpcScaleWrite >=
                        std::chrono::seconds(3);

                if (transitionTimedOut)
                {
                    lastCommandStatus =
                        "VRAM transition canceled: intermediate "
                        "resolution was not confirmed.";

                    cancelVramTransition();
                }
                else if (
                    intermediateReached &&
                    vramTransition.startedAt !=
                        std::chrono::steady_clock::time_point::min() &&
                    transitionNow - vramTransition.startedAt >=
                        vramTransitionDelay)
                {
                    std::string applyMessage;

                    const double destinationScale =
                        vramTransition.destinationScale;

                    if (
                        resolutionBackend.applyScale(
                            destinationScale,
                            applyMessage))
                    {
                        expectedSteamVrScale =
                            destinationScale;

                        lastVrpcScaleWrite =
                            transitionNow;

                        externalScaleMismatchCount = 0;

                        resolutionExperiment =
                            vrpc::core::ResolutionExperiment {};

                        pendingPredictionValid = false;
                        pendingPredictedGpuMs = 0.0;

                        experimentInterrupted = true;

                        totalGpu.clear();
                        sceneGpu.clear();
                        appCpu.clear();
                        appFrameInterval.clear();

                        fastTotalGpu.clear();
                        fastSceneGpu.clear();

                        vrpc::core::resetController(
                            automaticControllerState);

                        lastCommandStatus =
                            "VRAM transition completed: " +
                            applyMessage;
                    }
                    else
                    {
                        lastCommandStatus =
                            "VRAM transition failed: " +
                            applyMessage;
                    }

                    cancelVramTransition();
                }
            }

            // ============================================================
            // Periodically refresh Motion Smoothing state
            // ============================================================

            const auto motionSmoothingNow =
                std::chrono::steady_clock::now();

            // ============================================================
            // Refresh Motion Smoothing and FPS targets
            // ============================================================

            if (
                motionSmoothingNow - lastMotionSmoothingCheck >=
                    std::chrono::seconds(1))
            {
                const auto updatedState =
                    readMotionSmoothing(session.settings());

                if (
                    updatedState != MotionSmoothingState::Unknown &&
                    updatedState != motionSmoothingState)
                {
                    motionSmoothingState = updatedState;

                    configureControllerForPreset(
                        controllerConfiguration,
                        preset,
                        refreshRateHz,
                        baseRenderHeight,
                        motionSmoothingState ==
                            MotionSmoothingState::Enabled);

                    // The FPS budget changed, so old controller
                    // confirmation state is no longer appropriate.
                    vrpc::core::resetController(
                        automaticControllerState);

                    // Discard experiments measured against
                    // the previous FPS budget.
                    resolutionExperiment =
                        vrpc::core::ResolutionExperiment {};

                    pendingPredictionValid = false;
                    pendingPredictedGpuMs = 0.0;
                    experimentInterrupted = true;
                    cpuBudgetInitialized = false;
                    smoothedCpuBudgetMs = 0.0;
                    cpuMode = vrpc::core::CpuModeState {};

                    std::cout
                        << "[Motion Smoothing] "
                        << "State changed. Internal FPS target: "
                        << controllerConfiguration.targetFps
                        << '\n';
                }

                lastMotionSmoothingCheck =
                    motionSmoothingNow;
            }

            // ============================================================
            // Refresh runtime settings
            // ============================================================

            const auto settingsNow =
                std::chrono::steady_clock::now();

            if (
                lastSettingsRead ==
                    std::chrono::steady_clock::time_point::min() ||
                settingsNow - lastSettingsRead >=
                    std::chrono::milliseconds(500))
            {
                // Remember the previous boundary setting.
                const bool previousBoundaryEnabled =
                    effectiveResolutionBoundaryEnabled;

                // Load the updated settings.
                const auto updatedSettings =
                    readControllerRuntimeSettings(
                        controllerSettingsPath);

                const bool updatedBoundaryEnabled =
                    resolveResolutionBoundaryEnabled(
                        updatedSettings,
                        detectedTotalVramGiB);

                // Resolve automatic defaults and user overrides.
                const auto updatedVramSettings =
                    resolveVramSettings(
                        updatedSettings,
                        detectedTotalVramGiB);

                // Detect changes to effective VRAM settings.
                const bool vramSettingsChanged =
                    updatedVramSettings.safetyReservePercent !=
                        effectiveVramSettings.safetyReservePercent ||
                    updatedVramSettings.transitionMinimumHeight !=
                        effectiveVramSettings.transitionMinimumHeight;

                // Detect Aggressive Mode changes.
                const bool aggressiveModeChanged =
                    runtimeSettings.aggressiveModeEnabled !=
                        updatedSettings.aggressiveModeEnabled;

                // Detect when Resolution Boundary is switched OFF.
                const bool boundaryJustDisabled =
                    previousBoundaryEnabled &&
                    !updatedBoundaryEnabled;

                if (boundaryJustDisabled)
                {
                    clearUnsafeResolutionBoundary(
                        unsafeResolution);

                    std::cout
                        << "[VRPC Settings] Resolution boundary "
                        "disabled. Existing boundary cleared.\n";
                }

                if (aggressiveModeChanged)
                {
                    vrpc::core::resetController(
                        automaticControllerState);

                    std::cout
                        << "[VRPC Settings] Aggressive Mode "
                        << (updatedSettings.aggressiveModeEnabled
                            ? "enabled"
                            : "disabled")
                        << '\n';
                }

                // Cancel pending transitions if VRAM settings changed.
                if (vramSettingsChanged)
                {
                    cancelVramTransition();

                    stableVramBudget =
                        ResolutionVramBudget {};

                    std::cout
                        << "[VRPC Settings] VRAM configuration updated. "
                        "Pending transition canceled.\n";
                }

                // Apply the new settings.
                runtimeSettings = updatedSettings;

                effectiveResolutionBoundaryEnabled =
                    updatedBoundaryEnabled;

                effectiveVramSettings = updatedVramSettings;

                lastSettingsRead = settingsNow;
            }

            // Process pending commands even when SteamVR is idle.
            processControllerCommands(
                std::chrono::steady_clock::now());

            // A stop command may have requested shutdown.
            if (!keepRunning)
            {
                break;
            }

            // Detect preset changes even without compositor frames.
            processPresetChanges(
                std::chrono::steady_clock::now());

            const auto timingNow =
                std::chrono::steady_clock::now();

            if (
                !idleTimingReset &&
                timingNow - lastFreshFrameAt >=
                    std::chrono::seconds(2))
            {
                // Discard stale timing measurements.
                totalGpu.clear();
                sceneGpu.clear();
                appCpu.clear();
                appFrameInterval.clear();

                fastTotalGpu.clear();
                fastSceneGpu.clear();

                resetGpuTimingSelection(
                    sceneGpuPreferred,
                    sceneGpuDiscrepancySamples,
                    sceneGpuRecoverySamples);

                vrpc::core::resetController(
                    automaticControllerState);

                // Invalidate incomplete resolution experiments.
                resolutionExperiment =
                    vrpc::core::ResolutionExperiment {};

                pendingPredictionValid = false;
                pendingPredictedGpuMs = 0.0;

                experimentInterrupted = true;

                idleTimingReset = true;
            }

            printTimingDiagnostics();

            const auto frame =
                timingReader.read();

            ++timingReadCount;

            if (!frame.available)
            {
                ++unavailableFrameCount;

                writeIdleTelemetry(
                    std::chrono::steady_clock::now());

                std::this_thread::sleep_for(
                    std::chrono::milliseconds(10));

                continue;
            }

            /*
                GetFrameTiming can return the same compositor frame
                more than once. Ignore duplicate samples.
            */
            if (
                frame.frameIndex ==
                previousFrameIndex)
            {
                ++duplicateFrameCount;

                writeIdleTelemetry(
                    std::chrono::steady_clock::now());

                std::this_thread::sleep_for(
                    std::chrono::milliseconds(1));

                continue;
            }

            previousFrameIndex =
                frame.frameIndex;

            ++freshFrameCount;

            lastFreshFrameAt =
                std::chrono::steady_clock::now();

            idleTimingReset = false;

            if (
                std::isfinite(frame.totalGpuMs) &&
                frame.totalGpuMs > 0.0)
            {
                totalGpu.add(frame.totalGpuMs);
                fastTotalGpu.add(frame.totalGpuMs);
            }

            if (
                std::isfinite(frame.sceneGpuMs) &&
                frame.sceneGpuMs > 0.0)
            {
                sceneGpu.add(frame.sceneGpuMs);
                fastSceneGpu.add(frame.sceneGpuMs);
            }

            // Track whether Scene GPU timing has stopped changing.
            const auto loadingNow =
                std::chrono::steady_clock::now();

            loadingScreenDetection.update(
                frame.sceneGpuMs,
                loadingNow);

            if (frame.appRenderCpuMs > 0.0)
            {
                appCpu.add(
                    frame.appRenderCpuMs);
            }

            // Measure application frame pacing.
            if (
                std::isfinite(frame.clientFrameIntervalMs) &&
                frame.clientFrameIntervalMs > 0.0)
            {
                appFrameInterval.add(
                    frame.clientFrameIntervalMs);
            }

            totalDroppedFrames +=
                frame.droppedFrames;

            totalMisPresentedFrames +=
                frame.misPresentedFrames;

            const auto now =
                std::chrono::steady_clock::now();

            const bool dashboardVisible =
                session.overlay() != nullptr &&
                session.overlay()
                    ->IsDashboardVisible();

            if (dashboardVisible)
            {
                loadingScreenDetection.reset();

                loadingCandidateStartedAt =
                    std::chrono::steady_clock::time_point::min();
            }

            if (
                resolutionExperiment.status !=
                    vrpc::core::ExperimentStatus::Idle &&
                dashboardVisible)
            {
                experimentInterrupted = true;
            }

            const bool dashboardJustOpened =
                dashboardVisible &&
                !dashboardMode.previouslyVisible;

            const bool dashboardJustClosed =
                !dashboardVisible &&
                dashboardMode.previouslyVisible;

            if (dashboardJustOpened)
            {
                resolutionExperiment =
                    vrpc::core::ResolutionExperiment {};

                automaticControllerState.conditionActive =
                    false;

                automaticControllerState.reason =
                    "SteamVR dashboard is visible. Holding resolution.";
            }

            if (dashboardJustClosed)
            {
                dashboardMode.recoveryEndsAt =
                    now +
                    dashboardRecoveryDuration;

                resetTimingState(
                    totalGpu,
                    sceneGpu,
                    appCpu,
                    sceneGpuPreferred,
                    sceneGpuDiscrepancySamples,
                    sceneGpuRecoverySamples,
                    automaticControllerState);

                /*
                    The dashboard has closed.

                    Keep the fresh timing-sample requirement,
                    but avoid repeating the full controller warmup.
                */
                automaticControllerState.startedAt =
                    now -
                    controllerConfiguration.warmupDuration;
            }

            dashboardMode.previouslyVisible =
                dashboardVisible;

            const bool dashboardRecoveryActive =
                !dashboardVisible &&
                dashboardMode.recoveryEndsAt !=
                    std::chrono::steady_clock::
                        time_point::min() &&
                now <
                    dashboardMode.recoveryEndsAt;

            if (
                dashboardMode.recoveryEndsAt !=
                    std::chrono::steady_clock::
                        time_point::min() &&
                now >=
                    dashboardMode.recoveryEndsAt
            )
            {
                dashboardMode.recoveryEndsAt =
                    std::chrono::steady_clock::
                        time_point::min();
            }

            const bool telemetryDue =
                lastFullTelemetryWrite ==
                    std::chrono::steady_clock::
                        time_point::min() ||
                now - lastFullTelemetryWrite >=
                    std::chrono::milliseconds(200);

            if (!telemetryDue)
            {
                continue;
            }

            // A preset may have changed while compositor
            // timing was unavailable.
            const bool presetReloadedThisCycle =
                presetReloadPending;

            presetReloadPending = false;


            const double averageGpuMs =
                totalGpu.average();

            const double averageSceneGpuMs =
                sceneGpu.average();

            const double averageCpuMs =
                appCpu.average();

            /*
                Some OpenVR runtimes, particularly streaming paths,
                can report scene GPU time substantially above total
                render GPU time.

                Require both an absolute and relative discrepancy so
                small timing noise does not switch the policy source.
            */
            constexpr double
                sceneDiscrepancyMinimumMs =
                    2.0;

            constexpr double
                sceneDiscrepancyEnterRatio =
                    1.25;

            constexpr double
                sceneDiscrepancyExitRatio =
                    1.10;

            constexpr int
                sceneDiscrepancyConfirmationSamples =
                    3;

            constexpr int
                sceneDiscrepancyRecoverySamples =
                    6;

            const bool totalGpuValid =
                std::isfinite(
                    averageGpuMs) &&
                averageGpuMs > 0.0;

            const bool sceneGpuValid =
                std::isfinite(
                    averageSceneGpuMs) &&
                averageSceneGpuMs > 0.0;

            const bool sceneGpuDiscrepancy =
                totalGpuValid &&
                sceneGpuValid &&
                averageSceneGpuMs >=
                    averageGpuMs +
                        sceneDiscrepancyMinimumMs &&
                averageSceneGpuMs >=
                    averageGpuMs *
                        sceneDiscrepancyEnterRatio;

            if (sceneGpuDiscrepancy)
            {
                ++sceneGpuDiscrepancySamples;

                sceneGpuRecoverySamples =
                    0;

                if (
                    sceneGpuDiscrepancySamples >=
                        sceneDiscrepancyConfirmationSamples
                )
                {
                    sceneGpuPreferred =
                        true;
                }
            }
            else
            {
                sceneGpuDiscrepancySamples =
                    0;

                const bool discrepancyRecovered =
                    !sceneGpuValid ||
                    !totalGpuValid ||
                    averageSceneGpuMs <=
                        averageGpuMs *
                            sceneDiscrepancyExitRatio;

                if (
                    sceneGpuPreferred &&
                    discrepancyRecovered
                )
                {
                    ++sceneGpuRecoverySamples;

                    if (
                        sceneGpuRecoverySamples >=
                            sceneDiscrepancyRecoverySamples
                    )
                    {
                        sceneGpuPreferred =
                            false;

                        sceneGpuRecoverySamples =
                            0;
                    }
                }
                else
                {
                    sceneGpuRecoverySamples =
                        0;
                }
            }

            double effectiveGpuMs =
                0.0;

            if (
                totalGpuValid &&
                sceneGpuValid
            )
            {
                effectiveGpuMs =
                    sceneGpuPreferred
                        ? std::max(
                            averageGpuMs,
                            averageSceneGpuMs)
                        : averageGpuMs;
            }
            else if (sceneGpuValid)
            {
                effectiveGpuMs =
                    averageSceneGpuMs;
            }
            else if (totalGpuValid)
            {
                effectiveGpuMs =
                    averageGpuMs;
            }

            // ============================================================
            // Application FPS from compositor client frame intervals
            // ============================================================

            double applicationFps = 0.0;

            const double averageAppFrameIntervalMs =
                appFrameInterval.average();

            if (
                std::isfinite(averageAppFrameIntervalMs) &&
                averageAppFrameIntervalMs > 0.0)
            {
                applicationFps =
                    1000.0 / averageAppFrameIntervalMs;

                if (refreshRateHz > 0.0)
                {
                    applicationFps =
                        std::min(
                            applicationFps,
                            refreshRateHz);
                }
            }

            // ============================================================
            // Calibrated CPU and GPU FPS estimates
            // ============================================================

            // GPU calibration.
            constexpr double gpuFrameTimeMultiplier = 0.974;
            constexpr double gpuFrameTimeOverheadMs = 2.05;

            // CPU calibration.
            constexpr double cpuFrameTimeMultiplier = 0.952;
            constexpr double cpuFrameTimeOverheadMs = 6.19;

            // Validate measurements.
            const bool gpuTimingAvailable =
                std::isfinite(effectiveGpuMs) &&
                effectiveGpuMs > 0.0;

            const bool cpuTimingAvailable =
                std::isfinite(averageCpuMs) &&
                averageCpuMs > 0.0;

            // Calculate calibrated frame times.
            const double calibratedGpuMs =
                gpuTimingAvailable
                    ? effectiveGpuMs * gpuFrameTimeMultiplier +
                    gpuFrameTimeOverheadMs
                    : 0.0;

            const double calibratedCpuMs =
                cpuTimingAvailable
                    ? averageCpuMs * cpuFrameTimeMultiplier +
                    cpuFrameTimeOverheadMs
                    : 0.0;

            // Calculate independent FPS estimates.
            const double gpuEstimatedFps =
                calibratedGpuMs > 0.0
                    ? 1000.0 / calibratedGpuMs
                    : 0.0;

            const double cpuEstimatedFps =
                calibratedCpuMs > 0.0
                    ? 1000.0 / calibratedCpuMs
                    : 0.0;

            // Determine the limiting component.
            const bool gpuLimited =
                gpuTimingAvailable &&
                (
                    !cpuTimingAvailable ||
                    gpuEstimatedFps <= cpuEstimatedFps
                );

            const bool cpuLimited =
                cpuTimingAvailable &&
                (
                    !gpuTimingAvailable ||
                    cpuEstimatedFps < gpuEstimatedFps
                );

            // Select the limiting FPS estimate.
            double estimatedFps = 0.0;

            if (gpuTimingAvailable && cpuTimingAvailable)
            {
                estimatedFps =
                    std::min(
                        gpuEstimatedFps,
                        cpuEstimatedFps);
            }
            else if (gpuTimingAvailable)
            {
                estimatedFps = gpuEstimatedFps;
            }
            else if (cpuTimingAvailable)
            {
                estimatedFps = cpuEstimatedFps;
            }

            // Preserve existing FPS limits.
            if (
                std::isfinite(estimatedFps) &&
                estimatedFps > 0.0)
            {
                if (
                    std::isfinite(refreshRateHz) &&
                    refreshRateHz > 0.0)
                {
                    estimatedFps =
                        std::min(
                            estimatedFps,
                            refreshRateHz);
                }

                estimatedFps =
                    std::clamp(
                        estimatedFps,
                        1.0,
                        240.0);
            }
            else
            {
                estimatedFps = 0.0;
            }

            const auto resolution =
                resolutionReader.read();

            const double observedSteamVrScale =
                resolution.scaleAvailable
                    ? resolution.scale
                    : resolutionBackend.currentScale();

            const bool observedScaleValid =
                std::isfinite(
                    observedSteamVrScale) &&
                observedSteamVrScale > 0.0;

            const bool insideOwnWriteGracePeriod =
                lastVrpcScaleWrite !=
                    std::chrono::steady_clock::
                        time_point::min() &&
                now - lastVrpcScaleWrite <
                    ownWriteGracePeriod;

            const bool unexpectedScaleMismatch =
                observedScaleValid &&
                expectedSteamVrScale > 0.0 &&
                !scalesApproximatelyEqual(
                    observedSteamVrScale,
                    expectedSteamVrScale);

            if (
                unexpectedScaleMismatch &&
                !insideOwnWriteGracePeriod
            )
            {
                ++externalScaleMismatchCount;

                if (
                    externalScaleMismatchCount >=
                        externalScaleConfirmationsRequired
                )
                {
                    externalScaleChangeDetected =
                        true;

                    expectedSteamVrScale =
                        observedSteamVrScale;

                    controllerPaused =
                        true;

                    externalScaleStatus =
                        "External SteamVR scale change detected. "
                        "Automatic control was paused.";

                    lastCommandStatus =
                        externalScaleStatus;

                    resolutionExperiment =
                        vrpc::core::ResolutionExperiment {};

                    pendingPredictionValid = false;
                    pendingPredictedGpuMs = 0.0;

                    experimentInterrupted = true;

                    experimentCompletedAt =
                        std::chrono::steady_clock::
                            time_point::min();

                    resetTimingState(
                        totalGpu,
                        sceneGpu,
                        appCpu,
                        sceneGpuPreferred,
                        sceneGpuDiscrepancySamples,
                        sceneGpuRecoverySamples,
                        automaticControllerState);

                    /*
                        Accept this as the new expected value. This
                        prevents detecting the same external change
                        during every telemetry cycle.
                    */
                    externalScaleMismatchCount =
                        0;
                }
            }
            else
            {
                externalScaleMismatchCount =
                    0;
            }

            std::uint32_t sceneProcessId = 0;

            if (session.applications() != nullptr)
            {
                sceneProcessId =
                    session.applications()
                        ->GetCurrentSceneProcessId();
            }

            if (sceneProcessId != previousSceneProcessId)
            {
                cancelVramTransition();

                adaptivePrediction.reset();

                loadingScreenDetection.reset();

                loadingCandidateStartedAt =
                    std::chrono::steady_clock::time_point::min();

                loadingMode.active = false;
                loadingRecoveryActive = false;
                loadingResolutionApplied = false;

                loadingRecoveryEndsAt =
                    std::chrono::steady_clock::time_point::min();

                experimentInterrupted = true;

                pendingPredictionValid = false;
                pendingPredictedGpuMs = 0.0;

                previousStableGpuMs = 0.0;
                previousStableScale = 0.0;
                sceneChangeSamples = 0;

                previousSceneProcessId = sceneProcessId;
            }

            const bool vrGameActive =
                sceneProcessId != 0;

            const bool automaticWritesEnabled =
                options.applyResolution &&
                options.applyAutomaticActions;

            if (
                vrGameActive &&
                options.testScale.has_value() &&
                !testApplied
            )
            {
                std::string applyMessage;

                const bool applied =
                    resolutionBackend.applyScale(
                        *options.testScale,
                        applyMessage);

                std::cout
                    << applyMessage
                    << '\n';

                testApplied =
                    applied;
            }

            vrpc::core::ControllerMetrics
                controllerMetrics;

            controllerMetrics.vrGameActive =
                vrGameActive;

            controllerMetrics.refreshRateHz =
                refreshRateHz;

            controllerMetrics.totalGpuMs =
                effectiveGpuMs;

            controllerMetrics.sceneGpuMs =
                averageSceneGpuMs;

            controllerMetrics.appRenderCpuMs =
                averageCpuMs;

            controllerMetrics.currentScale =
                observedSteamVrScale;

            controllerMetrics.baseRenderWidth =
                resolution.baseWidth;

            controllerMetrics.baseRenderHeight =
                resolution.baseHeight;

            controllerMetrics.totalGpuSampleCount =
                totalGpu.count();

            controllerMetrics.dashboardVisible =
                dashboardVisible;

            const bool measurementWindowReady =
                totalGpu.count() >= 45;

            const double defaultBudgetMs =
                controllerConfiguration.targetFps > 0.0
                    ? 1000.0 /
                        controllerConfiguration.targetFps
                    : 0.0;

            constexpr auto cpuEntryDuration =
                std::chrono::milliseconds(750);

            constexpr auto cpuExitDuration =
                std::chrono::seconds(3);

            // ============================================================
            // CPU Bottleneck detection using calibrated FPS
            // ============================================================

            // Require CPU FPS to be meaningfully lower than GPU FPS.
            constexpr double cpuEntryRatio = 0.75;

            // Use a wider exit threshold to avoid rapid switching.
            constexpr double cpuExitRatio = 1.15;

            // CPU must be below the configured FPS target.
            constexpr double cpuTargetEntryRatio = 0.95;

            // Allow recovery slightly below the target.
            constexpr double cpuTargetExitRatio = 0.98;

            const bool cpuTimingValid =
                cpuTimingAvailable &&
                gpuTimingAvailable &&
                std::isfinite(controllerConfiguration.targetFps) &&
                controllerConfiguration.targetFps > 0.0;

            // CPU is clearly slower than GPU.
            const bool cpuClearlyLimiting =
                cpuTimingValid &&
                cpuEstimatedFps <
                    gpuEstimatedFps * cpuEntryRatio;

            // CPU is failing to meet the target.
            const bool cpuBelowTarget =
                cpuTimingValid &&
                cpuEstimatedFps <
                    controllerConfiguration.targetFps *
                        cpuTargetEntryRatio;

            // ============================================================
            // CPU Bottleneck recovery detection
            // ============================================================

            // Exit when the GPU becomes significantly slower
            // than the CPU, indicating a genuine GPU bottleneck.
            const bool gpuClearlyLimiting =
                cpuTimingValid &&
                calibratedGpuMs >
                    calibratedCpuMs * cpuExitRatio;

            // Exit when the CPU can meet its original FPS target.
            const bool cpuTargetRecovered =
                cpuTimingValid &&
                cpuEstimatedFps >=
                    controllerConfiguration.targetFps *
                        cpuTargetExitRatio;

            // Determine whether CPU Bottleneck mode should end.
            const bool cpuRecovered =
                !cpuTimingValid ||
                cpuTargetRecovered ||
                gpuClearlyLimiting;

            // Enter only when CPU is the likely limiting component.
            const bool cpuEntryCandidate =
                measurementWindowReady &&
                cpuClearlyLimiting &&
                cpuBelowTarget;

            if (!cpuMode.active)
            {
                cpuMode.recoveryStartedAt =
                    std::chrono::steady_clock::
                        time_point::min();

                if (cpuEntryCandidate)
                {
                    if (
                        cpuMode.candidateStartedAt ==
                            std::chrono::steady_clock::
                                time_point::min()
                    )
                    {
                        cpuMode.candidateStartedAt =
                            now;
                    }

                    if (
                        now -
                            cpuMode.candidateStartedAt >=
                        cpuEntryDuration
                    )
                    {
                        cpuMode.active =
                            true;

                        cpuMode.candidateStartedAt =
                            std::chrono::steady_clock::
                                time_point::min();
                    }
                }
                else
                {
                    cpuMode.candidateStartedAt =
                        std::chrono::steady_clock::
                            time_point::min();
                }
            }
            else
            {
                cpuMode.candidateStartedAt =
                    std::chrono::steady_clock::
                        time_point::min();

                if (cpuRecovered)
                {
                    if (
                        cpuMode.recoveryStartedAt ==
                            std::chrono::steady_clock::
                                time_point::min()
                    )
                    {
                        cpuMode.recoveryStartedAt =
                            now;
                    }

                    if (
                        now -
                            cpuMode.recoveryStartedAt >=
                        cpuExitDuration
                    )
                    {
                        cpuMode.active =
                            false;

                        cpuMode.recoveryStartedAt =
                            std::chrono::steady_clock::
                                time_point::min();
                    }
                }
                else
                {
                    cpuMode.recoveryStartedAt =
                        std::chrono::steady_clock::
                            time_point::min();
                }
            }

            // ============================================================
            // Smoothed CPU Bottleneck budget
            // ============================================================

            const double maximumCpuBudgetMs =
                defaultBudgetMs * 2.0;

            // Calculate the instantaneous CPU-based budget.
            const double instantaneousCpuBudgetMs =
                defaultBudgetMs > 0.0 &&
                std::isfinite(calibratedCpuMs) &&
                calibratedCpuMs > 0.0
                    ? std::clamp(
                        calibratedCpuMs,
                        defaultBudgetMs,
                        maximumCpuBudgetMs)
                    : defaultBudgetMs;

            // Update the persistent budget while CPU Bottleneck is active.
            if (cpuMode.active && defaultBudgetMs > 0.0)
            {
                if (!cpuBudgetInitialized)
                {
                    // Initialize from the current CPU timing.
                    smoothedCpuBudgetMs =
                        instantaneousCpuBudgetMs;

                    cpuBudgetInitialized = true;
                }
                else
                {
                    // Use different smoothing rates for increases
                    // and decreases.
                    const double smoothingRate =
                        instantaneousCpuBudgetMs >
                            smoothedCpuBudgetMs
                                ? cpuBudgetIncreaseRate
                                : cpuBudgetDecreaseRate;

                    smoothedCpuBudgetMs +=
                        (
                            instantaneousCpuBudgetMs -
                            smoothedCpuBudgetMs
                        ) * smoothingRate;

                    // Preserve the configured budget limits.
                    smoothedCpuBudgetMs =
                        std::clamp(
                            smoothedCpuBudgetMs,
                            defaultBudgetMs,
                            maximumCpuBudgetMs);
                }
            }
            else
            {
                // CPU Bottleneck mode has ended.
                // Reset the smoothing state.
                smoothedCpuBudgetMs = defaultBudgetMs;

                cpuBudgetInitialized = false;
            }

            // This is the budget passed to PerformanceMode.
            const double cpuAdjustedBudgetMs =
                cpuMode.active
                    ? smoothedCpuBudgetMs
                    : defaultBudgetMs;

            const double visualBalanceScale =
                vrpc::core::calculateScaleForHeight(
                    resolution.baseHeight,
                    preset.targetResolutionHeight,
                    controllerConfiguration.minimumScale,
                    controllerConfiguration.maximumScale);

            const bool visualBalanceTargetValid =
                resolution.baseHeight > 0 &&
                preset.targetResolutionHeight > 0 &&
                visualBalanceScale >=
                    controllerConfiguration.minimumScale &&
                visualBalanceScale <=
                    controllerConfiguration.maximumScale;

            const bool predictedTargetOverBudget =
                visualBalanceTargetValid &&
                predictionConfirmsVisualBalanceOverload(
                    adaptivePrediction,
                    visualBalanceScale);

            double estimatedProtectedGpuMs =
                defaultBudgetMs;

            if (
                controllerMetrics.currentScale > 0.0 &&
                effectiveGpuMs > 0.0
            )
            {
                estimatedProtectedGpuMs =
                    effectiveGpuMs *
                    (
                        visualBalanceScale /
                        controllerMetrics.currentScale
                    );
            }

            const bool atOrBelowProtectedHeight =
                resolution.currentHeight > 0 &&
                resolution.currentHeight <=
                    preset.targetResolutionHeight + 2;

            const bool protectedResolutionNeedsMoreBudget =
                defaultBudgetMs > 0.0 &&
                estimatedProtectedGpuMs >
                    defaultBudgetMs *
                        0.95;

            const double protectedHeightRatio =
                preset.targetResolutionHeight > 0
                    ? static_cast<double>(
                        resolution.currentHeight) /
                    static_cast<double>(
                        preset.targetResolutionHeight)
                    : 1.0;

            const bool severeResolutionDeficit =
                resolution.currentHeight > 0 &&
                protectedHeightRatio <= 0.75;

            const bool visualBalanceEntryCandidate =
                measurementWindowReady &&
                atOrBelowProtectedHeight &&
                (
                    protectedResolutionNeedsMoreBudget ||
                    severeResolutionDeficit
                );

            const bool aboveVisualBalanceTarget =
                resolution.currentHeight >
                    preset.targetResolutionHeight;

            const bool atVisualBalanceTarget =
                resolution.currentHeight ==
                    preset.targetResolutionHeight;

            const bool boundaryBlocksAboveTarget =
                effectiveResolutionBoundaryEnabled &&
                unsafeResolution.lowestHeight.has_value() &&
                *unsafeResolution.lowestHeight <=
                    preset.targetResolutionHeight + 1;

            const bool visualBalanceRecovered =
                (
                    aboveVisualBalanceTarget ||
                    (
                        atVisualBalanceTarget &&
                        boundaryBlocksAboveTarget
                    )
                ) &&
                effectiveGpuMs <=
                    defaultBudgetMs * 0.90;

            constexpr auto visualBalanceEntryDuration =
                std::chrono::seconds(1);

            constexpr auto severeVisualBalanceEntryDuration =
                std::chrono::milliseconds(500);

            constexpr auto visualBalanceExitDuration =
                std::chrono::seconds(1);

            if (!visualBalanceMode.active)
            {
                visualBalanceMode.recoveryStartedAt =
                    std::chrono::steady_clock::
                        time_point::min();

                if (visualBalanceEntryCandidate)
                {
                    if (
                        visualBalanceMode.candidateStartedAt ==
                            std::chrono::steady_clock::
                                time_point::min()
                    )
                    {
                        visualBalanceMode.candidateStartedAt =
                            now;
                    }

                    const auto requiredDuration =
                        severeResolutionDeficit
                            ? severeVisualBalanceEntryDuration
                            : std::chrono::duration_cast<
                                std::chrono::milliseconds>(
                                    visualBalanceEntryDuration);

                    if (
                        now -
                            visualBalanceMode.candidateStartedAt >=
                        requiredDuration
                    )
                    {
                        visualBalanceMode.active =
                            true;

                        visualBalanceMode.candidateStartedAt =
                            std::chrono::steady_clock::
                                time_point::min();
                    }
                }
                else
                {
                    visualBalanceMode.candidateStartedAt =
                        std::chrono::steady_clock::
                            time_point::min();
                }
            }
            else
            {
                visualBalanceMode.candidateStartedAt =
                    std::chrono::steady_clock::
                        time_point::min();

                if (visualBalanceRecovered)
                {
                    if (
                        visualBalanceMode.recoveryStartedAt ==
                            std::chrono::steady_clock::
                                time_point::min()
                    )
                    {
                        visualBalanceMode.recoveryStartedAt =
                            now;
                    }

                    if (
                        now -
                            visualBalanceMode.recoveryStartedAt >=
                        visualBalanceExitDuration
                    )
                    {
                        visualBalanceMode.active =
                            false;

                        visualBalanceMode.recoveryStartedAt =
                            std::chrono::steady_clock::
                                time_point::min();
                    }
                }
                else
                {
                    visualBalanceMode.recoveryStartedAt =
                        std::chrono::steady_clock::
                            time_point::min();
                }
            }

            constexpr double maximumVisualBalanceBudgetMs =
                1000.0 /
                30.0;

            double requestedVisualBalanceBudgetMs =
                estimatedProtectedGpuMs /
                0.90;

            if (severeResolutionDeficit)
            {
                requestedVisualBalanceBudgetMs =
                    std::max(
                        requestedVisualBalanceBudgetMs,
                        defaultBudgetMs *
                            1.15);
            }

            const double visualBalanceBudgetMs =
                defaultBudgetMs > 0.0
                    ? std::clamp(
                        requestedVisualBalanceBudgetMs,
                        defaultBudgetMs,
                        std::max(
                            defaultBudgetMs,
                            maximumVisualBalanceBudgetMs))
                    : 0.0;

            // Check whether the current resolution is inside
            // the protected Visual Balance range.
            const bool visualBalanceAtOrBelowTarget =
                visualBalanceTargetValid &&
                resolution.currentHeight > 0 &&
                resolution.currentHeight <=
                    preset.targetResolutionHeight;

            // Check whether the normal GPU budget is exceeded.
            const bool visualBalanceNormalBudgetExceeded =
                measurementWindowReady &&
                defaultBudgetMs > 0.0 &&
                std::isfinite(effectiveGpuMs) &&
                effectiveGpuMs >
                    defaultBudgetMs * 1.03;

            const bool visualBalanceBoundaryCandidate =
                visualBalanceAtOrBelowTarget &&
                visualBalanceNormalBudgetExceeded &&
                vrGameActive &&
                !dashboardVisible &&
                !dashboardRecoveryActive &&
                !presetReloadedThisCycle &&
                !insideOwnWriteGracePeriod;

            if (visualBalanceBoundaryCandidate)
            {
                if (
                    visualBalanceBoundaryStartedAt ==
                        std::chrono::steady_clock::time_point::min())
                {
                    visualBalanceBoundaryStartedAt = now;
                }
            }
            else
            {
                visualBalanceBoundaryStartedAt =
                    std::chrono::steady_clock::time_point::min();
            }

            const bool targetBoundaryAlreadyActive =
                effectiveResolutionBoundaryEnabled &&
                unsafeResolution.lowestHeight.has_value() &&
                *unsafeResolution.lowestHeight <=
                    preset.targetResolutionHeight + 1;

            if (
                visualBalanceBoundaryStartedAt !=
                    std::chrono::steady_clock::time_point::min() &&
                now - visualBalanceBoundaryStartedAt >=
                    std::chrono::seconds(1) &&
                !targetBoundaryAlreadyActive)
            {
                if (effectiveResolutionBoundaryEnabled)
                {   
                    recordUnsafeResolution(
                        unsafeResolution,
                        preset.targetResolutionHeight,
                        resolution.baseHeight,
                        preset.targetResolutionHeight,
                        controllerConfiguration.minimumScale,
                        controllerConfiguration.maximumScale,
                        effectiveGpuMs,
                        defaultBudgetMs,
                        now);
                }

                visualBalanceBoundaryStartedAt =
                    std::chrono::steady_clock::time_point::min();
            }

            // ============================================================
            // Loading Screen Mode detection and recovery
            // ============================================================

            const bool loadingCandidate =
                loadingScreenDetection.active &&
                vrGameActive &&
                !dashboardVisible &&
                !dashboardRecoveryActive;

            // Track sustained loading-screen detection.
            if (loadingCandidate)
            {
                if (
                    loadingCandidateStartedAt ==
                        std::chrono::steady_clock::time_point::min())
                {
                    loadingCandidateStartedAt = now;
                }
            }
            else
            {
                // Any interruption resets confirmation.
                loadingCandidateStartedAt =
                    std::chrono::steady_clock::time_point::min();
            }

            // Require one second of continuous detection.
            const bool loadingDetected =
                loadingCandidate &&
                loadingCandidateStartedAt !=
                    std::chrono::steady_clock::time_point::min() &&
                now - loadingCandidateStartedAt >=
                    loadingConfirmationDuration;

            if (loadingDetected)
            {
                clearUnsafeConfirmation(
                    unsafeResolution);

                loadingMode.active = true;

                loadingRecoveryActive = false;

                loadingRecoveryEndsAt =
                    std::chrono::steady_clock::time_point::min();

                pendingPredictionValid = false;
                pendingPredictedGpuMs = 0.0;
            }
            else if (loadingMode.active && !loadingCandidate)
            {
                // Loading-screen timing is no longer sustained.
                loadingMode.active = false;

                loadingRecoveryActive = true;

                loadingRecoveryEndsAt =
                    now + loadingRecoveryDuration;
            }

            if (
                loadingRecoveryActive &&
                now >= loadingRecoveryEndsAt)
            {
                loadingRecoveryActive = false;

                loadingRecoveryEndsAt =
                    std::chrono::steady_clock::time_point::min();

                loadingResolutionApplied = false;
            }

            const bool loadingScreenRecoveryActive =
                loadingRecoveryActive;

            /*
                VRAM does not need to be sampled on every
                compositor frame. Twice per second is enough
                for mode detection.
            */
            const bool gpuMemoryReadDue =
                lastGpuMemoryRead ==
                    std::chrono::steady_clock::
                        time_point::min() ||
                now - lastGpuMemoryRead >=
                    gpuMemoryReadInterval;

            if (gpuMemoryReadDue)
            {
                gpuMemoryMetrics =
                    gpuMemoryReader.read();

                lastGpuMemoryRead = now;

                if (
                    gpuMemoryMetrics.available &&
                    std::isfinite(gpuMemoryMetrics.totalGiB) &&
                    gpuMemoryMetrics.totalGiB > 0.0)
                {
                    detectedTotalVramGiB =
                        gpuMemoryMetrics.totalGiB;
                }
            }

            // ============================================================
            // Refresh automatic Resolution Boundary default
            // ============================================================

            const bool refreshedBoundaryEnabled =
                resolveResolutionBoundaryEnabled(
                    runtimeSettings,
                    detectedTotalVramGiB);

            if (
                effectiveResolutionBoundaryEnabled &&
                !refreshedBoundaryEnabled)
            {
                clearUnsafeResolutionBoundary(
                    unsafeResolution);
            }

            if (
                refreshedBoundaryEnabled !=
                effectiveResolutionBoundaryEnabled)
            {
                std::cout
                    << "[VRPC Settings] Resolution Boundary "
                    << (refreshedBoundaryEnabled
                        ? "enabled"
                        : "disabled")
                    << " based on GPU VRAM.\n";
            }

            effectiveResolutionBoundaryEnabled =
                refreshedBoundaryEnabled;

            // ============================================================
            // Update GPU-dependent defaults when detected VRAM changes
            // ============================================================

            const auto refreshedVramSettings =
                resolveVramSettings(
                    runtimeSettings,
                    detectedTotalVramGiB);

            const bool gpuDefaultsChanged =
                refreshedVramSettings.safetyReservePercent !=
                    effectiveVramSettings.safetyReservePercent ||
                refreshedVramSettings.transitionMinimumHeight !=
                    effectiveVramSettings.transitionMinimumHeight;

            if (gpuDefaultsChanged)
            {
                cancelVramTransition();

                stableVramBudget =
                    ResolutionVramBudget {};

                std::cout
                    << "[VRAM Defaults] GPU-dependent settings updated.\n";
            }

            effectiveVramSettings =
                refreshedVramSettings;

            // ============================================================
            // Resolution-aware VRAM monitoring
            // ============================================================

            ResolutionVramBudget resolutionVramBudget;

            if (
                gpuMemoryMetrics.available &&
                !vramTransition.active &&
                !insideOwnWriteGracePeriod)
            {
                const auto candidateBudget =
                    calculateResolutionVramBudget(
                        resolution.currentWidth,
                        resolution.currentHeight,
                        gpuMemoryMetrics.usedGiB,
                        gpuMemoryMetrics.totalGiB,
                        effectiveVramSettings.safetyReservePercent);

                if (candidateBudget.valid)
                {
                    stableVramBudget = candidateBudget;
                }
            }

            resolutionVramBudget = stableVramBudget;

            if (
                resolutionVramBudget.valid &&
                (
                    lastVramDiagnostic ==
                        std::chrono::steady_clock::time_point::min() ||
                    now - lastVramDiagnostic >=
                        std::chrono::seconds(5)
                ))
            {
                std::cout
                    << "[VRAM Model] "
                    << "Current MP: "
                    << resolutionVramBudget.currentPixels / 1'000'000.0
                    << " | Baseline: "
                    << resolutionVramBudget.baselineGiB
                    << " GiB"
                    << " | Maximum MP: "
                    << resolutionVramBudget.maximumPixels / 1'000'000.0
                    << '\n';

                lastVramDiagnostic = now;
            }

            // ============================================================
            // VRAM Limited detection
            // ============================================================

            // Enter when the current resolution uses at least
            // 70% of the estimated maximum pixel budget.
            constexpr double vramLimitedEntryRatio = 0.80;

            // Exit below 68% to prevent rapid mode switching.
            constexpr double vramLimitedExitRatio = 0.78;

            const double currentVramPixels =
                calculatePixelsForScale(
                    resolution.baseWidth,
                    resolution.baseHeight,
                    controllerMetrics.currentScale);

            const bool vramProximityValid =
                resolutionVramBudget.valid &&
                resolutionVramBudget.maximumPixels > 0.0 &&
                currentVramPixels > 0.0;

            const double vramPixelRatio =
                vramProximityValid
                    ? currentVramPixels /
                    resolutionVramBudget.maximumPixels
                    : 0.0;

            if (!vramProximityValid)
            {
                vramMode.active = vramTransition.active;
            }
            else if (vramTransition.active)
            {
                vramMode.active = true;
            }
            else if (!vramMode.active)
            {
                vramMode.active =
                    vramPixelRatio >= vramLimitedEntryRatio;
            }
            else
            {
                vramMode.active =
                    vramPixelRatio >= vramLimitedExitRatio;
            }

            const auto performanceMode =
                vrpc::core::selectPerformanceMode(
                    dashboardVisible,
                    dashboardRecoveryActive,
                    loadingMode.active,
                    loadingScreenRecoveryActive,
                    vramTransition.active,
                    visualBalanceMode.active,
                    cpuMode.active,
                    defaultBudgetMs,
                    visualBalanceBudgetMs,
                    cpuAdjustedBudgetMs);

            // ============================================================
            // CPU Bottleneck diagnostics
            // ============================================================

            if (
                lastCpuDiagnostic ==
                    std::chrono::steady_clock::time_point::min() ||
                now - lastCpuDiagnostic >=
                    std::chrono::seconds(1))
            {
                std::cout
                    << "[CPU Mode] "
                    << "Active: " << cpuMode.active
                    << " | CPU: " << calibratedCpuMs
                    << "ms | GPU: " << calibratedGpuMs
                    << "ms | Instant CPU budget: "
                    << instantaneousCpuBudgetMs
                    << "ms | Smoothed CPU budget: "
                    << smoothedCpuBudgetMs
                    << "ms | Effective budget: "
                    << performanceMode.effectiveBudgetMs
                    << "ms\n";

                lastCpuDiagnostic = now;
            }

            // ============================================================
            // Apply conservative loading-screen resolution
            // ============================================================

            if (
                performanceMode.active ==
                    vrpc::core::PerformanceMode::LoadingScreen &&
                loadingMode.active &&
                !loadingResolutionApplied &&
                !vramTransition.active &&
                automaticWritesEnabled &&
                !controllerPaused &&
                vrGameActive &&
                observedScaleValid &&
                !externalScaleChangeDetected &&
                !unexpectedScaleMismatch &&
                !presetReloadedThisCycle)
            {
                const std::uint32_t targetHeight =
                    calculateLoadingResolutionHeight(
                        gpuMemoryMetrics.available
                            ? gpuMemoryMetrics.totalGiB
                            : 0.0);

                double targetScale =
                    vrpc::core::calculateScaleForHeight(
                        resolution.baseHeight,
                        targetHeight,
                        controllerConfiguration.minimumScale,
                        controllerConfiguration.maximumScale);

                // Validate loading-screen decreases against VRAM overlap.
                bool loadingVramSafe = true;

                if (
                    resolutionVramBudget.valid &&
                    targetScale < controllerMetrics.currentScale)
                {
                    const auto decreasePlan =
                        planVramDecrease(
                            controllerMetrics.currentScale,
                            targetScale,
                            controllerConfiguration.minimumScale,
                            resolution.baseWidth,
                            resolution.baseHeight,
                            resolutionVramBudget);

                    if (decreasePlan.valid)
                    {
                        targetScale =
                            decreasePlan.destinationScale;
                    }
                    else
                    {
                        loadingVramSafe = false;

                        lastCommandStatus =
                            "Loading Screen resolution change blocked: "
                            "no VRAM-safe destination exists.";
                    }
                }

                const bool loadingResolutionAlreadySet =
                    !isMeaningfulResolutionChange(
                        controllerMetrics.currentScale,
                        targetScale,
                        resolution.baseHeight,
                        20);

                if (
                    loadingVramSafe &&
                    std::isfinite(targetScale) &&
                    targetScale > 0.0 &&
                    !loadingResolutionAlreadySet)
                {
                    std::string applyMessage;

                    if (
                        resolutionBackend.applyScale(
                            targetScale,
                            applyMessage))
                    {
                        loadingResolutionApplied = true;

                        expectedSteamVrScale = targetScale;
                        lastVrpcScaleWrite = now;

                        externalScaleMismatchCount = 0;

                        // Cancel the previous experiment.
                        resolutionExperiment =
                            vrpc::core::ResolutionExperiment {};

                        experimentCompletedAt =
                            std::chrono::steady_clock::
                                time_point::min();

                        pendingPredictionValid = false;
                        pendingPredictedGpuMs = 0.0;

                        experimentInterrupted = true;

                        // Discard measurements from the old resolution.
                        totalGpu.clear();
                        sceneGpu.clear();
                        appCpu.clear();

                        fastTotalGpu.clear();
                        fastSceneGpu.clear();

                        resetGpuTimingSelection(
                            sceneGpuPreferred,
                            sceneGpuDiscrepancySamples,
                            sceneGpuRecoverySamples);

                        vrpc::core::resetController(
                            automaticControllerState);

                        lastCommandStatus =
                            "Loading Screen Mode: " +
                            applyMessage;
                    }
                }
                else if (loadingVramSafe)
                {
                    loadingResolutionApplied = true;
                }
            }

            // ============================================================
            // CPU Bottleneck unsafe-boundary management
            // ============================================================

            const bool cpuBottleneckModeActive =
                performanceMode.active ==
                    vrpc::core::PerformanceMode::CpuBottleneck;

            if (cpuBottleneckModeActive)
            {
                // Detect the beginning of CPU Bottleneck mode.
                if (
                    cpuBottleneckModeStartedAt ==
                        std::chrono::steady_clock::time_point::min())
                {
                    cpuBottleneckModeStartedAt = now;

                    cpuBottleneckBoundaryCleared = false;

                    /*
                        CPU Bottleneck changes the effective GPU budget.

                        Allow existing unsafe boundaries to expire
                        without requiring a scene change.
                    */
                    notifyUnsafeResolutionSceneChange(
                        unsafeResolution,
                        now);
                }
            }
            else
            {
                // CPU Bottleneck mode is no longer selected.
                cpuBottleneckModeStartedAt =
                    std::chrono::steady_clock::time_point::min();

                cpuBottleneckBoundaryCleared = false;
            }

            const double effectiveBudgetMs =
                performanceMode.effectiveBudgetMs;

            const bool nearVisualBalanceTarget =
                visualBalanceTargetValid &&
                resolution.currentHeight > 0 &&
                resolution.currentHeight <=
                    preset.targetResolutionHeight +
                        visualBalanceHeightTolerance;

            const bool visualBalanceTargetOverloaded =
                nearVisualBalanceTarget &&
                measurementWindowReady &&
                !insideOwnWriteGracePeriod &&
                !dashboardVisible &&
                !dashboardRecoveryActive &&
                !presetReloadedThisCycle &&
                observedScaleValid &&
                !unexpectedScaleMismatch &&
                std::abs(
                    observedSteamVrScale -
                    visualBalanceScale) < 0.001 &&
                totalGpu.count() >= 45 &&
                std::isfinite(effectiveGpuMs) &&
                effectiveGpuMs >
                    visualBalanceMaximumGpuMs * 1.03;

            if (visualBalanceTargetOverloaded)
            {
                if (
                    visualBalanceTargetOverloadStartedAt ==
                        std::chrono::steady_clock::time_point::min())
                {
                    visualBalanceTargetOverloadStartedAt = now;
                }
            }
            else
            {
                visualBalanceTargetOverloadStartedAt =
                    std::chrono::steady_clock::time_point::min();
            }

            const bool visualBalanceTargetOverloadConfirmed =
                visualBalanceTargetOverloadStartedAt !=
                    std::chrono::steady_clock::time_point::min() &&
                now - visualBalanceTargetOverloadStartedAt >=
                    visualBalanceTargetOverloadDuration;

            // Calculate a fast GPU frame-time estimate.
            double fastEffectiveGpuMs = 0.0;

            const bool fastTotalReady =
                fastTotalGpu.count() >= 10 &&
                std::isfinite(fastTotalGpu.average()) &&
                fastTotalGpu.average() > 0.0;

            const bool fastSceneReady =
                fastSceneGpu.count() >= 10 &&
                std::isfinite(fastSceneGpu.average()) &&
                fastSceneGpu.average() > 0.0;

            if (sceneGpuPreferred)
            {
                if (fastTotalReady && fastSceneReady)
                {
                    fastEffectiveGpuMs =
                        std::max(
                            fastTotalGpu.average(),
                            fastSceneGpu.average());
                }
            }
            else if (fastTotalReady)
            {
                fastEffectiveGpuMs =
                    fastTotalGpu.average();
            }

            const bool unsafeResolutionRecorded =
                effectiveResolutionBoundaryEnabled &&
                !presetReloadedThisCycle &&
                vrGameActive &&
                !dashboardVisible &&
                !dashboardRecoveryActive &&
                !loadingMode.active &&
                !loadingScreenRecoveryActive &&
                updateUnsafeResolutionState(
                    unsafeResolution,
                    controllerMetrics.currentScale,
                    resolution.currentHeight,
                    effectiveGpuMs,
                    totalGpu.count(),
                    effectiveBudgetMs,
                    resolution.baseHeight,
                    preset.targetResolutionHeight,
                    controllerConfiguration.minimumScale,
                    controllerConfiguration.maximumScale,
                    now);

            /*
                While CPU Bottleneck mode is active,
                newly recorded unsafe boundaries should receive
                an expiration timer automatically.
            */
            if (
                cpuBottleneckModeActive &&
                unsafeResolutionRecorded)
            {
                notifyUnsafeResolutionSceneChange(
                    unsafeResolution,
                    now);
            }

            // ============================================================
            // Clear unsafe boundary after sustained CPU limitation
            // ============================================================

            const bool cpuBoundaryClearTimeReached =
                cpuBottleneckModeActive &&
                cpuBottleneckModeStartedAt !=
                    std::chrono::steady_clock::time_point::min() &&
                now - cpuBottleneckModeStartedAt >=
                    cpuBoundaryClearDuration;

            const bool cpuSignificantlySlowerThanGpu =
                cpuTimingAvailable &&
                gpuTimingAvailable &&
                calibratedCpuMs >=
                    calibratedGpuMs * cpuBoundaryClearRatio;

            if (
                cpuBoundaryClearTimeReached &&
                cpuSignificantlySlowerThanGpu &&
                !cpuBottleneckBoundaryCleared)
            {
                clearUnsafeResolutionBoundary(
                    unsafeResolution);

                cpuBottleneckBoundaryCleared = true;

                automaticControllerState.reason =
                    "Unsafe resolution boundary cleared after "
                    "sustained CPU bottleneck detection.";
            }

            if (unsafeResolutionRecorded)
            {
                automaticControllerState.reason =
                    "The current resolution remained above the "
                    "GPU frame-time budget and was temporarily "
                    "marked unsafe.";
            }

            if (
                !vrGameActive ||
                dashboardVisible ||
                dashboardRecoveryActive
            )
            {
                clearUnsafeConfirmation(
                    unsafeResolution);
            }

            auto effectiveControllerConfiguration =
                controllerConfiguration;

            const double effectiveTargetFps =
                effectiveBudgetMs > 0.0
                    ? 1000.0 /
                        effectiveBudgetMs
                    : controllerConfiguration.targetFps;

            effectiveControllerConfiguration.targetFps =
                effectiveTargetFps;

            const bool experimentWindowReady =
                totalGpu.count() >= 45 &&
                sceneGpu.count() >= 45 &&
                appCpu.count() >= 45;

            const auto experimentResult =
                vrpc::core::evaluateExperiment(
                    resolutionExperiment,
                    effectiveGpuMs,
                    averageCpuMs,
                    estimatedFps,
                    effectiveTargetFps,
                    experimentWindowReady,
                    now);

            /*
                Train the adaptive GPU model using completed
                resolution experiments.

                Both measurements must correspond to known
                resolution scales.
            */

            TrainingSample trainingSample;

            trainingSample.previousScale =
                resolutionExperiment.previousScale;

            trainingSample.appliedScale =
                resolutionExperiment.appliedScale;

            trainingSample.observedScale =
                controllerMetrics.currentScale;

            trainingSample.baselineGpuMs =
                resolutionExperiment.baselineGpuMs;

            trainingSample.currentGpuMs =
                effectiveGpuMs;

            trainingSample.totalGpuSamples =
                totalGpu.count();

            trainingSample.sceneGpuSamples =
                sceneGpu.count();

            trainingSample.cpuSamples =
                appCpu.count();

            trainingSample.experimentCompleted =
                experimentResult.complete;

            trainingSample.experimentAccepted =
                experimentResult.accepted;

            trainingSample.sameTimingSource =
                experimentUsedSceneGpu ==
                    sceneGpuPreferred;

            trainingSample.sameApplication =
                sceneProcessId != 0 &&
                experimentSceneProcessId ==
                    sceneProcessId;

            trainingSample.dashboardVisible =
                dashboardVisible;

            trainingSample.loadingScreenActive =
                loadingMode.active ||
                loadingScreenRecoveryActive;

            trainingSample.dashboardRecovering =
                dashboardRecoveryActive;

            trainingSample.presetChanged =
                presetReloadedThisCycle;

            trainingSample.controllerPaused =
                controllerPaused || experimentInterrupted;

            trainingSample.externalScaleChanged =
                externalScaleChangeDetected;

            trainingSample.sceneChanged =
                experimentSceneChanged;

            // Validate the entire observation before learning.
            if (isTrainingSampleValid(trainingSample))
            {
                // Evaluate prediction accuracy before updating.
                if (pendingPredictionValid)
                {
                    adaptivePrediction.recordPredictionAccuracy(
                        pendingPredictedGpuMs,
                        effectiveGpuMs);
                }

                // Train using the completed experiment.
                adaptivePrediction.observe(
                    trainingSample.previousScale,
                    trainingSample.baselineGpuMs,
                    trainingSample.appliedScale,
                    trainingSample.currentGpuMs);
            }

            if (experimentResult.complete)
            {
                pendingPredictionValid = false;
                pendingPredictedGpuMs = 0.0;
            }

            const auto bottleneck =
                vrpc::core::classifyBottleneck(
                    controllerMetrics,
                    effectiveTargetFps,
                    cpuMode.active);

            const bool experimentActive =
                resolutionExperiment.status ==
                    vrpc::core::ExperimentStatus::
                        WaitingForFreshSamples ||
                resolutionExperiment.status ==
                    vrpc::core::ExperimentStatus::
                        Evaluating;

            // Only inspect stable, comparable GPU measurements.
            const bool stableMeasurementReady =
                vrGameActive &&
                measurementWindowReady &&
                experimentWindowReady &&
                !experimentActive &&
                !dashboardVisible &&
                !dashboardRecoveryActive &&
                !presetReloadedThisCycle &&
                !controllerPaused &&
                observedScaleValid &&
                std::isfinite(effectiveGpuMs) &&
                effectiveGpuMs > 0.0 &&
                !insideOwnWriteGracePeriod &&
                resolutionExperiment.status ==
                    vrpc::core::ExperimentStatus::Idle;

            if (stableMeasurementReady)
            {
                const bool sameScale =
                    std::abs(
                        observedSteamVrScale -
                        previousStableScale) < 0.001;

                const bool sameTimingSource =
                    sceneGpuPreferred ==
                        previousTimingSourceWasScene;

                if (
                    lastPassivePredictionCheck ==
                        std::chrono::steady_clock::time_point::min() ||
                    now - lastPassivePredictionCheck >=
                        std::chrono::seconds(2)
                )
                {
                    adaptivePrediction.observeStablePerformance(
                        observedSteamVrScale,
                        effectiveGpuMs);

                    lastPassivePredictionCheck = now;
                }

                if (
                    previousStableGpuMs > 0.0 &&
                    sameScale &&
                    sameTimingSource)
                {
                    const double gpuDifference =
                        std::abs(
                            effectiveGpuMs - previousStableGpuMs)
                        / previousStableGpuMs;

                    // Gradually update the baseline when stable.
                    if (gpuDifference < 0.10)
                    {
                        constexpr double baselineLearningRate = 0.05;

                        previousStableGpuMs =
                            previousStableGpuMs *
                                (1.0 - baselineLearningRate) +
                            effectiveGpuMs *
                                baselineLearningRate;
                    }

                    if (significantGpuChange(
                        previousStableGpuMs,
                        effectiveGpuMs))
                    {
                        ++sceneChangeSamples;
                    }
                    else
                    {
                        sceneChangeSamples = 0;
                    }

                    if (sceneChangeSamples >= 2)
                    {
                        // The current scene differs significantly
                        // from the previously established baseline.
                        adaptivePrediction.invalidateConfidence();

                        // Start the unsafe-boundary expiration timer.
                        notifyUnsafeResolutionSceneChange(
                            unsafeResolution,
                            now);

                        // Adopt the new GPU timing baseline.
                        previousStableGpuMs = effectiveGpuMs;
                        previousStableScale = observedSteamVrScale;

                        // Reset the confirmation counter.
                        sceneChangeSamples = 0;
                    }
                }
                else
                {
                    previousStableGpuMs = effectiveGpuMs;
                    previousStableScale = observedSteamVrScale;

                    previousTimingSourceWasScene =
                        sceneGpuPreferred;

                    sceneChangeSamples = 0;
                }
            }

            const bool modeSuspendsController =
                performanceMode.suspendOrdinaryControl;

            const bool policyPaused =
                controllerPaused ||
                experimentActive ||
                modeSuspendsController ||
                vramTransition.active;

            auto automaticOutput =
                vrpc::core::updateController(
                    automaticControllerState,
                    effectiveControllerConfiguration,
                    controllerMetrics,
                    bottleneck,
                    measurementWindowReady,
                    policyPaused,
                    runtimeSettings.aggressiveModeEnabled,
                    now);

            // ============================================================
            // Visual Balance target-resolution protection
            // ============================================================

            if (
                visualBalanceTargetValid &&
                automaticOutput.issueAction &&
                automaticOutput.action ==
                    vrpc::core::ControllerAction::Decrease)
            {
                const double currentScale =
                    controllerMetrics.currentScale;

                const double requestedScale =
                    automaticOutput.requestedScale;

                const bool mayDecreaseBelowTarget =
                    predictedTargetOverBudget ||
                    visualBalanceTargetOverloadConfirmed;

                if (
                    requestedScale < visualBalanceScale &&
                    !mayDecreaseBelowTarget)
                {
                    if (currentScale > visualBalanceScale)
                    {
                        automaticOutput.requestedScale =
                            visualBalanceScale;

                        automaticOutput.reason =
                            "Visual Balance is stopping at the "
                            "target resolution for GPU validation.";
                    }
                    else
                    {
                        automaticOutput.action =
                            vrpc::core::ControllerAction::Hold;

                        automaticOutput.issueAction = false;

                        automaticOutput.requestedScale =
                            currentScale;

                        automaticOutput.reason =
                            "Visual Balance is preserving the target "
                            "resolution until overload is confirmed.";
                    }
                }
            }

            // ============================================================
            // Visual Balance target-resolution restoration
            // ============================================================

            const bool belowVisualBalanceTarget =
                visualBalanceTargetValid &&
                resolution.currentHeight > 0 &&
                resolution.currentHeight <
                    preset.targetResolutionHeight;

            const double predictedTargetGpuMs =
                adaptivePrediction.trained
                    ? adaptivePrediction.predictGpuMs(
                        visualBalanceScale)
                    : 0.0;

            const bool learnedTargetPredictionReliable =
                adaptivePrediction.confidence() !=
                    vrpc::core::PredictionConfidence::Low &&
                std::isfinite(predictedTargetGpuMs) &&
                predictedTargetGpuMs > 0.0;

            const double fallbackTargetGpuMs =
                effectiveGpuMs *
                (
                    visualBalanceScale /
                    controllerMetrics.currentScale
                );

            const double estimatedTargetGpuMs =
                learnedTargetPredictionReliable
                    ? predictedTargetGpuMs
                    : fallbackTargetGpuMs;

            const bool targetLikelySustainable =
                std::isfinite(estimatedTargetGpuMs) &&
                estimatedTargetGpuMs > 0.0 &&
                estimatedTargetGpuMs <=
                    visualBalanceMaximumGpuMs * 0.95;

            if (
                belowVisualBalanceTarget &&
                targetLikelySustainable &&
                automaticWritesEnabled &&
                !policyPaused &&
                measurementWindowReady &&
                !experimentActive &&
                performanceMode.permitResolutionIncrease &&
                !vramTransition.active &&
                !externalScaleChangeDetected &&
                !unexpectedScaleMismatch)
            {
                automaticOutput.action =
                    vrpc::core::ControllerAction::Increase;

                automaticOutput.issueAction = true;

                automaticOutput.requestedScale =
                    visualBalanceScale;

                automaticOutput.reason =
                    "Visual Balance is restoring the user's "
                    "target resolution.";
            }

            // Experimental predictive resolution increases.
            constexpr bool enablePredictiveIncreases = true;

            if (
                enablePredictiveIncreases &&
                automaticOutput.issueAction &&
                automaticOutput.action ==
                    vrpc::core::ControllerAction::Increase &&
                !policyPaused &&
                measurementWindowReady &&
                experimentWindowReady &&
                std::isfinite(effectiveGpuMs) &&
                effectiveGpuMs > 0.0 &&
                std::isfinite(effectiveTargetFps) &&
                effectiveTargetFps > 0.0)
            {
                const double targetGpuMs =
                    (900.0 / effectiveTargetFps) * 0.99;

                double predictedScale =
                    controllerMetrics.currentScale;

                const auto confidence =
                    adaptivePrediction.confidence();

                const bool learnedModelReady =
                    adaptivePrediction.trained &&
                    adaptivePrediction.observations >= 3 &&
                    confidence !=
                        vrpc::core::PredictionConfidence::Low;

                if (learnedModelReady)
                {
                    predictedScale =
                        adaptivePrediction.predictScale(
                            targetGpuMs,
                            controllerMetrics.currentScale,
                            controllerConfiguration.maximumScale);

                    // Small experimental boost for reliable predictions.
                    constexpr double predictionBoost = 1.05;

                    if (
                        confidence ==
                            vrpc::core::PredictionConfidence::High &&
                        predictedScale >
                            controllerMetrics.currentScale)
                    {
                        predictedScale =
                            std::min(
                                predictedScale * predictionBoost,
                                controllerConfiguration.maximumScale);
                    }
                }
                else
                {
                    predictedScale =
                        calculatePredictedIncreaseScale(
                            controllerMetrics.currentScale,
                            effectiveGpuMs,
                            effectiveTargetFps,
                            controllerConfiguration.maximumScale);
                }

                // Determine maximum permitted jump.
                // Set this to the same as Low
                double maximumJumpMultiplier = 1.75;

                switch (confidence)
                {
                    case vrpc::core::PredictionConfidence::High:
                        maximumJumpMultiplier = 10.00;
                        break;

                    case vrpc::core::PredictionConfidence::Medium:
                        maximumJumpMultiplier = 3.00;
                        break;

                    case vrpc::core::PredictionConfidence::Low:
                    default:
                        maximumJumpMultiplier = 1.75;
                        break;
                }

                // Apply confidence-based safety limit.
                const double maximumAllowedScale =
                    std::min(
                        controllerConfiguration.maximumScale,
                        controllerMetrics.currentScale *
                            maximumJumpMultiplier);

                predictedScale = std::clamp(
                    predictedScale,
                    controllerMetrics.currentScale,
                    maximumAllowedScale);

                // Use the prediction when it exceeds the
                // original controller proposal.
                if (
                    std::isfinite(predictedScale) &&
                    predictedScale >
                        automaticOutput.requestedScale)
                {
                    automaticOutput.requestedScale =
                        predictedScale;

                    automaticOutput.reason =
                        "Confidence-aware predictive resolution "
                        "increase proposed.";
                }

                // Apply the limit even to the original proposal.
                automaticOutput.requestedScale =
                    std::min(
                        automaticOutput.requestedScale,
                        maximumAllowedScale);
            }

            if (
                automaticOutput.action ==
                    vrpc::core::ControllerAction::
                        Increase &&
                !performanceMode
                    .permitResolutionIncrease
            )
            {
                automaticOutput.action =
                    vrpc::core::ControllerAction::Hold;

                automaticOutput.issueAction =
                    false;

                automaticOutput.requestedScale =
                    controllerMetrics.currentScale;

                automaticOutput.reason =
                    performanceMode.reason;
            }

            // ============================================================
            // Avoid unnecessary increases at the protected target boundary
            // ============================================================

            const bool atProtectedBoundary =
                effectiveResolutionBoundaryEnabled &&
                unsafeResolution.lowestHeight.has_value() &&
                preset.targetResolutionHeight <
                    std::numeric_limits<std::uint32_t>::max() &&
                *unsafeResolution.lowestHeight <=
                    preset.targetResolutionHeight + 1 &&
                resolution.currentHeight >=
                    preset.targetResolutionHeight;

            if (
                atProtectedBoundary &&
                automaticOutput.issueAction &&
                automaticOutput.action ==
                    vrpc::core::ControllerAction::Increase)
            {
                automaticOutput.action =
                    vrpc::core::ControllerAction::Hold;

                automaticOutput.issueAction = false;

                automaticOutput.requestedScale =
                    controllerMetrics.currentScale;

                automaticOutput.reason =
                    "The target resolution has been reached "
                    "and the unsafe boundary prevents further increases.";

                automaticControllerState.conditionActive = false;
            }

            const bool restoringVisualBalanceTarget =
                visualBalanceTargetValid &&
                automaticOutput.issueAction &&
                automaticOutput.action ==
                    vrpc::core::ControllerAction::Increase &&
                resolution.currentHeight <
                    preset.targetResolutionHeight &&
                std::abs(
                    automaticOutput.requestedScale -
                    visualBalanceScale) < 0.001;

            if (
                automaticOutput.issueAction &&
                automaticOutput.action ==
                    vrpc::core::ControllerAction::Increase)
            {
                const double originalRequestedScale =
                    automaticOutput.requestedScale;

                const double safeRequestedScale =
                    effectiveResolutionBoundaryEnabled
                        ? clampIncreaseToSafeScale(
                            unsafeResolution,
                            controllerMetrics.currentScale,
                            originalRequestedScale,
                            resolution.baseHeight,
                            preset.targetResolutionHeight)
                        : originalRequestedScale;

                // Check whether the destination was restricted.
                const bool increaseWasClamped =
                    safeRequestedScale <
                        originalRequestedScale - 0.0001;

                automaticOutput.requestedScale =
                    safeRequestedScale;

                // Check whether the proposed increase is meaningful.
                const bool meaningfulIncrease =
                    safeRequestedScale >
                        controllerMetrics.currentScale &&
                    (
                        restoringVisualBalanceTarget ||
                        isMeaningfulResolutionChange(
                            controllerMetrics.currentScale,
                            safeRequestedScale,
                            resolution.baseHeight,
                            50)
                    );

                if (!meaningfulIncrease)
                {
                    automaticOutput.action =
                        vrpc::core::ControllerAction::Hold;

                    automaticOutput.issueAction = false;

                    automaticOutput.requestedScale =
                        controllerMetrics.currentScale;

                    automaticOutput.reason =
                        "Resolution increase skipped because "
                        "the proposed change is too small.";

                    automaticControllerState.conditionActive = false;
                }
                else if (increaseWasClamped)
                {
                    automaticOutput.reason =
                        "Predicted increase clamped to the highest "
                        "permitted resolution below the unsafe boundary.";
                }
            }

            if (
                automaticOutput.action ==
                    vrpc::core::ControllerAction::
                        Decrease &&
                !performanceMode
                    .permitResolutionDecrease
            )
            {
                automaticOutput.action =
                    vrpc::core::ControllerAction::Hold;

                automaticOutput.issueAction =
                    false;

                automaticOutput.requestedScale =
                    controllerMetrics.currentScale;

                automaticOutput.reason =
                    performanceMode.reason;
            }

            if (
                vramTransition.active &&
                automaticOutput.action ==
                    vrpc::core::ControllerAction::Increase
            )
            {
                automaticOutput.action =
                    vrpc::core::ControllerAction::
                        Hold;

                automaticOutput.issueAction =
                    false;

                automaticOutput.requestedScale =
                    controllerMetrics.currentScale;

                automaticOutput.reason =
                    "VRAM Limited mode is active. "
                    "Resolution increases are blocked until "
                    "dedicated GPU memory usage recovers.";

                automaticControllerState.conditionActive =
                    false;
            }

            std::string automaticWriteBlockReason;

            if (!automaticWritesEnabled)
            {
                automaticWriteBlockReason =
                    "Automatic writes are disabled.";
            }
            else if (controllerPaused)
            {
                automaticWriteBlockReason =
                    "Automatic control is paused.";
            }
            else if (dashboardVisible)
            {
                automaticWriteBlockReason =
                    "SteamVR dashboard is visible.";
            }
            else if (!measurementWindowReady)
            {
                automaticWriteBlockReason =
                    "Waiting for timing samples.";
            }
            else if (experimentActive)
            {
                automaticWriteBlockReason =
                    "A resolution experiment is active.";
            }
            else if (!automaticOutput.issueAction)
            {
                automaticWriteBlockReason =
                    "The policy has not confirmed an action.";
            }
            else
            {
                automaticWriteBlockReason =
                    "Automatic write is permitted.";
            }

            /*
                Final safety validation.

                An increase should never reach an active unsafe
                boundary, including after any earlier adjustments
                to the proposed destination.
            */
            if (
                effectiveResolutionBoundaryEnabled &&
                automaticOutput.issueAction &&
                automaticOutput.action ==
                    vrpc::core::ControllerAction::Increase &&
                wouldCrossUnsafeBoundary(
                    unsafeResolution,
                    automaticOutput.requestedScale,
                    resolution.baseHeight,
                    preset.targetResolutionHeight))
            {
                // Fail safely if the destination is still unsafe.
                automaticOutput.action =
                    vrpc::core::ControllerAction::Hold;

                automaticOutput.issueAction = false;

                automaticOutput.requestedScale =
                    controllerMetrics.currentScale;

                automaticOutput.reason =
                    "Final safety validation rejected an unsafe "
                    "resolution increase.";

                automaticControllerState.conditionActive = false;
            }

            // ============================================================
            // Emergency GPU overload protection
            // ============================================================

            bool emergencyDecreaseApplied = false;

            const bool emergencyAllowed =
                automaticWritesEnabled &&
                !controllerPaused &&
                vrGameActive &&
                !dashboardVisible &&
                !dashboardRecoveryActive &&
                !modeSuspendsController &&
                performanceMode.permitResolutionDecrease &&
                !externalScaleChangeDetected &&
                !presetReloadedThisCycle &&
                observedScaleValid &&
                !unexpectedScaleMismatch &&
                std::isfinite(effectiveBudgetMs) &&
                effectiveBudgetMs > 0.0 &&
                std::isfinite(fastEffectiveGpuMs) &&
                fastEffectiveGpuMs > 0.0 &&
                std::isfinite(controllerMetrics.currentScale) &&
                controllerMetrics.currentScale >
                    controllerConfiguration.minimumScale + 0.001;

            const bool emergencyOverBudget =
                emergencyAllowed &&
                fastEffectiveGpuMs >
                    effectiveBudgetMs *
                        emergencyGpuBudgetMultiplier;

            const bool emergencyCooldownActive =
                lastEmergencyDecreaseAt !=
                    std::chrono::steady_clock::time_point::min() &&
                now - lastEmergencyDecreaseAt <
                    emergencyDecreaseCooldown;

            if (!emergencyOverBudget || emergencyCooldownActive)
            {
                emergencyOverloadStartedAt =
                    std::chrono::steady_clock::time_point::min();
            }
            else
            {
                if (
                    emergencyOverloadStartedAt ==
                    std::chrono::steady_clock::time_point::min())
                {
                    emergencyOverloadStartedAt = now;
                }

                const bool emergencyConfirmed =
                    now - emergencyOverloadStartedAt >=
                        emergencyConfirmationDuration;

                if (emergencyConfirmed)
                {
                    const double previousScale =
                        controllerMetrics.currentScale;

                    // Estimate a useful decrease from the overload ratio.
                    // Leave some additional performance headroom.
                    const double targetGpuMs =
                        effectiveBudgetMs * 0.90;

                    const double scaleRatio =
                        targetGpuMs / fastEffectiveGpuMs;

                    // Allow larger emergency decreases when GPU
                    // frame times are significantly over budget.
                    const double decreaseMultiplier =
                        std::clamp(
                            scaleRatio,
                            0.30,
                            0.85);

                    double requestedScale =
                        std::clamp(
                            previousScale * decreaseMultiplier,
                            controllerConfiguration.minimumScale,
                            previousScale);

                    // Protect the Visual Balance target unless
                    // overload has been confirmed or reliably predicted.
                    if (
                        visualBalanceTargetValid &&
                        !predictedTargetOverBudget &&
                        !visualBalanceTargetOverloadConfirmed &&
                        previousScale > visualBalanceScale)
                    {
                        requestedScale =
                            std::max(
                                requestedScale,
                                visualBalanceScale);
                    }

                    // ============================================================
                    // Validate emergency decrease against VRAM overlap
                    // ============================================================

                    bool emergencyVramSafe = true;

                    if (resolutionVramBudget.valid)
                    {
                        const auto decreasePlan =
                            planVramDecrease(
                                previousScale,
                                requestedScale,
                                controllerConfiguration.minimumScale,
                                resolution.baseWidth,
                                resolution.baseHeight,
                                resolutionVramBudget);

                        if (decreasePlan.valid)
                        {
                            requestedScale =
                                decreasePlan.destinationScale;

                            if (decreasePlan.forcedMinimum)
                            {
                                std::cout
                                    << "[VRAM Recovery] Emergency decrease "
                                    "requires the preset minimum. "
                                    "VRAM overlap may temporarily exceed "
                                    "the estimated budget.\n";
                            }
                        }
                        else
                        {
                            emergencyVramSafe = false;

                            lastCommandStatus =
                                "Emergency decrease blocked: "
                                "no acceptable destination exists.";
                        }
                    }

                    if (
                        emergencyVramSafe &&
                        requestedScale < previousScale - 0.0001)
                    {
                        std::string applyMessage;

                        if (
                            resolutionBackend.applyScale(
                                requestedScale,
                                applyMessage))
                        {
                            const std::uint32_t previousHeight =
                                vrpc::core::calculateScaledDimension(
                                    resolution.baseHeight,
                                    previousScale);

                            // Retain the existing unsafe-boundary
                            // protection for overloaded resolutions.
                            if (effectiveResolutionBoundaryEnabled)
                            {
                                recordUnsafeResolution(
                                    unsafeResolution,
                                    previousHeight,
                                    resolution.baseHeight,
                                    preset.targetResolutionHeight,
                                    controllerConfiguration.minimumScale,
                                    controllerConfiguration.maximumScale,
                                    fastEffectiveGpuMs,
                                    effectiveBudgetMs,
                                    now);
                            }

                            // CPU Bottleneck boundaries should expire automatically.
                            if (cpuBottleneckModeActive)
                            {
                                notifyUnsafeResolutionSceneChange(
                                    unsafeResolution,
                                    now);
                            }

                            // Cancel any experiment that was interrupted.
                            // Do not train using incomplete measurements.
                            resolutionExperiment =
                                vrpc::core::ResolutionExperiment {};

                            experimentCompletedAt =
                                std::chrono::steady_clock::
                                    time_point::min();

                            pendingPredictionValid = false;
                            pendingPredictedGpuMs = 0.0;

                            experimentInterrupted = true;
                            experimentSceneChanged = false;

                            // Update our expected SteamVR resolution.
                            expectedSteamVrScale = requestedScale;
                            lastVrpcScaleWrite = now;
                            externalScaleMismatchCount = 0;

                            // Discard measurements from the
                            // previous resolution.
                            totalGpu.clear();
                            sceneGpu.clear();
                            appCpu.clear();

                            fastTotalGpu.clear();
                            fastSceneGpu.clear();

                            // Preserve timing-source selection, but
                            // reset its switching history.
                            sceneGpuDiscrepancySamples = 0;
                            sceneGpuRecoverySamples = 0;

                            // Prevent stale normal-policy proposals
                            // from immediately following this decrease.
                            automaticControllerState.conditionActive =
                                false;

                            automaticControllerState.conditionStartedAt =
                                vrpc::core::Clock::time_point::min();

                            automaticControllerState.lastActionAt =
                                now;

                            automaticControllerState.phase =
                                vrpc::core::ControllerPhase::Settle;

                            automaticControllerState.reason =
                                "Emergency GPU overload protection "
                                "reduced rendering resolution.";

                            automaticOutput.action =
                                vrpc::core::ControllerAction::Decrease;

                            automaticOutput.issueAction = true;
                            automaticOutput.requestedScale =
                                requestedScale;

                            automaticOutput.reason =
                                "Emergency GPU overload decrease applied.";

                            lastEmergencyDecreaseAt = now;
                            emergencyDecreaseApplied = true;

                            lastCommandStatus =
                                "Emergency decrease: " + applyMessage;

                            // Require a new sustained overload before
                            // another emergency decrease.
                            emergencyOverloadStartedAt =
                                std::chrono::steady_clock::
                                    time_point::min();
                        }
                        else
                        {
                            lastCommandStatus =
                                "Emergency decrease failed: " +
                                applyMessage;

                            emergencyOverloadStartedAt =
                                std::chrono::steady_clock::
                                    time_point::min();
                        }
                    }
                }
            }

            // ============================================================
            // Clamp automatic decreases to the VRAM overlap budget
            // ============================================================

            if (
                automaticOutput.issueAction &&
                automaticOutput.action ==
                    vrpc::core::ControllerAction::Decrease &&
                resolutionVramBudget.valid)
            {
                const auto decreasePlan =
                    planVramDecrease(
                        controllerMetrics.currentScale,
                        automaticOutput.requestedScale,
                        controllerConfiguration.minimumScale,
                        resolution.baseWidth,
                        resolution.baseHeight,
                        resolutionVramBudget);

                if (!decreasePlan.valid)
                {
                    automaticOutput.action =
                        vrpc::core::ControllerAction::Hold;

                    automaticOutput.issueAction = false;

                    automaticOutput.requestedScale =
                        controllerMetrics.currentScale;

                    automaticOutput.reason =
                        "No VRAM-safe one-step resolution decrease "
                        "is available.";

                    automaticControllerState.conditionActive =
                        false;
                }
                else
                {
                    automaticOutput.requestedScale =
                        decreasePlan.destinationScale;

                    if (decreasePlan.forcedMinimum)
                    {
                        automaticOutput.reason =
                            "VRAM overlap capacity is insufficient. "
                            "Attempting recovery at the preset minimum "
                            "resolution.";

                        std::cout
                            << "[VRAM Recovery] Normal decrease could not "
                            "fit within the overlap budget. "
                            "Attempting preset minimum resolution.\n";
                    }
                    else if (decreasePlan.clamped)
                    {
                        automaticOutput.reason =
                            "Resolution decrease adjusted to avoid "
                            "exceeding the estimated VRAM overlap budget.";
                    }
                }
            }

            // ============================================================
            // Prevent insignificant automatic resolution changes
            // ============================================================

            if (
                automaticOutput.issueAction &&
                (
                    automaticOutput.action ==
                        vrpc::core::ControllerAction::Increase ||
                    automaticOutput.action ==
                        vrpc::core::ControllerAction::Decrease
                )
            )
            {
                const std::uint32_t minimumChangeHeight =
                    automaticOutput.action ==
                        vrpc::core::ControllerAction::Decrease
                            ? 10U
                            : 50U;

                const bool meaningfulChange =
                    (
                        restoringVisualBalanceTarget ||
                        isMeaningfulResolutionChange(
                            controllerMetrics.currentScale,
                            automaticOutput.requestedScale,
                            resolution.baseHeight,
                            minimumChangeHeight)
                    );

                const bool reachingMinimumScale =
                    automaticOutput.action ==
                        vrpc::core::ControllerAction::Decrease &&
                    automaticOutput.requestedScale <=
                        controllerConfiguration.minimumScale + 0.0001;

                if (!meaningfulChange && !reachingMinimumScale)
                {
                    automaticOutput.action =
                        vrpc::core::ControllerAction::Hold;

                    automaticOutput.issueAction = false;

                    automaticOutput.requestedScale =
                        controllerMetrics.currentScale;

                    automaticOutput.reason =
                        "Automatic resolution change skipped "
                        "because the difference is below 20p.";

                    automaticControllerState.conditionActive = false;
                }
            }

            // ============================================================
            // VRAM-aware automatic resolution increases
            // ============================================================

            bool stagedVramIncreaseStarted = false;

            if (
                !vramTransition.active &&
                !emergencyDecreaseApplied &&
                automaticWritesEnabled &&
                !controllerPaused &&
                !dashboardVisible &&
                !externalScaleChangeDetected &&
                !unexpectedScaleMismatch &&
                resolutionVramBudget.valid &&
                automaticOutput.issueAction &&
                automaticOutput.action ==
                    vrpc::core::ControllerAction::Increase)
            {
                const auto plan =
                    planVramTransition(
                        controllerMetrics.currentScale,
                        automaticOutput.requestedScale,
                        controllerConfiguration.minimumScale,
                        controllerConfiguration.maximumScale,
                        resolution.baseWidth,
                        resolution.baseHeight,
                        resolutionVramBudget,
                        effectiveVramSettings.transitionMinimumHeight);

                if (!plan.valid)
                {
                    automaticOutput.issueAction = false;

                    automaticOutput.action =
                        vrpc::core::ControllerAction::Hold;

                    automaticOutput.requestedScale =
                        controllerMetrics.currentScale;

                    automaticOutput.reason =
                        "The current resolution is already near the "
                        "estimated VRAM limit, or no meaningful "
                        "increase is available.";

                    automaticControllerState.conditionActive =
                        false;
                }
                else
                {
                    const double originalRequestedScale =
                        automaticOutput.requestedScale;

                    // Use the highest permitted destination.
                    automaticOutput.requestedScale =
                        plan.destinationScale;

                    const bool vramClamped =
                        plan.destinationScale <
                            originalRequestedScale - 0.0001;

                    if (vramClamped)
                    {
                        automaticOutput.reason =
                            "Resolution increase adjusted to the "
                            "highest permitted VRAM resolution.";
                    }

                    // Keep your existing intermediate-transition
                    // handling immediately below this point.

                    if (plan.requiresIntermediate)
                    {
                        std::string applyMessage;

                        if (
                            resolutionBackend.applyScale(
                                plan.intermediateScale,
                                applyMessage))
                        {
                            vramTransition.active = true;

                            vramTransition.destinationScale =
                                plan.destinationScale;

                            vramTransition.intermediateScale =
                                plan.intermediateScale;

                            vramTransition.startedAt =
                                std::chrono::steady_clock::
                                    time_point::min();

                            expectedSteamVrScale =
                                plan.intermediateScale;

                            lastVrpcScaleWrite = now;

                            externalScaleMismatchCount = 0;

                            resolutionExperiment =
                                vrpc::core::ResolutionExperiment {};

                            pendingPredictionValid = false;
                            pendingPredictedGpuMs = 0.0;

                            experimentInterrupted = true;

                            totalGpu.clear();
                            sceneGpu.clear();
                            appCpu.clear();
                            appFrameInterval.clear();
                            fastTotalGpu.clear();
                            fastSceneGpu.clear();

                            vrpc::core::resetController(
                                automaticControllerState);

                            vramMode.active = true;

                            stagedVramIncreaseStarted = true;

                            lastCommandStatus =
                                "VRAM Limited: intermediate resolution applied.";
                        }
                        else
                        {
                            automaticOutput.issueAction = false;

                            automaticOutput.action =
                                vrpc::core::ControllerAction::Hold;

                            automaticOutput.reason =
                                "Could not apply intermediate resolution.";

                            lastCommandStatus =
                                applyMessage;
                        }
                    }
                }
            }

            if (
                !emergencyDecreaseApplied &&
                !stagedVramIncreaseStarted &&
                !vramTransition.active &&
                automaticWritesEnabled &&
                automaticOutput.issueAction &&
                resolutionExperiment.status ==
                    vrpc::core::ExperimentStatus::Idle)
            {
                std::string applyMessage;

                const double previousScale =
                    controllerMetrics.currentScale;

                const std::uint32_t previousHeight =
                    vrpc::core::calculateScaledDimension(
                        resolution.baseHeight,
                        previousScale);

                if (
                    resolutionBackend.applyScale(
                        automaticOutput.requestedScale,
                        applyMessage)
                )
                {
                    if (
                        automaticOutput.action ==
                            vrpc::core::ControllerAction::
                                Decrease
                    )
                    {
                        if (effectiveResolutionBoundaryEnabled)
                        {
                            recordUnsafeResolution(
                                unsafeResolution,
                                previousHeight,
                                resolution.baseHeight,
                                preset.targetResolutionHeight,
                                controllerConfiguration.minimumScale,
                                controllerConfiguration.maximumScale,
                                effectiveGpuMs,
                                effectiveBudgetMs,
                                now);
                        }

                        if (cpuBottleneckModeActive)
                        {
                            notifyUnsafeResolutionSceneChange(
                                unsafeResolution,
                                now);
                        }
                    }
                    else
                    {
                        clearUnsafeConfirmation(
                            unsafeResolution);
                    }

                    pendingPredictionValid =
                        adaptivePrediction.trained &&
                        automaticOutput.action ==
                            vrpc::core::ControllerAction::Increase;

                    pendingPredictedGpuMs =
                        pendingPredictionValid
                            ? adaptivePrediction.predictGpuMs(
                                automaticOutput.requestedScale)
                            : 0.0;

                    // Capture the experiment environment.
                    experimentUsedSceneGpu =
                        sceneGpuPreferred;

                    experimentSceneProcessId =
                        sceneProcessId;

                    experimentInterrupted = false;
                    experimentSceneChanged = false;

                    // Start measuring the resolution change.
                    vrpc::core::beginExperiment(
                        resolutionExperiment,
                        previousScale,
                        automaticOutput.requestedScale,
                        effectiveGpuMs,
                        averageCpuMs,
                        estimatedFps,
                        now);

                    experimentCompletedAt =
                        std::chrono::steady_clock::
                            time_point::min();
                            
                    expectedSteamVrScale =
                        automaticOutput.requestedScale;

                    lastVrpcScaleWrite =
                        now;

                    externalScaleMismatchCount =
                        0;
        
                    totalGpu.clear();
                    sceneGpu.clear();
                    appCpu.clear();

                    fastTotalGpu.clear();
                    fastSceneGpu.clear();

                    emergencyOverloadStartedAt =
                        std::chrono::steady_clock::time_point::min();

                    lastCommandStatus =
                        applyMessage;
                }
            }

            if (
                experimentResult.complete &&
                experimentCompletedAt ==
                    std::chrono::steady_clock::
                        time_point::min()
            )
            {
                experimentCompletedAt =
                    now;
            }

            const bool completedExperimentVisible =
                experimentCompletedAt !=
                    std::chrono::steady_clock::
                        time_point::min() &&
                now - experimentCompletedAt <
                    experimentResultDisplayDuration;

            if (
                experimentCompletedAt !=
                    std::chrono::steady_clock::time_point::min() &&
                !completedExperimentVisible
            )
            {
                resolutionExperiment =
                    vrpc::core::ResolutionExperiment {};

                experimentCompletedAt =
                    std::chrono::steady_clock::time_point::min();
            }

            const std::uint32_t proposedWidth =
                vrpc::core::calculateScaledDimension(
                    resolution.baseWidth,
                    automaticOutput.requestedScale);

            const std::uint32_t proposedHeight =
                vrpc::core::calculateScaledDimension(
                    resolution.baseHeight,
                    automaticOutput.requestedScale);

            const double targetBudgetMs =
                effectiveBudgetMs;

            const double gpuBudgetPercent =
                targetBudgetMs > 0.0
                    ? effectiveGpuMs /
                        targetBudgetMs *
                        100.0
                    : 0.0;

            vrpc::ControllerTelemetry telemetry;

            telemetry.platform =
                platformName;

            telemetry.openVrConnected =
                true;

            telemetry.vrGameActive =
                vrGameActive;

            telemetry.controllerStatus =
                vrGameActive
                    ? "Running"
                    : "WaitingForVrApplication";

            telemetry.message =
                vrGameActive
                    ? "OpenVR timing data is available."
                    : "Waiting for a VR scene application.";

            telemetry.motionSmoothingState =
                motionSmoothingState ==
                    MotionSmoothingState::Enabled
                        ? "Enabled"
                        : motionSmoothingState ==
                            MotionSmoothingState::Disabled
                                ? "Disabled"
                                : "Unknown";

            telemetry.recommendedRenderWidth =
                resolution.currentWidth;

            telemetry.recommendedRenderHeight =
                resolution.currentHeight;

            telemetry.currentScalePercent =
                resolution.scaleAvailable
                    ? resolution.scalePercent
                    : 0.0;

            telemetry.baseRenderWidth =
                resolution.baseWidth;

            telemetry.baseRenderHeight =
                resolution.baseHeight;

            telemetry.currentRenderWidth =
                resolution.currentWidth;

            telemetry.currentRenderHeight =
                resolution.currentHeight;

            telemetry.refreshRateHz =
                refreshRateHz;

            telemetry.totalGpuMs =
                averageGpuMs;

            telemetry.sceneGpuMs =
                averageSceneGpuMs;

            telemetry.appRenderCpuMs =
                averageCpuMs;

            telemetry.estimatedFps =
                estimatedFps;

            telemetry.applicationFps =
                applicationFps;

            telemetry.droppedFrames =
                totalDroppedFrames;

            telemetry.misPresentedFrames =
                totalMisPresentedFrames;

            telemetry.controllerPaused =
                controllerPaused;

            telemetry.lastCommandStatus =
                lastCommandStatus;

            telemetry.lastCommandRequestId =
                lastCommandRequestId;

            telemetry.resolutionWritesEnabled =
                resolutionBackend.writesEnabled();

            telemetry.automaticPhase =
                vrpc::core::phaseToString(
                    automaticControllerState.phase);

            telemetry.automaticAction =
                vrpc::core::actionToString(
                    automaticOutput.action);

            telemetry.automaticReason =
                automaticOutput.reason;

            telemetry.automaticActionProposed =
                automaticOutput.issueAction;

            telemetry.proposedScalePercent =
                automaticOutput.requestedScale *
                100.0;

            telemetry.proposedRenderWidth =
                proposedWidth;

            telemetry.proposedRenderHeight =
                proposedHeight;

            telemetry.targetFps =
                controllerConfiguration.targetFps;

            telemetry.targetBudgetMs =
                targetBudgetMs;

            telemetry.gpuBudgetPercent =
                gpuBudgetPercent;

            telemetry.dashboardVisible =
                dashboardVisible;

            telemetry.bottleneck =
                vrpc::core::bottleneckToString(
                    bottleneck.kind);

            telemetry.automaticWritesEnabled =
                automaticWritesEnabled;

            telemetry.measurementWindowReady =
                measurementWindowReady;

            telemetry.experimentActive =
                experimentActive;

            telemetry.automaticWriteBlockReason =
                automaticWriteBlockReason;

            telemetry.experimentStatus =
                vrpc::core::experimentStatusToString(
                    resolutionExperiment.status);

            telemetry.experimentResult =
                resolutionExperiment.result;

            telemetry.experimentPreviousScalePercent =
                resolutionExperiment.previousScale *
                100.0;

            telemetry.experimentAppliedScalePercent =
                resolutionExperiment.appliedScale *
                100.0;

            telemetry.updatedAtUtc =
                currentUtcTime();

            telemetry.effectiveGpuMs =
                effectiveGpuMs;

            telemetry.sceneGpuPreferred =
                sceneGpuPreferred;

            telemetry.gpuTimingSource =
                sceneGpuPreferred
                    ? "SCENE"
                    : "TOTAL";

            telemetry.performancePreset =
                preset.name;

            telemetry.minimumScalePercent =
                controllerConfiguration.minimumScale *
                100.0;

            telemetry.maximumScalePercent =
                controllerConfiguration.maximumScale *
                100.0;

            telemetry.minimumRenderHeight =
                vrpc::core::calculateScaledDimension(
                    resolution.baseHeight,
                    controllerConfiguration.minimumScale);

            telemetry.maximumRenderHeight =
                vrpc::core::calculateScaledDimension(
                    resolution.baseHeight,
                    controllerConfiguration.maximumScale);

            telemetry.externalScaleChangeDetected =
                externalScaleChangeDetected;

            telemetry.externalScaleStatus =
                externalScaleStatus;

            telemetry.expectedScalePercent =
                expectedSteamVrScale *
                100.0;

            telemetry.observedScalePercent =
                observedSteamVrScale *
                100.0;

            telemetry.presetStatus =
                presetStatus;

            // ============================================================
            // Display VRAM Limited mode near the estimated VRAM ceiling
            // ============================================================

            // Preserve the controller's actual operating mode.
            telemetry.performanceMode =
                vrpc::core::performanceModeToString(
                    performanceMode.active);

            telemetry.performanceModeReason =
                performanceMode.reason;

            // Show VRAM Limited when the current resolution
            // approaches the estimated memory ceiling.
            //
            // Do not override higher-priority temporary modes.
            const bool showVramLimitedMode =
                vramMode.active &&
                performanceMode.active !=
                    vrpc::core::PerformanceMode::SteamVrMenu &&
                performanceMode.active !=
                    vrpc::core::PerformanceMode::LoadingScreen;

            if (showVramLimitedMode)
            {
                telemetry.performanceMode =
                    "VRAM Limited";

                if (vramTransition.active)
                {
                    telemetry.performanceModeReason =
                        "VRPC is temporarily lowering the rendering "
                        "resolution before increasing it to reduce "
                        "the estimated peak VRAM requirement.";
                }
                else
                {
                    telemetry.performanceModeReason =
                        "The current rendering resolution is approaching "
                        "the estimated VRAM limit. VRPC is restricting "
                        "further resolution increases to prevent "
                        "exceeding the available memory budget.";
                }
            }

            telemetry.normalBudgetMs =
                defaultBudgetMs;

            telemetry.effectiveBudgetMs =
                effectiveBudgetMs;

            telemetry.effectiveTargetFps =
                effectiveTargetFps;

            telemetry.cpuBottleneckMode =
                cpuMode.active;

            telemetry.visualBalanceMode =
                visualBalanceMode.active;

            telemetry.steamVrMenuMode =
                performanceMode.active ==
                    vrpc::core::PerformanceMode::
                        SteamVrMenu;

            telemetry.loadingScreenMode =
                loadingMode.active;

            telemetry.vramLimitedMode =
                vramMode.active;

            telemetry.dashboardRecoveryActive =
                dashboardRecoveryActive;

            telemetry.loadingScreenRecoveryActive =
                loadingScreenRecoveryActive;

            telemetry.startWithSteamVr =
                startWithSteamVr;

            telemetry.autoLaunchStatus =
                startWithSteamVr
                    ? "SteamVR auto-launch is enabled."
                    : "SteamVR auto-launch is disabled.";

            telemetry.targetResolutionHeight =
                preset.targetResolutionHeight;

            expireUnsafeResolution(
                unsafeResolution,
                now);

            telemetry.unsafeResolutionActive =
                unsafeResolution.lowestScale
                    .has_value();

            // Report the effective setting, including GPU defaults.
            telemetry.resolutionBoundaryEnabled =
                effectiveResolutionBoundaryEnabled;

            telemetry.unsafeResolutionScalePercent =
                unsafeResolution.lowestScale
                    .value_or(0.0) *
                100.0;

            telemetry.unsafeResolutionHeight =
                unsafeResolution.lowestHeight
                    .value_or(0);

            if (!unsafeResolution.lowestScale.has_value())
            {
                // No unsafe boundary exists.
                telemetry.unsafeResolutionSecondsRemaining = 0.0;
            }
            else if (
                unsafeResolution.expiresAt ==
                std::chrono::steady_clock::time_point::min())
            {
                // Boundary remains active indefinitely
                // until a significant scene change occurs.
                telemetry.unsafeResolutionSecondsRemaining = -1.0;
            }
            else
            {
                // Scene-change expiration is active.
                telemetry.unsafeResolutionSecondsRemaining =
                    std::max(
                        0.0,
                        std::chrono::duration<double>(
                            unsafeResolution.expiresAt - now).count());
            }

            telemetry.unsafeResolutionCount =
                unsafeResolution.recordedCount;

            telemetry.gpuMemoryAvailable =
                gpuMemoryMetrics.available;

            telemetry.gpuMemoryUsedGiB =
                gpuMemoryMetrics.usedGiB;

            telemetry.gpuMemoryTotalGiB =
                gpuMemoryMetrics.totalGiB;

            telemetry.gpuMemoryUsedPercent =
                gpuMemoryMetrics.usedPercent;

            // ============================================================
            // Resolution-aware VRAM telemetry
            // ============================================================

            telemetry.vramBudgetValid =
                resolutionVramBudget.valid;

            telemetry.vramBaselineGiB =
                resolutionVramBudget.valid
                    ? resolutionVramBudget.baselineGiB
                    : 0.0;

            telemetry.vramSafetyReserveGiB =
                resolutionVramBudget.valid
                    ? resolutionVramBudget.safetyReserveGiB
                    : 0.0;

            telemetry.vramSafetyReservePercent =
                effectiveVramSettings.safetyReservePercent;

            telemetry.vramTransitionMinimumHeight =
                effectiveVramSettings.transitionMinimumHeight;

            telemetry.vramMaximumPixels =
                resolutionVramBudget.valid
                    ? resolutionVramBudget.maximumPixels
                    : 0.0;

            // Convert the pixel budget to readable dimensions.
            const auto vramResolutionLimit =
                calculateVramResolutionLimit(
                    resolutionVramBudget.maximumPixels,
                    resolution.baseWidth,
                    resolution.baseHeight);

            telemetry.vramMaximumRenderWidth =
                resolutionVramBudget.valid
                    ? vramResolutionLimit.width
                    : 0;

            telemetry.vramMaximumRenderHeight =
                resolutionVramBudget.valid
                    ? vramResolutionLimit.height
                    : 0;

            // Legacy percentage thresholds are no longer used.
            telemetry.vramLimitEnterPercent = 0.0;
            telemetry.vramLimitExitPercent = 0.0;

            telemetry.predictedGpuMs =
                adaptivePrediction.predictGpuMs(
                    observedSteamVrScale);

            telemetry.predictionErrorPercent =
                adaptivePrediction.lastPredictionError * 100.0;

            telemetry.predictionAverageErrorPercent =
                adaptivePrediction.confidenceInitialized
                    ? adaptivePrediction.averagePredictionError * 100.0
                    : 0.0;

            telemetry.predictionObservations =
                adaptivePrediction.observations;

            switch (adaptivePrediction.confidence())
            {
                case vrpc::core::PredictionConfidence::High:
                    telemetry.predictionConfidence = "HIGH";
                    break;

                case vrpc::core::PredictionConfidence::Medium:
                    telemetry.predictionConfidence = "MEDIUM";
                    break;

                case vrpc::core::PredictionConfidence::Low:
                default:
                    telemetry.predictionConfidence = "LOW";
                    break;
            }

            // Preserve the complete controller state for idle updates.
            cachedTelemetry =
                telemetry;

            hasCachedTelemetry = true;

            if (
                !vrpc::writeTelemetry(
                    telemetryPath,
                    telemetry))
            {
                std::cerr
                    << "Could not write telemetry.\n";
            }

            // Record the most recent telemetry write.
            lastTelemetryWrite = now;

            // Record the most recent complete performance update.
            lastFullTelemetryWrite = now;
        }

        // ============================================================
        // Normal controller shutdown
        // ============================================================

        // The loop ended because VRPC was asked to stop.
        // SteamVR has not been reported disconnected.

        if (session.connected())
        {
            std::string restoreMessage;

            if (
                !resolutionBackend.restore(
                    restoreMessage))
            {
                std::cerr
                    << "[SteamVR] Resolution restoration failed: "
                    << restoreMessage
                    << '\n';
            }
            else
            {
                std::cout
                    << restoreMessage
                    << '\n';
            }
        }

        return SteamVrSessionResult::StopRequested;
    }
}

int main(
    int argc,
    char** argv)
{
    for (int index = 1; index < argc; ++index)
    {
        const std::string_view argument =
            argv[index];

        if (argument == "--enable-steamvr-autostart")
        {
            return configureSteamVrAutoLaunch(true);
        }

        if (argument == "--disable-steamvr-autostart")
        {
            return configureSteamVrAutoLaunch(false);
        }
    }

    std::signal(
        SIGINT,
        handleSignal);

    std::signal(
        SIGTERM,
        handleSignal);

    const auto options =
        parseOptions(
            argc,
            argv);

    const auto platform =
        vrpc::getPlatformInformation();

    const auto runtimeDirectory =
        getExecutableDirectory() /
        "runtime";

    const auto controllerSettingsPath =
        runtimeDirectory /
        "controller_settings.json";

    std::error_code runtimeError;

    std::filesystem::create_directories(
        runtimeDirectory,
        runtimeError);

    if (runtimeError)
    {
        std::cerr
            << "Could not create VRPC runtime directory: "
            << runtimeError.message()
            << '\n';

        return 1;
    }

    const auto telemetryPath =
        runtimeDirectory /
        "controller_state.json";

    const auto commandPath =
        runtimeDirectory /
        "controller_command.json";

    const auto presetPath =
        runtimeDirectory /
        "controller_preset.json";

    #ifdef _WIN32

    controllerInstanceMutex =
        CreateMutexW(
            nullptr,
            TRUE,
            L"Local\\VRPC_Controller_SingleInstance");

    if (controllerInstanceMutex == nullptr)
    {
        std::cerr
            << "Could not create controller instance mutex.\n";

        return 1;
    }

    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        std::cerr
            << "Another VRPC controller is already running.\n";

        CloseHandle(controllerInstanceMutex);

        return 1;
    }

    #endif

    std::cout
        << "VRPC controller running on "
        << platform.name
        << '\n'
        << "Telemetry: "
        << telemetryPath.string()
        << '\n';

    // ============================================================
    // Persistent SteamVR connection lifecycle
    // ============================================================

    while (keepRunning)
    {
        // Stop if the UI has closed.
        if (
            options.parentProcessId != 0 &&
            !isParentProcessAlive(
                options.parentProcessId))
        {
            keepRunning = false;
            break;
        }

        vrpc::OpenVrSession session;

        std::string connectionError;

        // ========================================================
        // Wait for SteamVR
        // ========================================================

        while (keepRunning)
        {
            if (
                options.parentProcessId != 0 &&
                !isParentProcessAlive(
                    options.parentProcessId))
            {
                keepRunning = false;
                break;
            }

            if (session.connect(connectionError))
            {
                break;
            }

            writeWaitingTelemetry(
                telemetryPath,
                platform.name,
                connectionError);

            std::this_thread::sleep_for(
                std::chrono::milliseconds(500));
        }

        if (!keepRunning)
        {
            break;
        }

        std::cout
            << "[SteamVR] Connected.\n";

        // ========================================================
        // Run the connected controller
        // ========================================================

        const auto result =
            runConnectedSession(
                session,
                options,
                telemetryPath,
                commandPath,
                presetPath,
                controllerSettingsPath,
                runtimeDirectory,
                platform.name);

        // The controller has been intentionally stopped.
        if (
            result ==
            SteamVrSessionResult::StopRequested)
        {
            keepRunning = false;
            break;
        }

        // Destroy the previous OpenVR connection.
        session.disconnect();

        if (
            result ==
            SteamVrSessionResult::InitializationFailed)
        {
            std::cerr
                << "[SteamVR] Session initialization failed.\n";
        }
        else
        {
            std::cout
                << "[SteamVR] Connection lost.\n";
        }

        // Return the UI to its waiting state.
        writeWaitingTelemetry(
            telemetryPath,
            platform.name,
            "Looking for SteamVR...");

        // Avoid immediately reconnecting in a tight loop.
        std::this_thread::sleep_for(
            std::chrono::milliseconds(500));
    }

    #ifdef _WIN32

    if (controllerInstanceMutex != nullptr)
    {
        ReleaseMutex(controllerInstanceMutex);
        CloseHandle(controllerInstanceMutex);
    }

    #endif

    return 0;
}