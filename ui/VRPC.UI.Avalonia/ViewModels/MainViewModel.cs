using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading.Tasks;
using System.Collections.ObjectModel;
using System.Diagnostics;

using Avalonia.Threading;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using VRPC.UI.Avalonia.Models;
using VRPC.UI.Avalonia.Services;
using Avalonia.Media;

namespace VRPC.UI.Avalonia.ViewModels;

public partial class MainWindowViewModel :
    ViewModelBase
{
    private readonly ControllerTelemetryService
        _telemetryService =
            new();

    private readonly ControllerCommandService
        _commandService =
            new();

    [ObservableProperty]
    private string _controllerStatus =
        "Waiting for controller";

    [ObservableProperty]
    private string _platformText =
        "Platform: Unknown";

    [ObservableProperty]
    private string _openVrText =
        "OpenVR: Not connected";

    [ObservableProperty]
    private bool _isSteamVrConnected;

    [ObservableProperty]
    private bool _isWaitingForSteamVr = true;

    [ObservableProperty]
    private string _renderTargetText =
        "Render target: N/A";

    [ObservableProperty]
    private string _refreshRateText =
        "Refresh rate: N/A";

    [ObservableProperty]
    private string _vrApplicationText =
        "VR application: Unknown";

    [ObservableProperty]
    private string _estimatedFpsText =
        "Estimated FPS: N/A";

    [ObservableProperty]
    private string _gpuFrameTimeText =
        "GPU frame time: N/A";

    [ObservableProperty]
    private string _sceneGpuFrameTimeText =
        "Scene GPU time: N/A";

    [ObservableProperty]
    private string _cpuFrameTimeText =
        "Application CPU time: N/A";

    [ObservableProperty]
    private string _currentScaleText =
        "Current scale: N/A";

    [ObservableProperty]
    private string _currentResolutionText =
        "Current resolution: N/A";

    [ObservableProperty]
    private string _frameStatisticsText =
        "Frame statistics: N/A";

    [ObservableProperty]
    private string _lastUpdatedText =
        "Last updated: N/A";

    [ObservableProperty]
    private double _requestedScalePercent =
        20.0;

    [ObservableProperty]
    private string _message =
        "Waiting for telemetry...";

    [ObservableProperty]
    private string _automationModeText =
        "Automation: Simulation";

    [ObservableProperty]
    private string _automaticPhaseText =
        "Phase: N/A";

    [ObservableProperty]
    private string _automaticActionText =
        "Action: N/A";

    [ObservableProperty]
    private string _bottleneckText =
        "Bottleneck: N/A";

    [ObservableProperty]
    private string _targetBudgetText =
        "Target budget: N/A";

    [ObservableProperty]
    private string _gpuBudgetText =
        "GPU budget use: N/A";

    [ObservableProperty]
    private string _proposedScaleText =
        "Proposed scale: N/A";

    [ObservableProperty]
    private string _proposedResolutionText =
        "Proposed resolution: N/A";

    [ObservableProperty]
    private string _automaticReasonText =
        "Waiting for policy evaluation.";

    [ObservableProperty]
    private string _effectiveGpuFrameTimeText =
        "Effective GPU time: N/A";

    [ObservableProperty]
    private string _gpuTimingSourceText =
        "Controller timing source: N/A";

    [ObservableProperty]
    private string _fpsValueText =
        "-- FPS";

    [ObservableProperty]
    private string _gpuBudgetValueText =
        "--%";

    [ObservableProperty]
    private string _resolutionValueText =
        "----p";

    [ObservableProperty]
    private double _manualResolutionHeight =
        1200.0;

    [ObservableProperty]
    private double _minimumResolutionHeight =
        800.0;

    [ObservableProperty]
    private double _maximumResolutionHeight =
        3000.0;

    [ObservableProperty]
    private string _modeText =
        "Simulation";

    [ObservableProperty]
    private string _controllerButtonText =
        "Pause Automatic Changes";

    [ObservableProperty]
    private bool _isControllerPaused;

    [ObservableProperty]
    private IReadOnlyList<PerformanceSample>
        _performanceHistory =
            Array.Empty<PerformanceSample>();

    [ObservableProperty]
    private double _graphMaximumFps =
        90.0;

    private bool
        _updatingPresetFromTelemetry;

    [ObservableProperty]
    private string _selectedPreset =
        "Low";

    [ObservableProperty]
    private string _presetStatusText =
        "Preset: Low";

    private double _lastPresetRefreshRateHz;

    private bool _presetOptionsSmoothingEnabled;

    private bool _motionSmoothingUltraSwitchPending;

    private DateTime _motionSmoothingRequestStartedAt =
        DateTime.MinValue;

    private static readonly TimeSpan MotionSmoothingRequestTimeout =
        TimeSpan.FromSeconds(5);

    [ObservableProperty]
    private string _externalScaleStatusText =
        "External scale: No change detected";

    [ObservableProperty]
    private string _manualResolutionValueText =
        "1200p";

    [ObservableProperty]
    private string _automaticWriteStatusText =
        "Automatic write status: Unknown";

    [ObservableProperty]
    private string _performanceModeText =
        "Looking for SteamVR...";

    [ObservableProperty]
    private string _performanceModeReasonText =
        "VRPC is waiting for SteamVR to start (Or something is wrong).";

    [ObservableProperty]
    private IBrush _performanceModeBrush =
        new SolidColorBrush(
            Color.Parse("#FF626874"));

    [ObservableProperty]
    private IBrush _performanceModeBorderBrush =
        new SolidColorBrush(
            Color.Parse("#FF9299A6"));

    [ObservableProperty]
    private string _performanceModeFlagsText =
        "Mode flags: None";

    [ObservableProperty]
    private string _unsafeBoundaryStatusText =
        "Unsafe boundary: Unknown";

    // ============================================================
    // GPU VRAM diagnostics
    // ============================================================

    [ObservableProperty]
    private string _gpuMemoryStatusText =
        "GPU memory monitoring: Unavailable";

    [ObservableProperty]
    private string _gpuMemoryUsageText =
        "VRAM usage: N/A";

    [ObservableProperty]
    private string _gpuMemoryTotalText =
        "Total VRAM: N/A";

    [ObservableProperty]
    private string _gpuMemoryPercentText =
        "VRAM utilization: N/A";

    [ObservableProperty]
    private string _vramLimitThresholdText =
        "VRAM Limited thresholds: N/A";

    [ObservableProperty]
    private string _vramMaximumResolutionText =
        "Estimated VRAM Limit: N/A";

    [ObservableProperty]
    private string _vramMaximumPixelsText =
        "Maximum Render Pixels: N/A";

    [ObservableProperty]
    private string _vramBaselineText =
        "Estimated Baseline VRAM: N/A";

    [ObservableProperty]
    private string _vramSafetyReserveText =
        "VRAM Safety Reserve: N/A";

    [ObservableProperty]
    private string _unsafeBoundaryResolutionText =
        "Boundary resolution: N/A";

    [ObservableProperty]
    private string _unsafeBoundaryScaleText =
        "Boundary scale: N/A";

    [ObservableProperty]
    private string _unsafeBoundaryExpirationText =
        "Boundary expiration: N/A";

    [ObservableProperty]
    private string _unsafeBoundaryCountText =
        "Unsafe resolutions recorded: 0";

    [ObservableProperty]
    private IBrush _unsafeBoundaryStatusBrush =
        new SolidColorBrush(
            Color.Parse("#FF43E98B"));

    [ObservableProperty]
    private string _settingsSelectedPreset =
        "Low";

    [ObservableProperty]
    private string _settingsCurrentPresetText =
        "Current: Low";

    [ObservableProperty]
    private double _settingsTargetResolutionHeight =
        1200.0;

    [ObservableProperty]
    private string _settingsTargetResolutionText =
        "1200p";

    [ObservableProperty]
    private bool _startWithSteamVr;

    [ObservableProperty]
    private string _steamVrAutoLaunchStatusText =
        "SteamVR auto-launch is disabled.";

    [ObservableProperty]
    private string _settingsStatusText =
        string.Empty;

    private bool
        _updatingAutoLaunchFromTelemetry;

    private bool _autoLaunchChangePending = false;

    private bool _requestedAutoLaunchValue = false;

    private DateTime _autoLaunchRequestStartedAt =
        DateTime.MinValue;

    private static readonly TimeSpan AutoLaunchRequestTimeout =
        TimeSpan.FromSeconds(5);

    [ObservableProperty]
    private string _lastControllerCommandText =
        "Last controller command: None";

    [ObservableProperty]
    private bool _isSettingsOpen;

    // Manual resolution Apply button.
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(ManualApplyText))]
    private bool _isManualApplyWaiting;

    public string ManualApplyText =>
        IsManualApplyWaiting ? "Wait..." : "Apply";


    // Performance preset Apply button.
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(PresetApplyText))]
    private bool _isPresetApplyWaiting;

    public string PresetApplyText =>
        IsPresetApplyWaiting ? "Wait..." : "Apply";


    // Target resolution Apply button.
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(TargetApplyText))]
    private bool _isTargetApplyWaiting;

    public string TargetApplyText =>
        IsTargetApplyWaiting ? "Wait..." : "Apply";

    // ============================================================
    // Custom Preset settings
    // ============================================================

    [ObservableProperty]
    private bool _isCustomPresetSelected;

    [ObservableProperty]
    private decimal? _customTargetFps = 60;

    [ObservableProperty]
    private decimal? _customMinimumResolution = 800;

    [ObservableProperty]
    private decimal? _customMaximumResolution = 5000;

    // ============================================================
    // Custom Preset Apply feedback
    // ============================================================

    [ObservableProperty]
    private bool _isCustomPresetApplyWaiting;

    [ObservableProperty]
    private string _customPresetApplyText = "Apply";


    [ObservableProperty]
    private string _customPresetStatusText =
        string.Empty;

    private readonly ControllerSettingsService
        _controllerSettingsService = new();

    // ============================================================
    // VRAM Settings
    // ============================================================

    [ObservableProperty]
    private decimal? _vramSafetyReservePercent = 8;

    [ObservableProperty]
    private decimal? _vramTransitionMinimumHeight = 1000;

    [ObservableProperty]
    private bool _isVramSettingsApplyWaiting;

    [ObservableProperty]
    private string _vramSettingsApplyText = "Apply";

    [ObservableProperty]
    private string _vramSettingsStatusText = string.Empty;

    [ObservableProperty]
    private bool _useAutomaticVramSettings = true;

    public bool HasVramSettingsStatus =>
        !string.IsNullOrWhiteSpace(VramSettingsStatusText);

    // ============================================================
    // Resolution Boundary
    // ============================================================

    [ObservableProperty]
    private bool _resolutionBoundaryEnabled = false;

    // Prevent telemetry updates from saving settings.
    private bool _updatingResolutionBoundaryFromTelemetry;

    private bool _resolutionBoundaryChangePending;

    // ============================================================
    // Aggressive Mode
    // ============================================================

    [ObservableProperty]
    private bool _aggressiveModeEnabled = false;

    private bool _loadingControllerSettings;

    [ObservableProperty]
    private double _fpsProgressValue;

    [ObservableProperty]
    private double _fpsProgressMaximum =
        90.0;

    [ObservableProperty]
    private string _fpsMetricText =
        "Estimated Framerate - -- FPS";

    [ObservableProperty]
    private double _gpuBudgetProgressValue;

    [ObservableProperty]
    private string _gpuBudgetMetricText =
        "GPU Budget Used - --%";

    [ObservableProperty]
    private double _resolutionProgressValue =
        0.0;

    [ObservableProperty]
    private string _resolutionMetricText =
        "Resolution - ----p";

    [ObservableProperty]
    private IBrush _controllerButtonBrush =
        new SolidColorBrush(
            Color.Parse("#55113D25"));

    [ObservableProperty]
    private IBrush _controllerButtonBorderBrush =
        new SolidColorBrush(
            Color.Parse("#FF70FF9A"));
    
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(SettingsPresetHeaderText))]
    private int _settingsPresetIndex;

    public string SettingsPresetHeaderText =>
        SettingsPresetIndex >= 0 &&
        SettingsPresetIndex < PresetDisplayOptions.Count
            ? PresetDisplayOptions[SettingsPresetIndex]
            : SettingsSelectedPreset;

    [ObservableProperty]
    private bool _isPresetExpanderOpen = false;

    [ObservableProperty]
    private bool _isModeHelpOpen;

    [ObservableProperty]
    private bool _isPresetHelpOpen;

    [ObservableProperty]
    private bool _isTargetResolutionHelpOpen;

    [ObservableProperty]
    private bool _isVramSettingsHelpOpen;

    // ============================================================
    // Customizable metric bars
    // ============================================================

    public ObservableCollection<MetricBarItem> MetricBars
    {
        get;
    } = new();

    // ============================================================
    // Metric row layout
    // ============================================================

    public ObservableCollection<MetricRowItem> MetricRows
    {
        get;
    } = new();

    private MetricRowItem? _selectedMetricRow;

    private bool _metricPickerAdding;

    [ObservableProperty]
    private bool _isMetricPickerOpen;

    [ObservableProperty]
    private string _metricPickerTitle =
        "Replace metric with...?";

    private MetricBarItem? _selectedMetricBar;

    [ObservableProperty]
    private global::Avalonia.Thickness _metricPickerMargin =
        new(0, 0, 0, -235);

    [ObservableProperty]
    private bool _metricPickerHitTestEnabled;

    // ============================================================
    // First-launch setup
    // ============================================================

    private readonly SetupService _setupService = new();

    [ObservableProperty]
    private bool _isSetupOpen;

    [ObservableProperty]
    private int _setupPresetIndex = 1;

    // Low preset description shown during setup.
    [ObservableProperty]
    private string _setupLowPresetDescription =
        "Refresh Rate FPS Target - Low Quality";

    // ============================================================
    // Low VRAM setup warning
    // ============================================================

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(SetupProgress))]
    [NotifyPropertyChangedFor(nameof(SetupStepText))]
    private bool _isSetupLowVramPageVisible;

    [ObservableProperty]
    private string _setupDetectedVramText =
        "Detected GPU VRAM: Unknown";

    private bool _lowVramWarningRequired;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(SetupFinishText))]
    private bool _isSetupFinishing;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(HasSetupStatus))]
    private string _setupStatusText = string.Empty;

    public string SetupFinishText =>
        IsSetupFinishing
            ? "Wait..."
            : "Next >";

    public double SetupProgress
    {
        get
        {
            var totalSteps = 1;

            if (IsMotionSmoothingEnabled)
            {
                totalSteps++;
            }

            if (_lowVramWarningRequired)
            {
                totalSteps++;
            }

            var currentStep = 1;

            if (IsSetupLowVramPageVisible)
            {
                currentStep = totalSteps;
            }
            else if (IsSetupMotionSmoothingPageVisible)
            {
                currentStep = 2;
            }

            return currentStep * 100.0 / totalSteps;
        }
    }

    public string SetupStepText
    {
        get
        {
            var totalSteps = 1;

            if (IsMotionSmoothingEnabled)
            {
                totalSteps++;
            }

            if (_lowVramWarningRequired)
            {
                totalSteps++;
            }

            var currentStep = 1;

            if (IsSetupLowVramPageVisible)
            {
                currentStep = totalSteps;
            }
            else if (IsSetupMotionSmoothingPageVisible)
            {
                currentStep = 2;
            }

            return $"Step {currentStep} of {totalSteps}";
        }
    }

    public bool HasSetupStatus =>
        !string.IsNullOrWhiteSpace(SetupStatusText);

    // ============================================================
    // Motion Smoothing setup
    // ============================================================

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(SetupProgress))]
    [NotifyPropertyChangedFor(nameof(SetupStepText))]
    private bool _isSetupPresetPageVisible;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(SetupProgress))]
    [NotifyPropertyChangedFor(nameof(SetupStepText))]
    private bool _isSetupMotionSmoothingPageVisible;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(SetupProgress))]
    [NotifyPropertyChangedFor(nameof(SetupStepText))]
    private bool _isMotionSmoothingEnabled;

    [ObservableProperty]
    private bool _isMotionSmoothingChangePending;

    private bool _motionSmoothingPromptHandledThisSession;

    private bool _updatingMotionSmoothingFromTelemetry;

    private bool _motionSmoothingSettingPending;

    private bool _requestedMotionSmoothingValue;

    private bool _initialSetupRequired;

    [ObservableProperty]
    private string _applicationFpsText =
        "Application FPS: N/A";

    [RelayCommand]
    private async Task ApplyScaleAsync()
    {
        await _commandService.SendAsync(
            "set_scale",
            RequestedScalePercent);
    }

    [RelayCommand]
    private async Task RestoreScaleAsync()
    {
        await _commandService.SendAsync(
            "restore");
    }

    [RelayCommand]
    private async Task PauseAsync()
    {
        await _commandService.SendAsync(
            "pause");
    }

    [RelayCommand]
    private async Task ResumeAsync()
    {
        await _commandService.SendAsync(
            "resume");
    }

    [RelayCommand]
    private async Task StopControllerAsync()
    {
        await _commandService.SendAsync(
            "stop");
    }

    [RelayCommand]
    private async Task ToggleAutomaticControlAsync()
    {
        if (ControllerButtonText.StartsWith(
            "Resume",
            StringComparison.Ordinal))
        {
            await _commandService.SendAsync(
                "resume");
        }
        else
        {
            await _commandService.SendAsync(
                "pause");
        }
    }
    
    [RelayCommand]
    private async Task ApplyManualResolutionAsync()
    {
        if (IsManualApplyWaiting)
        {
            return;
        }

        await RunApplyFeedbackAsync(
            async () =>
            {
                if (
                    ManualResolutionHeight <= 0.0 ||
                    MinimumResolutionHeight <= 0.0 ||
                    MaximumResolutionHeight <= 0.0)
                {
                    return;
                }

                var currentHeight =
                    _latestCurrentRenderHeight;

                var currentScalePercent =
                    _latestCurrentScalePercent;

                if (
                    currentHeight <= 0.0 ||
                    currentScalePercent <= 0.0)
                {
                    return;
                }

                var linearRatio =
                    ManualResolutionHeight /
                    currentHeight;

                var requestedScalePercent =
                    currentScalePercent *
                    linearRatio *
                    linearRatio;

                _pendingManualResolutionHeight =
                    (uint)Math.Round(
                        ManualResolutionHeight);

                _manualResolutionDirty = true;

                await _commandService.SendAsync(
                    "set_scale",
                    requestedScalePercent);
            },
            waiting =>
                IsManualApplyWaiting = waiting);
    }

    [RelayCommand]
    private async Task ApplySettingsPresetAsync()
    {
        if (IsPresetApplyWaiting)
        {
            return;
        }

        await RunApplyFeedbackAsync(
            async () =>
            {
                try
                {
                    if (
                        string.Equals(
                            SettingsSelectedPreset,
                            "Custom",
                            StringComparison.OrdinalIgnoreCase))
                    {
                        await ApplyCustomPresetAsync();
                    }
                    else
                    {
                        await _presetService.WritePresetAsync(
                            SettingsSelectedPreset);

                        SettingsStatusText =
                            $"Preset requested: {SettingsSelectedPreset}";
                    }
                }
                catch (Exception exception)
                {
                    SettingsStatusText =
                        $"Preset error: " +
                        $"{exception.Message}";
                }
            },
            waiting =>
                IsPresetApplyWaiting = waiting);
    }

    [RelayCommand]
    private async Task ApplyTargetResolutionAsync()
    {
        if (IsTargetApplyWaiting)
        {
            return;
        }

        await RunApplyFeedbackAsync(
            async () =>
            {
                try
                {
                    var targetResolution =
                        (uint)Math.Round(
                            SettingsTargetResolutionHeight);

                    if (
                        string.Equals(
                            SettingsSelectedPreset,
                            "Custom",
                            StringComparison.OrdinalIgnoreCase))
                    {
                        var shownTargetFps =
                            (double)(CustomTargetFps ?? 60);

                        var internalTargetFps =
                            shownTargetFps * 1.15;

                        var minimumResolution =
                            (uint)(CustomMinimumResolution ?? 800);

                        var maximumResolution =
                            (uint)(CustomMaximumResolution ?? 5000);

                        targetResolution =
                            Math.Clamp(
                                targetResolution,
                                minimumResolution,
                                maximumResolution);

                        await _presetService.WriteCustomPresetAsync(
                            shownTargetFps,
                            internalTargetFps,
                            minimumResolution,
                            maximumResolution,
                            targetResolution);
                    }
                    else
                    {
                        await _presetService
                            .WritePresetTargetResolutionAsync(
                                SettingsSelectedPreset,
                                targetResolution);
                    }

                    SettingsStatusText =
                        $"Target resolution requested: " +
                        $"{targetResolution}p";
                }
                catch (Exception exception)
                {
                    SettingsStatusText =
                        $"Target resolution error: " +
                        $"{exception.Message}";
                }
            },
            waiting =>
                IsTargetApplyWaiting = waiting);
    }

    [RelayCommand]
    private async Task ApplyCustomPresetAsync()
    {
        // Prevent repeated Apply requests.
        if (IsCustomPresetApplyWaiting)
        {
            return;
        }

        // Validate all inputs before entering the waiting state.
        if (
            !CustomTargetFps.HasValue ||
            !CustomMinimumResolution.HasValue ||
            !CustomMaximumResolution.HasValue)
        {
            CustomPresetStatusText =
                "Please enter all Custom Preset values.";

            return;
        }

        var shownTargetFps =
            (double)CustomTargetFps.Value;

        var minimumValue =
            CustomMinimumResolution.Value;

        var maximumValue =
            CustomMaximumResolution.Value;

        if (
            shownTargetFps < 10.0 ||
            shownTargetFps > 240.0 ||
            minimumValue < 512 ||
            minimumValue > 8192 ||
            maximumValue < 512 ||
            maximumValue > 8192 ||
            minimumValue >= maximumValue)
        {
            CustomPresetStatusText =
                "Invalid Custom Preset values.";

            return;
        }

        var minimumResolution =
            (uint)minimumValue;

        var maximumResolution =
            (uint)maximumValue;

        var internalTargetFps =
            shownTargetFps * 1.15;

        var targetResolution =
            (uint)Math.Clamp(
                Math.Round(SettingsTargetResolutionHeight),
                minimumResolution,
                maximumResolution);

        try
        {
            // Enter waiting state.
            IsCustomPresetApplyWaiting = true;
            CustomPresetApplyText = "Wait...";

            // Write the requested Custom Preset.
            await _presetService.WriteCustomPresetAsync(
                shownTargetFps,
                internalTargetFps,
                minimumResolution,
                maximumResolution,
                targetResolution);

            SettingsTargetResolutionHeight =
                targetResolution;

            CustomPresetStatusText =
                "Custom Preset request written.";

            // Briefly preserve the waiting appearance.
            await Task.Delay(1200);
        }
        catch (Exception exception)
        {
            CustomPresetStatusText =
                $"Custom Preset error: {exception.Message}";
        }
        finally
        {
            // Restore the normal Apply appearance.
            IsCustomPresetApplyWaiting = false;
            CustomPresetApplyText = "Apply";
        }
    }

    [RelayCommand]
    private void OpenSettings()
    {
        /*
            Start the settings controls from the currently
            applied controller values.
        */
        SettingsSelectedPreset =
            SelectedPreset;

        IsCustomPresetSelected =
            string.Equals(
                SelectedPreset,
                "Custom",
                StringComparison.OrdinalIgnoreCase);

        var presetIndex =
            PresetOptions
                .ToList()
                .FindIndex(
                    preset => string.Equals(
                        preset,
                        SelectedPreset,
                        StringComparison.OrdinalIgnoreCase));

        SettingsPresetIndex =
            presetIndex >= 0
                ? presetIndex
                : 0;

        SettingsTargetResolutionHeight =
            _latestTargetResolutionHeight > 0.0
                ? _latestTargetResolutionHeight
                : ManualResolutionHeight;

        SettingsStatusText =
            string.Empty;

        IsPresetExpanderOpen = false;

        // Start with all explanations collapsed.
        IsPresetHelpOpen = false;
        IsTargetResolutionHelpOpen = false;
        IsVramSettingsHelpOpen = false;

        // Refresh automatic VRAM values before
        // allowing the user to edit them.
        if (
            UseAutomaticVramSettings &&
            _latestMetricSnapshot is not null)
        {
            UpdateAutomaticVramSettings(
                _latestMetricSnapshot);
        }

        IsSettingsOpen = true;
    }

    [RelayCommand]
    private void CloseSettings()
    {
        IsSettingsOpen =
            false;
    }

    [RelayCommand]
    private void CloseMetricPicker()
    {
        MetricPickerMargin =
            new global::Avalonia.Thickness(0, 0, 0, -235);

        MetricPickerHitTestEnabled = false;

        IsMetricPickerOpen = false;

        _selectedMetricRow = null;
        _metricPickerAdding = false;
    }

    [RelayCommand]
    private async Task ReplaceMetricAsync(
        string metricName)
    {
        if (
            _selectedMetricBar is null ||
            _selectedMetricRow is null)
        {
            return;
        }

        if (!Enum.TryParse<MetricBarType>(
            metricName,
            out var newType))
        {
            return;
        }

        if (!Enum.IsDefined(newType))
        {
            return;
        }

        var selectedBar = _selectedMetricBar;
        var selectedRow = _selectedMetricRow;

        if (_metricPickerAdding)
        {
            // Each row supports two metrics.
            if (selectedRow.HasSecondaryBar)
            {
                return;
            }

            // Prevent duplicate metrics.
            if (MetricBars.Any(bar => bar.Type == newType))
            {
                return;
            }

            var newBar = new MetricBarItem(
                newType,
                OpenMetricPicker);

            selectedRow.SecondaryBar = newBar;

            MetricBars.Add(newBar);
        }
        else
        {
            // Preserve the existing swap behavior.
            var existingBar =
                MetricBars.FirstOrDefault(bar =>
                    bar != selectedBar &&
                    bar.Type == newType);

            if (existingBar is not null)
            {
                existingBar.Type = selectedBar.Type;
            }

            selectedBar.Type = newType;
        }

        if (_latestMetricSnapshot is not null)
        {
            UpdateMetricBars(_latestMetricSnapshot);
        }

        selectedRow.IsMenuOpen = false;
        selectedRow.IsDescriptionOpen = false;

        CloseMetricPicker();

        await SaveMetricRowsAsync();
    }

    [RelayCommand]
    private async Task FinishSetupAsync()
    {
        if (IsSetupFinishing)
        {
            return;
        }

        string[] presets =
        {
            "Low",
            "Medium",
            "High",
            "Ultra"
        };

        if (
            SetupPresetIndex < 0 ||
            SetupPresetIndex >= presets.Length)
        {
            SetupStatusText =
                "Please select a performance preset.";

            return;
        }

        var selectedPreset =
            presets[SetupPresetIndex];

        try
        {
            IsSetupFinishing = true;

            SetupStatusText =
                "Saving your performance preset...";

            // Save the selected preset using the existing service.
            await _presetService.WritePresetAsync(
                selectedPreset);

            SetupStatusText = string.Empty;

            IsSetupPresetPageVisible = false;

            // ============================================================
            // Continue first-launch setup
            // ============================================================

            if (
                IsMotionSmoothingEnabled &&
                !_motionSmoothingPromptHandledThisSession)
            {
                // Motion Smoothing warning comes first.
                OpenMotionSmoothingSetup();
            }
            else if (_lowVramWarningRequired)
            {
                // Show the Low VRAM warning when necessary.
                OpenLowVramSetup();
            }
            else
            {
                // No additional setup pages required.
                await CompleteSetupAsync();
            }
        }
        catch (Exception exception)
        {
            SetupStatusText =
                $"Could not finish setup: {exception.Message}";
        }
        finally
        {
            IsSetupFinishing = false;
        }
    }

    [RelayCommand]
    private async Task KeepMotionSmoothingEnabledAsync()
    {
        if (IsMotionSmoothingChangePending)
        {
            return;
        }

        _motionSmoothingPromptHandledThisSession = true;

        IsSetupMotionSmoothingPageVisible = false;

        SetupStatusText = string.Empty;

        if (
            _initialSetupRequired &&
            _lowVramWarningRequired)
        {
            OpenLowVramSetup();
        }
        else if (_initialSetupRequired)
        {
            await CompleteSetupAsync();
        }
        else
        {
            IsSetupOpen = false;
        }
    }

    [RelayCommand]
    private async Task DisableMotionSmoothingAsync()
    {
        if (IsMotionSmoothingChangePending)
        {
            return;
        }

        try
        {
            IsMotionSmoothingChangePending = true;

            SetupStatusText =
                "Disabling Motion Smoothing...";

            await _commandService.SendAsync(
                "set_motion_smoothing",
                enabled: false);

            // Do not close the wizard here.
            // Wait for controller telemetry to confirm success.
        }
        catch (Exception exception)
        {
            IsMotionSmoothingChangePending = false;

            SetupStatusText =
                $"Could not disable Motion Smoothing: " +
                exception.Message;
        }
    }

    [RelayCommand]
    private async Task ApplyVramSettingsAsync()
    {
        if (IsVramSettingsApplyWaiting)
        {
            return;
        }

        // Ensure both values are present.
        if (
            !VramSafetyReservePercent.HasValue ||
            !VramTransitionMinimumHeight.HasValue)
        {
            VramSettingsStatusText =
                "Please enter both VRAM settings.";

            return;
        }

        var reserve =
            VramSafetyReservePercent.Value;

        var minimumHeight =
            VramTransitionMinimumHeight.Value;

        // Validate the values.
        if (
            reserve < 0 ||
            reserve > 50 ||
            minimumHeight < 512 ||
            minimumHeight > 4000)
        {
            VramSettingsStatusText =
                "Invalid VRAM settings.";

            return;
        }

        try
        {
            IsVramSettingsApplyWaiting = true;
            VramSettingsApplyText = "Wait...";

            // Load existing settings to preserve
            // Aggressive Mode and Resolution Boundary.
            var settings =
                await _controllerSettingsService.LoadAsync();

            // Save the displayed values as manual overrides.
            settings.VramSafetyReservePercent =
                (double)reserve;

            settings.VramTransitionMinimumHeight =
                (uint)minimumHeight;

            await _controllerSettingsService.SaveAsync(
                settings);

            // The controller now has manual overrides.
            UseAutomaticVramSettings = false;

            VramSettingsStatusText =
                "VRAM settings saved.";

            await Task.Delay(1000);
        }
        catch (Exception exception)
        {
            VramSettingsStatusText =
                $"Could not save VRAM settings: {exception.Message}";
        }
        finally
        {
            IsVramSettingsApplyWaiting = false;
            VramSettingsApplyText = "Apply";
        }
    }

    [RelayCommand]
    private async Task CompleteLowVramSetupAsync()
    {
        await CompleteSetupAsync();
    }

    private static IBrush CreateMetricGradient(
        params string[] colors)
    {
        var gradient = new LinearGradientBrush
        {
            StartPoint =
                new global::Avalonia.RelativePoint(
                    0.5,
                    0,
                    global::Avalonia.RelativeUnit.Relative),

            EndPoint =
                new global::Avalonia.RelativePoint(
                    0.5,
                    1,
                    global::Avalonia.RelativeUnit.Relative)
        };

        for (var index = 0; index < colors.Length; index++)
        {
            gradient.GradientStops.Add(
                new GradientStop(
                    Color.Parse(colors[index]),
                    (double)index / (colors.Length - 1)));
        }

        return gradient;
    }

    private static readonly IBrush FpsBarBrush =
        CreateMetricGradient(
            "#FF83FFB4",
            "#FF25C96D",
            "#FF08743D");

    private static readonly IBrush GpuBudgetBarBrush =
        CreateMetricGradient(
            "#FF9AEAFF",
            "#FF249FD8",
            "#FF075686");

    private static readonly IBrush ResolutionBarBrush =
        CreateMetricGradient(
            "#FFF3A0FF",
            "#FFB63AD7",
            "#FF631579");

    private static readonly IBrush VramBarBrush =
        CreateMetricGradient(
            "#FFFF8798",
            "#FFFF4560",
            "#FFD42140");

    private static readonly IBrush ResolutionScaleBarBrush =
        CreateMetricGradient(
            "#FF8FAAFF",
            "#FF527DE8",
            "#FF243F99");

    // ============================================================
    // Estimated VRAM Limit: Dark Green
    // ============================================================

    private static readonly IBrush VramLimitBarBrush =
        CreateMetricGradient(
            "#FF49B879",
            "#FF238653",
            "#FF105C37",
            "#FF073D25");

    private static readonly IBrush VramLimitBackgroundBrush =
        new SolidColorBrush(
            Color.Parse("#8010241B"));

    private static readonly IBrush VramLimitBorderBrush =
        new SolidColorBrush(
            Color.Parse("#AA38A66C"));

    private ControllerSnapshot? _latestMetricSnapshot;

    private void UpdateMetricBars(
        ControllerSnapshot snapshot)
    {
        foreach (var bar in MetricBars)
        {
            UpdateMetricBar(bar, snapshot);
        }
    }

    private void UpdateMetricBar(
        MetricBarItem bar,
        ControllerSnapshot snapshot)
    {
        switch (bar.Type)
        {
            case MetricBarType.EstimatedFramerate:
            {
                bar.FillBrush = FpsBarBrush;

                bar.BackgroundBrush =
                    new SolidColorBrush(
                        Color.Parse("#8020362A"));

                bar.BorderBrush =
                    new SolidColorBrush(
                        Color.Parse("#AA52FFA0"));

                bar.Maximum =
                    snapshot.RefreshRateHz > 0
                        ? snapshot.RefreshRateHz
                        : Math.Max(snapshot.TargetFps, 90);

                bar.Value =
                    snapshot.EstimatedFps > 0
                        ? Math.Clamp(
                            snapshot.EstimatedFps,
                            0,
                            bar.Maximum)
                        : 0;

                bar.DisplayText =
                    snapshot.EstimatedFps > 0
                        ? $"Estimated Framerate - " +
                        $"{snapshot.EstimatedFps:0} FPS"
                        : "Estimated Framerate - N/A";

                bar.CompactDisplayText =
                    snapshot.EstimatedFps > 0
                        ? $"FPS - " +
                        $"{snapshot.EstimatedFps:0}"
                        : "FPS - N/A";

                break;
            }

            case MetricBarType.GpuBudget:
            {
                bar.FillBrush = GpuBudgetBarBrush;

                bar.BackgroundBrush =
                    new SolidColorBrush(
                        Color.Parse("#80172936"));

                bar.BorderBrush =
                    new SolidColorBrush(
                        Color.Parse("#AA54D9FF"));

                var budgetMs =
                    snapshot.EffectiveBudgetMs > 0
                        ? snapshot.EffectiveBudgetMs
                        : snapshot.TargetBudgetMs;

                var percent =
                    budgetMs > 0 &&
                    snapshot.EffectiveGpuMs > 0
                        ? snapshot.EffectiveGpuMs /
                        budgetMs * 100
                        : snapshot.GpuBudgetPercent;

                bar.Value =
                    budgetMs > 0
                        ? Math.Clamp(percent, 0, 100)
                        : 0;

                bar.DisplayText =
                    budgetMs > 0
                        ? $"GPU Budget Used - {percent:0}%"
                        : "GPU Budget Used - N/A";

                bar.CompactDisplayText =
                    budgetMs > 0
                        ? $"Budget - {percent:0}%"
                        : "Budget - N/A";

                break;
            }

            case MetricBarType.Resolution:
            {
                bar.FillBrush = ResolutionBarBrush;

                bar.BackgroundBrush =
                    new SolidColorBrush(
                        Color.Parse("#802C1935"));

                bar.BorderBrush =
                    new SolidColorBrush(
                        Color.Parse("#AADF63FF"));

                bar.Maximum =
                    Math.Max(
                        snapshot.MaximumRenderHeight,
                        1);

                bar.Value =
                    Math.Clamp(
                        snapshot.CurrentRenderHeight,
                        0,
                        bar.Maximum);

                bar.DisplayText =
                    snapshot.CurrentRenderHeight > 0
                        ? $"Resolution - " +
                        $"{snapshot.CurrentRenderHeight}p"
                        : "Resolution - N/A";

                bar.CompactDisplayText =
                    snapshot.CurrentRenderHeight > 0
                        ? $"Res. - " +
                        $"{snapshot.CurrentRenderHeight}p"
                        : "Res. - N/A";

                break;
            }

            case MetricBarType.VramUsage:
            {
                bar.FillBrush = VramBarBrush;

                bar.BackgroundBrush =
                    new SolidColorBrush(
                        Color.Parse("#802A1018"));

                bar.BorderBrush =
                    new SolidColorBrush(
                        Color.Parse("#AAFF4560"));

                bar.Maximum = 100;

                var available =
                    snapshot.GpuMemoryAvailable &&
                    snapshot.GpuMemoryTotalGiB > 0;

                bar.Value =
                    available
                        ? Math.Clamp(
                            snapshot.GpuMemoryUsedPercent,
                            0,
                            100)
                        : 0;

                bar.DisplayText =
                    available
                        ? $"VRAM Usage - " +
                        $"{snapshot.GpuMemoryUsedPercent:0}%"
                        : "VRAM Usage - N/A";

                bar.CompactDisplayText =
                    available
                        ? $"VRAM - {snapshot.GpuMemoryUsedPercent:0}%"
                        : "VRAM - N/A";

                break;
            }

            case MetricBarType.ResolutionScale:
            {
                bar.FillBrush = ResolutionScaleBarBrush;

                bar.BackgroundBrush =
                    new SolidColorBrush(
                        Color.Parse("#80121A38"));

                bar.BorderBrush =
                    new SolidColorBrush(
                        Color.Parse("#AA527DE8"));

                // SteamVR scale is a percentage, not
                // the vertical resolution itself.
                var maximumScale =
                    snapshot.BaseRenderHeight > 0 &&
                    snapshot.MaximumRenderHeight > 0
                        ? Math.Pow(
                            (double)snapshot.MaximumRenderHeight /
                            snapshot.BaseRenderHeight,
                            2) * 100.0
                        : 100.0;

                bar.Maximum =
                    Math.Max(maximumScale, 1);

                bar.Value =
                    Math.Clamp(
                        snapshot.CurrentScalePercent,
                        0,
                        bar.Maximum);

                bar.DisplayText =
                    snapshot.CurrentScalePercent > 0
                        ? $"Resolution Scale - " +
                        $"{snapshot.CurrentScalePercent:0.0}%"
                        : "Resolution Scale - N/A";

                bar.CompactDisplayText =
                    snapshot.CurrentScalePercent > 0
                        ? $"Scale - {snapshot.CurrentScalePercent:0}%"
                        : "Scale - N/A";

                break;
            }

            // ============================================================
            // Estimated VRAM Limit
            // ============================================================

            case MetricBarType.EstimatedVramLimit:
            {
                bar.FillBrush = VramLimitBarBrush;

                bar.BackgroundBrush =
                    VramLimitBackgroundBrush;

                bar.BorderBrush =
                    VramLimitBorderBrush;

                // The progress bar represents the current
                // preset's usable vertical resolution range,
                // beginning at zero.
                bar.Maximum =
                    Math.Max(
                        snapshot.MaximumRenderHeight,
                        1.0);

                // Check that the controller has supplied
                // a valid VRAM resolution estimate.
                var available =
                    snapshot.VramBudgetValid &&
                    snapshot.VramMaximumRenderHeight > 0;

                if (available)
                {
                    // Preserve the actual estimated VRAM limit.
                    var estimatedHeight =
                        (double)snapshot.VramMaximumRenderHeight;

                    // Only clamp the visual fill.
                    // The text should show the actual estimate.
                    bar.Value =
                        Math.Clamp(
                            estimatedHeight,
                            0.0,
                            bar.Maximum);

                    bar.DisplayText =
                        $"Estimated VRAM Limit - {estimatedHeight:0}p";

                    bar.CompactDisplayText =
                        $"Limit - {estimatedHeight:0}p";
                }
                else
                {
                    bar.Value = 0.0;

                    bar.DisplayText =
                        "Estimated VRAM Limit - N/A";

                    bar.CompactDisplayText =
                        "Limit - N/A";
                }

                break;
            }
        }
    }

    private async Task LoadMetricLayoutAsync()
    {
        var savedRows =
            await MetricLayoutService.LoadRowsAsync();

        if (savedRows is null)
        {
            return;
        }

        Dispatcher.UIThread.Post(() =>
        {
            var parsedRows =
                new List<(
                    MetricBarType Primary,
                    MetricBarType? Secondary)>();

            var usedTypes =
                new HashSet<MetricBarType>();

            foreach (var saved in savedRows)
            {
                if (
                    !Enum.TryParse<MetricBarType>(
                        saved.Primary,
                        out var primaryType) ||
                    !Enum.IsDefined(primaryType) ||
                    !usedTypes.Add(primaryType))
                {
                    return;
                }

                MetricBarType? secondaryType = null;

                if (!string.IsNullOrWhiteSpace(saved.Secondary))
                {
                    if (
                        !Enum.TryParse<MetricBarType>(
                            saved.Secondary,
                            out var parsedSecondary) ||
                        !Enum.IsDefined(parsedSecondary) ||
                        !usedTypes.Add(parsedSecondary))
                    {
                        return;
                    }

                    secondaryType = parsedSecondary;
                }

                parsedRows.Add((
                    primaryType,
                    secondaryType));
            }

            if (parsedRows.Count != 3)
            {
                return;
            }

            MetricBars.Clear();
            MetricRows.Clear();

            foreach (var saved in parsedRows)
            {
                AddMetricRow(saved.Primary);

                if (saved.Secondary.HasValue)
                {
                    var row = MetricRows[^1];

                    var secondaryBar = new MetricBarItem(
                        saved.Secondary.Value,
                        OpenMetricPicker);

                    row.SecondaryBar = secondaryBar;

                    MetricBars.Add(secondaryBar);
                }
            }

            if (_latestMetricSnapshot is not null)
            {
                UpdateMetricBars(_latestMetricSnapshot);
            }
        });
    }

    private double _latestCurrentRenderHeight;
    private double _latestCurrentScalePercent;

    private bool
        _updatingManualResolutionFromTelemetry;

    private bool
        _manualResolutionDirty;

    private uint?
        _pendingManualResolutionHeight;

    private const int MaximumHistorySamples =
        120;

    private readonly Queue<PerformanceSample>
        _performanceSamples =
            new();

    private readonly PresetService
        _presetService =
            new();

    private double
        _latestTargetResolutionHeight;

    public ObservableCollection<string> PresetOptions
    {
        get;
    } = new()
    {
        "Low",
        "Medium",
        "High",
        "Ultra",
        "Custom"
    };

    public ObservableCollection<string>
        PresetDisplayOptions
    {
        get;
    } =
    [
        "Low - Refresh Rate FPS Target",
        "Medium - 60 FPS Target",
        "High - 45 FPS Target",
        "Ultra - 30 FPS Target",
        "Custom - Custom FPS Target"
    ];

    // ============================================================
    // Update preset choices for Motion Smoothing
    // ============================================================

    private void RefreshPresetOptions(double refreshRateHz)
    {
        var smoothingEnabled =
            IsMotionSmoothingEnabled;

        var validRefreshRate =
            double.IsFinite(refreshRateHz) &&
            refreshRateHz > 0.0;

        var rate =
            validRefreshRate
                ? refreshRateHz
                : 90.0;

        // Preserve the selected preset by name.
        var selectedPreset =
            SettingsSelectedPreset;

        PresetOptions.Clear();
        PresetDisplayOptions.Clear();

        PresetOptions.Add("Low");
        PresetDisplayOptions.Add(
            $"Low - {rate:0.#} FPS Target");

        PresetOptions.Add("Medium");
        PresetDisplayOptions.Add(
            smoothingEnabled
                ? $"Medium - {rate / 2.0:0.#} FPS Target"
                : "Medium - 60 FPS Target");

        PresetOptions.Add("High");
        PresetDisplayOptions.Add(
            smoothingEnabled
                ? $"High - {rate / 3.0:0.#} FPS Target"
                : "High - 45 FPS Target");

        if (!smoothingEnabled)
        {
            PresetOptions.Add("Ultra");
            PresetDisplayOptions.Add(
                "Ultra - 30 FPS Target");
        }

        PresetOptions.Add("Custom");
        PresetDisplayOptions.Add(
            "Custom - Custom FPS Target");

        // Ultra is unavailable with Motion Smoothing.
        if (
            smoothingEnabled &&
            string.Equals(
                selectedPreset,
                "Ultra",
                StringComparison.OrdinalIgnoreCase))
        {
            selectedPreset = "High";
        }

        var index =
            PresetOptions.IndexOf(selectedPreset);

        SettingsPresetIndex =
            index >= 0 ? index : 0;

        SettingsSelectedPreset =
            PresetOptions[SettingsPresetIndex];

        OnPropertyChanged(
            nameof(SettingsPresetHeaderText));
    }

    public MainWindowViewModel()
    {
        // Show setup until the first-launch wizard is completed.
        _initialSetupRequired =
            !_setupService.IsSetupComplete();

        IsSetupOpen =
            _initialSetupRequired;

        IsSetupPresetPageVisible =
            _initialSetupRequired;

        IsSetupMotionSmoothingPageVisible =
            false;

        AddMetricRow(
            MetricBarType.EstimatedFramerate);

        AddMetricRow(
            MetricBarType.GpuBudget);

        AddMetricRow(
            MetricBarType.Resolution);

        _telemetryService.SnapshotReceived +=
            OnSnapshotReceived;

        _telemetryService.ConnectionError +=
            OnConnectionError;

        // Restore previously saved Custom Preset values.
        _ = LoadSavedCustomPresetAsync();

        _ = LoadMetricLayoutAsync();

        _ = LoadControllerSettingsAsync();

        _telemetryService.Start();
    }

    private static string GetMetricName(
        MetricBarType type)
    {
        return type switch
        {
            MetricBarType.EstimatedFramerate =>
                "Estimated Framerate",

            MetricBarType.GpuBudget =>
                "GPU Budget Used",

            MetricBarType.Resolution =>
                "Resolution",

            MetricBarType.VramUsage =>
                "VRAM Usage",

            MetricBarType.ResolutionScale =>
                "Resolution Scale",

            MetricBarType.EstimatedVramLimit =>
                "Estimated VRAM Limit",

            _ => "Unknown Metric"
        };
    }

    private static string GetMetricDescription(
        MetricBarType type)
    {
        return type switch
        {
            MetricBarType.EstimatedFramerate =>
                "VRPC can't actually see the FPS of your game (And yes, " +
                "I've tried many times to get it to), So it's estimating " +
                "your FPS based on how long the CPU and GPU are taking to " +
                "render each frame. PLEASE let me (Tuck2846) know if this " +
                "ever gets really inaccurate for you; It should ideally never " +
                "get more than 10 FPS away from the actual FPS.",

            MetricBarType.GpuBudget =>
                "GPU Budget Used shows how much of VRPC's internal " +
                "frametime budget is being used by the GPU. Less than " +
                "100% means the GPU's FPS is higher than the target FPS, While " +
                "more than 100% means it's lower. VRPC is supposed to start " +
                "changing the resolution once this gets outside of around " +
                "a 75% - 110% range, Or 85% - 105% if you have Aggressive " +
                "Mode on.",

            MetricBarType.Resolution =>
                "This is the current Resolution measured in vertical pixels. " +
                "Why this way? Because people usually understand the terms '720p', " +
                "'1080p', And '1440p' more than they understand stuff like '120%'. " +
                "Also, The same percentage means different resolutions on different " +
                "PCs because it's relative to your headset's native resolution. (You " +
                "can still use the 'Resolution Scale' bar if you like it that way though)",

            MetricBarType.VramUsage =>
                "VRAM Usage shows the amount of your GPU's VRAM that's currently being " +
                "used. Go to Extra Details if you'd like to see how much that is in " +
                "Gigabyt- *cough* GigaBITS, Sorry.",

            MetricBarType.ResolutionScale =>
                "'Resolution Scale' is the term SteamVR likes to use for it's resolution " +
                "setting. '100%' could mean a couple things: Your headset's native " +
                "resolution (If using SteamVR directly), Or your current streaming " +
                "resolution (If using something like ALVR or Virtual Desktop). By the " +
                "way... If you're using a Link Cable (Or have good internet), You should " +
                "be able turn up your streaming resolution for basically free! I'd " +
                "highly recommend it, Since that will make all resolutions look better " +
                "to an extent (Even the lower ones).",

            MetricBarType.EstimatedVramLimit =>
                "Estimated VRAM Limit shows the highest resolution VRPC thinks " +
                "will fit in your VRAM currently (Minus whatever 'VRAM Headroom %' is set " +
                "to). I'm using a fairly nutty algorithim to calculate this, But it's SO " +
                "worth it since VRAM stutters have been the bane of my existence while " +
                "developing this thing.",

            _ => "No description available."
        };
    }

    private void ShowMetricHelp(
        MetricRowItem row)
    {
        if (_selectedMetricBar is null)
        {
            return;
        }

        row.DescriptionText =
            GetMetricDescription(
                _selectedMetricBar.Type);

        row.IsDescriptionOpen =
            !row.IsDescriptionOpen;
    }

    private void OpenReplaceMetricPicker(
        MetricRowItem row)
    {
        if (_selectedMetricBar is null)
        {
            return;
        }

        _selectedMetricRow = row;
        _metricPickerAdding = false;

        MetricPickerTitle =
            $"Replace {GetMetricName(_selectedMetricBar.Type)} With...?";

        OpenMetricPickerOverlay();
    }

    private void OpenAddMetricPicker(
        MetricRowItem row)
    {
        if (_selectedMetricBar is null)
        {
            return;
        }

        if (row.HasSecondaryBar)
        {
            return;
        }

        _selectedMetricRow = row;
        _metricPickerAdding = true;

        MetricPickerTitle = "Add Which Bar?";

        OpenMetricPickerOverlay();
    }

    // ============================================================
    // Remove a bar from a split metric row
    // ============================================================

    private void RemoveMetricBar(
        MetricRowItem row)
    {
        // A row must contain two bars before one can be removed.
        if (
            !row.HasSecondaryBar ||
            row.SecondaryBar is null ||
            _selectedMetricBar is null)
        {
            return;
        }

        var selectedBar = _selectedMetricBar;

        // Make sure the selected bar belongs to this row.
        if (
            selectedBar != row.PrimaryBar &&
            selectedBar != row.SecondaryBar)
        {
            return;
        }

        if (selectedBar == row.PrimaryBar)
        {
            // The left bar was selected.
            // Move the right bar into the primary position.
            var remainingBar = row.SecondaryBar;

            MetricBars.Remove(row.PrimaryBar);

            row.PrimaryBar = remainingBar;

            row.SecondaryBar = null;
        }
        else
        {
            // The right bar was selected.
            // Keep the existing left bar.
            MetricBars.Remove(row.SecondaryBar);

            row.SecondaryBar = null;
        }

        // Close the customization menu.
        row.IsMenuOpen = false;
        row.IsDescriptionOpen = false;

        // Clear the previous selection.
        _selectedMetricBar = null;
        _selectedMetricRow = null;

        if (_latestMetricSnapshot is not null)
        {
            UpdateMetricBars(_latestMetricSnapshot);
        }

        // Save the updated layout.
        _ = SaveMetricRowsAsync();
    }

    private void OpenMetricPickerOverlay()
    {
        IsMetricPickerOpen = true;
        MetricPickerHitTestEnabled = true;

        MetricPickerMargin =
            new global::Avalonia.Thickness(0);
    }

    private void OpenMetricPicker(
        MetricBarItem selectedBar)
    {
        var selectedRow =
            MetricRows.FirstOrDefault(row =>
                row.PrimaryBar == selectedBar ||
                row.SecondaryBar == selectedBar);

        if (selectedRow is null)
        {
            return;
        }

        // Clicking the same selected bar closes its menu.
        if (
            _selectedMetricBar == selectedBar &&
            selectedRow.IsMenuOpen)
        {
            selectedRow.IsMenuOpen = false;
            selectedRow.IsDescriptionOpen = false;

            _selectedMetricBar = null;
            _selectedMetricRow = null;

            return;
        }

        // Close other row menus.
        foreach (var row in MetricRows)
        {
            row.IsMenuOpen = false;
            row.IsDescriptionOpen = false;
        }

        _selectedMetricBar = selectedBar;
        _selectedMetricRow = selectedRow;

        selectedRow.IsMenuOpen = true;
    }

    private void AddMetricRow(MetricBarType type)
    {
        var bar = new MetricBarItem(
            type,
            OpenMetricPicker);

        var row = new MetricRowItem(
            bar,
            ShowMetricHelp,
            OpenReplaceMetricPicker,
            OpenAddMetricPicker,
            RemoveMetricBar);

        MetricBars.Add(bar);
        MetricRows.Add(row);
    }

    private async Task SaveMetricRowsAsync()
    {
        try
        {
            await MetricLayoutService.SaveRowsAsync(
                MetricRows);
        }
        catch (Exception exception)
        {
            Debug.WriteLine(
                $"Could not save metric layout: " +
                exception.Message);
        }
    }

    partial void OnSelectedPresetChanged(
        string value)
    {
        if (
            _updatingPresetFromTelemetry ||
            string.IsNullOrWhiteSpace(value)
        )
        {
            return;
        }

        _ =
            ApplySelectedPresetAsync(
                value);
    }

    private async Task ApplySelectedPresetAsync(
        string value)
    {
        try
        {
            await _presetService
                .WritePresetAsync(
                    value);

            PresetStatusText =
                $"Preset requested: {value}";
        }
        catch (Exception exception)
        {
            PresetStatusText =
                $"Preset error: {exception.Message}";
        }
    }

    partial void OnIsPresetHelpOpenChanged(bool value)
    {
        if (value)
        {
            IsTargetResolutionHelpOpen = false;
            IsVramSettingsHelpOpen = false;
        }
    }

    partial void OnIsTargetResolutionHelpOpenChanged(bool value)
    {
        if (value)
        {
            IsPresetHelpOpen = false;
            IsVramSettingsHelpOpen = false;
        }
    }

    partial void OnIsVramSettingsHelpOpenChanged(bool value)
    {
        if (value)
        {
            IsPresetHelpOpen = false;
            IsTargetResolutionHelpOpen = false;
        }
    }

    partial void OnSettingsPresetIndexChanged(
        int value)
    {
        if (
            value < 0 ||
            value >= PresetOptions.Count)
        {
            return;
        }

        SettingsSelectedPreset =
            PresetOptions[value];

        // Show custom settings only when Custom is selected.
        IsCustomPresetSelected =
            string.Equals(
                SettingsSelectedPreset,
                "Custom",
                StringComparison.OrdinalIgnoreCase);

        // Close the selector after choosing a preset.
        IsPresetExpanderOpen = false;
    }

    partial void OnManualResolutionHeightChanged(
        double value)
    {
        ManualResolutionValueText =
            $"{Math.Round(value):0}p";

        if (_updatingManualResolutionFromTelemetry)
        {
            return;
        }

        _manualResolutionDirty =
            true;
    }

    partial void OnSettingsTargetResolutionHeightChanged(
        double value)
    {
        SettingsTargetResolutionText =
            $"{Math.Round(value):0}p";
    }

    partial void OnStartWithSteamVrChanged(
        bool value)
    {
        if (_updatingAutoLaunchFromTelemetry)
        {
            return;
        }

        _autoLaunchChangePending = true;

        _requestedAutoLaunchValue = value;

        _autoLaunchRequestStartedAt =
            DateTime.UtcNow;

        _ = SetSteamVrAutoLaunchAsync(value);
    }

    private async Task SetSteamVrAutoLaunchAsync(
        bool value)
    {
        try
        {
            await _commandService.SendAsync(
                "set_autolaunch",
                enabled:
                    value);

            SteamVrAutoLaunchStatusText =
                value
                    ? "Enabling SteamVR auto-launch..."
                    : "Disabling SteamVR auto-launch...";
        }
        catch (Exception exception)
        {
            SteamVrAutoLaunchStatusText =
                $"Auto-launch error: " +
                $"{exception.Message}";
        }
    }

    private static double GetUserFacingTargetFps(
        ControllerSnapshot snapshot)
    {
        var refreshRate =
            snapshot.RefreshRateHz > 0.0
                ? snapshot.RefreshRateHz
                : 90.0;

        var smoothingEnabled =
            string.Equals(
                snapshot.MotionSmoothingState,
                "Enabled",
                StringComparison.OrdinalIgnoreCase);

        var preset =
            snapshot.PerformancePreset;

        if (
            string.Equals(
                preset,
                "Low",
                StringComparison.OrdinalIgnoreCase))
        {
            return refreshRate;
        }

        if (
            string.Equals(
                preset,
                "Medium",
                StringComparison.OrdinalIgnoreCase))
        {
            return smoothingEnabled
                ? refreshRate / 2.0
                : 60.0;
        }

        if (
            string.Equals(
                preset,
                "High",
                StringComparison.OrdinalIgnoreCase))
        {
            return smoothingEnabled
                ? refreshRate / 3.0
                : 45.0;
        }

        if (
            string.Equals(
                preset,
                "Ultra",
                StringComparison.OrdinalIgnoreCase))
        {
            return smoothingEnabled
                ? refreshRate / 3.0
                : 30.0;
        }

        // Custom keeps its existing target.
        return snapshot.TargetFps > 0.0
            ? snapshot.TargetFps / 1.15
            : 60.0;
    }

    private static async Task RunApplyFeedbackAsync(
        Func<Task> applyAction,
        Action<bool> setWaiting)
    {
        setWaiting(true);

        var stopwatch = Stopwatch.StartNew();

        try
        {
            // Execute the actual Apply operation.
            await applyAction();
        }
        finally
        {
            // Keep the waiting state visible for
            // at least one second after the click.
            var remaining =
                TimeSpan.FromSeconds(1) -
                stopwatch.Elapsed;

            if (remaining > TimeSpan.Zero)
            {
                await Task.Delay(remaining);
            }

            setWaiting(false);
        }
    }

    private async Task LoadSavedCustomPresetAsync()
    {
        try
        {
            var savedPreset =
                await _presetService.ReadCustomPresetAsync();

            if (savedPreset is null)
            {
                return;
            }

            Dispatcher.UIThread.Post(() =>
            {
                CustomTargetFps =
                    savedPreset.TargetFps;

                CustomMinimumResolution =
                    savedPreset.MinimumResolution;

                CustomMaximumResolution =
                    savedPreset.MaximumResolution;

                CustomPresetStatusText =
                    "Saved Custom Preset loaded.";
            });
        }
        catch (Exception exception)
        {
            Dispatcher.UIThread.Post(() =>
            {
                CustomPresetStatusText =
                    $"Could not load Custom Preset: " +
                    exception.Message;
            });
        }
    }

    private void OpenMotionSmoothingSetup()
    {
        _motionSmoothingPromptHandledThisSession = true;

        IsSetupPresetPageVisible = false;
        IsSetupMotionSmoothingPageVisible = true;

        IsSetupOpen = true;
    }

    private async Task LoadControllerSettingsAsync()
    {
        try
        {
            var settings =
                await _controllerSettingsService.LoadAsync();

            Dispatcher.UIThread.Post(() =>
            {
                _loadingControllerSettings = true;

                try
                {
                    // ============================================================
                    // Load VRAM configuration
                    // ============================================================

                    UseAutomaticVramSettings =
                        settings.VramSafetyReservePercent is null &&
                        settings.VramTransitionMinimumHeight is null;

                    if (UseAutomaticVramSettings)
                    {
                        // Automatic mode:
                        // Keep the controller's effective telemetry values.
                        if (_latestMetricSnapshot is not null)
                        {
                            UpdateAutomaticVramSettings(
                                _latestMetricSnapshot);
                        }
                    }
                    else
                    {
                        // Manual mode:
                        // Display the user's saved overrides.
                        VramSafetyReservePercent =
                            settings.VramSafetyReservePercent.HasValue
                                ? (decimal)settings.VramSafetyReservePercent.Value
                                : null;

                        VramTransitionMinimumHeight =
                            settings.VramTransitionMinimumHeight.HasValue
                                ? (decimal)settings.VramTransitionMinimumHeight.Value
                                : null;
                    }

                    // Load the other controller settings.
                    ResolutionBoundaryEnabled =
                        settings.ResolutionBoundaryEnabled;

                    AggressiveModeEnabled =
                        settings.AggressiveModeEnabled;
                }
                finally
                {
                    _loadingControllerSettings = false;
                }
            });
        }
        catch (Exception exception)
        {
            Dispatcher.UIThread.Post(() =>
            {
                VramSettingsStatusText =
                    $"Could not load settings: {exception.Message}";
            });
        }
    }

    // ============================================================
    // Synchronize automatic VRAM settings with telemetry
    // ============================================================

    private void UpdateAutomaticVramSettings(
        ControllerSnapshot snapshot)
    {
        // Only synchronize GPU-dependent defaults.
        if (!UseAutomaticVramSettings)
        {
            return;
        }

        // Don't overwrite values while the user
        // is editing settings.
        if (IsSettingsOpen)
        {
            return;
        }

        // Avoid displaying invalid telemetry.
        if (
            !snapshot.GpuMemoryAvailable ||
            !snapshot.VramBudgetValid ||
            !double.IsFinite(
                snapshot.VramSafetyReservePercent) ||
            snapshot.VramSafetyReservePercent < 0.0 ||
            snapshot.VramSafetyReservePercent > 50.0 ||
            snapshot.VramTransitionMinimumHeight < 512 ||
            snapshot.VramTransitionMinimumHeight > 4000)
        {
            return;
        }

        VramSafetyReservePercent =
            (decimal)snapshot.VramSafetyReservePercent;

        VramTransitionMinimumHeight =
            snapshot.VramTransitionMinimumHeight;
    }

    partial void OnResolutionBoundaryEnabledChanged(bool value)
    {
        if (
            _loadingControllerSettings ||
            _updatingResolutionBoundaryFromTelemetry)
        {
            return;
        }

        _resolutionBoundaryChangePending = true;

        _ = SaveResolutionBoundarySettingAsync();
    }

    private async Task SaveResolutionBoundarySettingAsync()
    {
        try
        {
            var settings =
                await _controllerSettingsService.LoadAsync();

            settings.ResolutionBoundaryEnabled =
                ResolutionBoundaryEnabled;

            await _controllerSettingsService.SaveAsync(
                settings);
        }
        catch (Exception exception)
        {
            VramSettingsStatusText =
                $"Could not update resolution boundary: " +
                exception.Message;
        }
    }

    partial void OnVramSettingsStatusTextChanged(string value)
    {
        OnPropertyChanged(nameof(HasVramSettingsStatus));
    }

    partial void OnAggressiveModeEnabledChanged(bool value)
    {
        if (_loadingControllerSettings)
        {
            return;
        }

        _ = SaveAggressiveModeSettingAsync();
    }

    private async Task SaveAggressiveModeSettingAsync()
    {
        try
        {
            var settings =
                await _controllerSettingsService.LoadAsync();

            settings.AggressiveModeEnabled =
                AggressiveModeEnabled;

            await _controllerSettingsService.SaveAsync(
                settings);
        }
        catch (Exception exception)
        {
            VramSettingsStatusText =
                $"Could not update Aggressive Mode: " +
                exception.Message;
        }
    }

    private void OpenLowVramSetup()
    {
        IsSetupPresetPageVisible = false;

        IsSetupMotionSmoothingPageVisible = false;

        IsSetupLowVramPageVisible = true;

        SetupStatusText = string.Empty;

        IsSetupOpen = true;
    }

    private async Task CompleteSetupAsync()
    {
        try
        {
            await _setupService.MarkSetupCompleteAsync();

            _initialSetupRequired = false;

            IsSetupPresetPageVisible = false;
            IsSetupMotionSmoothingPageVisible = false;
            IsSetupLowVramPageVisible = false;

            IsSetupOpen = false;

            SetupStatusText = string.Empty;
        }
        catch (Exception exception)
        {
            SetupStatusText =
                $"Could not complete setup: {exception.Message}";
        }
    }

    partial void OnIsMotionSmoothingEnabledChanged(bool value)
    {
        if (_updatingMotionSmoothingFromTelemetry)
        {
            return;
        }

        _motionSmoothingSettingPending = true;

        _requestedMotionSmoothingValue = value;

        _motionSmoothingRequestStartedAt =
            DateTime.UtcNow;

        _ = ApplyMotionSmoothingSettingAsync(value);
    }

    private async Task ApplyMotionSmoothingSettingAsync(
        bool enabled)
    {
        try
        {
            await _commandService.SendAsync(
                "set_motion_smoothing",
                enabled: enabled);
        }
        catch (Exception exception)
        {
            _motionSmoothingSettingPending = false;

            SettingsStatusText =
                $"Motion Smoothing error: {exception.Message}";
        }
    }

    private void OnSnapshotReceived(
        object? sender,
        ControllerSnapshot snapshot)
    {
        Dispatcher.UIThread.Post(() =>
        {
            ControllerStatus =
                snapshot.ControllerStatus;

            // Determine whether VRPC is waiting for SteamVR.
            var waitingForSteamVr =
                !snapshot.OpenVrConnected &&
                string.Equals(
                    snapshot.ControllerStatus,
                    "WaitingForSteamVR",
                    StringComparison.OrdinalIgnoreCase);

            IsWaitingForSteamVr = waitingForSteamVr;

            IsSteamVrConnected =
                snapshot.OpenVrConnected;

            PlatformText =
                $"Platform: {snapshot.Platform}";

            OpenVrText =
                snapshot.OpenVrConnected
                    ? "OpenVR: Connected"
                    : "OpenVR: Waiting";

            RenderTargetText =
                snapshot.RecommendedRenderWidth > 0 &&
                snapshot.RecommendedRenderHeight > 0
                    ? $"Render target: " +
                      $"{snapshot.RecommendedRenderWidth} × " +
                      $"{snapshot.RecommendedRenderHeight}"
                    : "Render target: N/A";

            RefreshRateText =
                snapshot.RefreshRateHz > 0.0
                    ? $"Refresh rate: " +
                      $"{snapshot.RefreshRateHz:0.#} Hz"
                    : "Refresh rate: N/A";

            // Update the Low preset description using the
            // headset refresh rate reported by SteamVR.
            SetupLowPresetDescription =
                snapshot.OpenVrConnected &&
                double.IsFinite(snapshot.RefreshRateHz) &&
                snapshot.RefreshRateHz > 0.0
                    ? $"{snapshot.RefreshRateHz:0.#} FPS Target - Low Quality"
                    : "Refresh Rate FPS Target - Low Quality";

            VrApplicationText =
                snapshot.VrGameActive
                    ? "VR application: Active"
                    : "VR application: Not active";

            EstimatedFpsText =
                snapshot.EstimatedFps > 0.0
                    ? $"Est. FPS: " +
                    $"{snapshot.EstimatedFps:0.0}"
                    : "Est. FPS: N/A";

            GpuFrameTimeText =
                snapshot.TotalGpuMs > 0.0
                    ? $"GPU frame time: " +
                    $"{snapshot.TotalGpuMs:0.00} ms"
                    : "GPU frame time: N/A";

            SceneGpuFrameTimeText =
                snapshot.SceneGpuMs > 0.0
                    ? $"Scene GPU time: " +
                    $"{snapshot.SceneGpuMs:0.00} ms"
                    : "Scene GPU time: N/A";

            CpuFrameTimeText =
                snapshot.AppRenderCpuMs > 0.0
                    ? $"Application CPU time: " +
                    $"{snapshot.AppRenderCpuMs:0.00} ms"
                    : "Application CPU time: N/A";

            CurrentScaleText =
                snapshot.CurrentScalePercent > 0.0
                    ? $"Current scale: " +
                    $"{snapshot.CurrentScalePercent:0.0}%"
                    : "Current scale: N/A";

            CurrentResolutionText =
                snapshot.CurrentRenderWidth > 0 &&
                snapshot.CurrentRenderHeight > 0
                    ? $"Current resolution: " +
                    $"{snapshot.CurrentRenderWidth} × " +
                    $"{snapshot.CurrentRenderHeight}"
                    : "Current resolution: N/A";

            FrameStatisticsText =
                $"Dropped frames: " +
                $"{snapshot.DroppedFrames:N0}  •  " +
                $"Mis-presented: " +
                $"{snapshot.MisPresentedFrames:N0}";

            LastUpdatedText =
                DateTimeOffset.TryParse(
                    snapshot.UpdatedAtUtc,
                    out var updatedAt)
                    ? $"Last updated: " +
                    $"{updatedAt.ToLocalTime():HH:mm:ss}"
                    : "Last updated: N/A";

            AutomationModeText =
                "Automation: Simulation";

            AutomaticPhaseText =
                $"Phase: {snapshot.AutomaticPhase}";

            AutomaticActionText =
                snapshot.AutomaticActionProposed
                    ? $"Action: {snapshot.AutomaticAction} proposed"
                    : $"Action: {snapshot.AutomaticAction}";

            BottleneckText =
                $"Bottleneck: {snapshot.Bottleneck}";

            TargetBudgetText =
                snapshot.TargetBudgetMs > 0.0
                    ? $"Target: " +
                    $"{snapshot.TargetFps:0.0} FPS " +
                    $"({snapshot.TargetBudgetMs:0.00} ms)"
                    : "Target budget: N/A";

            GpuBudgetText =
                snapshot.TargetBudgetMs > 0.0
                    ? $"GPU budget use: " +
                    $"{snapshot.GpuBudgetPercent:0.0}%"
                    : "GPU budget use: N/A";

            ProposedScaleText =
                snapshot.ProposedScalePercent > 0.0
                    ? $"Proposed scale: " +
                    $"{snapshot.ProposedScalePercent:0.0}%"
                    : "Proposed scale: N/A";

            ProposedResolutionText =
                snapshot.ProposedRenderWidth > 0 &&
                snapshot.ProposedRenderHeight > 0
                    ? $"Proposed resolution: " +
                    $"{snapshot.ProposedRenderWidth} × " +
                    $"{snapshot.ProposedRenderHeight}"
                    : "Proposed resolution: N/A";

            AutomaticReasonText =
                string.IsNullOrWhiteSpace(
                    snapshot.AutomaticReason)
                    ? "No automatic-controller reason available."
                    : snapshot.AutomaticReason;

            EffectiveGpuFrameTimeText =
                snapshot.EffectiveGpuMs > 0.0
                    ? $"Effective GPU time: " +
                    $"{snapshot.EffectiveGpuMs:0.00} ms"
                    : "Effective GPU time: N/A";

            GpuTimingSourceText =
                snapshot.SceneGpuPreferred
                    ? "Controller timing source: Scene GPU"
                    : "Controller timing source: Total GPU";

            FpsValueText =
                snapshot.EstimatedFps > 0.0
                    ? $"{snapshot.EstimatedFps:0} FPS"
                    : "-- FPS";

            FpsProgressMaximum =
                snapshot.RefreshRateHz > 0.0
                    ? snapshot.RefreshRateHz
                    : Math.Max(
                        snapshot.TargetFps,
                        90.0);

            FpsProgressValue =
                snapshot.EstimatedFps > 0.0
                    ? Math.Clamp(
                        snapshot.EstimatedFps,
                        0.0,
                        FpsProgressMaximum)
                    : 0.0;

            FpsMetricText =
                snapshot.EstimatedFps > 0.0
                    ? $"Estimated Framerate - " +
                    $"{snapshot.EstimatedFps:0} FPS"
                    : "Estimated Framerate - N/A";

            GpuBudgetValueText =
                snapshot.GpuBudgetPercent > 0.0
                    ? $"{snapshot.GpuBudgetPercent:0}%"
                    : "--%";

            ResolutionValueText =
                snapshot.CurrentRenderHeight > 0
                    ? $"{snapshot.CurrentRenderHeight}p"
                    : "----p";

            if (snapshot.CurrentRenderHeight > 0)
            {
                const double appliedResolutionTolerance =
                    3.0;

                var pendingResolutionApplied =
                    _pendingManualResolutionHeight
                        .HasValue &&
                    Math.Abs(
                        snapshot.CurrentRenderHeight -
                        _pendingManualResolutionHeight.Value) <=
                            appliedResolutionTolerance;

                if (pendingResolutionApplied)
                {
                    /*
                        SteamVR now reports the requested resolution.
                        Telemetry may control the slider again.
                    */
                    _pendingManualResolutionHeight =
                        null;

                    _manualResolutionDirty =
                        false;
                }

                if (!_manualResolutionDirty)
                {
                    _updatingManualResolutionFromTelemetry =
                        true;

                    ManualResolutionHeight =
                        snapshot.CurrentRenderHeight;

                    _updatingManualResolutionFromTelemetry =
                        false;
                }
            }

            MinimumResolutionHeight =
                snapshot.MinimumRenderHeight > 0
                    ? snapshot.MinimumRenderHeight
                    : 800.0;

            MaximumResolutionHeight =
                snapshot.MaximumRenderHeight >
                    snapshot.MinimumRenderHeight
                    ? snapshot.MaximumRenderHeight
                    : 3000.0;

            ResolutionProgressValue =
                snapshot.CurrentRenderHeight > 0
                    ? Math.Clamp(
                        snapshot.CurrentRenderHeight,
                        MinimumResolutionHeight,
                        MaximumResolutionHeight)
                    : 0.0;

            ResolutionMetricText =
                snapshot.CurrentRenderHeight > 0
                    ? $"Resolution - " +
                    $"{snapshot.CurrentRenderHeight}p"
                    : "Resolution - N/A";

            ModeText =
                snapshot.AutomaticWritesEnabled
                    ? "Mode: Automatic"
                    : "Mode: Simulation";

            IsControllerPaused =
                snapshot.ControllerPaused;

            ControllerButtonText =
                snapshot.ControllerPaused
                    ? "Resume Automatic Changes"
                    : "Pause Automatic Changes";

            ControllerButtonBrush =
                snapshot.ControllerPaused
                    ? new SolidColorBrush(
                        Color.Parse("#554D3905"))
                    : new SolidColorBrush(
                        Color.Parse("#55113D25"));

            ControllerButtonBorderBrush =
                snapshot.ControllerPaused
                    ? new SolidColorBrush(
                        Color.Parse("#FFFFE36A"))
                    : new SolidColorBrush(
                        Color.Parse("#FF70FF9A"));

            var userFacingTargetFps =
                GetUserFacingTargetFps(
                    snapshot);

            if (
                snapshot.EstimatedFps > 0.0 &&
                userFacingTargetFps > 0.0 &&
                double.IsFinite(
                    snapshot.EstimatedFps) &&
                double.IsFinite(
                    userFacingTargetFps)
            )
            {
                _performanceSamples.Enqueue(
                    new PerformanceSample(
                        snapshot.EstimatedFps,
                        userFacingTargetFps));

                while (
                    _performanceSamples.Count >
                        MaximumHistorySamples
                )
                {
                    _performanceSamples.Dequeue();
                }

                PerformanceHistory =
                    _performanceSamples
                        .ToArray();
            }

            GraphMaximumFps =
                snapshot.RefreshRateHz > 0.0
                    ? Math.Max(
                        snapshot.RefreshRateHz,
                        userFacingTargetFps)
                    : Math.Max(
                        90.0,
                        userFacingTargetFps);

            if (
                !string.IsNullOrWhiteSpace(
                    snapshot.PerformancePreset) &&
                !string.Equals(
                    SelectedPreset,
                    snapshot.PerformancePreset,
                    StringComparison.OrdinalIgnoreCase)
            )
            {
                _updatingPresetFromTelemetry =
                    true;

                SelectedPreset =
                    snapshot.PerformancePreset;

                _updatingPresetFromTelemetry =
                    false;
            }

            PresetStatusText =
                string.IsNullOrWhiteSpace(
                    snapshot.PresetStatus)
                    ? $"Preset: " +
                    $"{snapshot.PerformancePreset}"
                    : snapshot.PresetStatus;

            var lowPresetLabel =
                snapshot.RefreshRateHz > 0.0
                    ? $"Low - {snapshot.RefreshRateHz:0.#} FPS Target"
                    : "Low - Refresh Rate FPS Target";

            if (
                PresetDisplayOptions[0] !=
                    lowPresetLabel
            )
            {
                PresetDisplayOptions[0] =
                    lowPresetLabel;

                // Refresh the expander header if Low is selected.
                if (SettingsPresetIndex == 0)
                {
                    OnPropertyChanged(
                        nameof(SettingsPresetHeaderText));
                }
            }

            ExternalScaleStatusText =
                snapshot.ExternalScaleChangeDetected
                    ? snapshot.ExternalScaleStatus
                    : $"Expected scale: " +
                    $"{snapshot.ExpectedScalePercent:0.0}% • " +
                    $"Observed scale: " +
                    $"{snapshot.ObservedScalePercent:0.0}%";

            _latestCurrentRenderHeight =
                snapshot.CurrentRenderHeight;

            _latestCurrentScalePercent =
                snapshot.CurrentScalePercent;

            AutomaticWriteStatusText =
                string.IsNullOrWhiteSpace(
                    snapshot.AutomaticWriteBlockReason)
                    ? "Automatic write status: Unknown"
                    : $"Automatic write status: " +
                    $"{snapshot.AutomaticWriteBlockReason}";

            if (waitingForSteamVr)
            {
                PerformanceModeText =
                    "Looking for SteamVR...";

                PerformanceModeReasonText =
                    "VRPC is waiting for SteamVR to start (Or something is wrong).";
            }
            else
            {
                PerformanceModeText =
                    $"Mode: {snapshot.PerformanceMode}";

                PerformanceModeReasonText =
                    snapshot.PerformanceModeReason;
            }

            var displayedTargetFps =
                snapshot.EffectiveTargetFps > 0.0
                    ? snapshot.EffectiveTargetFps
                    : snapshot.TargetFps;

            var displayedBudgetMs =
                snapshot.EffectiveBudgetMs > 0.0
                    ? snapshot.EffectiveBudgetMs
                    : snapshot.TargetBudgetMs;

            TargetBudgetText =
                userFacingTargetFps > 0.0
                    ? $"Target: " +
                    $"{userFacingTargetFps:0.0} FPS"
                    : "Target: N/A";

            var displayedGpuBudgetPercent =
                displayedBudgetMs > 0.0 &&
                snapshot.EffectiveGpuMs > 0.0
                    ? snapshot.EffectiveGpuMs /
                    displayedBudgetMs *
                    100.0
                    : snapshot.GpuBudgetPercent;

            GpuBudgetProgressValue =
                Math.Clamp(
                    displayedGpuBudgetPercent,
                    0.0,
                    100.0);

            GpuBudgetMetricText =
                displayedBudgetMs > 0.0
                    ? $"GPU Budget Used - " +
                    $"{displayedGpuBudgetPercent:0}%"
                    : "GPU Budget Used - N/A";

            GpuBudgetText =
                displayedBudgetMs > 0.0
                    ? $"GPU budget use: " +
                    $"{displayedGpuBudgetPercent:0.0}%"
                    : "GPU budget use: N/A";

            GpuBudgetValueText =
                displayedBudgetMs > 0.0
                    ? $"{displayedGpuBudgetPercent:0}%"
                    : "--%";

            var modeColors =
                waitingForSteamVr
                    ? ("#FF626874", "#FF9299A6")
                    : (snapshot.PerformanceMode ?? string.Empty)
                        .Trim()
                        .ToUpperInvariant() switch
                    {
                        "NORMAL" =>
                            ("#FF32F02E", "#FF28BD25"),

                        "STEAMVR MENU" =>
                            ("#FF12DFF0", "#FF10A8B6"),

                        "VISUAL BALANCE" =>
                            ("#FFFF45B5", "#FFD63892"),

                        "VRAM LIMITED" =>
                            ("#FFFF5735", "#FFD4472B"),

                        "CPU BOTTLENECK" =>
                            ("#FFFFCC28", "#FFD2A721"),

                        "LOADING SCREEN" =>
                            ("#FFFFDEAD", "#FFD4B78E"),

                        _ =>
                            ("#FF9CA3AF", "#FF747B87")
                    };

            PerformanceModeBrush =
                new SolidColorBrush(
                    Color.Parse(modeColors.Item1));

            PerformanceModeBorderBrush =
                new SolidColorBrush(
                    Color.Parse(modeColors.Item2));

            var activeModeFlags =
                new List<string>();

            if (snapshot.VisualBalanceMode)
            {
                activeModeFlags.Add(
                    "Visual Balance");
            }

            if (snapshot.CpuBottleneckMode)
            {
                activeModeFlags.Add(
                    "CPU Bottleneck");
            }

            if (snapshot.SteamVrMenuMode)
            {
                activeModeFlags.Add(
                    "SteamVR Menu");
            }

            if (snapshot.LoadingScreenMode)
            {
                activeModeFlags.Add(
                    "Loading Screen");
            }

            if (snapshot.VramLimitedMode)
            {
                activeModeFlags.Add(
                    "VRAM Limited");
            }

            if (snapshot.DashboardRecoveryActive)
            {
                activeModeFlags.Add(
                    "Dashboard Recovery");
            }

            if (snapshot.LoadingScreenRecoveryActive)
            {
                activeModeFlags.Add(
                    "Loading Recovery");
            }

            PerformanceModeFlagsText =
                activeModeFlags.Count > 0
                    ? $"Mode flags: " +
                    string.Join(
                        ", ",
                        activeModeFlags)
                    : "Mode flags: Normal";

            // ============================================================
            // Detect low VRAM for first-launch setup
            // ============================================================

            if (
                _initialSetupRequired &&
                snapshot.GpuMemoryAvailable &&
                double.IsFinite(snapshot.GpuMemoryTotalGiB) &&
                snapshot.GpuMemoryTotalGiB > 0.0)
            {
                _lowVramWarningRequired =
                    snapshot.GpuMemoryTotalGiB <= 6.0;

                SetupDetectedVramText =
                    $"Detected GPU VRAM: " +
                    $"{snapshot.GpuMemoryTotalGiB:0.0} GiB";
            }

            // ============================================================
            // Update automatic VRAM values shown in Settings
            // ============================================================

            UpdateAutomaticVramSettings(snapshot);

            // ============================================================
            // GPU VRAM telemetry
            // ============================================================

            if (
                snapshot.GpuMemoryAvailable &&
                snapshot.GpuMemoryTotalGiB > 0.0)
            {
                GpuMemoryStatusText =
                    "GPU memory monitoring: Available";

                GpuMemoryUsageText =
                    $"VRAM used: " +
                    $"{snapshot.GpuMemoryUsedGiB:0.00} GiB";

                GpuMemoryTotalText =
                    $"Total VRAM: " +
                    $"{snapshot.GpuMemoryTotalGiB:0.00} GiB";

                GpuMemoryPercentText =
                    $"VRAM utilization: " +
                    $"{snapshot.GpuMemoryUsedPercent:0.0}%";
            }
            else
            {
                GpuMemoryStatusText =
                    "GPU memory monitoring: Unavailable";

                GpuMemoryUsageText =
                    "VRAM used: N/A";

                GpuMemoryTotalText =
                    "Total VRAM: N/A";

                GpuMemoryPercentText =
                    "VRAM utilization: N/A";
            }

            // Display the controller's configured thresholds.
            VramLimitThresholdText =
                snapshot.VramLimitEnterPercent > 0.0 &&
                snapshot.VramLimitExitPercent >= 0.0
                    ? $"VRAM Limited: " +
                    $"Enter at {snapshot.VramLimitEnterPercent:0.#}%, " +
                    $"exit below {snapshot.VramLimitExitPercent:0.#}%"
                    : "VRAM Limited thresholds: N/A";

            // ============================================================
            // Resolution-aware VRAM diagnostics
            // ============================================================

            if (
                snapshot.VramBudgetValid &&
                snapshot.VramMaximumRenderWidth > 0 &&
                snapshot.VramMaximumRenderHeight > 0 &&
                double.IsFinite(snapshot.VramMaximumPixels) &&
                snapshot.VramMaximumPixels > 0.0)
            {
                VramMaximumResolutionText =
                    $"Estimated VRAM Limit: " +
                    $"{snapshot.VramMaximumRenderWidth:N0} × " +
                    $"{snapshot.VramMaximumRenderHeight:N0} per eye";

                VramMaximumPixelsText =
                    $"Maximum Render Pixels: " +
                    $"{snapshot.VramMaximumPixels / 1_000_000.0:0.00} MP per eye";

                VramBaselineText =
                    $"Estimated Baseline VRAM: " +
                    $"{snapshot.VramBaselineGiB:0.00} GiB";

                VramSafetyReserveText =
                    $"VRAM Safety Reserve: " +
                    $"{snapshot.VramSafetyReserveGiB:0.00} GiB " +
                    $"({snapshot.VramSafetyReservePercent:0.#}%)";
            }
            else
            {
                VramMaximumResolutionText =
                    "Estimated VRAM Limit: N/A";

                VramMaximumPixelsText =
                    "Maximum Render Pixels: N/A";

                VramBaselineText =
                    "Estimated Baseline VRAM: N/A";

                VramSafetyReserveText =
                    "VRAM Safety Reserve: N/A";
            }

            // ============================================================
            // Synchronize effective Resolution Boundary setting
            // ============================================================

            if (_resolutionBoundaryChangePending)
            {
                if (
                    snapshot.ResolutionBoundaryEnabled ==
                        ResolutionBoundaryEnabled)
                {
                    _resolutionBoundaryChangePending = false;
                }
            }
            else if (
                !_loadingControllerSettings &&
                ResolutionBoundaryEnabled !=
                    snapshot.ResolutionBoundaryEnabled)
            {
                _updatingResolutionBoundaryFromTelemetry = true;

                try
                {
                    ResolutionBoundaryEnabled =
                        snapshot.ResolutionBoundaryEnabled;
                }
                finally
                {
                    _updatingResolutionBoundaryFromTelemetry = false;
                }
            }

            UnsafeBoundaryStatusText =
                snapshot.UnsafeResolutionActive
                    ? "Unsafe boundary: ACTIVE"
                    : "Unsafe boundary: Inactive";

            UnsafeBoundaryResolutionText =
                snapshot.UnsafeResolutionActive
                    ? $"Boundary resolution: " +
                    $"{snapshot.UnsafeResolutionHeight}p"
                    : "Boundary resolution: N/A";

            UnsafeBoundaryScaleText =
                snapshot.UnsafeResolutionActive
                    ? $"Boundary scale: " +
                    $"{snapshot.UnsafeResolutionScalePercent:0.0}%"
                    : "Boundary scale: N/A";

            UnsafeBoundaryExpirationText =
                !snapshot.UnsafeResolutionActive
                    ? "Boundary expiration: N/A"
                    : snapshot.UnsafeResolutionSecondsRemaining < 0.0
                        ? "Boundary expiration: Until scene change"
                        : $"Boundary expiration: " +
                        $"{snapshot.UnsafeResolutionSecondsRemaining:0.0}s remaining";
            
            UnsafeBoundaryCountText =
                $"Unsafe resolutions recorded: " +
                $"{snapshot.UnsafeResolutionCount}";

            UnsafeBoundaryStatusBrush =
                !snapshot.UnsafeResolutionActive
                    ? new SolidColorBrush(
                        Color.Parse("#FF43E98B"))
                    : snapshot.UnsafeResolutionSecondsRemaining >= 0.0
                        ? new SolidColorBrush(
                            Color.Parse("#FF54CFFF"))
                        : new SolidColorBrush(
                            Color.Parse("#FFFFD85A"));

            if (
                !string.IsNullOrWhiteSpace(
                    snapshot.PerformancePreset)
            )
            {
                SettingsCurrentPresetText =
                    $"Current: " +
                    $"{snapshot.PerformancePreset}";

                if (
                    !IsSettingsOpen &&
                    !string.IsNullOrWhiteSpace(
                        snapshot.PerformancePreset)
                )
                {
                    SettingsSelectedPreset =
                        snapshot.PerformancePreset;
                }
            }

            // ============================================================
            // SteamVR auto-launch telemetry synchronization
            // ============================================================

            if (_autoLaunchChangePending)
            {
                const string successEnabled =
                    "SteamVR auto-launch enabled.";

                const string successDisabled =
                    "SteamVR auto-launch disabled.";

                var expectedSuccess =
                    _requestedAutoLaunchValue
                        ? successEnabled
                        : successDisabled;

                var acknowledged =
                    snapshot.StartWithSteamVr ==
                        _requestedAutoLaunchValue &&
                    string.Equals(
                        snapshot.LastCommandStatus,
                        expectedSuccess,
                        StringComparison.Ordinal);

                var timedOut =
                    DateTime.UtcNow -
                        _autoLaunchRequestStartedAt >=
                    AutoLaunchRequestTimeout;

                var failed =
                    snapshot.LastCommandStatus.StartsWith(
                        "Could not change SteamVR auto-launch:",
                        StringComparison.Ordinal) ||
                    snapshot.LastCommandStatus.StartsWith(
                        "VRPC is not registered with SteamVR.",
                        StringComparison.Ordinal);

                if (acknowledged || timedOut || failed)
                {
                    _autoLaunchChangePending = false;
                }
            }

            if (!_autoLaunchChangePending)
            {
                if (
                    StartWithSteamVr !=
                        snapshot.StartWithSteamVr)
                {
                    _updatingAutoLaunchFromTelemetry = true;

                    try
                    {
                        StartWithSteamVr =
                            snapshot.StartWithSteamVr;
                    }
                    finally
                    {
                        _updatingAutoLaunchFromTelemetry = false;
                    }
                }
            }

            LastControllerCommandText =
                "Last controller command: " +
                snapshot.LastCommandStatus;
                
            SteamVrAutoLaunchStatusText =
                string.IsNullOrWhiteSpace(
                    snapshot.AutoLaunchStatus)
                    ? "SteamVR auto-launch status unavailable."
                    : snapshot.AutoLaunchStatus;

            _latestTargetResolutionHeight =
                snapshot.TargetResolutionHeight;

            if (
                !IsSettingsOpen &&
                snapshot.TargetResolutionHeight > 0
            )
            {
                SettingsTargetResolutionHeight =
                    snapshot.TargetResolutionHeight;
            }

            _latestMetricSnapshot = snapshot;

            UpdateMetricBars(snapshot);

            // ============================================================
            // Synchronize Motion Smoothing with SteamVR
            // ============================================================

            var motionSmoothingKnown =
                snapshot.OpenVrConnected &&
                (
                    string.Equals(
                        snapshot.MotionSmoothingState,
                        "Enabled",
                        StringComparison.OrdinalIgnoreCase) ||
                    string.Equals(
                        snapshot.MotionSmoothingState,
                        "Disabled",
                        StringComparison.OrdinalIgnoreCase)
                );

            var motionSmoothingEnabled =
                string.Equals(
                    snapshot.MotionSmoothingState,
                    "Enabled",
                    StringComparison.OrdinalIgnoreCase);

            if (motionSmoothingKnown)
            {
                if (_motionSmoothingSettingPending)
                {
                    var acknowledged =
                        motionSmoothingEnabled ==
                            _requestedMotionSmoothingValue;

                    var timedOut =
                        DateTime.UtcNow -
                            _motionSmoothingRequestStartedAt >=
                                MotionSmoothingRequestTimeout;

                    if (acknowledged || timedOut)
                    {
                        _motionSmoothingSettingPending = false;
                    }
                }
                else if (
                    IsMotionSmoothingEnabled !=
                        motionSmoothingEnabled)
                {
                    _updatingMotionSmoothingFromTelemetry = true;

                    try
                    {
                        IsMotionSmoothingEnabled =
                            motionSmoothingEnabled;
                    }
                    finally
                    {
                        _updatingMotionSmoothingFromTelemetry = false;
                    }
                }
            }

            // ============================================================
            // Switch Ultra to High when Motion Smoothing is enabled
            // ============================================================

            if (
                motionSmoothingKnown &&
                motionSmoothingEnabled &&
                string.Equals(
                    snapshot.PerformancePreset,
                    "Ultra",
                    StringComparison.OrdinalIgnoreCase) &&
                !_motionSmoothingUltraSwitchPending)
            {
                _motionSmoothingUltraSwitchPending = true;

                SettingsSelectedPreset = "High";

                _ = ApplySelectedPresetAsync("High");
            }

            // Clear the pending flag when the controller
            // confirms that High is active.
            if (
                _motionSmoothingUltraSwitchPending &&
                string.Equals(
                    snapshot.PerformancePreset,
                    "High",
                    StringComparison.OrdinalIgnoreCase))
            {
                _motionSmoothingUltraSwitchPending = false;
            }

            if (
                motionSmoothingEnabled &&
                !_motionSmoothingPromptHandledThisSession &&
                !IsSetupMotionSmoothingPageVisible)
            {
                // Don't interrupt the first-launch preset page.
                if (
                    !IsSetupPresetPageVisible &&
                    !IsSetupLowVramPageVisible)
                {
                    OpenMotionSmoothingSetup();
                }
            }

            if (IsMotionSmoothingChangePending)
            {
                var disabled =
                    string.Equals(
                        snapshot.MotionSmoothingState,
                        "Disabled",
                        StringComparison.OrdinalIgnoreCase);

                if (disabled)
                {
                    IsMotionSmoothingChangePending = false;

                    _motionSmoothingPromptHandledThisSession = true;

                    SetupStatusText = string.Empty;

                    IsSetupMotionSmoothingPageVisible = false;

                    if (
                        _initialSetupRequired &&
                        _lowVramWarningRequired)
                    {
                        OpenLowVramSetup();
                    }
                    else if (_initialSetupRequired)
                    {
                        _ = CompleteSetupAsync();
                    }
                    else
                    {
                        IsSetupOpen = false;
                    }
                }
            }

            // ============================================================
            // Refresh preset descriptions when necessary
            // ============================================================

            if (
                motionSmoothingKnown &&
                (
                    Math.Abs(
                        snapshot.RefreshRateHz -
                        _lastPresetRefreshRateHz) > 0.01
                    ||
                    _presetOptionsSmoothingEnabled !=
                        IsMotionSmoothingEnabled
                ))
            {
                _lastPresetRefreshRateHz =
                    snapshot.RefreshRateHz;

                RefreshPresetOptions(
                    snapshot.RefreshRateHz);

                _presetOptionsSmoothingEnabled =
                    IsMotionSmoothingEnabled;
            }

            OnPropertyChanged(nameof(SetupProgress));
            OnPropertyChanged(nameof(SetupStepText));

            ApplicationFpsText =
                snapshot.OpenVrConnected &&
                snapshot.VrGameActive &&
                double.IsFinite(snapshot.ApplicationFps) &&
                snapshot.ApplicationFps > 0.0
                    ? $"Application FPS: {snapshot.ApplicationFps:0.0}"
                    : "Application FPS: N/A";

            Message =
                snapshot.Message;
        });
    }

    private void OnConnectionError(
        object? sender,
        string message)
    {
        Dispatcher.UIThread.Post(() =>
        {
            Message =
                $"Telemetry error: {message}";
        });
    }
}