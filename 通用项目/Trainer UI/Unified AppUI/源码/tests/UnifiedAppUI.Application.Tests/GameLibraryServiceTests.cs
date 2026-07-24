using UnifiedAppUI.Application.Abstractions;
using UnifiedAppUI.Application.Services;
using UnifiedAppUI.Domain.Manifests;
using UnifiedAppUI.Domain.Models;

namespace UnifiedAppUI.Application.Tests;

public sealed class GameLibraryServiceTests
{
    [Fact]
    public async Task LoadAsync_GroupsVariantsAndOrdersVersionsDescending()
    {
        var catalog = new FakeCatalog(
            CreatePackage("1.0.0", TrainerVariantType.Standalone),
            CreatePackage("2.0.0", TrainerVariantType.Standalone),
            CreatePackage("1.5.0", TrainerVariantType.Dll));
        var state = new FakeStateStore(new LibraryState
        {
            FavoriteGameIds = new HashSet<string> { "example-game" },
        });

        var result = await new GameLibraryService(catalog, state).LoadAsync("zh-CN");

        var game = Assert.Single(result);
        Assert.Equal("示例游戏", game.DisplayName);
        Assert.True(game.IsFavorite);
        Assert.Equal(2, game.Variants.Count);
        var standalone = Assert.Single(game.Variants, item => item.Type == TrainerVariantType.Standalone);
        Assert.Equal("2.0.0", standalone.Versions[0].Version.ToString());
    }

    [Fact]
    public void Filter_AppliesSearchAndFavoriteState()
    {
        var source = new[]
        {
            new GameLibraryItem("one", "Diplomacy", null, [], true, DateTimeOffset.UtcNow),
            new GameLibraryItem("two", "Hero Academy", null, [], false, null),
        };

        var result = GameLibraryService.Filter(source, "dip", favoritesOnly: true, recentOnly: false);

        Assert.Equal("one", Assert.Single(result).GameId);
    }

    [Fact]
    public async Task LibraryStateService_PreservesExistingValuesWhenUpdatingFavorite()
    {
        var store = new RecordingStateStore(new LibraryState
        {
            GameExecutablePaths = new Dictionary<string, string> { ["dno"] = "D:\\Games\\DNO.exe" },
            GameDirectoryPaths = new Dictionary<string, string> { ["dno"] = "D:\\Games" },
            LastUsedUtc = new Dictionary<string, DateTimeOffset> { ["dno"] = DateTimeOffset.Parse("2026-07-24T00:00:00Z") },
        });

        await new LibraryStateService(store).SetFavoriteAsync("dno", isFavorite: true);

        Assert.Equal("D:\\Games\\DNO.exe", store.State.GameExecutablePaths["dno"]);
        Assert.Equal("D:\\Games", store.State.GameDirectoryPaths["dno"]);
        Assert.Contains("dno", store.State.FavoriteGameIds);
        Assert.Equal(DateTimeOffset.Parse("2026-07-24T00:00:00Z"), store.State.LastUsedUtc["dno"]);
    }

    private static InstalledPackage CreatePackage(string version, TrainerVariantType type)
    {
        var parsed = SemanticVersion.TryParse(version, out var semanticVersion);
        Assert.True(parsed);
        var manifest = new PackageManifest
        {
            SchemaVersion = 1,
            PackageId = $"example-{type.ToString().ToLowerInvariant()}",
            PackageVersion = version,
            Game = new GameManifest
            {
                Id = "example-game",
                Name = new Dictionary<string, string> { ["zh-CN"] = "示例游戏", ["en-US"] = "Example Game" },
            },
            Variant = new VariantManifest
            {
                Type = type,
                Label = new Dictionary<string, string> { ["zh-CN"] = type.ToString(), ["en-US"] = type.ToString() },
            },
        };
        return new InstalledPackage(manifest, semanticVersion, "C:\\package", "C:\\package\\manifest.json");
    }

    private sealed class FakeCatalog(params InstalledPackage[] packages) : IPackageCatalog
    {
        public Task<IReadOnlyList<InstalledPackage>> ScanAsync(CancellationToken cancellationToken = default) =>
            Task.FromResult<IReadOnlyList<InstalledPackage>>(packages);
    }

    private sealed class FakeStateStore(LibraryState state) : IPortableStateStore
    {
        public Task<LibraryState> LoadLibraryStateAsync(CancellationToken cancellationToken = default) => Task.FromResult(state);

        public Task SaveLibraryStateAsync(LibraryState value, CancellationToken cancellationToken = default) => Task.CompletedTask;
    }

    private sealed class RecordingStateStore(LibraryState initialState) : IPortableStateStore
    {
        public LibraryState State { get; private set; } = initialState;

        public Task<LibraryState> LoadLibraryStateAsync(CancellationToken cancellationToken = default) => Task.FromResult(State);

        public Task SaveLibraryStateAsync(LibraryState value, CancellationToken cancellationToken = default)
        {
            State = value;
            return Task.CompletedTask;
        }
    }
}
