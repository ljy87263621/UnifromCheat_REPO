using UnifiedAppUI.Application.Abstractions;

namespace UnifiedAppUI.Application.Services;

public sealed class LibraryStateService(IPortableStateStore stateStore)
{
    private readonly SemaphoreSlim updateLock = new(1, 1);

    public Task<LibraryState> LoadAsync(CancellationToken cancellationToken = default) =>
        stateStore.LoadLibraryStateAsync(cancellationToken);

    public Task SetGameExecutablePathAsync(
        string gameId,
        string executablePath,
        CancellationToken cancellationToken = default) =>
        UpdateAsync(state =>
        {
            var paths = new Dictionary<string, string>(state.GameExecutablePaths, StringComparer.Ordinal)
            {
                [gameId] = executablePath,
            };
            return state with { GameExecutablePaths = paths };
        }, cancellationToken);

    public Task SetGameDirectoryPathAsync(
        string gameId,
        string directoryPath,
        CancellationToken cancellationToken = default) =>
        UpdateAsync(state =>
        {
            var paths = new Dictionary<string, string>(state.GameDirectoryPaths, StringComparer.Ordinal)
            {
                [gameId] = directoryPath,
            };
            return state with { GameDirectoryPaths = paths };
        }, cancellationToken);

    public Task SetFavoriteAsync(
        string gameId,
        bool isFavorite,
        CancellationToken cancellationToken = default) =>
        UpdateAsync(state =>
        {
            var favorites = new HashSet<string>(state.FavoriteGameIds, StringComparer.Ordinal);
            if (isFavorite)
            {
                favorites.Add(gameId);
            }
            else
            {
                favorites.Remove(gameId);
            }

            return state with { FavoriteGameIds = favorites };
        }, cancellationToken);

    public Task MarkUsedAsync(string gameId, CancellationToken cancellationToken = default) =>
        UpdateAsync(state =>
        {
            var lastUsed = new Dictionary<string, DateTimeOffset>(state.LastUsedUtc, StringComparer.Ordinal)
            {
                [gameId] = DateTimeOffset.UtcNow,
            };
            return state with { LastUsedUtc = lastUsed };
        }, cancellationToken);

    private async Task UpdateAsync(
        Func<LibraryState, LibraryState> update,
        CancellationToken cancellationToken)
    {
        await updateLock.WaitAsync(cancellationToken).ConfigureAwait(false);
        try
        {
            var current = await stateStore.LoadLibraryStateAsync(cancellationToken).ConfigureAwait(false);
            await stateStore.SaveLibraryStateAsync(update(current), cancellationToken).ConfigureAwait(false);
        }
        finally
        {
            updateLock.Release();
        }
    }
}
