using System.Text.Json.Serialization;

namespace UnifiedAppUI.Domain.Manifests;

public enum TrainerVariantType
{
    [JsonStringEnumMemberName("standalone")]
    Standalone,

    [JsonStringEnumMemberName("dll")]
    Dll,

    [JsonStringEnumMemberName("bepinex")]
    BepInEx,
}

public enum LaunchTarget
{
    [JsonStringEnumMemberName("trainer")]
    Trainer,

    [JsonStringEnumMemberName("game")]
    Game,
}

public enum DeploymentStrategy
{
    [JsonStringEnumMemberName("none")]
    None,

    [JsonStringEnumMemberName("bepinex")]
    BepInEx,
}

public enum RuntimeArchitecture
{
    [JsonStringEnumMemberName("x64")]
    X64,
}
