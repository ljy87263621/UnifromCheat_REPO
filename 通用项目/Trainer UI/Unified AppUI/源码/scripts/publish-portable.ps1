[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'

$scriptRoot = $PSScriptRoot
$sourceRoot = Split-Path -Path $scriptRoot -Parent
$projectRoot = Split-Path -Path $sourceRoot -Parent
$dotnet = 'D:\Develope\DotNet\dotnet.exe'
$version = '0.1.5'
$releaseName = "UnifiedTrainerHub-$version-win-x64"
$buildRoot = Join-Path $projectRoot '构建产物'
$publishDirectory = Join-Path $buildRoot (Join-Path 'publish' $releaseName)
$packageDirectory = Join-Path $buildRoot 'package'
$zipPath = Join-Path $packageDirectory "$releaseName.zip"
$solutionPath = Join-Path $sourceRoot 'UnifiedAppUI.sln'
$appProjectPath = Join-Path $sourceRoot 'src\UnifiedAppUI.App\UnifiedAppUI.App.csproj'
$dnoStandaloneSource = 'D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\Standalone版\构建产物\DiplomacyStandaloneTrainer.exe'
$dnoDllReleaseRoot = 'D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\构建产物\build\release-check-20260722\release\v0.3.3'
$heroSource = 'D:\Documents\Hero Academy Trainer\artifacts\release\v0.8.6\win-x64\HeroAcademyTrainer.exe'

if (-not (Test-Path -LiteralPath $dotnet -PathType Leaf)) {
    throw "Required .NET SDK was not found: $dotnet"
}

function Reset-ReleaseDirectory([string] $path) {
    $resolvedBuildRoot = [IO.Path]::GetFullPath($buildRoot).TrimEnd('\') + '\'
    $resolvedPath = [IO.Path]::GetFullPath($path)
    if (-not $resolvedPath.StartsWith($resolvedBuildRoot, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to clear a path outside the build root: $resolvedPath"
    }

    if (Test-Path -LiteralPath $resolvedPath) {
        Remove-Item -LiteralPath $resolvedPath -Recurse -Force
    }

    New-Item -ItemType Directory -Path $resolvedPath -Force | Out-Null
}

function Copy-RequiredFile([string] $source, [string] $destination) {
    if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
        throw "Required Trainer artifact was not found: $source"
    }

    New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force | Out-Null
    Copy-Item -LiteralPath $source -Destination $destination -Force
}

function Write-BuiltinManifest([string] $packageRoot, [string] $json) {
    New-Item -ItemType Directory -Path $packageRoot -Force | Out-Null
    $json | Set-Content -LiteralPath (Join-Path $packageRoot 'manifest.json') -Encoding utf8
}

function Add-BuiltinPackages([string] $packagesRoot) {
    $dnoDll = Join-Path $dnoDllReleaseRoot 'DiplomacyTrainer.dll'
    $dnoInjector = Join-Path $dnoDllReleaseRoot 'DiplomacyTrainer.exe'

    $dnoStandaloneRoot = Join-Path $packagesRoot 'diplomacy-is-not-an-option\standalone\0.1.0'
    Copy-RequiredFile $dnoStandaloneSource (Join-Path $dnoStandaloneRoot 'DiplomacyStandaloneTrainer.exe')
    Write-BuiltinManifest $dnoStandaloneRoot @'
{
  "schemaVersion": 1,
  "packageId": "dno-standalone",
  "packageVersion": "0.1.0",
  "description": {
    "zh-CN": "DNO 独立版修改器，连接运行中的游戏进程。",
    "en-US": "DNO standalone trainer for the running game process."
  },
  "game": {
    "id": "diplomacy-is-not-an-option",
    "name": { "zh-CN": "Diplomacy is Not an Option", "en-US": "Diplomacy is Not an Option" },
    "processNames": ["Diplomacy is Not an Option.exe"],
    "executableNames": ["Diplomacy is Not an Option.exe"]
  },
  "variant": { "type": "standalone", "label": { "zh-CN": "独立版", "en-US": "Standalone" } },
  "runtime": { "architecture": "x64", "requiresAdmin": true },
  "entryPoint": { "path": "DiplomacyStandaloneTrainer.exe", "arguments": [] },
  "launch": { "target": "trainer", "requiresProcesses": ["Diplomacy is Not an Option.exe"] },
  "deployment": { "strategy": "none", "files": [] },
  "assets": { "cover": null }
}
'@

    $dnoDllRoot = Join-Path $packagesRoot 'diplomacy-is-not-an-option\dll\0.3.3'
    Copy-RequiredFile $dnoInjector (Join-Path $dnoDllRoot 'DiplomacyTrainer.exe')
    Copy-RequiredFile $dnoDll (Join-Path $dnoDllRoot 'DiplomacyTrainer.dll')
    Write-BuiltinManifest $dnoDllRoot @'
{
  "schemaVersion": 1,
  "packageId": "dno-dll",
  "packageVersion": "0.3.3",
  "description": {
    "zh-CN": "DNO DLL 注入器。请先启动游戏，再启动注入器。",
    "en-US": "DNO DLL injector. Start the game before launching the injector."
  },
  "game": {
    "id": "diplomacy-is-not-an-option",
    "name": { "zh-CN": "Diplomacy is Not an Option", "en-US": "Diplomacy is Not an Option" },
    "processNames": ["Diplomacy is Not an Option.exe"],
    "executableNames": ["Diplomacy is Not an Option.exe"]
  },
  "variant": { "type": "dll", "label": { "zh-CN": "DLL 注入版", "en-US": "DLL injector" } },
  "runtime": { "architecture": "x64", "requiresAdmin": true },
  "entryPoint": { "path": "DiplomacyTrainer.exe", "arguments": [] },
  "launch": { "target": "trainer", "requiresProcesses": ["Diplomacy is Not an Option.exe"] },
  "deployment": { "strategy": "none", "files": [] },
  "assets": { "cover": null }
}
'@

    $heroRoot = Join-Path $packagesRoot 'hero-academy\standalone\0.8.6'
    Copy-RequiredFile $heroSource (Join-Path $heroRoot 'HeroAcademyTrainer.exe')
    Write-BuiltinManifest $heroRoot @'
{
  "schemaVersion": 1,
  "packageId": "hero-academy-save-editor",
  "packageVersion": "0.8.6",
  "description": {
    "zh-CN": "Hero Academy 离线存档修改器，不需要运行游戏。",
    "en-US": "Hero Academy offline save editor; the game does not need to be running."
  },
  "game": {
    "id": "hero-academy",
    "name": { "zh-CN": "Hero Academy", "en-US": "Hero Academy" },
    "processNames": ["HeroAcademy.exe"],
    "executableNames": ["HeroAcademy.exe"],
    "steamAppId": ""
  },
  "variant": { "type": "standalone", "label": { "zh-CN": "存档修改器", "en-US": "Save editor" } },
  "runtime": { "architecture": "x64", "requiresAdmin": false },
  "entryPoint": { "path": "HeroAcademyTrainer.exe", "arguments": [] },
  "launch": { "target": "trainer", "requiresProcesses": [] },
  "deployment": { "strategy": "none", "files": [] },
  "assets": { "cover": null }
}
'@
}

function Assert-RequiredTrainerArtifacts {
    $required = @(
        $dnoStandaloneSource,
        (Join-Path $dnoDllReleaseRoot 'DiplomacyTrainer.exe'),
        (Join-Path $dnoDllReleaseRoot 'DiplomacyTrainer.dll'),
        $heroSource
    )

    foreach ($artifact in $required) {
        if (-not (Test-Path -LiteralPath $artifact -PathType Leaf)) {
            throw "Required Trainer artifact was not found: $artifact"
        }
    }
}

& $dotnet test $solutionPath -c Release
if ($LASTEXITCODE -ne 0) {
    throw "Tests failed with exit code $LASTEXITCODE."
}

Assert-RequiredTrainerArtifacts
Reset-ReleaseDirectory $publishDirectory
New-Item -ItemType Directory -Path $packageDirectory -Force | Out-Null
if (Test-Path -LiteralPath $zipPath) {
    Remove-Item -LiteralPath $zipPath -Force
}

& $dotnet publish $appProjectPath -c Release -r win-x64 --self-contained true -o $publishDirectory
if ($LASTEXITCODE -ne 0) {
    throw "Publish failed with exit code $LASTEXITCODE."
}

New-Item -ItemType Directory -Path (Join-Path $publishDirectory 'Trainer\packages') -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $publishDirectory 'Trainer\state\logs') -Force | Out-Null
Add-BuiltinPackages (Join-Path $publishDirectory 'Trainer\packages')
@'
This release includes the DNO standalone trainer, DNO DLL injector, and Hero Academy save editor.
Additional ZIP packages can be imported through the Import package button.
'@ | Set-Content -LiteralPath (Join-Path $publishDirectory 'Trainer\packages\README.txt') -Encoding utf8
@'
Portable settings, library state, and future logs are stored here.
'@ | Set-Content -LiteralPath (Join-Path $publishDirectory 'Trainer\state\README.txt') -Encoding utf8
Copy-Item -LiteralPath (Join-Path $sourceRoot 'docs\V0.1.5-release.md') -Destination (Join-Path $publishDirectory 'README.md')
Copy-Item -LiteralPath (Join-Path $sourceRoot 'docs\manifest-schema.json') -Destination (Join-Path $publishDirectory 'manifest-schema.json')

Compress-Archive -LiteralPath $publishDirectory -DestinationPath $zipPath -CompressionLevel Optimal
$hash = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash
$hash | Set-Content -LiteralPath "$zipPath.sha256" -NoNewline -Encoding ascii

Write-Host "Portable release: $publishDirectory"
Write-Host "ZIP package: $zipPath"
Write-Host "SHA-256: $hash"
