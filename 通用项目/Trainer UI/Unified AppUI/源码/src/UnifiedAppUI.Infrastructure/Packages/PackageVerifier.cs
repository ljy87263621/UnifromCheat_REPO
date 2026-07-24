using System.Security.Cryptography;
using System.Text.Json;
using UnifiedAppUI.Domain.Models;
using UnifiedAppUI.Domain.Validation;
using UnifiedAppUI.Infrastructure.Paths;
using UnifiedAppUI.Infrastructure.Serialization;

namespace UnifiedAppUI.Infrastructure.Packages;

public sealed class PackageVerifier
{
    public async Task<PackageVerificationResult> VerifyAsync(
        string packageRoot,
        CancellationToken cancellationToken = default)
    {
        var manifestPath = Path.Combine(packageRoot, "manifest.json");
        if (!File.Exists(manifestPath))
        {
            return PackageVerificationResult.Failed("manifest_missing", "Package root does not contain manifest.json.");
        }

        try
        {
            var manifest = await ManifestJson.ReadAsync(manifestPath, cancellationToken).ConfigureAwait(false);
            var validation = PackageManifestValidator.Validate(manifest);
            if (!validation.IsValid || manifest is null || validation.Version is null)
            {
                var message = string.Join(Environment.NewLine, validation.Issues.Select(issue => $"{issue.Path}: {issue.Message}"));
                return PackageVerificationResult.Failed("manifest_invalid", message);
            }

            if (manifest.EntryPoint is not null)
            {
                var entryPath = SafePath.ResolveWithin(packageRoot, manifest.EntryPoint.Path);
                if (!File.Exists(entryPath))
                {
                    return PackageVerificationResult.Failed("entry_point_missing", $"Entry point was not found: {manifest.EntryPoint.Path}");
                }
            }

            if (manifest.Assets.Cover is not null)
            {
                var coverPath = SafePath.ResolveWithin(packageRoot, manifest.Assets.Cover);
                if (!File.Exists(coverPath))
                {
                    return PackageVerificationResult.Failed("cover_missing", $"Cover asset was not found: {manifest.Assets.Cover}");
                }
            }

            foreach (var deploymentFile in manifest.Deployment.Files)
            {
                var sourcePath = SafePath.ResolveWithin(packageRoot, deploymentFile.Source);
                if (!File.Exists(sourcePath))
                {
                    return PackageVerificationResult.Failed("deployment_source_missing", $"Deployment source was not found: {deploymentFile.Source}");
                }

                if (deploymentFile.Sha256 is not null &&
                    !await MatchesSha256Async(sourcePath, deploymentFile.Sha256, cancellationToken).ConfigureAwait(false))
                {
                    return PackageVerificationResult.Failed("hash_mismatch", $"SHA-256 mismatch: {deploymentFile.Source}");
                }
            }

            return PackageVerificationResult.Verified(new InstalledPackage(
                manifest,
                validation.Version.Value,
                Path.GetFullPath(packageRoot),
                manifestPath));
        }
        catch (Exception exception) when (exception is JsonException or IOException or UnauthorizedAccessException or InvalidDataException)
        {
            return PackageVerificationResult.Failed("package_invalid", exception.Message);
        }
    }

    public static async Task<bool> MatchesSha256Async(
        string path,
        string expected,
        CancellationToken cancellationToken = default)
    {
        await using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 64 * 1024, true);
        var hash = await SHA256.HashDataAsync(stream, cancellationToken).ConfigureAwait(false);
        return string.Equals(Convert.ToHexString(hash), expected, StringComparison.OrdinalIgnoreCase);
    }
}

public sealed record PackageVerificationResult(bool IsValid, InstalledPackage? Package, string? ErrorCode, string? Message)
{
    public static PackageVerificationResult Verified(InstalledPackage package) => new(true, package, null, null);

    public static PackageVerificationResult Failed(string code, string message) => new(false, null, code, message);
}
