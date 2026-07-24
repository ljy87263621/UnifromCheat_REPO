using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using UnifiedAppUI.Domain.Models;
using Windows.Storage.Pickers;
using WinRT.Interop;

namespace UnifiedAppUI.App;

public sealed partial class MainWindow : Window
{
    public MainWindow(MainViewModel viewModel)
    {
        ViewModel = viewModel;
        InitializeComponent();
        RootGrid.Loaded += RootGrid_Loaded;
    }

    public MainViewModel ViewModel { get; }

    private async void RootGrid_Loaded(object sender, RoutedEventArgs e)
    {
        RootGrid.Loaded -= RootGrid_Loaded;
        try
        {
            App.WriteStartupLog("Root grid loaded: initializing view model.");
            await ViewModel.InitializeAsync();
            App.WriteStartupLog("Root grid loaded: view model initialized.");
            ApplyLocalizedText();
            App.WriteStartupLog("Root grid loaded: localized text applied.");
            GameList.SelectedItem = ViewModel.SelectedGame;
            App.WriteStartupLog("Root grid loaded: game selection applied.");
            VariantBox.SelectedItem = ViewModel.SelectedVariant;
            App.WriteStartupLog("Root grid loaded: variant selection applied.");
            VersionBox.SelectedItem = ViewModel.SelectedVersion;
            App.WriteStartupLog("Root grid loaded: version selection applied.");
            UpdateActionVisibility();
            App.WriteStartupLog("Root grid loaded: action visibility updated.");
        }
        catch (Exception exception)
        {
            App.WriteStartupLog(exception, "Root grid initialization failed.");
        }
    }

    private async void LanguageButton_Click(object sender, RoutedEventArgs e)
    {
        await ViewModel.ToggleLocaleAsync();
        ApplyLocalizedText();
    }

    private async void ImportButton_Click(object sender, RoutedEventArgs e)
    {
        var picker = new FileOpenPicker();
        picker.FileTypeFilter.Add(".zip");
        InitializeWithWindow.Initialize(picker, WindowNative.GetWindowHandle(this));
        var file = await picker.PickSingleFileAsync();
        if (file is not null)
        {
            await ViewModel.ImportAsync(file.Path);
            GameList.SelectedItem = ViewModel.SelectedGame;
        }
    }

    private async void GameList_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        try
        {
            App.WriteStartupLog("Game list selection changed.");
            await ViewModel.SelectGameAsync(GameList.SelectedItem as GameLibraryItem);
            App.WriteStartupLog("Game list selection: view model updated.");
            VariantBox.SelectedItem = ViewModel.SelectedVariant;
            VersionBox.SelectedItem = ViewModel.SelectedVersion;
            UpdateActionVisibility();
            App.WriteStartupLog("Game list selection: controls updated.");
        }
        catch (Exception exception)
        {
            App.WriteStartupLog(exception, "Game list selection failed.");
        }
    }

    private void VariantBox_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        try
        {
            App.WriteStartupLog("Variant selection changed.");
            ViewModel.SelectedVariant = VariantBox.SelectedItem as VariantLibraryItem;
            VersionBox.SelectedItem = ViewModel.SelectedVersion;
            UpdateActionVisibility();
            App.WriteStartupLog("Variant selection: controls updated.");
        }
        catch (Exception exception)
        {
            App.WriteStartupLog(exception, "Variant selection failed.");
        }
    }

    private void VersionBox_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        try
        {
            App.WriteStartupLog("Version selection changed.");
            SetSelectedVersion();
            App.WriteStartupLog("Version selection: view model updated.");
        }
        catch (Exception exception)
        {
            App.WriteStartupLog(exception, "Version selection failed.");
        }
    }

    private async void SearchBox_TextChanged(object sender, TextChangedEventArgs e)
    {
        await ViewModel.ApplyFilterAsync(SearchBox.Text, FavoriteFilter.IsChecked == true, RecentFilter.IsChecked == true);
        GameList.SelectedItem = ViewModel.SelectedGame;
    }

    private async void Filter_Checked(object sender, RoutedEventArgs e)
    {
        await ViewModel.ApplyFilterAsync(SearchBox.Text, FavoriteFilter.IsChecked == true, RecentFilter.IsChecked == true);
        GameList.SelectedItem = ViewModel.SelectedGame;
    }

    private async void FavoriteButton_Click(object sender, RoutedEventArgs e)
    {
        await ViewModel.ToggleFavoriteAsync();
        GameList.SelectedItem = ViewModel.SelectedGame;
        ApplyLocalizedText();
    }

    private async void ChooseGameButton_Click(object sender, RoutedEventArgs e)
    {
        var picker = new FileOpenPicker();
        picker.FileTypeFilter.Add(".exe");
        InitializeWithWindow.Initialize(picker, WindowNative.GetWindowHandle(this));
        var file = await picker.PickSingleFileAsync();
        if (file is not null)
        {
            await ViewModel.SetGameExecutablePathAsync(file.Path);
        }
    }

    private async void ChooseDirectoryButton_Click(object sender, RoutedEventArgs e)
    {
        var picker = new FolderPicker();
        picker.FileTypeFilter.Add("*");
        InitializeWithWindow.Initialize(picker, WindowNative.GetWindowHandle(this));
        var folder = await picker.PickSingleFolderAsync();
        if (folder is not null)
        {
            await ViewModel.SetGameDirectoryAsync(folder.Path);
        }
    }

    private async void LaunchGameButton_Click(object sender, RoutedEventArgs e) =>
        await ViewModel.LaunchGameAsync();

    private async void LaunchTrainerButton_Click(object sender, RoutedEventArgs e) =>
        await ViewModel.LaunchTrainerAsync();

    private async void DeployButton_Click(object sender, RoutedEventArgs e) =>
        await ViewModel.DeployAsync();

    private void ApplyLocalizedText()
    {
        var zh = ViewModel.Locale.StartsWith("zh", StringComparison.OrdinalIgnoreCase);
        Title = "Unified Trainer Hub";
        AppTitleText.Text = "Unified Trainer Hub";
        AppSubtitleText.Text = zh ? "本地修改器库" : "LOCAL TRAINER LIBRARY";
        LanguageButton.Content = zh ? "English" : "中文";
        ImportButton.Content = zh ? "导入包" : "Import package";
        LibraryText.Text = zh ? "游戏库" : "Library";
        SearchBox.PlaceholderText = zh ? "搜索游戏" : "Search games";
        FavoriteFilter.Content = zh ? "收藏" : "Favorites";
        RecentFilter.Content = zh ? "最近使用" : "Recent";
        DetailLabelText.Text = zh ? "详情" : "DETAILS";
        VariantText.Text = zh ? "修改器类型" : "Trainer type";
        VersionText.Text = zh ? "版本" : "Version";
        GamePathText.Text = zh ? "游戏程序" : "Game executable";
        GameDirectoryText.Text = zh ? "游戏目录" : "Game directory";
        ChooseGameButton.Content = zh ? "选择程序" : "Choose file";
        ChooseDirectoryButton.Content = zh ? "选择目录" : "Choose folder";
        LaunchGameButton.Content = zh ? "启动游戏" : "Launch game";
        LaunchTrainerButton.Content = zh ? "启动修改器" : "Launch trainer";
        DeployButton.Content = zh ? "部署 BepInEx" : "Deploy BepInEx";
        FavoriteButton.Content = ViewModel.SelectedGame?.IsFavorite == true
            ? (zh ? "取消收藏" : "Unfavorite")
            : (zh ? "收藏" : "Favorite");
        PortableText.Text = zh ? "便携数据：Trainer" : "Portable data: Trainer";
    }

    private void SetSelectedVersion()
    {
        ViewModel.SelectedVersion = VersionBox.SelectedItem as PackageSelection;
        UpdateActionVisibility();
    }

    private void UpdateActionVisibility()
    {
        DeployButton.Visibility = ViewModel.DeploymentAvailable ? Visibility.Visible : Visibility.Collapsed;
        LaunchTrainerButton.Visibility = ViewModel.TrainerLaunchAvailable ? Visibility.Visible : Visibility.Collapsed;
    }
}
