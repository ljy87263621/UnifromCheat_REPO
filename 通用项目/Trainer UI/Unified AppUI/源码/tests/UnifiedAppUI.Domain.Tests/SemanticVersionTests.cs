using UnifiedAppUI.Domain.Models;

namespace UnifiedAppUI.Domain.Tests;

public sealed class SemanticVersionTests
{
    [Theory]
    [InlineData("0.1.0", 0, 1, 0, null)]
    [InlineData("10.20.30-beta.2", 10, 20, 30, "beta.2")]
    public void TryParse_AcceptsSupportedVersions(string text, int major, int minor, int patch, string? preRelease)
    {
        Assert.True(SemanticVersion.TryParse(text, out var version));
        Assert.Equal(new SemanticVersion(major, minor, patch, preRelease), version);
    }

    [Theory]
    [InlineData("")]
    [InlineData("1.0")]
    [InlineData("01.0.0")]
    [InlineData("v1.0.0")]
    public void TryParse_RejectsInvalidVersions(string text)
    {
        Assert.False(SemanticVersion.TryParse(text, out _));
    }

    [Fact]
    public void CompareTo_PutsStableAbovePreRelease()
    {
        Assert.True(new SemanticVersion(1, 0, 0).CompareTo(new SemanticVersion(1, 0, 0, "rc.1")) > 0);
        Assert.True(new SemanticVersion(1, 1, 0).CompareTo(new SemanticVersion(1, 0, 99)) > 0);
    }
}
