using System.Collections.ObjectModel;
using System.ComponentModel;
using System.Runtime.CompilerServices;
using UnifiedAppUI.Application.Abstractions;
using UnifiedAppUI.Application.Services;
using UnifiedAppUI.Domain.Localization;
using UnifiedAppUI.Domain.Manifests;
using UnifiedAppUI.Domain.Models;

namespace UnifiedAppUI.App;

public sealed class MainViewModel : INotifyPropertyChanged
{
    private readonly GameLibraryService gameLibraryService;
    private readonly LibraryStateService libraryStateService;
    private readonly IAppSettingsStore settingsStore;
    private readonly IPackageImporter packageImporter;
    private readonly IProcessService processService;
    private readonly IDeploymentService deploymentService;
    private IReadOnlyList<GameLibraryItem> allGames = [];
    private string locale = "zh-CN";
    private GameLibraryItem? selectedGame;
    private VariantLibraryItem? selectedVariant;
    private PackageSelection? selectedVersion;
    private string gameExecutablePath = string.Empty;
    private string gameDirectory = string.Empty;
    private string statusText = string.Empty;

    public MainViewModel(
        GameLibraryService gameLibraryService,
        LibraryStateService libraryStateService,
        IAppSettingsStore settingsStore,
        IPackageImporter packageImporter,
        IProcessService processService,
        IDeploymentService deploymentService)
    {
        this.gameLibraryService = gameLibraryService;
        this.libraryStateService = libraryStateService;
        this.settingsStore = settingsStore;
        this.packageImporter = packageImporter;
        this.processService = processService;
        this.deploymentService = deploymentService;
    }

    public event PropertyChangedEventHandler? PropertyChanged;

    public ObservableCollection<GameLibraryItem> Games { get; } = [];

    public ObservableCollection<VariantLibraryItem> Variants { get; } = [];

    public ObservableCollection<PackageSelection> Versions { get; } = [];

    public string Locale
    {
        get => locale;
        private set => SetField(ref locale, value);
    }

    public GameLibraryItem? SelectedGame
    {
        get => selectedGame;
        private set
        {
            if (SetField(ref selectedGame, value))
            {
                OnPropertyChanged(nameof(SelectedGameTitle));
                OnPropertyChanged(nameof(SelectedGameDescription));
            }
        }
    }

    public VariantLibraryItem? SelectedVariant
    {
        get => selectedVariant;
        set
        {
            if (!SetField(ref selectedVariant, value))
            {
                return;
            }

            Versions.Clear();
            if (value is not null)
            {
                foreach (var package in value.Versions)
                {
                    Versions.Add(new PackageSelection(package));
                }
            }

            SelectedVersion = Versions.FirstOrDefault();
        }
    }

    public PackageSelection? SelectedVersion
    {
        get => selectedVersion;
        set
        {
            if (SetField(ref selectedVersion, value))
            {
                OnPropertyChanged(nameof(DeploymentAvailable));
                OnPropertyChanged(nameof(TrainerLaunchAvailable));
                OnPropertyChanged(nameof(SelectedGameDescription));
            }
        }
    }

    public string GameExecutablePath
    {
        get => gameExecutablePath;
        set
        {
            if (SetField(ref gameExecutablePath, value) &&
                !string.IsNullOrWhiteSpace(value) &&
                string.IsNullOrWhiteSpace(GameDirectory))
            {
                GameDirectory = Path.GetDirectoryName(value) ?? string.Empty;
            }
        }
    }

    public string GameDirectory
    {
        get => gameDirectory;
        set => SetField(ref gameDirectory, value);
    }

    public string StatusText
    {
        get => statusText;
        private set => SetField(ref statusText, value);
    }

    public string SelectedGameTitle => SelectedGame?.DisplayName ?? Localize("未选择游戏", "No game selected");

    public string SelectedGameDescription
    {
        get
        {
            var package = SelectedVersion?.Package;
            return package is null
                ? Localize("从游戏库选择一个已导入的修改器包。", "Select an imported Trainer package from the library.")
                : LocalizedText.Resolve(package.Manifest.Description, Locale);
        }
    }

    public bool DeploymentAvailable =>
        SelectedVersion?.Package.Manifest.Deployment.Strategy == DeploymentStrategy.BepInEx;

    public bool TrainerLaunchAvailable =>
        SelectedVersion?.Package.Manifest.Launch.Target == LaunchTarget.Trainer;

    public async Task InitializeAsync()
    {
        var settings = await settingsStore.LoadAsync().ConfigureAwait(true);
        Locale = settings.Locale is "zh-CN" or "en-US" ? settings.Locale : "zh-CN";
        await RefreshAsync().ConfigureAwait(true);
        StatusText = Localize("就绪", "Ready");
    }

    public async Task ToggleLocaleAsync()
    {
        Locale = Locale == "zh-CN" ? "en-US" : "zh-CN";
        await settingsStore.SaveAsync(new AppSettings { Locale = Locale }).ConfigureAwait(true);
        await RefreshAsync(SelectedGame?.GameId).ConfigureAwait(true);
    }

    public async Task RefreshAsync(string? gameId = null)
    {
        allGames = await gameLibraryService.LoadAsync(Locale).ConfigureAwait(true);
        await ApplyFilterAsync(null, false, false, gameId).ConfigureAwait(true);
    }

    public Task ApplyFilterAsync(string? search, bool favoritesOnly, bool recentOnly) =>
        ApplyFilterAsync(search, favoritesOnly, recentOnly, SelectedGame?.GameId);

    public async Task SelectGameAsync(GameLibraryItem? game)
    {
        SelectedGame = game;
        Variants.Clear();
        if (game is null)
        {
            SelectedVariant = null;
            GameExecutablePath = string.Empty;
            GameDirectory = string.Empty;
            return;
        }

        foreach (var variant in game.Variants)
        {
            Variants.Add(variant);
        }

        SelectedVariant = Variants.FirstOrDefault();
        var state = await libraryStateService.LoadAsync().ConfigureAwait(true);
        GameExecutablePath = state.GameExecutablePaths.TryGetValue(game.GameId, out var path) ? path : string.Empty;
        GameDirectory = state.GameDirectoryPaths.TryGetValue(game.GameId, out var directory)
            ? directory
            : Path.GetDirectoryName(GameExecutablePath) ?? string.Empty;
    }

    public async Task SetGameExecutablePathAsync(string executablePath)
    {
        if (SelectedGame is null)
        {
            StatusText = Localize("请先选择游戏。", "Select a game first.");
            return;
        }

        GameExecutablePath = executablePath;
        await libraryStateService.SetGameExecutablePathAsync(SelectedGame.GameId, executablePath).ConfigureAwait(true);
        if (!string.IsNullOrWhiteSpace(GameDirectory))
        {
            await libraryStateService.SetGameDirectoryPathAsync(SelectedGame.GameId, GameDirectory).ConfigureAwait(true);
        }
        StatusText = Localize("已保存游戏程序路径。", "Game executable path saved.");
    }

    public async Task SetGameDirectoryAsync(string directoryPath)
    {
        if (SelectedGame is null)
        {
            StatusText = Localize("请先选择游戏。", "Select a game first.");
            return;
        }

        GameDirectory = directoryPath;
        await libraryStateService.SetGameDirectoryPathAsync(SelectedGame.GameId, directoryPath).ConfigureAwait(true);
        StatusText = Localize("已保存游戏目录。", "Game directory saved.");
    }

    public async Task ToggleFavoriteAsync()
    {
        if (SelectedGame is null)
        {
            return;
        }

        await libraryStateService.SetFavoriteAsync(SelectedGame.GameId, !SelectedGame.IsFavorite).ConfigureAwait(true);
        await RefreshAsync(SelectedGame.GameId).ConfigureAwait(true);
    }

    public async Task ImportAsync(string zipPath)
    {
        var result = await packageImporter.ImportAsync(zipPath).ConfigureAwait(true);
        if (!result.Success)
        {
            StatusText = result.Message ?? Localize("导入失败。", "Import failed.");
            return;
        }

        await RefreshAsync(result.Package!.Manifest.Game.Id).ConfigureAwait(true);
        StatusText = Localize("修改器包已导入。", "Trainer package imported.");
    }

    public async Task LaunchGameAsync()
    {
        if (SelectedGame is null)
        {
            StatusText = Localize("请先选择游戏。", "Select a game first.");
            return;
        }

        await PersistTypedExecutablePathAsync().ConfigureAwait(true);
        var result = await processService.LaunchGameAsync(GameExecutablePath).ConfigureAwait(true);
        await ReportLaunchAsync(result).ConfigureAwait(true);
    }

    public async Task LaunchTrainerAsync()
    {
        if (SelectedGame is null || SelectedVersion is null)
        {
            StatusText = Localize("请选择修改器版本。", "Select a Trainer version.");
            return;
        }

        var result = await processService.LaunchTrainerAsync(SelectedVersion.Package).ConfigureAwait(true);
        await ReportLaunchAsync(result).ConfigureAwait(true);
    }

    public async Task DeployAsync()
    {
        if (SelectedVersion is null)
        {
            StatusText = Localize("请选择修改器版本。", "Select a Trainer version.");
            return;
        }

        if (SelectedGame is not null && !string.IsNullOrWhiteSpace(GameDirectory))
        {
            await libraryStateService.SetGameDirectoryPathAsync(SelectedGame.GameId, GameDirectory).ConfigureAwait(true);
        }

        var result = await deploymentService.DeployAsync(SelectedVersion.Package, GameDirectory).ConfigureAwait(true);
        if (result.Success)
        {
            StatusText = Localize($"已部署 {result.FilesCopied} 个文件。", $"Deployed {result.FilesCopied} files.");
            return;
        }

        StatusText = result.Message ?? Localize("部署失败。", "Deployment failed.");
    }

    private async Task ApplyFilterAsync(string? search, bool favoritesOnly, bool recentOnly, string? preferredGameId)
    {
        var filtered = GameLibraryService.Filter(allGames, search, favoritesOnly, recentOnly);
        Games.Clear();
        foreach (var game in filtered)
        {
            Games.Add(game);
        }

        var next = filtered.FirstOrDefault(game => string.Equals(game.GameId, preferredGameId, StringComparison.OrdinalIgnoreCase))
            ?? filtered.FirstOrDefault();
        await SelectGameAsync(next).ConfigureAwait(true);
    }

    private async Task PersistTypedExecutablePathAsync()
    {
        if (SelectedGame is not null && !string.IsNullOrWhiteSpace(GameExecutablePath))
        {
            await libraryStateService.SetGameExecutablePathAsync(SelectedGame.GameId, GameExecutablePath).ConfigureAwait(true);
        }
    }

    private async Task ReportLaunchAsync(LaunchResult result)
    {
        if (!result.Success)
        {
            StatusText = result.MissingProcesses.Count > 0
                ? Localize(
                    $"请先启动：{string.Join("、", result.MissingProcesses)}",
                    $"Start first: {string.Join(", ", result.MissingProcesses)}")
                : result.Message ?? Localize("启动失败。", "Launch failed.");
            return;
        }

        if (SelectedGame is not null)
        {
            await libraryStateService.MarkUsedAsync(SelectedGame.GameId).ConfigureAwait(true);
        }

        StatusText = Localize("已启动。", "Started.");
    }

    private string Localize(string chinese, string english) => Locale == "zh-CN" ? chinese : english;

    private bool SetField<T>(ref T field, T value, [CallerMemberName] string? propertyName = null)
    {
        if (EqualityComparer<T>.Default.Equals(field, value))
        {
            return false;
        }

        field = value;
        OnPropertyChanged(propertyName);
        return true;
    }

    private void OnPropertyChanged([CallerMemberName] string? propertyName = null) =>
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
}

public sealed record PackageSelection(InstalledPackage Package)
{
    public string DisplayName => Package.Version.ToString();
}
