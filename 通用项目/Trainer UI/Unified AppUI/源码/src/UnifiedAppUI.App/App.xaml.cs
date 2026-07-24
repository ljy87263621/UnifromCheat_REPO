using Microsoft.UI.Xaml;
using UnifiedAppUI.Application.Services;
using UnifiedAppUI.Infrastructure.Deployment;
using UnifiedAppUI.Infrastructure.Packages;
using UnifiedAppUI.Infrastructure.Paths;
using UnifiedAppUI.Infrastructure.Process;
using UnifiedAppUI.Infrastructure.State;

namespace UnifiedAppUI.App;

public partial class App : Microsoft.UI.Xaml.Application
{
    private Window? mainWindow;

    public App()
    {
        UnhandledException += OnUnhandledException;
        try
        {
            InitializeComponent();
            WriteStartupLog("Application resources initialized.");
        }
        catch (Exception exception)
        {
            WriteStartupLog(exception, "Application resource initialization failed.");
            throw;
        }
    }

    protected override void OnLaunched(LaunchActivatedEventArgs args)
    {
        try
        {
            WriteStartupLog("Launch activated.");
            var paths = new PortablePaths(AppContext.BaseDirectory);
            var verifier = new PackageVerifier();
            var stateStore = new JsonPortableStateStore(paths);
            var viewModel = new MainViewModel(
                new GameLibraryService(new LocalPackageCatalog(paths, verifier), stateStore),
                new LibraryStateService(stateStore),
                new JsonAppSettingsStore(paths),
                new ZipPackageImporter(paths, verifier),
                new WindowsProcessService(),
                new BepInExDeploymentService());

            WriteStartupLog("View model initialized.");
            mainWindow = new MainWindow(viewModel);
            WriteStartupLog("Main window initialized.");
            mainWindow.Activate();
            WriteStartupLog("Main window activated.");
        }
        catch (Exception exception)
        {
            WriteStartupLog(exception, "Launch failed.");
            throw;
        }
    }

    private void OnUnhandledException(object sender, Microsoft.UI.Xaml.UnhandledExceptionEventArgs args)
    {
        WriteStartupLog(args.Exception, "Unhandled WinUI exception.");
    }

    internal static void WriteStartupLog(string message)
    {
        try
        {
            var logDirectory = Path.Combine(AppContext.BaseDirectory, "Trainer", "state", "logs");
            Directory.CreateDirectory(logDirectory);
            File.AppendAllText(
                Path.Combine(logDirectory, "startup.log"),
                $"[{DateTimeOffset.Now:O}] {message}{Environment.NewLine}");
        }
        catch
        {
            // Startup diagnostics must never interfere with application startup.
        }
    }

    internal static void WriteStartupLog(Exception exception, string message)
    {
        WriteStartupLog($"{message}{Environment.NewLine}{exception}");
    }
}
