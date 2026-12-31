using System;
using System.Diagnostics;
using System.Linq;

using Avalonia.Threading;
using Avalonia;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Markup.Xaml;

using VRPC.UI.Avalonia.ViewModels;
using VRPC.UI.Avalonia.Views;
using VRPC.UI.Avalonia.Services;

namespace VRPC.UI.Avalonia;

public partial class App : Application
{
    private ControllerProcessService? _controllerProcessService;

    // Monitor SteamVR only when VRPC was launched by SteamVR.
    private DispatcherTimer? _steamVrMonitor;

    // Track when SteamVR was last detected.
    private DateTime _lastSteamVrDetectedAt =
        DateTime.UtcNow;

    // Allow SteamVR a short shutdown/restart grace period.
    private static readonly TimeSpan SteamVrShutdownGracePeriod =
        TimeSpan.FromSeconds(1);

    public override void Initialize()
    {
        AvaloniaXamlLoader.Load(this);
    }

    private static bool IsSteamVrRunning()
    {
        try
        {
            var processes =
                Process.GetProcessesByName("vrserver");

            try
            {
                return processes.Any(
                    process => !process.HasExited);
            }
            finally
            {
                foreach (var process in processes)
                {
                    process.Dispose();
                }
            }
        }
        catch (Exception exception)
        {
            Console.Error.WriteLine(
                "Could not check SteamVR process: " +
                exception.Message);

            // Avoid closing VRPC because of a monitoring error.
            return true;
        }
    }

    private void StartSteamVrShutdownMonitor(
        IClassicDesktopStyleApplicationLifetime desktop)
    {
        _lastSteamVrDetectedAt =
            DateTime.UtcNow;

        _steamVrMonitor = new DispatcherTimer
        {
            Interval =
                TimeSpan.FromMilliseconds(500)
        };

        _steamVrMonitor.Tick += (_, _) =>
        {
            if (IsSteamVrRunning())
            {
                _lastSteamVrDetectedAt =
                    DateTime.UtcNow;

                return;
            }

            // SteamVR is no longer detected.
            // Allow a short grace period before closing.
            if (
                DateTime.UtcNow -
                    _lastSteamVrDetectedAt <
                SteamVrShutdownGracePeriod)
            {
                return;
            }

            Console.WriteLine(
                "SteamVR has closed. Shutting down VRPC.");

            _steamVrMonitor?.Stop();

            // Close the Avalonia application normally.
            desktop.Shutdown();
        };

        _steamVrMonitor.Start();
    }

    public override void OnFrameworkInitializationCompleted()
    {
        if (
            ApplicationLifetime is
                IClassicDesktopStyleApplicationLifetime desktop)
        {
            // Start the controller automatically.
            _controllerProcessService =
                new ControllerProcessService();

            var controllerStarted =
                _controllerProcessService.Start();

            if (!controllerStarted)
            {
                Console.Error.WriteLine(
                    "VRPC controller could not be started.");
            }

            // Initialize the main window with its ViewModel.
            desktop.MainWindow =
                new MainWindow
                {
                    DataContext =
                        new MainWindowViewModel()
                };

            // Monitor SteamVR shutdown only when launched by SteamVR.
            const string steamVrAutoStartArgument =
                "--steamvr-autostart";

            var launchedBySteamVr =
                desktop.Args?.Contains(
                    steamVrAutoStartArgument,
                    StringComparer.OrdinalIgnoreCase) == true;

            if (launchedBySteamVr)
            {
                Console.WriteLine(
                    "VRPC was launched by SteamVR.");

                StartSteamVrShutdownMonitor(desktop);
            }

            // Release the process handle when the UI exits.
            desktop.Exit += (_, _) =>
            {
                // Stop monitoring SteamVR.
                _steamVrMonitor?.Stop();
                _steamVrMonitor = null;

                // Release the controller process handle.
                _controllerProcessService?.Dispose();
            };
        }

        base.OnFrameworkInitializationCompleted();
    }
}