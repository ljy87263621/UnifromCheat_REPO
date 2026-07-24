using UnifiedAppUI.Application.Abstractions;
using UnifiedAppUI.Infrastructure.Paths;
using UnifiedAppUI.Infrastructure.State;

namespace UnifiedAppUI.Infrastructure.Tests;

public sealed class PortableStateStoreTests
{
    [Fact]
    public async Task SaveAndLoad_RoundTripsPortableState()
    {
        using var temporary = new TemporaryDirectory();
        var store = new JsonPortableStateStore(new PortablePaths(temporary.Path));
        var expected = new LibraryState
        {
            GameExecutablePaths = new Dictionary<string, string> { ["game"] = "D:\\Games\\Game.exe" },
            GameDirectoryPaths = new Dictionary<string, string> { ["game"] = "D:\\Games" },
            FavoriteGameIds = new HashSet<string> { "game" },
            LastUsedUtc = new Dictionary<string, DateTimeOffset> { ["game"] = DateTimeOffset.Parse("2026-07-24T00:00:00Z") },
        };

        await store.SaveLibraryStateAsync(expected);
        var actual = await store.LoadLibraryStateAsync();

        Assert.Equal(expected.GameExecutablePaths["game"], actual.GameExecutablePaths["game"]);
        Assert.Equal(expected.GameDirectoryPaths["game"], actual.GameDirectoryPaths["game"]);
        Assert.Contains("game", actual.FavoriteGameIds);
        Assert.Equal(expected.LastUsedUtc["game"], actual.LastUsedUtc["game"]);
    }

    [Fact]
    public async Task Load_ReadsExistingPortableStateDocument()
    {
        using var temporary = new TemporaryDirectory();
        var paths = new PortablePaths(temporary.Path);
        paths.EnsureCreated();
        await File.WriteAllTextAsync(
            paths.LibraryStatePath,
            """
            {
              "gameExecutablePaths": { "dno": "D:\\Games\\DNO.exe" },
              "gameDirectoryPaths": { "dno": "D:\\Games" },
              "favoriteGameIds": ["dno"],
              "lastUsedUtc": { "dno": "2026-07-24T00:00:00+00:00" }
            }
            """);

        var actual = await new JsonPortableStateStore(paths).LoadLibraryStateAsync();

        Assert.Equal("D:\\Games\\DNO.exe", actual.GameExecutablePaths["dno"]);
        Assert.Equal("D:\\Games", actual.GameDirectoryPaths["dno"]);
        Assert.Contains("dno", actual.FavoriteGameIds);
        Assert.Equal(DateTimeOffset.Parse("2026-07-24T00:00:00Z"), actual.LastUsedUtc["dno"]);
    }

    [Fact]
    public async Task AppSettings_SaveAndLoad_RoundTripsLocale()
    {
        using var temporary = new TemporaryDirectory();
        var store = new JsonAppSettingsStore(new PortablePaths(temporary.Path));

        await store.SaveAsync(new AppSettings { Locale = "en-US" });
        var actual = await store.LoadAsync();

        Assert.Equal("en-US", actual.Locale);
    }
}
