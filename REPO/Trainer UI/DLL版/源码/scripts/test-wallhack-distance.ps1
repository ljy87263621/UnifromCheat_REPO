$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$projectRoot = Split-Path -Parent $root
$source = Join-Path $root 'WallHack\WallHackDistanceRules.cs'
$work = Join-Path $projectRoot '构建产物\tests'
$exe = Join-Path $work 'WallHackDistanceRulesTests.exe'
$testSource = Join-Path $work 'WallHackDistanceRulesTests.cs'

New-Item -ItemType Directory -Force -Path $work | Out-Null

@'
using System;
using UnifromCheat_REPO.WallHack;

public static class WallHackDistanceRulesTests
{
    public static int Main()
    {
        AssertTrue(WallHackDistanceRules.ShouldShow(25f, 5f), "same distance is visible");
        AssertTrue(WallHackDistanceRules.ShouldShow(24.99f, 5f), "nearer object is visible");
        AssertFalse(WallHackDistanceRules.ShouldShow(25.01f, 5f), "farther object is hidden");
        AssertTrue(WallHackDistanceRules.ShouldShow(100000f, 0f), "zero max distance means unlimited");
        AssertTrue(WallHackDistanceRules.ShouldShow(100000f, -1f), "negative max distance means unlimited");
        return 0;
    }

    private static void AssertTrue(bool condition, string message)
    {
        if (!condition)
            throw new Exception(message);
    }

    private static void AssertFalse(bool condition, string message)
    {
        if (condition)
            throw new Exception(message);
    }
}
'@ | Set-Content -LiteralPath $testSource -Encoding UTF8

$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
& $csc /nologo /target:exe /out:$exe $source $testSource
& $exe
