namespace UnifiedAppUI.Domain.Manifests;

public sealed record PackageManifest
{
    public int SchemaVersion { get; init; }

    public string PackageId { get; init; } = string.Empty;

    public string PackageVersion { get; init; } = string.Empty;

    public IReadOnlyDictionary<string, string> Description { get; init; } =
        new Dictionary<string, string>();

    public GameManifest Game { get; init; } = new();

    public VariantManifest Variant { get; init; } = new();

    public RuntimeManifest Runtime { get; init; } = new();

    public EntryPointManifest? EntryPoint { get; init; }

    public LaunchManifest Launch { get; init; } = new();

    public DeploymentManifest Deployment { get; init; } = new();

    public AssetsManifest Assets { get; init; } = new();
}

public sealed record GameManifest
{
    public string Id { get; init; } = string.Empty;

    public IReadOnlyDictionary<string, string> Name { get; init; } =
        new Dictionary<string, string>();

    public IReadOnlyList<string> ProcessNames { get; init; } = [];

    public IReadOnlyList<string> ExecutableNames { get; init; } = [];

    public string? SteamAppId { get; init; }
}

public sealed record VariantManifest
{
    public TrainerVariantType Type { get; init; }

    public IReadOnlyDictionary<string, string> Label { get; init; } =
        new Dictionary<string, string>();
}

public sealed record RuntimeManifest
{
    public RuntimeArchitecture Architecture { get; init; } = RuntimeArchitecture.X64;

    public bool RequiresAdmin { get; init; }
}

public sealed record EntryPointManifest
{
    public string Path { get; init; } = string.Empty;

    public IReadOnlyList<string> Arguments { get; init; } = [];
}

public sealed record LaunchManifest
{
    public LaunchTarget Target { get; init; }

    public IReadOnlyList<string> RequiresProcesses { get; init; } = [];
}

public sealed record DeploymentManifest
{
    public DeploymentStrategy Strategy { get; init; }

    public IReadOnlyList<DeploymentFileManifest> Files { get; init; } = [];
}

public sealed record DeploymentFileManifest
{
    public string Source { get; init; } = string.Empty;

    public string Target { get; init; } = string.Empty;

    public string? Sha256 { get; init; }
}

public sealed record AssetsManifest
{
    public string? Cover { get; init; }
}
