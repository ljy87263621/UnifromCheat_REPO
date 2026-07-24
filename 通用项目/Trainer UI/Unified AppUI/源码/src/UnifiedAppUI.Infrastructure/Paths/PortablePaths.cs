namespace UnifiedAppUI.Infrastructure.Paths;

public sealed class PortablePaths
{
    public PortablePaths(string applicationRoot)
    {
        ApplicationRoot = Path.GetFullPath(applicationRoot);
        TrainerRoot = Path.Combine(ApplicationRoot, "Trainer");
        PackagesRoot = Path.Combine(TrainerRoot, "packages");
        StateRoot = Path.Combine(TrainerRoot, "state");
        LogsRoot = Path.Combine(StateRoot, "logs");
        ImportStagingRoot = Path.Combine(TrainerRoot, ".import-staging");
    }

    public string ApplicationRoot { get; }

    public string TrainerRoot { get; }

    public string PackagesRoot { get; }

    public string StateRoot { get; }

    public string LogsRoot { get; }

    public string ImportStagingRoot { get; }

    public string LibraryStatePath => Path.Combine(StateRoot, "library.json");

    public string SettingsPath => Path.Combine(StateRoot, "settings.json");

    public void EnsureCreated()
    {
        Directory.CreateDirectory(PackagesRoot);
        Directory.CreateDirectory(StateRoot);
        Directory.CreateDirectory(LogsRoot);
        Directory.CreateDirectory(ImportStagingRoot);
    }
}
