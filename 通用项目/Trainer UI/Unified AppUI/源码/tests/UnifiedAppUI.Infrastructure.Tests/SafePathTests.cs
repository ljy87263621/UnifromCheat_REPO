using UnifiedAppUI.Infrastructure.Paths;

namespace UnifiedAppUI.Infrastructure.Tests;

public sealed class SafePathTests
{
    [Fact]
    public void ResolveWithin_ResolvesChildPath()
    {
        using var temporary = new TemporaryDirectory();

        var result = SafePath.ResolveWithin(temporary.Path, "files/plugin.dll");

        Assert.StartsWith(temporary.Path, result, StringComparison.OrdinalIgnoreCase);
    }

    [Theory]
    [InlineData("../escape.dll")]
    [InlineData("C:\\escape.dll")]
    public void ResolveWithin_RejectsEscapes(string path)
    {
        using var temporary = new TemporaryDirectory();

        Assert.Throws<InvalidDataException>(() => SafePath.ResolveWithin(temporary.Path, path));
    }
}
