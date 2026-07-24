using System.Security.Cryptography;
using UnifiedAppUI.Domain.Manifests;
using UnifiedAppUI.Domain.Models;
using UnifiedAppUI.Infrastructure.Deployment;

namespace UnifiedAppUI.Infrastructure.Tests;

public sealed class DeploymentServiceTests
{
    [Fact]
    public async Task DeployAsync_CopiesAndVerifiesBepInExFiles()
    {
        using var temporary = new TemporaryDirectory();
        var packageRoot = Path.Combine(temporary.Path, "package");
        var gameRoot = Path.Combine(temporary.Path, "game");
        Directory.CreateDirectory(Path.Combine(packageRoot, "files"));
        Directory.CreateDirectory(gameRoot);
        var sourcePath = Path.Combine(packageRoot, "files", "Trainer.dll");
        await File.WriteAllTextAsync(sourcePath, "plugin payload");
        var hash = Convert.ToHexString(SHA256.HashData(await File.ReadAllBytesAsync(sourcePath)));
        var manifest = PackageImporterTests.CreateManifest() with
        {
            PackageId = "example-bepinex",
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
                Files =
                [
                    new DeploymentFileManifest
                    {
                        Source = "files/Trainer.dll",
                        Target = "BepInEx/plugins/Trainer.dll",
                        Sha256 = hash,
                    },
                ],
            },
        };
        var package = new InstalledPackage(manifest, new SemanticVersion(1, 0, 0), packageRoot, Path.Combine(packageRoot, "manifest.json"));

        var result = await new BepInExDeploymentService().DeployAsync(package, gameRoot);

        Assert.True(result.Success, result.Message);
        Assert.Equal(1, result.FilesCopied);
        Assert.True(File.Exists(Path.Combine(gameRoot, "BepInEx", "plugins", "Trainer.dll")));
    }

    [Fact]
    public async Task PreviewAsync_RejectsTargetEscape()
    {
        using var temporary = new TemporaryDirectory();
        var packageRoot = Path.Combine(temporary.Path, "package");
        var gameRoot = Path.Combine(temporary.Path, "game");
        Directory.CreateDirectory(packageRoot);
        Directory.CreateDirectory(gameRoot);
        await File.WriteAllTextAsync(Path.Combine(packageRoot, "Trainer.dll"), "payload");
        var manifest = PackageImporterTests.CreateManifest() with
        {
            EntryPoint = null,
            Variant = new VariantManifest { Type = TrainerVariantType.BepInEx, Label = new Dictionary<string, string> { ["en-US"] = "BepInEx" } },
            Launch = new LaunchManifest { Target = LaunchTarget.Game },
            Deployment = new DeploymentManifest
            {
                Strategy = DeploymentStrategy.BepInEx,
                Files = [new DeploymentFileManifest { Source = "Trainer.dll", Target = "../outside.dll" }],
            },
        };
        var package = new InstalledPackage(manifest, new SemanticVersion(1, 0, 0), packageRoot, Path.Combine(packageRoot, "manifest.json"));

        var result = await new BepInExDeploymentService().PreviewAsync(package, gameRoot);

        Assert.False(result.IsValid);
        Assert.Equal("deployment_preview_failed", result.ErrorCode);
    }
}
