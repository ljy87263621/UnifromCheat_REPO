using System.IO.Compression;
using System.Text.Json;
using UnifiedAppUI.Domain.Manifests;
using UnifiedAppUI.Infrastructure.Packages;
using UnifiedAppUI.Infrastructure.Paths;
using UnifiedAppUI.Infrastructure.Serialization;

namespace UnifiedAppUI.Infrastructure.Tests;

public sealed class PackageImporterTests
{
    [Fact]
    public async Task ImportAsync_VerifiesAndInstallsPackage()
    {
        using var temporary = new TemporaryDirectory();
        var source = Path.Combine(temporary.Path, "source");
        Directory.CreateDirectory(source);
        await File.WriteAllTextAsync(Path.Combine(source, "Trainer.exe"), "test executable placeholder");
        await WriteManifestAsync(source, CreateManifest());
        var zipPath = Path.Combine(temporary.Path, "package.zip");
        ZipFile.CreateFromDirectory(source, zipPath);
        var paths = new PortablePaths(Path.Combine(temporary.Path, "app"));

        var result = await new ZipPackageImporter(paths, new PackageVerifier()).ImportAsync(zipPath);

        Assert.True(result.Success, result.Message);
        Assert.NotNull(result.Package);
        Assert.True(File.Exists(Path.Combine(paths.PackagesRoot, "example-game", "standalone", "1.0.0", "Trainer.exe")));
    }

    [Fact]
    public async Task ImportAsync_RejectsZipSlipEntry()
    {
        using var temporary = new TemporaryDirectory();
        var zipPath = Path.Combine(temporary.Path, "malicious.zip");
        using (var archive = ZipFile.Open(zipPath, ZipArchiveMode.Create))
        {
            archive.CreateEntry("../outside.txt");
        }

        var result = await new ZipPackageImporter(
            new PortablePaths(Path.Combine(temporary.Path, "app")),
            new PackageVerifier()).ImportAsync(zipPath);

        Assert.False(result.Success);
        Assert.Equal("import_failed", result.ErrorCode);
        Assert.False(File.Exists(Path.Combine(temporary.Path, "outside.txt")));
    }

    [Fact]
    public async Task ImportAsync_AcceptsBepInExPackageWithoutEntryPoint()
    {
        using var temporary = new TemporaryDirectory();
        var source = Path.Combine(temporary.Path, "source");
        var pluginPath = Path.Combine(source, "BepInEx", "plugins", "ExamplePlugin.dll");
        Directory.CreateDirectory(Path.GetDirectoryName(pluginPath)!);
        await File.WriteAllTextAsync(pluginPath, "test plugin placeholder");
        await WriteManifestAsync(source, CreateManifest() with
        {
            EntryPoint = null,
            Variant = new VariantManifest
            {
                Type = TrainerVariantType.BepInEx,
                Label = new Dictionary<string, string> { ["en-US"] = "BepInEx" },
            },
            Launch = new LaunchManifest { Target = LaunchTarget.Game },
            Deployment = new DeploymentManifest
            {
                Strategy = DeploymentStrategy.BepInEx,
                Files = [new DeploymentFileManifest
                {
                    Source = "BepInEx/plugins/ExamplePlugin.dll",
                    Target = "BepInEx/plugins/ExamplePlugin.dll",
                }],
            },
        });
        var zipPath = Path.Combine(temporary.Path, "bepinex-package.zip");
        ZipFile.CreateFromDirectory(source, zipPath);
        var paths = new PortablePaths(Path.Combine(temporary.Path, "app"));

        var result = await new ZipPackageImporter(paths, new PackageVerifier()).ImportAsync(zipPath);

        Assert.True(result.Success, result.Message);
        Assert.NotNull(result.Package);
        Assert.Null(result.Package.Manifest.EntryPoint);
        Assert.True(File.Exists(Path.Combine(
            paths.PackagesRoot,
            "example-game",
            "bepinex",
            "1.0.0",
            "BepInEx",
            "plugins",
            "ExamplePlugin.dll")));
    }

    internal static PackageManifest CreateManifest() => new()
    {
        SchemaVersion = 1,
        PackageId = "example-trainer",
        PackageVersion = "1.0.0",
        Game = new GameManifest
        {
            Id = "example-game",
            Name = new Dictionary<string, string> { ["zh-CN"] = "示例游戏", ["en-US"] = "Example Game" },
            ProcessNames = ["ExampleGame.exe"],
            ExecutableNames = ["ExampleGame.exe"],
        },
        Variant = new VariantManifest
        {
            Type = TrainerVariantType.Standalone,
            Label = new Dictionary<string, string> { ["zh-CN"] = "独立版", ["en-US"] = "Standalone" },
        },
        Runtime = new RuntimeManifest(),
        EntryPoint = new EntryPointManifest { Path = "Trainer.exe" },
        Launch = new LaunchManifest { Target = LaunchTarget.Trainer },
        Deployment = new DeploymentManifest { Strategy = DeploymentStrategy.None },
        Assets = new AssetsManifest(),
    };

    internal static async Task WriteManifestAsync(string directory, PackageManifest manifest)
    {
        await using var stream = File.Create(Path.Combine(directory, "manifest.json"));
        await JsonSerializer.SerializeAsync(stream, manifest, ManifestJson.Options);
    }
}
