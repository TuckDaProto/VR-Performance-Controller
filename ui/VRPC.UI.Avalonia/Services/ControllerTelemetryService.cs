using System;
using System.IO;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;
using VRPC.UI.Avalonia.Models;

namespace VRPC.UI.Avalonia.Services;

public sealed class ControllerTelemetryService :
    IAsyncDisposable
{
    private readonly CancellationTokenSource
        _cancellation =
            new();

    private Task?
        _monitorTask;

    public event EventHandler<ControllerSnapshot>?
        SnapshotReceived;

    public event EventHandler<string>?
        ConnectionError;

    public void Start()
    {
        _monitorTask ??=
            MonitorAsync(
                _cancellation.Token);
    }

    private async Task MonitorAsync(
        CancellationToken cancellationToken)
    {
        var statePath =
            VrpcPaths.TelemetryPath;

        while (
            !cancellationToken
                .IsCancellationRequested)
        {
            try
            {
                if (File.Exists(statePath))
                {
                    var json =
                        await File.ReadAllTextAsync(
                            statePath,
                            cancellationToken);

                    var snapshot =
                        JsonSerializer
                            .Deserialize<
                                ControllerSnapshot>(
                                    json);

                    if (snapshot is not null)
                    {
                        SnapshotReceived?.Invoke(
                            this,
                            snapshot);
                    }
                }
            }
            catch (
                OperationCanceledException)
            {
                break;
            }
            catch (Exception exception)
            {
                ConnectionError?.Invoke(
                    this,
                    exception.Message);
            }

            await Task.Delay(
                TimeSpan.FromMilliseconds(200),
                cancellationToken);
        }
    }

    public async ValueTask DisposeAsync()
    {
        _cancellation.Cancel();

        if (_monitorTask is not null)
        {
            try
            {
                await _monitorTask;
            }
            catch (
                OperationCanceledException)
            {
            }
        }

        _cancellation.Dispose();
    }
}