using System;
using System.IO;
using System.Text.Json;
using System.Threading.Tasks;

namespace VRPC.UI.Avalonia.Services;

public sealed class ControllerSettings
{
    public double? VramSafetyReservePercent { get; set; }

    public uint? VramTransitionMinimumHeight { get; set; }

    public bool ResolutionBoundaryEnabled { get; set; } = false;

    public bool AggressiveModeEnabled { get; set; } = false;
}

public sealed class ControllerSettingsService
{
    private static string SettingsPath =>
        Path.Combine(
            VrpcPaths.RuntimeDirectory,
            "controller_settings.json");

    public async Task<ControllerSettings> LoadAsync()
    {
        if (!File.Exists(SettingsPath))
        {
            return new ControllerSettings();
        }

        var json =
            await File.ReadAllTextAsync(SettingsPath);

        var settings =
            JsonSerializer.Deserialize<ControllerSettings>(
                json,
                new JsonSerializerOptions
                {
                    PropertyNameCaseInsensitive = true
                }) ?? new ControllerSettings();

        return settings;
    }

    public async Task SaveAsync(
        ControllerSettings settings)
    {
        VrpcPaths.EnsureRuntimeDirectory();

        var json =
            JsonSerializer.Serialize(
                settings,
                new JsonSerializerOptions
                {
                    WriteIndented = true,
                    PropertyNamingPolicy =
                        JsonNamingPolicy.CamelCase
                });

        var temporaryPath =
            SettingsPath + ".tmp";

        await File.WriteAllTextAsync(
            temporaryPath,
            json);

        File.Move(
            temporaryPath,
            SettingsPath,
            true);
    }
}