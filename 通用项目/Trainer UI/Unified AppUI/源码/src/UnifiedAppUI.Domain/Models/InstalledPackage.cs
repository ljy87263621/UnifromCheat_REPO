using UnifiedAppUI.Domain.Manifests;

namespace UnifiedAppUI.Domain.Models;

public sealed record InstalledPackage(
    PackageManifest Manifest,
    SemanticVersion Version,
    string PackageRoot,
    string ManifestPath);

public sealed record GameLibraryItem(
    string GameId,
    string DisplayName,
    string? CoverPath,
    IReadOnlyList<VariantLibraryItem> Variants,
    bool IsFavorite,
    DateTimeOffset? LastUsedUtc);

public sealed record VariantLibraryItem(
    TrainerVariantType Type,
    string DisplayName,
    IReadOnlyList<InstalledPackage> Versions);
