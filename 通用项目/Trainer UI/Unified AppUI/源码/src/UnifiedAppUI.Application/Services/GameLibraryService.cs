using UnifiedAppUI.Application.Abstractions;
using UnifiedAppUI.Domain.Localization;
using UnifiedAppUI.Domain.Models;

namespace UnifiedAppUI.Application.Services;

public sealed class GameLibraryService(IPackageCatalog packageCatalog, IPortableStateStore stateStore)
{
    public async Task<IReadOnlyList<GameLibraryItem>> LoadAsync(
        string locale,
        CancellationToken cancellationToken = default)
    {
        var packagesTask = packageCatalog.ScanAsync(cancellationToken);
        var stateTask = stateStore.LoadLibraryStateAsync(cancellationToken);
        await Task.WhenAll(packagesTask, stateTask).ConfigureAwait(false);

        var state = await stateTask.ConfigureAwait(false);
        var games = (await packagesTask.ConfigureAwait(false))
            .GroupBy(package => package.Manifest.Game.Id, StringComparer.OrdinalIgnoreCase)
            .Select(group => CreateGameItem(group, state, locale))
            .OrderByDescending(item => item.LastUsedUtc)
            .ThenBy(item => item.DisplayName, StringComparer.CurrentCultureIgnoreCase)
            .ToArray();

        return games;
    }

    public static IReadOnlyList<GameLibraryItem> Filter(
        IEnumerable<GameLibraryItem> source,
        string? searchText,
        bool favoritesOnly,
        bool recentOnly)
    {
        var query = source;
        if (!string.IsNullOrWhiteSpace(searchText))
        {
            query = query.Where(item => item.DisplayName.Contains(searchText.Trim(), StringComparison.CurrentCultureIgnoreCase));
        }

        if (favoritesOnly)
        {
            query = query.Where(item => item.IsFavorite);
        }

        if (recentOnly)
        {
            query = query.Where(item => item.LastUsedUtc.HasValue);
        }

        return query
            .OrderByDescending(item => item.LastUsedUtc)
            .ThenBy(item => item.DisplayName, StringComparer.CurrentCultureIgnoreCase)
            .ToArray();
    }

    private static GameLibraryItem CreateGameItem(
        IGrouping<string, InstalledPackage> group,
        LibraryState state,
        string locale)
    {
        var newestPackage = group.OrderByDescending(package => package.Version).First();
        var variants = group
            .GroupBy(package => package.Manifest.Variant.Type)
            .Select(variantGroup =>
            {
                var newestVariant = variantGroup.OrderByDescending(package => package.Version).First();
                return new VariantLibraryItem(
                    variantGroup.Key,
                    LocalizedText.Resolve(newestVariant.Manifest.Variant.Label, locale),
                    variantGroup.OrderByDescending(package => package.Version).ToArray());
            })
            .OrderBy(variant => variant.Type)
            .ToArray();

        var coverPath = newestPackage.Manifest.Assets.Cover is null
            ? null
            : Path.GetFullPath(Path.Combine(newestPackage.PackageRoot, newestPackage.Manifest.Assets.Cover));

        state.LastUsedUtc.TryGetValue(group.Key, out var lastUsed);
        return new GameLibraryItem(
            group.Key,
            LocalizedText.Resolve(newestPackage.Manifest.Game.Name, locale),
            coverPath,
            variants,
            state.FavoriteGameIds.Contains(group.Key),
            lastUsed == default ? null : lastUsed);
    }
}
