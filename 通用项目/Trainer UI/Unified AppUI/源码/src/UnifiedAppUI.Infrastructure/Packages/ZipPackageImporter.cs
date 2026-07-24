using System.IO.Compression;
using UnifiedAppUI.Application.Abstractions;
using UnifiedAppUI.Infrastructure.Paths;

namespace UnifiedAppUI.Infrastructure.Packages;

public sealed class ZipPackageImporter(PortablePaths paths, PackageVerifier verifier) : IPackageImporter
{
    public async Task<PackageImportResult> ImportAsync(string zipPath, CancellationToken cancellationToken = default)
    {
        if (!File.Exists(zipPath) || !string.Equals(Path.GetExtension(zipPath), ".zip", StringComparison.OrdinalIgnoreCase))
        {
            return PackageImportResult.Failed("zip_missing", "Select an existing ZIP package.");
        }

        paths.EnsureCreated();
        var stagingRoot = Path.Combine(paths.ImportStagingRoot, Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(stagingRoot);

        try
        {
            await ExtractSafelyAsync(zipPath, stagingRoot, cancellationToken).ConfigureAwait(false);
            var manifestPaths = Directory.EnumerateFiles(stagingRoot, "manifest.json", SearchOption.AllDirectories).ToArray();
            if (manifestPaths.Length != 1)
            {
                return PackageImportResult.Failed("manifest_count_invalid", "A Trainer ZIP must contain exactly one manifest.json.");
            }

            var packageRoot = Path.GetDirectoryName(manifestPaths[0])!;
            var verification = await verifier.VerifyAsync(packageRoot, cancellationToken).ConfigureAwait(false);
            if (!verification.IsValid || verification.Package is null)
            {
                return PackageImportResult.Failed(
                    verification.ErrorCode ?? "package_invalid",
                    verification.Message ?? "Package verification failed.");
            }

            var manifest = verification.Package.Manifest;
            var destination = Path.Combine(
                paths.PackagesRoot,
                manifest.Game.Id,
                VariantFolderName(manifest.Variant.Type),
                manifest.PackageVersion);
            if (Directory.Exists(destination))
            {
                return PackageImportResult.Failed("version_exists", "This Trainer version is already installed.");
            }

            Directory.CreateDirectory(Path.GetDirectoryName(destination)!);
            Directory.Move(packageRoot, destination);
            var imported = await verifier.VerifyAsync(destination, cancellationToken).ConfigureAwait(false);
            return imported.IsValid && imported.Package is not null
                ? PackageImportResult.Imported(imported.Package)
                : PackageImportResult.Failed("post_import_verification_failed", imported.Message ?? "Imported package failed verification.");
        }
        catch (Exception exception) when (exception is IOException or UnauthorizedAccessException or InvalidDataException)
        {
            return PackageImportResult.Failed("import_failed", exception.Message);
        }
        finally
        {
            if (Directory.Exists(stagingRoot))
            {
                Directory.Delete(stagingRoot, recursive: true);
            }
        }
    }

    private static async Task ExtractSafelyAsync(string zipPath, string stagingRoot, CancellationToken cancellationToken)
    {
        using var archive = ZipFile.OpenRead(zipPath);
        foreach (var entry in archive.Entries)
        {
            cancellationToken.ThrowIfCancellationRequested();
            if (string.IsNullOrEmpty(entry.FullName))
            {
                continue;
            }

            var target = SafePath.ResolveWithin(stagingRoot, entry.FullName.Replace('/', Path.DirectorySeparatorChar));
            if (entry.FullName.EndsWith('/') || entry.FullName.EndsWith('\\'))
            {
                Directory.CreateDirectory(target);
                continue;
            }

            Directory.CreateDirectory(Path.GetDirectoryName(target)!);
            await using var source = entry.Open();
            await using var destination = new FileStream(target, FileMode.CreateNew, FileAccess.Write, FileShare.None, 64 * 1024, true);
            await source.CopyToAsync(destination, cancellationToken).ConfigureAwait(false);
        }
    }

    private static string VariantFolderName(Domain.Manifests.TrainerVariantType type) => type switch
    {
        Domain.Manifests.TrainerVariantType.Standalone => "standalone",
        Domain.Manifests.TrainerVariantType.Dll => "dll",
        Domain.Manifests.TrainerVariantType.BepInEx => "bepinex",
        _ => throw new ArgumentOutOfRangeException(nameof(type), type, null),
    };
}
