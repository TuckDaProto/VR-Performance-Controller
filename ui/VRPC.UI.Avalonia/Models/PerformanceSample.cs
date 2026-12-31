namespace VRPC.UI.Avalonia.Models;

public sealed record PerformanceSample(
    double EstimatedFps,
    double TargetFps);