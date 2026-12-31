using System;
using System.IO;
using System.Linq;
using System.Text.Json;
using System.Threading.Tasks;
using System.Collections.Generic;

using VRPC.UI.Avalonia.Models;

namespace VRPC.UI.Avalonia.Services;

public static class MetricLayoutService
{
    private static readonly string LayoutPath =
        Path.Combine(
            AppContext.BaseDirectory,
            "runtime",
            "metric_layout.json");

    public static async Task SaveAsync(
        MetricBarType[] layout)
    {
        Directory.CreateDirectory(
            Path.GetDirectoryName(LayoutPath)!);

        var names = layout
            .Select(type => type.ToString())
            .ToArray();

        var json =
            JsonSerializer.Serialize(
                names,
                new JsonSerializerOptions
                {
                    WriteIndented = true
                });

        await File.WriteAllTextAsync(
            LayoutPath,
            json);
    }

    public static async Task<MetricBarType[]?>
        LoadAsync()
    {
        if (!File.Exists(LayoutPath))
        {
            return null;
        }

        try
        {
            var json =
                await File.ReadAllTextAsync(
                    LayoutPath);

            var names =
                JsonSerializer.Deserialize<string[]>(
                    json);

            if (names is null || names.Length != 3)
            {
                return null;
            }

            var result =
                new MetricBarType[3];

            for (var i = 0; i < 3; i++)
            {
                if (!Enum.TryParse(
                        names[i],
                        out result[i]) ||
                    !Enum.IsDefined(result[i]))
                {
                    return null;
                }
            }

            if (result.Distinct().Count() != 3)
            {
                return null;
            }

            return result;
        }
        catch
        {
            return null;
        }
    }

    public sealed class SavedMetricRow
    {
        public string Primary { get; set; } = "";

        public string? Secondary { get; set; }
    }

    public static async Task SaveRowsAsync(
        IEnumerable<MetricRowItem> rows)
    {
        Directory.CreateDirectory(
            Path.GetDirectoryName(LayoutPath)!);

        var layout = rows.Select(row =>
            new SavedMetricRow
            {
                Primary = row.PrimaryBar.Type.ToString(),

                Secondary =
                    row.SecondaryBar?.Type.ToString()
            }).ToArray();

        var json = JsonSerializer.Serialize(
            layout,
            new JsonSerializerOptions
            {
                WriteIndented = true
            });

        await File.WriteAllTextAsync(
            LayoutPath,
            json);
    }

    public static async Task<SavedMetricRow[]?> LoadRowsAsync()
    {
        if (!File.Exists(LayoutPath))
        {
            return null;
        }

        try
        {
            var json =
                await File.ReadAllTextAsync(LayoutPath);

            return JsonSerializer.Deserialize<SavedMetricRow[]>(
                json);
        }
        catch
        {
            return null;
        }
    }
}