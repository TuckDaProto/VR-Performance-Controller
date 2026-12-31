using System;
using System.Collections.Generic;
using System.Linq;

using Avalonia;
using Avalonia.Controls;
using Avalonia.Media;

using VRPC.UI.Avalonia.Models;

namespace VRPC.UI.Avalonia.Controls;

public sealed class PerformanceGraph : Control
{
    public static readonly StyledProperty<
        IReadOnlyList<PerformanceSample>?>
        SamplesProperty =
            AvaloniaProperty.Register<
                PerformanceGraph,
                IReadOnlyList<PerformanceSample>?>(
                    nameof(Samples));

    public static readonly StyledProperty<double>
        MaximumFpsProperty =
            AvaloniaProperty.Register<
                PerformanceGraph,
                double>(
                    nameof(MaximumFps),
                    90.0);

    public static readonly StyledProperty<IBrush>
        GraphBackgroundProperty =
            AvaloniaProperty.Register<
                PerformanceGraph,
                IBrush>(
                    nameof(GraphBackground),
                    new SolidColorBrush(
                        Color.FromArgb(
                            220,
                            12,
                            15,
                            20)));

    public static readonly StyledProperty<IBrush>
        GridBrushProperty =
            AvaloniaProperty.Register<
                PerformanceGraph,
                IBrush>(
                    nameof(GridBrush),
                    new SolidColorBrush(
                        Color.FromArgb(
                            72,
                            110,
                            119,
                            132)));

    public static readonly StyledProperty<IBrush>
        LineBrushProperty =
            AvaloniaProperty.Register<
                PerformanceGraph,
                IBrush>(
                    nameof(LineBrush),
                    new SolidColorBrush(
                        Color.FromRgb(
                            87,
                            225,
                            119)));

    public static readonly StyledProperty<IBrush>
        FillBrushProperty =
            AvaloniaProperty.Register<
                PerformanceGraph,
                IBrush>(
                    nameof(FillBrush),
                    new SolidColorBrush(
                        Color.FromArgb(
                            30,
                            87,
                            225,
                            119)));

    public static readonly StyledProperty<IBrush>
        TargetBrushProperty =
            AvaloniaProperty.Register<
                PerformanceGraph,
                IBrush>(
                    nameof(TargetBrush),
                    new SolidColorBrush(
                        Color.FromArgb(
                            190,
                            218,
                            74,
                            133)));

    public static readonly StyledProperty<IBrush>
        BorderBrushProperty =
            AvaloniaProperty.Register<
                PerformanceGraph,
                IBrush>(
                    nameof(BorderBrush),
                    new SolidColorBrush(
                        Color.FromArgb(
                            115,
                            105,
                            113,
                            128)));

    static PerformanceGraph()
    {
        AffectsRender<PerformanceGraph>(
            SamplesProperty,
            MaximumFpsProperty,
            GraphBackgroundProperty,
            GridBrushProperty,
            LineBrushProperty,
            FillBrushProperty,
            TargetBrushProperty,
            BorderBrushProperty);
    }

    public IReadOnlyList<PerformanceSample>? Samples
    {
        get =>
            GetValue(
                SamplesProperty);

        set =>
            SetValue(
                SamplesProperty,
                value);
    }

    public double MaximumFps
    {
        get =>
            GetValue(
                MaximumFpsProperty);

        set =>
            SetValue(
                MaximumFpsProperty,
                value);
    }

    public IBrush GraphBackground
    {
        get =>
            GetValue(
                GraphBackgroundProperty);

        set =>
            SetValue(
                GraphBackgroundProperty,
                value);
    }

    public IBrush GridBrush
    {
        get =>
            GetValue(
                GridBrushProperty);

        set =>
            SetValue(
                GridBrushProperty,
                value);
    }

    public IBrush LineBrush
    {
        get =>
            GetValue(
                LineBrushProperty);

        set =>
            SetValue(
                LineBrushProperty,
                value);
    }

    public IBrush FillBrush
    {
        get =>
            GetValue(
                FillBrushProperty);

        set =>
            SetValue(
                FillBrushProperty,
                value);
    }

    public IBrush TargetBrush
    {
        get =>
            GetValue(
                TargetBrushProperty);

        set =>
            SetValue(
                TargetBrushProperty,
                value);
    }

    public IBrush BorderBrush
    {
        get =>
            GetValue(
                BorderBrushProperty);

        set =>
            SetValue(
                BorderBrushProperty,
                value);
    }

    public override void Render(
        DrawingContext context)
    {
        base.Render(
            context);

        var bounds =
            new Rect(
                Bounds.Size);

        if (
            bounds.Width <= 1.0 ||
            bounds.Height <= 1.0
        )
        {
            return;
        }

        const double cornerRadius =
            4.0;

        context.DrawRectangle(
            GraphBackground,
            new Pen(
                BorderBrush,
                1.0),
            bounds,
            cornerRadius,
            cornerRadius);

        /*
            Leave slight padding so the line does not overlap
            the outer border.
        */
        var plotBounds =
            new Rect(
                bounds.X + 1.0,
                bounds.Y + 1.0,
                Math.Max(
                    0.0,
                    bounds.Width - 2.0),
                Math.Max(
                    0.0,
                    bounds.Height - 2.0));

        DrawGrid(
            context,
            plotBounds);

        var validSamples =
            Samples?
                .Where(
                    sample =>
                        sample is not null &&
                        double.IsFinite(
                            sample.EstimatedFps) &&
                        double.IsFinite(
                            sample.TargetFps))
                .ToArray()
            ?? Array.Empty<
                PerformanceSample>();

        if (validSamples.Length == 0)
        {
            return;
        }

        var effectiveMaximum =
            CalculateMaximumFps(
                validSamples);

        DrawTargetLine(
            context,
            plotBounds,
            validSamples,
            effectiveMaximum);

        DrawPerformanceFill(
            context,
            plotBounds,
            validSamples,
            effectiveMaximum);

        DrawPerformanceLine(
            context,
            plotBounds,
            validSamples,
            effectiveMaximum);
    }

    private void DrawGrid(
        DrawingContext context,
        Rect plotBounds)
    {
        var gridPen =
            new Pen(
                GridBrush,
                1.0);

        /*
            Draw quarter-height horizontal guides.
        */
        for (
            var index = 1;
            index < 4;
            ++index)
        {
            var ratio =
                index /
                4.0;

            var y =
                plotBounds.Top +
                plotBounds.Height *
                ratio;

            context.DrawLine(
                gridPen,
                new Point(
                    plotBounds.Left,
                    y),
                new Point(
                    plotBounds.Right,
                    y));
        }

        /*
            Add a few vertical guides. These are deliberately
            subtle and do not represent fixed time intervals.
        */
        for (
            var index = 1;
            index < 4;
            ++index)
        {
            var ratio =
                index /
                4.0;

            var x =
                plotBounds.Left +
                plotBounds.Width *
                ratio;

            context.DrawLine(
                gridPen,
                new Point(
                    x,
                    plotBounds.Top),
                new Point(
                    x,
                    plotBounds.Bottom));
        }
    }

    private double CalculateMaximumFps(
        IReadOnlyList<
            PerformanceSample> samples)
    {
        var configuredMaximum =
            double.IsFinite(
                MaximumFps) &&
            MaximumFps > 0.0
                ? MaximumFps
                : 90.0;

        var highestSample =
            samples
                .SelectMany(
                    sample =>
                        new double[]
                        {
                            sample.EstimatedFps,
                            sample.TargetFps
                        })
                .Where(
                    value =>
                        double.IsFinite(
                            value) &&
                        value > 0.0)
                .DefaultIfEmpty(
                    configuredMaximum)
                .Max();

        /*
            Preserve the requested scale, but give samples
            above it enough headroom to remain visible.
        */
        return
            Math.Max(
                configuredMaximum,
                highestSample *
                    1.08);
    }

    private void DrawTargetLine(
        DrawingContext context,
        Rect plotBounds,
        IReadOnlyList<
            PerformanceSample> samples,
        double maximumFps)
    {
        var target =
            samples
                .Select(
                    sample =>
                        sample.TargetFps)
                .LastOrDefault(
                    value =>
                        double.IsFinite(
                            value) &&
                        value > 0.0);

        if (target <= 0.0)
        {
            return;
        }

        var y =
            ConvertFpsToY(
                target,
                maximumFps,
                plotBounds);

        context.DrawLine(
            new Pen(
                TargetBrush,
                1.0),
            new Point(
                plotBounds.Left,
                y),
            new Point(
                plotBounds.Right,
                y));
    }

    private void DrawPerformanceLine(
        DrawingContext context,
        Rect plotBounds,
        IReadOnlyList<
            PerformanceSample> samples,
        double maximumFps)
    {
        if (samples.Count < 2)
        {
            return;
        }

        var linePen =
            new Pen(
                LineBrush,
                2.0);

        var previousPoint =
            CreatePoint(
                samples,
                0,
                maximumFps,
                plotBounds);

        for (
            var index = 1;
            index < samples.Count;
            ++index)
        {
            var currentPoint =
                CreatePoint(
                    samples,
                    index,
                    maximumFps,
                    plotBounds);

            context.DrawLine(
                linePen,
                previousPoint,
                currentPoint);

            previousPoint =
                currentPoint;
        }
    }

    private void DrawPerformanceFill(
        DrawingContext context,
        Rect plotBounds,
        IReadOnlyList<
            PerformanceSample> samples,
        double maximumFps)
    {
        if (samples.Count < 2)
        {
            return;
        }

        /*
            Fill the area below the FPS line with narrow
            vertical strips. This avoids creating a complex
            mutable geometry while keeping the result smooth
            at the graph's small display size.
        */
        for (
            var index = 0;
            index < samples.Count;
            ++index)
        {
            var point =
                CreatePoint(
                    samples,
                    index,
                    maximumFps,
                    plotBounds);

            var nextX =
                index + 1 <
                    samples.Count
                    ? CreatePoint(
                        samples,
                        index + 1,
                        maximumFps,
                        plotBounds).X
                    : plotBounds.Right;

            var width =
                Math.Max(
                    1.0,
                    nextX -
                    point.X);

            var fillRectangle =
                new Rect(
                    point.X,
                    point.Y,
                    width,
                    Math.Max(
                        0.0,
                        plotBounds.Bottom -
                        point.Y));

            context.DrawRectangle(
                FillBrush,
                null,
                fillRectangle);
        }
    }

    private static Point CreatePoint(
        IReadOnlyList<
            PerformanceSample> samples,
        int index,
        double maximumFps,
        Rect plotBounds)
    {
        var horizontalRatio =
            samples.Count <= 1
                ? 0.0
                : index /
                    (double)(
                        samples.Count -
                        1);

        var x =
            plotBounds.Left +
            plotBounds.Width *
                horizontalRatio;

        var y =
            ConvertFpsToY(
                samples[index]
                    .EstimatedFps,
                maximumFps,
                plotBounds);

        return
            new Point(
                x,
                y);
    }

    private static double ConvertFpsToY(
        double fps,
        double maximumFps,
        Rect plotBounds)
    {
        if (
            !double.IsFinite(fps) ||
            fps < 0.0
        )
        {
            fps =
                0.0;
        }

        var normalized =
            maximumFps > 0.0
                ? Math.Clamp(
                    fps /
                    maximumFps,
                    0.0,
                    1.0)
                : 0.0;

        /*
            Avalonia's Y axis grows downward, so invert the
            normalized value.
        */
        return
            plotBounds.Bottom -
            plotBounds.Height *
                normalized;
    }
}