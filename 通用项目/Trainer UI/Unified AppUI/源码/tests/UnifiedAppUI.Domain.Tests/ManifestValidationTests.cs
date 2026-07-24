using UnifiedAppUI.Domain.Manifests;
using UnifiedAppUI.Domain.Validation;

namespace UnifiedAppUI.Domain.Tests;

public sealed class ManifestValidationTests
{
    [Fact]
    public void Validate_AcceptsStandalonePackage()
    {
        var result = PackageManifestValidator.Validate(TestManifestFactory.Create());

        Assert.True(result.IsValid);
        Assert.Equal("1.2.3", result.Version?.ToString());
    }

    [Fact]
    public void Validate_RejectsTrainerWithoutEntryPoint()
    {
        var manifest = TestManifestFactory.Create() with { EntryPoint = null };

        var result = PackageManifestValidator.Validate(manifest);

        Assert.False(result.IsValid);
        Assert.Contains(result.Issues, issue => issue.Code == "entry_point_required");
    }

    [Fact]
    public void Validate_RejectsBepInExWithoutFiles()
    {
        var manifest = TestManifestFactory.Create() with
        {
            EntryPoint = null,
            Variant = new VariantManifest
            {
                Type = TrainerVariantType.BepInEx,
                Label = new Dictionary<string, string> { ["en-US"] = "BepInEx" },
            },
            Launch = new LaunchManifest { Target = LaunchTarget.Game },
            Deployment = new DeploymentManifest { Strategy = DeploymentStrategy.BepInEx },
        };

        var result = PackageManifestValidator.Validate(manifest);

        Assert.False(result.IsValid);
        Assert.Contains(result.Issues, issue => issue.Code == "deployment_empty");
    }
}

internal static class TestManifestFactory
{
    public static PackageManifest Create() => new()
    {
        SchemaVersion = 1,
        PackageId = "example-standalone",
        PackageVersion = "1.2.3",
        Game = new GameManifest
        {
            Id = "example-game",
            Name = new Dictionary<string, string>
            {
                ["zh-CN"] = "示例游戏",
                ["en-US"] = "Example Game",
            },
            ProcessNames = ["ExampleGame.exe"],
            ExecutableNames = ["ExampleGame.exe"],
        },
        Variant = new VariantManifest
        {
            Type = TrainerVariantType.Standalone,
            Label = new Dictionary<string, string>
            {
                ["zh-CN"] = "独立版",
                ["en-US"] = "Standalone",
            },
        },
        Runtime = new RuntimeManifest(),
        EntryPoint = new EntryPointManifest { Path = "Trainer.exe" },
        Launch = new LaunchManifest { Target = LaunchTarget.Trainer },
        Deployment = new DeploymentManifest { Strategy = DeploymentStrategy.None },
        Assets = new AssetsManifest(),
    };
}
