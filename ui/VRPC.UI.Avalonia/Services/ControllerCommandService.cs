using System;
using System.IO;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

namespace VRPC.UI.Avalonia.Services;

public sealed class ControllerCommandService
{
    public async Task<string> SendAsync(
        string command,
        double? scalePercent = null,
        bool? enabled = null,
        CancellationToken cancellationToken =
            default)
    {
        VrpcPaths.EnsureRuntimeDirectory();

        var requestId =
            Guid.NewGuid()
                .ToString("N");

        var commandPath =
            VrpcPaths.CommandPath;

        var temporaryPath =
            commandPath +
            ".tmp";

        var payload =
            new
            {
                command,
                scalePercent,
                enabled,
                requestId
            };

        var json =
            JsonSerializer.Serialize(
                payload,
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
            commandPath,
            true);

        return requestId;
    }
}