using System;
using System.IO;
using System.Text.Json;
using System.Threading.Tasks;

namespace VRPC.UI.Avalonia.Services;

public sealed class SetupService
{
    private static readonly string SetupPath =
        Path.Combine(
            Path.GetDirectoryName(VrpcPaths.PresetPath)!,
            "setup_state.json");

    private sealed class SetupState
    {
        public bool Completed { get; set; }

        public int Version { get; set; } = 1;
    }

    public bool IsSetupComplete()
    {
        try
        {
            if (!File.Exists(SetupPath))
            {
                return false;
            }

            var json =
                File.ReadAllText(SetupPath);

            var state =
                JsonSerializer.Deserialize<SetupState>(
                    json);

            return state?.Completed == true &&
                   state.Version == 1;
        }
        catch (IOException)
        {
            return false;
        }
        catch (JsonException)
        {
            return false;
        }
        catch (UnauthorizedAccessException)
        {
            return false;
        }
    }

    public async Task MarkSetupCompleteAsync()
    {
        Directory.CreateDirectory(
            Path.GetDirectoryName(SetupPath)!);

        var state = new SetupState
        {
            Completed = true,
            Version = 1
        };

        var json =
            JsonSerializer.Serialize(
                state,
                new JsonSerializerOptions
                {
                    WriteIndented = true
                });

        await File.WriteAllTextAsync(
            SetupPath,
            json);
    }
}