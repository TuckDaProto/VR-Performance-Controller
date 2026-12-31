using System;
using System.IO;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

namespace VRPC.UI.Avalonia.Services;

public sealed class PresetService
{
    public async Task WritePresetAsync(
        string preset,
        CancellationToken cancellationToken =
            default)
    {
        VrpcPaths.EnsureRuntimeDirectory();

        var presetPath =
            VrpcPaths.PresetPath;

        var temporaryPath =
            presetPath +
            ".tmp";

        var document =
            new
            {
                preset =
                    preset.ToLowerInvariant()
            };

        var json =
            JsonSerializer.Serialize(
                document,
                new JsonSerializerOptions
                {
                    WriteIndented =
                        true
                });

        await File.WriteAllTextAsync(
            temporaryPath,
            json,
            cancellationToken);

        File.Move(
            temporaryPath,
            presetPath,
            true);
    }

    public async Task WriteCustomPresetAsync(
        double shownTargetFps,
        double internalTargetFps,
        uint minimumResolution,
        uint maximumResolution,
        uint targetResolution,
        CancellationToken cancellationToken =
            default)
    {
        VrpcPaths.EnsureRuntimeDirectory();

        var presetPath =
            VrpcPaths.PresetPath;

        var temporaryPath =
            presetPath +
            ".tmp";

        var document =
            new
            {
                preset =
                    "custom",

                shownTargetFps,
                internalTargetFps,
                minimumResolution,
                maximumResolution,
                targetResolution
            };

        var json =
            JsonSerializer.Serialize(
                document,
                new JsonSerializerOptions
                {
                    WriteIndented =
                        true
                });

        await File.WriteAllTextAsync(
            temporaryPath,
            json,
            cancellationToken);

        File.Move(
            temporaryPath,
            presetPath,
            true);
    }

    public async Task<CustomPresetData?>
        ReadCustomPresetAsync(
            CancellationToken cancellationToken = default)
    {
        var presetPath =
            VrpcPaths.PresetPath;

        if (!File.Exists(presetPath))
        {
            return null;
        }

        try
        {
            await using var stream =
                File.OpenRead(presetPath);

            using var document =
                await JsonDocument.ParseAsync(
                    stream,
                    cancellationToken:
                        cancellationToken);

            var root =
                document.RootElement;

            if (
                !root.TryGetProperty(
                    "preset",
                    out var presetElement) ||
                !string.Equals(
                    presetElement.GetString(),
                    "custom",
                    StringComparison.OrdinalIgnoreCase))
            {
                return null;
            }

            if (
                !root.TryGetProperty(
                    "shownTargetFps",
                    out var fpsElement) ||
                !root.TryGetProperty(
                    "minimumResolution",
                    out var minimumElement) ||
                !root.TryGetProperty(
                    "maximumResolution",
                    out var maximumElement))
            {
                return null;
            }

            var fps =
                fpsElement.GetDecimal();

            var minimum =
                minimumElement.GetDecimal();

            var maximum =
                maximumElement.GetDecimal();

            // Reject invalid saved values.
            if (
                fps < 10 ||
                fps > 240 ||
                minimum < 512 ||
                maximum > 8192 ||
                minimum >= maximum)
            {
                return null;
            }

            return new CustomPresetData(
                fps,
                minimum,
                maximum);
        }
        catch (JsonException)
        {
            return null;
        }
        catch (IOException)
        {
            return null;
        }
        catch (UnauthorizedAccessException)
        {
            return null;
        }
    }

    public async Task WritePresetTargetResolutionAsync(
        string preset,
        uint targetResolution,
        CancellationToken cancellationToken =
            default)
    {
        VrpcPaths.EnsureRuntimeDirectory();

        var presetPath =
            VrpcPaths.PresetPath;

        var temporaryPath =
            presetPath +
            ".tmp";

        object document;

        if (
            string.Equals(
                preset,
                "Custom",
                StringComparison.OrdinalIgnoreCase)
        )
        {
            document =
                new
                {
                    preset =
                        "custom",

                    shownTargetFps =
                        60.0,

                    internalTargetFps =
                        69.0,

                    minimumResolution =
                        800,

                    maximumResolution =
                        4000,

                    targetResolution
                };
        }
        else
        {
            document =
                new
                {
                    preset =
                        preset.ToLowerInvariant(),

                    targetResolution
                };
        }

        var json =
            JsonSerializer.Serialize(
                document,
                new JsonSerializerOptions
                {
                    WriteIndented =
                        true
                });

        await File.WriteAllTextAsync(
            temporaryPath,
            json,
            cancellationToken);

        File.Move(
            temporaryPath,
            presetPath,
            true);
    }
}