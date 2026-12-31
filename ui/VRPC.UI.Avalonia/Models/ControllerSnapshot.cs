using System.Text.Json.Serialization;

namespace VRPC.UI.Avalonia.Models;

public sealed class ControllerSnapshot
{
    [JsonPropertyName("schemaVersion")]
    public int SchemaVersion
    {
        get;
        set;
    }

    [JsonPropertyName("controllerStatus")]
    public string ControllerStatus
    {
        get;
        set;
    } = "Waiting";

    [JsonPropertyName("platform")]
    public string Platform
    {
        get;
        set;
    } = "Unknown";

    [JsonPropertyName("openVrConnected")]
    public bool OpenVrConnected
    {
        get;
        set;
    }

    [JsonPropertyName("recommendedRenderWidth")]
    public uint RecommendedRenderWidth
    {
        get;
        set;
    }

    [JsonPropertyName("recommendedRenderHeight")]
    public uint RecommendedRenderHeight
    {
        get;
        set;
    }

    [JsonPropertyName("refreshRateHz")]
    public double RefreshRateHz
    {
        get;
        set;
    }

    [JsonPropertyName("vrGameActive")]
    public bool VrGameActive
    {
        get;
        set;
    }

    [JsonPropertyName("totalGpuMs")]
    public double TotalGpuMs
    {
        get;
        set;
    }

    [JsonPropertyName("sceneGpuMs")]
    public double SceneGpuMs
    {
        get;
        set;
    }

    [JsonPropertyName("appRenderCpuMs")]
    public double AppRenderCpuMs
    {
        get;
        set;
    }

    [JsonPropertyName("estimatedFps")]
    public double EstimatedFps
    {
        get;
        set;
    }

    [JsonPropertyName("currentScalePercent")]
    public double CurrentScalePercent
    {
        get;
        set;
    }

    [JsonPropertyName("baseRenderWidth")]
    public uint BaseRenderWidth
    {
        get;
        set;
    }

    [JsonPropertyName("baseRenderHeight")]
    public uint BaseRenderHeight
    {
        get;
        set;
    }

    [JsonPropertyName("currentRenderWidth")]
    public uint CurrentRenderWidth
    {
        get;
        set;
    }

    [JsonPropertyName("currentRenderHeight")]
    public uint CurrentRenderHeight
    {
        get;
        set;
    }

    [JsonPropertyName("droppedFrames")]
    public ulong DroppedFrames
    {
        get;
        set;
    }

    [JsonPropertyName("misPresentedFrames")]
    public ulong MisPresentedFrames
    {
        get;
        set;
    }

    [JsonPropertyName("controllerPaused")]
    public bool ControllerPaused
    {
        get;
        set;
    }

    [JsonPropertyName("automaticWritesEnabled")]
    public bool AutomaticWritesEnabled
    {
        get;
        set;
    }

    [JsonPropertyName("minimumRenderHeight")]
    public uint MinimumRenderHeight
    {
        get;
        set;
    }

    [JsonPropertyName("maximumRenderHeight")]
    public uint MaximumRenderHeight
    {
        get;
        set;
    }

    [JsonPropertyName("message")]
    public string Message
    {
        get;
        set;
    } = string.Empty;

    [JsonPropertyName("updatedAtUtc")]
    public string UpdatedAtUtc
    {
        get;
        set;
    } = string.Empty;

    [JsonPropertyName("automaticPhase")]
    public string AutomaticPhase
    {
        get;
        set;
    } = "WARMUP";

    [JsonPropertyName("automaticAction")]
    public string AutomaticAction
    {
        get;
        set;
    } = "HOLD";

    [JsonPropertyName("automaticReason")]
    public string AutomaticReason
    {
        get;
        set;
    } = string.Empty;

    [JsonPropertyName("automaticActionProposed")]
    public bool AutomaticActionProposed
    {
        get;
        set;
    }

    [JsonPropertyName("proposedScalePercent")]
    public double ProposedScalePercent
    {
        get;
        set;
    }

    [JsonPropertyName("proposedRenderWidth")]
    public uint ProposedRenderWidth
    {
        get;
        set;
    }

    [JsonPropertyName("proposedRenderHeight")]
    public uint ProposedRenderHeight
    {
        get;
        set;
    }

    [JsonPropertyName("targetFps")]
    public double TargetFps
    {
        get;
        set;
    }

    [JsonPropertyName("targetBudgetMs")]
    public double TargetBudgetMs
    {
        get;
        set;
    }

    [JsonPropertyName("gpuBudgetPercent")]
    public double GpuBudgetPercent
    {
        get;
        set;
    }

    [JsonPropertyName("bottleneck")]
    public string Bottleneck
    {
        get;
        set;
    } = "UNKNOWN";

    [JsonPropertyName("effectiveGpuMs")]
    public double EffectiveGpuMs
    {
        get;
        set;
    }

    [JsonPropertyName("sceneGpuPreferred")]
    public bool SceneGpuPreferred
    {
        get;
        set;
    }

    [JsonPropertyName("gpuTimingSource")]
    public string GpuTimingSource
    {
        get;
        set;
    } = "TOTAL";

    [JsonPropertyName("performancePreset")]
    public string PerformancePreset
    {
        get;
        set;
    } = "Low";

    [JsonPropertyName("presetStatus")]
    public string PresetStatus
    {
        get;
        set;
    } = string.Empty;

    [JsonPropertyName("externalScaleChangeDetected")]
    public bool ExternalScaleChangeDetected
    {
        get;
        set;
    }

    [JsonPropertyName("externalScaleStatus")]
    public string ExternalScaleStatus
    {
        get;
        set;
    } = string.Empty;

    [JsonPropertyName("expectedScalePercent")]
    public double ExpectedScalePercent
    {
        get;
        set;
    }

    [JsonPropertyName("observedScalePercent")]
    public double ObservedScalePercent
    {
        get;
        set;
    }
    [JsonPropertyName("measurementWindowReady")]
    public bool MeasurementWindowReady
    {
        get;
        set;
    }

    [JsonPropertyName("experimentActive")]
    public bool ExperimentActive
    {
        get;
        set;
    }

    [JsonPropertyName("automaticWriteBlockReason")]
    public string AutomaticWriteBlockReason
    {
        get;
        set;
    } = string.Empty;

    [JsonPropertyName("performanceMode")]
    public string PerformanceMode
    {
        get;
        set;
    } = "Normal";

    [JsonPropertyName("performanceModeReason")]
    public string PerformanceModeReason
    {
        get;
        set;
    } = string.Empty;

    [JsonPropertyName("effectiveBudgetMs")]
    public double EffectiveBudgetMs
    {
        get;
        set;
    }

    [JsonPropertyName("effectiveTargetFps")]
    public double EffectiveTargetFps
    {
        get;
        set;
    }

    [JsonPropertyName("normalBudgetMs")]
    public double NormalBudgetMs
    {
        get;
        set;
    }

    [JsonPropertyName("cpuBottleneckMode")]
    public bool CpuBottleneckMode
    {
        get;
        set;
    }

    [JsonPropertyName("visualBalanceMode")]
    public bool VisualBalanceMode
    {
        get;
        set;
    }

    [JsonPropertyName("steamVrMenuMode")]
    public bool SteamVrMenuMode
    {
        get;
        set;
    }

    [JsonPropertyName("loadingScreenMode")]
    public bool LoadingScreenMode
    {
        get;
        set;
    }

    [JsonPropertyName("vramLimitedMode")]
    public bool VramLimitedMode
    {
        get;
        set;
    }

    [JsonPropertyName("dashboardRecoveryActive")]
    public bool DashboardRecoveryActive
    {
        get;
        set;
    }

    [JsonPropertyName("loadingScreenRecoveryActive")]
    public bool LoadingScreenRecoveryActive
    {
        get;
        set;
    }

    [JsonPropertyName("startWithSteamVr")]
    public bool StartWithSteamVr
    {
        get;
        set;
    }

    [JsonPropertyName("autoLaunchStatus")]
    public string AutoLaunchStatus
    {
        get;
        set;
    } = string.Empty;

    // Most recent controller command result.
    [JsonPropertyName("lastCommandStatus")]
    public string LastCommandStatus
    {
        get;
        set;
    } = string.Empty;

    // Identifies the most recently processed command.
    [JsonPropertyName("lastCommandRequestId")]
    public string LastCommandRequestId
    {
        get;
        set;
    } = string.Empty;

    [JsonPropertyName("targetResolutionHeight")]
    public uint TargetResolutionHeight
    {
        get;
        set;
    }

    // Effective Resolution Boundary setting.
    [JsonPropertyName("resolutionBoundaryEnabled")]
    public bool ResolutionBoundaryEnabled
    {
        get;
        set;
    }

    [JsonPropertyName("unsafeResolutionActive")]
    public bool UnsafeResolutionActive
    {
        get;
        set;
    }

    [JsonPropertyName("unsafeResolutionScalePercent")]
    public double UnsafeResolutionScalePercent
    {
        get;
        set;
    }

    [JsonPropertyName("unsafeResolutionHeight")]
    public uint UnsafeResolutionHeight
    {
        get;
        set;
    }

    [JsonPropertyName("unsafeResolutionSecondsRemaining")]
    public double UnsafeResolutionSecondsRemaining
    {
        get;
        set;
    }

    [JsonPropertyName("unsafeResolutionCount")]
    public ulong UnsafeResolutionCount
    {
        get;
        set;
    }

    // ============================================================
    // GPU VRAM telemetry
    // ============================================================

    [JsonPropertyName("gpuMemoryAvailable")]
    public bool GpuMemoryAvailable
    {
        get;
        set;
    }

    [JsonPropertyName("gpuMemoryUsedGiB")]
    public double GpuMemoryUsedGiB
    {
        get;
        set;
    }

    [JsonPropertyName("gpuMemoryTotalGiB")]
    public double GpuMemoryTotalGiB
    {
        get;
        set;
    }

    [JsonPropertyName("gpuMemoryUsedPercent")]
    public double GpuMemoryUsedPercent
    {
        get;
        set;
    }

    // ============================================================
    // Resolution-aware VRAM diagnostics
    // ============================================================

    [JsonPropertyName("vramBudgetValid")]
    public bool VramBudgetValid { get; set; }

    [JsonPropertyName("vramBaselineGiB")]
    public double VramBaselineGiB { get; set; }

    [JsonPropertyName("vramSafetyReserveGiB")]
    public double VramSafetyReserveGiB { get; set; }

    [JsonPropertyName("vramSafetyReservePercent")]
    public double VramSafetyReservePercent { get; set; }

    [JsonPropertyName("vramTransitionMinimumHeight")]
    public uint VramTransitionMinimumHeight { get; set; }

    [JsonPropertyName("vramMaximumPixels")]
    public double VramMaximumPixels { get; set; }

    [JsonPropertyName("vramMaximumRenderWidth")]
    public uint VramMaximumRenderWidth { get; set; }

    [JsonPropertyName("vramMaximumRenderHeight")]
    public uint VramMaximumRenderHeight { get; set; }

    [JsonPropertyName("vramLimitEnterPercent")]
    public double VramLimitEnterPercent
    {
        get;
        set;
    }

    [JsonPropertyName("vramLimitExitPercent")]
    public double VramLimitExitPercent
    {
        get;
        set;
    }

    [JsonPropertyName("motionSmoothingState")]
    public string MotionSmoothingState
    {
        get;
        set;
    } = "Unknown";

    [JsonPropertyName("applicationFps")]
    public double ApplicationFps
    {
        get;
        set;
    }
}
