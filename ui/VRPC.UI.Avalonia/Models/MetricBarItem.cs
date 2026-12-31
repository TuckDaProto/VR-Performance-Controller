using System;
using Avalonia.Media;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;

namespace VRPC.UI.Avalonia.Models;

public enum MetricBarType
{
    EstimatedFramerate,
    GpuBudget,
    Resolution,
    VramUsage,
    ResolutionScale,
    EstimatedVramLimit
}

public partial class MetricBarItem : ObservableObject
{
    private readonly Action<MetricBarItem> _onSelected;

    public MetricBarItem(
        MetricBarType type,
        Action<MetricBarItem> onSelected)
    {
        Type = type;
        _onSelected = onSelected;
    }

    [ObservableProperty]
    private MetricBarType _type;

    // Full-width metric label.
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(VisibleDisplayText))]
    private string _displayText = string.Empty;

    // Compact label for split rows.
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(VisibleDisplayText))]
    private string _compactDisplayText = string.Empty;

    // Whether this bar shares its row with another bar.
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(VisibleDisplayText))]
    private bool _isCompact;

    // Automatically select the appropriate label.
    public string VisibleDisplayText =>
        IsCompact
            ? CompactDisplayText
            : DisplayText;

    [ObservableProperty]
    private double _value;

    [ObservableProperty]
    private double _maximum = 100;

    [ObservableProperty]
    private IBrush _fillBrush =
        Brushes.Gray;

    [ObservableProperty]
    private IBrush _backgroundBrush =
        Brushes.Transparent;

    [ObservableProperty]
    private IBrush _borderBrush =
        Brushes.Gray;

    [RelayCommand]
    private void OpenPicker()
    {
        _onSelected(this);
    }
}