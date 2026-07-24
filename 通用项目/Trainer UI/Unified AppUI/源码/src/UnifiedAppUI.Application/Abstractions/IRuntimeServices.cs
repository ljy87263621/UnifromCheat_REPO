using UnifiedAppUI.Domain.Models;

namespace UnifiedAppUI.Application.Abstractions;

public interface IProcessService
{
    bool IsProcessRunning(string executableName);

    Task<LaunchResult> LaunchTrainerAsync(InstalledPackage package, CancellationToken cancellationToken = default);

    Task<LaunchResult> LaunchGameAsync(string gameExecutablePath, CancellationToken cancellationToken = default);
}

public interface IDeploymentService
{
    Task<DeploymentPreview> PreviewAsync(
        InstalledPackage package,
        string gameDirectory,
        CancellationToken cancellationToken = default);

    Task<DeploymentResult> DeployAsync(
        InstalledPackage package,
        string gameDirectory,
        CancellationToken cancellationToken = default);
}

public sealed record LaunchResult(
    bool Success,
    int? ProcessId,
    string? ErrorCode,
    string? Message,
    IReadOnlyList<string> MissingProcesses)
{
    public static LaunchResult Started(int processId) => new(true, processId, null, null, []);

    public static LaunchResult Failed(string code, string message, IReadOnlyList<string>? missingProcesses = null) =>
        new(false, null, code, message, missingProcesses ?? []);
}

public sealed record DeploymentPreviewItem(
    string SourcePath,
    string TargetPath,
    bool TargetExists,
    string? ExpectedSha256);

public sealed record DeploymentPreview(bool IsValid, IReadOnlyList<DeploymentPreviewItem> Items, string? ErrorCode, string? Message);

public sealed record DeploymentResult(bool Success, int FilesCopied, string? ErrorCode, string? Message)
{
    public static DeploymentResult Completed(int filesCopied) => new(true, filesCopied, null, null);

    public static DeploymentResult Failed(string code, string message) => new(false, 0, code, message);
}
