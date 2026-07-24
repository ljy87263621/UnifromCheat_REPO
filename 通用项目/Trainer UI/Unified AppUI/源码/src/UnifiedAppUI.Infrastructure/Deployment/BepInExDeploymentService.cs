using UnifiedAppUI.Application.Abstractions;
using UnifiedAppUI.Domain.Manifests;
using UnifiedAppUI.Domain.Models;
using UnifiedAppUI.Infrastructure.Packages;
using UnifiedAppUI.Infrastructure.Paths;

namespace UnifiedAppUI.Infrastructure.Deployment;

public sealed class BepInExDeploymentService : IDeploymentService
{
    public Task<DeploymentPreview> PreviewAsync(
        InstalledPackage package,
        string gameDirectory,
        CancellationToken cancellationToken = default)
    {
        cancellationToken.ThrowIfCancellationRequested();
        try
        {
            if (package.Manifest.Deployment.Strategy != DeploymentStrategy.BepInEx)
            {
                return Task.FromResult(new DeploymentPreview(false, [], "deployment_unsupported", "This package does not use BepInEx deployment."));
            }

            if (!Directory.Exists(gameDirectory))
            {
                return Task.FromResult(new DeploymentPreview(false, [], "game_directory_missing", "Select an existing game directory."));
            }

            var items = package.Manifest.Deployment.Files.Select(file =>
            {
                var source = SafePath.ResolveWithin(package.PackageRoot, file.Source);
                var target = SafePath.ResolveWithin(gameDirectory, file.Target);
                if (!File.Exists(source))
                {
                    throw new FileNotFoundException("Deployment source is missing.", source);
                }

                return new DeploymentPreviewItem(source, target, File.Exists(target), file.Sha256);
            }).ToArray();

            return Task.FromResult(new DeploymentPreview(true, items, null, null));
        }
        catch (Exception exception) when (exception is IOException or UnauthorizedAccessException or InvalidDataException)
        {
            return Task.FromResult(new DeploymentPreview(false, [], "deployment_preview_failed", exception.Message));
        }
    }

    public async Task<DeploymentResult> DeployAsync(
        InstalledPackage package,
        string gameDirectory,
        CancellationToken cancellationToken = default)
    {
        var preview = await PreviewAsync(package, gameDirectory, cancellationToken).ConfigureAwait(false);
        if (!preview.IsValid)
        {
            return DeploymentResult.Failed(preview.ErrorCode ?? "deployment_invalid", preview.Message ?? "Deployment preview failed.");
        }

        try
        {
            foreach (var item in preview.Items)
            {
                cancellationToken.ThrowIfCancellationRequested();
                if (item.ExpectedSha256 is not null &&
                    !await PackageVerifier.MatchesSha256Async(item.SourcePath, item.ExpectedSha256, cancellationToken).ConfigureAwait(false))
                {
                    return DeploymentResult.Failed("source_hash_mismatch", $"Source file changed before deployment: {Path.GetFileName(item.SourcePath)}");
                }
            }

            var copied = 0;
            foreach (var item in preview.Items)
            {
                cancellationToken.ThrowIfCancellationRequested();
                Directory.CreateDirectory(Path.GetDirectoryName(item.TargetPath)!);
                File.Copy(item.SourcePath, item.TargetPath, overwrite: true);
                if (item.ExpectedSha256 is not null &&
                    !await PackageVerifier.MatchesSha256Async(item.TargetPath, item.ExpectedSha256, cancellationToken).ConfigureAwait(false))
                {
                    return DeploymentResult.Failed("target_hash_mismatch", $"Deployed file failed verification: {Path.GetFileName(item.TargetPath)}");
                }

                copied++;
            }

            return DeploymentResult.Completed(copied);
        }
        catch (Exception exception) when (exception is IOException or UnauthorizedAccessException)
        {
            return DeploymentResult.Failed("deployment_failed", exception.Message);
        }
    }
}
