using System;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;

namespace VRPC.UI.Avalonia.Models;

public partial class MetricRowItem : ObservableObject
{
    [ObservableProperty]
    private MetricBarItem _primaryBar;

    [ObservableProperty]
    private MetricBarItem? _secondaryBar;

    [ObservableProperty]
    private bool _isMenuOpen;

    [ObservableProperty]
    private bool _isDescriptionOpen;

    [ObservableProperty]
    private string _descriptionText = string.Empty;

    public bool HasSecondaryBar =>
        SecondaryBar is not null;

    public int PrimaryColumnSpan =>
        HasSecondaryBar ? 1 : 2;

    private readonly Action<MetricRowItem> _onHelp;
    private readonly Action<MetricRowItem> _onReplace;
    private readonly Action<MetricRowItem> _onAdd;
    private readonly Action<MetricRowItem> _onRemove;

    public MetricRowItem(
        MetricBarItem primaryBar,
        Action<MetricRowItem> onHelp,
        Action<MetricRowItem> onReplace,
        Action<MetricRowItem> onAdd,
        Action<MetricRowItem> onRemove)
    {
        _primaryBar = primaryBar;

        _onHelp = onHelp;
        _onReplace = onReplace;
        _onAdd = onAdd;
        _onRemove = onRemove;
    }

    [RelayCommand]
    private void ShowHelp()
    {
        _onHelp(this);
    }

    [RelayCommand]
    private void ReplaceBar()
    {
        _onReplace(this);
    }

    [RelayCommand]
    private void AddBar()
    {
        _onAdd(this);
    }

    // ============================================================
    // Remove a metric from a split row
    // ============================================================

    [RelayCommand]
    private void RemoveBar()
    {
        _onRemove(this);
    }

    partial void OnSecondaryBarChanged(
        MetricBarItem? value)
    {
        OnPropertyChanged(nameof(HasSecondaryBar));
        OnPropertyChanged(nameof(PrimaryColumnSpan));

        // Both bars use compact labels when the row is split.
        PrimaryBar.IsCompact = value is not null;

        if (value is not null)
        {
            value.IsCompact = true;
        }
    }

    partial void OnPrimaryBarChanged(
        MetricBarItem value)
    {
        // Keep the new primary bar synchronized
        // with the current row layout.
        value.IsCompact = HasSecondaryBar;
    }
}