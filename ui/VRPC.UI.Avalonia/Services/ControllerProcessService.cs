using System;
using System.Diagnostics;
using System.IO;

namespace VRPC.UI.Avalonia.Services;

public sealed class ControllerProcessService : IDisposable
{
    private Process? _controllerProcess;

    public bool IsRunning =>
        _controllerProcess is not null &&
        !_controllerProcess.HasExited;

    public bool ExistingControllerDetected { get; private set; }

    public bool Start()
    {
        if (IsRunning)
        {
            return true;
        }

        var executableName =
            OperatingSystem.IsWindows()
                ? "vrpc-controller.exe"
                : "vrpc-controller";

        var executablePath =
            Path.Combine(
                AppContext.BaseDirectory,
                executableName);

        if (!File.Exists(executablePath))
        {
            Console.Error.WriteLine(
                $"VRPC controller not found: {executablePath}");

            return false;
        }

        // Check whether another controller is running.
        var existingProcesses =
            Process.GetProcessesByName(
                "vrpc-controller");

        try
        {
            foreach (var process in existingProcesses)
            {
                if (process.HasExited)
                {
                    continue;
                }

                ExistingControllerDetected = true;

                Console.WriteLine(
                    "An existing VRPC controller was detected. " +
                    "A second controller will not be launched.");

                return true;
            }
        }
        finally
        {
            foreach (var process in existingProcesses)
            {
                process.Dispose();
            }
        }

        var startInfo = new ProcessStartInfo
        {
            FileName = executablePath,

            WorkingDirectory =
                AppContext.BaseDirectory,

            UseShellExecute = false,

            // Don't create a terminal window.
            CreateNoWindow = true,

            // Additional Windows window-state preference.
            WindowStyle = ProcessWindowStyle.Hidden
        };

        startInfo.ArgumentList.Add(
            "--apply-resolution");

        startInfo.ArgumentList.Add(
            "--apply-automatic-actions");

        // Associate this controller with the UI process.
        startInfo.ArgumentList.Add(
            "--parent-pid");

        startInfo.ArgumentList.Add(
            Environment.ProcessId.ToString());

        try
        {
            _controllerProcess?.Dispose();

            _controllerProcess =
                Process.Start(startInfo);

            return _controllerProcess is not null;
        }
        catch (Exception exception)
        {
            Console.Error.WriteLine(
                "Could not start VRPC controller: " +
                exception.Message);

            return false;
        }
    }

    public void Dispose()
    {
        // Do not forcibly terminate the controller.
        //
        // When this UI process exits, the controller
        // detects its missing parent and shuts down
        // through its normal cleanup path.

        _controllerProcess?.Dispose();
        _controllerProcess = null;
    }
}