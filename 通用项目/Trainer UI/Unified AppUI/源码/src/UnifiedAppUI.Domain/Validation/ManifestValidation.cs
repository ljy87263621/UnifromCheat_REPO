using System.Text.RegularExpressions;
using UnifiedAppUI.Domain.Manifests;
using UnifiedAppUI.Domain.Models;

namespace UnifiedAppUI.Domain.Validation;

public sealed record ValidationIssue(string Path, string Code, string Message);

public sealed record ManifestValidationResult(
    bool IsValid,
    SemanticVersion? Version,
    IReadOnlyList<ValidationIssue> Issues);

public static partial class PackageManifestValidator
{
    public static ManifestValidationResult Validate(PackageManifest? manifest)
    {
        var issues = new List<ValidationIssue>();
        if (manifest is null)
        {
            issues.Add(new ValidationIssue("$", "manifest_null", "Manifest is empty."));
            return new ManifestValidationResult(false, null, issues);
        }

        if (manifest.SchemaVersion != 1)
        {
            issues.Add(new ValidationIssue("schemaVersion", "unsupported_schema", "Only schema version 1 is supported."));
        }

        ValidateIdentifier(manifest.PackageId, "packageId", issues);
        ValidateIdentifier(manifest.Game.Id, "game.id", issues);
        ValidateLocalizedText(manifest.Game.Name, "game.name", issues);
        ValidateLocalizedText(manifest.Variant.Label, "variant.label", issues);

        SemanticVersion? version = null;
        if (SemanticVersion.TryParse(manifest.PackageVersion, out var parsedVersion))
        {
            version = parsedVersion;
        }
        else
        {
            issues.Add(new ValidationIssue("packageVersion", "invalid_version", "Package version must be a semantic version."));
        }

        ValidateFileNames(manifest.Game.ProcessNames, "game.processNames", issues);
        ValidateFileNames(manifest.Game.ExecutableNames, "game.executableNames", issues);
        ValidateFileNames(manifest.Launch.RequiresProcesses, "launch.requiresProcesses", issues);

        if (manifest.Launch.Target == LaunchTarget.Trainer)
        {
            if (manifest.EntryPoint is null || string.IsNullOrWhiteSpace(manifest.EntryPoint.Path))
            {
                issues.Add(new ValidationIssue("entryPoint", "entry_point_required", "Trainer launch requires an entry point."));
            }
            else if (!string.Equals(Path.GetExtension(manifest.EntryPoint.Path), ".exe", StringComparison.OrdinalIgnoreCase))
            {
                issues.Add(new ValidationIssue("entryPoint.path", "entry_point_not_exe", "Entry point must be a Windows executable."));
            }
        }

        if (manifest.Deployment.Strategy == DeploymentStrategy.BepInEx && manifest.Deployment.Files.Count == 0)
        {
            issues.Add(new ValidationIssue("deployment.files", "deployment_empty", "BepInEx deployment must contain at least one file."));
        }

        if (manifest.Deployment.Strategy == DeploymentStrategy.None && manifest.Deployment.Files.Count != 0)
        {
            issues.Add(new ValidationIssue("deployment.files", "unexpected_deployment_files", "A package without deployment cannot declare deployment files."));
        }

        for (var index = 0; index < manifest.Deployment.Files.Count; index++)
        {
            var file = manifest.Deployment.Files[index];
            if (string.IsNullOrWhiteSpace(file.Source) || string.IsNullOrWhiteSpace(file.Target))
            {
                issues.Add(new ValidationIssue($"deployment.files[{index}]", "deployment_path_empty", "Deployment source and target are required."));
            }

            if (file.Sha256 is not null && !Sha256Pattern().IsMatch(file.Sha256))
            {
                issues.Add(new ValidationIssue($"deployment.files[{index}].sha256", "invalid_sha256", "SHA-256 must contain 64 hexadecimal characters."));
            }
        }

        return new ManifestValidationResult(issues.Count == 0, version, issues);
    }

    private static void ValidateIdentifier(string value, string path, ICollection<ValidationIssue> issues)
    {
        if (!IdentifierPattern().IsMatch(value ?? string.Empty))
        {
            issues.Add(new ValidationIssue(path, "invalid_identifier", "Identifier must use lowercase ASCII letters, digits, and single hyphens."));
        }
    }

    private static void ValidateLocalizedText(
        IReadOnlyDictionary<string, string> values,
        string path,
        ICollection<ValidationIssue> issues)
    {
        if (values.Count == 0 || values.All(pair => string.IsNullOrWhiteSpace(pair.Value)))
        {
            issues.Add(new ValidationIssue(path, "localized_text_empty", "At least one localized text value is required."));
        }
    }

    private static void ValidateFileNames(
        IEnumerable<string> values,
        string path,
        ICollection<ValidationIssue> issues)
    {
        var index = 0;
        foreach (var value in values)
        {
            if (string.IsNullOrWhiteSpace(value) || !string.Equals(Path.GetFileName(value), value, StringComparison.Ordinal))
            {
                issues.Add(new ValidationIssue($"{path}[{index}]", "invalid_file_name", "Process and executable values must be file names, not paths."));
            }

            index++;
        }
    }

    [GeneratedRegex("^[a-z0-9]+(?:-[a-z0-9]+)*$", RegexOptions.CultureInvariant)]
    private static partial Regex IdentifierPattern();

    [GeneratedRegex("^[0-9A-Fa-f]{64}$", RegexOptions.CultureInvariant)]
    private static partial Regex Sha256Pattern();
}
