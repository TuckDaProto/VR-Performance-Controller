namespace VRPC.UI.Avalonia.Services;

public sealed record CustomPresetData(
    decimal TargetFps,
    decimal MinimumResolution,
    decimal MaximumResolution);