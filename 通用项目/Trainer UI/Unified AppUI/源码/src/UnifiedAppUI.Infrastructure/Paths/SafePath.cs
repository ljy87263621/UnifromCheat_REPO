namespace UnifiedAppUI.Infrastructure.Paths;

public static class SafePath
{
    public static string ResolveWithin(string root, string relativePath)
    {
        if (string.IsNullOrWhiteSpace(relativePath))
        {
            throw new InvalidDataException("Relative path is empty.");
        }

        if (Path.IsPathRooted(relativePath))
        {
            throw new InvalidDataException("Absolute paths are not allowed.");
        }

        var fullRoot = Path.GetFullPath(root).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar) + Path.DirectorySeparatorChar;
        var candidate = Path.GetFullPath(Path.Combine(fullRoot, relativePath));
        if (!candidate.StartsWith(fullRoot, StringComparison.OrdinalIgnoreCase))
        {
            throw new InvalidDataException("Path escapes the authorized root.");
        }

        return candidate;
    }
}
