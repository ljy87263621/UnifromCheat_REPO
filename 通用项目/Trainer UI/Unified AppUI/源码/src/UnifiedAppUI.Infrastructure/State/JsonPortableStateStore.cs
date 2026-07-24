using System.Text.Json;
using UnifiedAppUI.Application.Abstractions;
using UnifiedAppUI.Infrastructure.Paths;

namespace UnifiedAppUI.Infrastructure.State;

public sealed class JsonPortableStateStore(PortablePaths paths) : IPortableStateStore
{
    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        PropertyNamingPolicy = JsonNamingPolicy.CamelCase,
        WriteIndented = true,
    };

    public async Task<LibraryState> LoadLibraryStateAsync(CancellationToken cancellationToken = default)
    {
        paths.EnsureCreated();
        if (!File.Exists(paths.LibraryStatePath))
        {
            return new LibraryState();
        }

        try
        {
            await using var stream = new FileStream(
                paths.LibraryStatePath,
                FileMode.Open,
                FileAccess.Read,
                FileShare.Read,
                16 * 1024,
                true);
            var document = await JsonSerializer.DeserializeAsync<LibraryStateDocument>(stream, JsonOptions, cancellationToken)
                .ConfigureAwait(false);
            return document?.ToLibraryState() ?? new LibraryState();
        }
        catch (JsonException)
        {
            return new LibraryState();
        }
    }

    public async Task SaveLibraryStateAsync(LibraryState state, CancellationToken cancellationToken = default)
    {
        paths.EnsureCreated();
        var temporaryPath = paths.LibraryStatePath + ".tmp";
        await using (var stream = new FileStream(
            temporaryPath,
            FileMode.Create,
            FileAccess.Write,
            FileShare.None,
            16 * 1024,
            true))
        {
            await JsonSerializer.SerializeAsync(
                    stream,
                    LibraryStateDocument.FromLibraryState(state),
                    JsonOptions,
                    cancellationToken)
                .ConfigureAwait(false);
            await stream.FlushAsync(cancellationToken).ConfigureAwait(false);
        }

        File.Move(temporaryPath, paths.LibraryStatePath, overwrite: true);
    }

    private sealed record LibraryStateDocument
    {
        public Dictionary<string, string> GameExecutablePaths { get; init; } = new(StringComparer.Ordinal);

        public Dictionary<string, string> GameDirectoryPaths { get; init; } = new(StringComparer.Ordinal);

        public HashSet<string> FavoriteGameIds { get; init; } = new(StringComparer.Ordinal);

        public Dictionary<string, DateTimeOffset> LastUsedUtc { get; init; } = new(StringComparer.Ordinal);

        public static LibraryStateDocument FromLibraryState(LibraryState state) => new()
        {
            GameExecutablePaths = new Dictionary<string, string>(state.GameExecutablePaths, StringComparer.Ordinal),
            GameDirectoryPaths = new Dictionary<string, string>(state.GameDirectoryPaths, StringComparer.Ordinal),
            FavoriteGameIds = new HashSet<string>(state.FavoriteGameIds, StringComparer.Ordinal),
            LastUsedUtc = new Dictionary<string, DateTimeOffset>(state.LastUsedUtc, StringComparer.Ordinal),
        };

        public LibraryState ToLibraryState() => new()
        {
            GameExecutablePaths = GameExecutablePaths,
            GameDirectoryPaths = GameDirectoryPaths,
            FavoriteGameIds = FavoriteGameIds,
            LastUsedUtc = LastUsedUtc,
        };
    }
}
