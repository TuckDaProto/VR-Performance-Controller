using System;
using System.IO;

namespace VRPC.UI.Avalonia.Services;

public static class VrpcPaths
{
    public static string ApplicationDirectory =>
        AppContext.BaseDirectory;

    public static string RuntimeDirectory =>
        Path.Combine(
            ApplicationDirectory,
            "runtime");

    public static string TelemetryPath =>
        Path.Combine(
            RuntimeDirectory,
            "controller_state.json");

    public static string CommandPath =>
        Path.Combine(
            RuntimeDirectory,
            "controller_command.json");

    public static string PresetPath =>
        Path.Combine(
            RuntimeDirectory,
            "controller_preset.json");

    public static void EnsureRuntimeDirectory()
    {
        Directory.CreateDirectory(
            RuntimeDirectory);
    }
}