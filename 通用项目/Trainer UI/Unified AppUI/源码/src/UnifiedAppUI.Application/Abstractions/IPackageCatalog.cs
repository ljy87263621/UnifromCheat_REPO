using UnifiedAppUI.Domain.Models;

namespace UnifiedAppUI.Application.Abstractions;

public interface IPackageCatalog
{
    Task<IReadOnlyList<InstalledPackage>> ScanAsync(CancellationToken cancellationToken = default);
}

public interface IPackageImporter
{
    Task<PackageImportResult> ImportAsync(string zipPath, CancellationToken cancellationToken = default);
}

public sealed record PackageImportResult(bool Success, InstalledPackage? Package, string? ErrorCode, string? Message)
{
    public static PackageImportResult Imported(InstalledPackage package) => new(true, package, null, null);

    public static PackageImportResult Failed(string code, string message) => new(false, null, code, message);
}
