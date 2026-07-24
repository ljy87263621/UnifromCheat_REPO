namespace UnifiedAppUI.Application.Abstractions;

/// <summary>
/// Extension point for a future online catalog. V0.1.0 intentionally ships without an implementation.
/// A downloaded file must still pass through <see cref="IPackageImporter"/>.
/// </summary>
public interface IPackageSource
{
    Task<IReadOnlyList<RemotePackageDescriptor>> GetCatalogAsync(CancellationToken cancellationToken = default);

    Task<string> DownloadAsync(RemotePackageDescriptor package, string destinationDirectory, CancellationToken cancellationToken = default);
}

public sealed record RemotePackageDescriptor(
    string PackageId,
    string PackageVersion,
    Uri DownloadUri,
    string Sha256);
