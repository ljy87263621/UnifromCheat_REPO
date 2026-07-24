using UnifiedAppUI.Application.Abstractions;
using UnifiedAppUI.Domain.Models;
using UnifiedAppUI.Infrastructure.Paths;

namespace UnifiedAppUI.Infrastructure.Packages;

public sealed class LocalPackageCatalog(PortablePaths paths, PackageVerifier verifier) : IPackageCatalog
{
    public async Task<IReadOnlyList<InstalledPackage>> ScanAsync(CancellationToken cancellationToken = default)
    {
        paths.EnsureCreated();
        var manifests = Directory.EnumerateFiles(paths.PackagesRoot, "manifest.json", SearchOption.AllDirectories)
            .Order(StringComparer.OrdinalIgnoreCase)
            .ToArray();
        var packages = new List<InstalledPackage>(manifests.Length);

        foreach (var manifestPath in manifests)
        {
            cancellationToken.ThrowIfCancellationRequested();
            var packageRoot = Path.GetDirectoryName(manifestPath)!;
            var result = await verifier.VerifyAsync(packageRoot, cancellationToken).ConfigureAwait(false);
            if (result.IsValid && result.Package is not null)
            {
                packages.Add(result.Package);
            }
        }

        return packages;
    }
}
