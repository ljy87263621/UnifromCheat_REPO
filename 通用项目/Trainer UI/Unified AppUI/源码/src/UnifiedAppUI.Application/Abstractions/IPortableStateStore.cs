namespace UnifiedAppUI.Application.Abstractions;

public interface IPortableStateStore
{
    Task<LibraryState> LoadLibraryStateAsync(CancellationToken cancellationToken = default);

    Task SaveLibraryStateAsync(LibraryState state, CancellationToken cancellationToken = default);
}

public sealed record LibraryState
{
    public IReadOnlyDictionary<string, string> GameExecutablePaths { get; init; } =
        new Dictionary<string, string>();

    public IReadOnlyDictionary<string, string> GameDirectoryPaths { get; init; } =
        new Dictionary<string, string>();

    public IReadOnlySet<string> FavoriteGameIds { get; init; } = new HashSet<string>();

    public IReadOnlyDictionary<string, DateTimeOffset> LastUsedUtc { get; init; } =
        new Dictionary<string, DateTimeOffset>();
}

public interface IAppSettingsStore
{
    Task<AppSettings> LoadAsync(CancellationToken cancellationToken = default);

    Task SaveAsync(AppSettings settings, CancellationToken cancellationToken = default);
}

public sealed record AppSettings
{
    public string Locale { get; init; } = "zh-CN";
}
