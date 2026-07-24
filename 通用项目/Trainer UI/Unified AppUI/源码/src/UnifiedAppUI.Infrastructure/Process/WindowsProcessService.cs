using System.ComponentModel;
using System.Diagnostics;
using UnifiedAppUI.Application.Abstractions;
using UnifiedAppUI.Domain.Manifests;
using UnifiedAppUI.Domain.Models;
using UnifiedAppUI.Infrastructure.Paths;

namespace UnifiedAppUI.Infrastructure.Process;

public sealed class WindowsProcessService : IProcessService
{
    public bool IsProcessRunning(string executableName)
    {
        var processName = Path.GetFileNameWithoutExtension(executableName);
        if (string.IsNullOrWhiteSpace(processName))
        {
            return false;
        }

        return System.Diagnostics.Process.GetProcessesByName(processName).Length > 0;
    }

    public Task<LaunchResult> LaunchTrainerAsync(
        InstalledPackage package,
        CancellationToken cancellationToken = default)
    {
        cancellationToken.ThrowIfCancellationRequested();
        if (package.Manifest.Launch.Target != LaunchTarget.Trainer || package.Manifest.EntryPoint is null)
        {
            return Task.FromResult(LaunchResult.Failed("trainer_launch_unsupported", "This package does not define a Trainer entry point."));
        }

        var missingProcesses = package.Manifest.Launch.RequiresProcesses
            .Where(process => !IsProcessRunning(process))
            .ToArray();
        if (missingProcesses.Length > 0)
        {
            return Task.FromResult(LaunchResult.Failed(
                "required_process_missing",
                "Start the game before launching this Trainer.",
                missingProcesses));
        }

        try
        {
            var entryPoint = SafePath.ResolveWithin(package.PackageRoot, package.Manifest.EntryPoint.Path);
            if (!File.Exists(entryPoint))
            {
                return Task.FromResult(LaunchResult.Failed("entry_point_missing", "Trainer entry point is missing."));
            }

            var startInfo = new ProcessStartInfo
            {
                FileName = entryPoint,
                WorkingDirectory = package.PackageRoot,
                UseShellExecute = package.Manifest.Runtime.RequiresAdmin,
                Verb = package.Manifest.Runtime.RequiresAdmin ? "runas" : string.Empty,
            };
            foreach (var argument in package.Manifest.EntryPoint.Arguments)
            {
                startInfo.ArgumentList.Add(argument);
            }

            var process = System.Diagnostics.Process.Start(startInfo);
            return Task.FromResult(process is null
                ? LaunchResult.Failed("process_start_failed", "Windows did not start the Trainer process.")
                : LaunchResult.Started(process.Id));
        }
        catch (Win32Exception exception) when (exception.NativeErrorCode == 1223)
        {
            return Task.FromResult(LaunchResult.Failed("uac_cancelled", "The administrator request was cancelled."));
        }
        catch (Exception exception) when (exception is Win32Exception or IOException or UnauthorizedAccessException or InvalidDataException)
        {
            return Task.FromResult(LaunchResult.Failed("process_start_failed", exception.Message));
        }
    }

    public Task<LaunchResult> LaunchGameAsync(string gameExecutablePath, CancellationToken cancellationToken = default)
    {
        cancellationToken.ThrowIfCancellationRequested();
        if (!File.Exists(gameExecutablePath) ||
            !string.Equals(Path.GetExtension(gameExecutablePath), ".exe", StringComparison.OrdinalIgnoreCase))
        {
            return Task.FromResult(LaunchResult.Failed("game_executable_missing", "Select an existing game executable."));
        }

        try
        {
            var process = System.Diagnostics.Process.Start(new ProcessStartInfo
            {
                FileName = gameExecutablePath,
                WorkingDirectory = Path.GetDirectoryName(gameExecutablePath)!,
                UseShellExecute = true,
            });
            return Task.FromResult(process is null
                ? LaunchResult.Failed("process_start_failed", "Windows did not start the game process.")
                : LaunchResult.Started(process.Id));
        }
        catch (Exception exception) when (exception is Win32Exception or IOException or UnauthorizedAccessException)
        {
            return Task.FromResult(LaunchResult.Failed("process_start_failed", exception.Message));
        }
    }
}
