param(
    [string]$OutputRoot = "",
    [string]$BuildRoot = "",
    [string]$LogRoot = "",
    [string]$GameManagedDir = "D:\Apps\Steam\steamapps\common\Diplomacy is Not an Option\Diplomacy is Not an Option_Data\Managed",
    [string]$ReleaseVersion = "0.3.4",
    [string]$PythonPath = "python",
    [int]$BuildParallelism = 1,
    [switch]$SkipTests,
    [switch]$KeepBuild
)

$ErrorActionPreference = "Stop"

$sourceRoot = Split-Path -Parent $PSScriptRoot
$dllProjectRoot = Resolve-Path (Join-Path $sourceRoot "..")
$repoRoot = Resolve-Path (Join-Path $sourceRoot "..\..\..\..")
$artifactRoot = if ($OutputRoot) { $OutputRoot } else { Join-Path $dllProjectRoot "构建产物" }
$artifactRoot = [System.IO.Path]::GetFullPath($artifactRoot)
$artifactRootBase = [System.IO.Path]::GetFullPath((Join-Path $sourceRoot "..\构建产物"))
$logsRoot = if ($LogRoot) { $LogRoot } else { Join-Path $artifactRoot "logs" }
$logsRoot = [System.IO.Path]::GetFullPath($logsRoot)
$reportsRoot = Join-Path $artifactRoot "reports"
$coverageRoot = Join-Path $artifactRoot "coverage"
$manifestRoot = Join-Path $artifactRoot "manifest"
$managedRoot = Join-Path $artifactRoot "managed"
$managedBridgeOutput = Join-Path $managedRoot "DiplomacyTrainerManagedBridge"
$managedBridgeRuntimeV5Name = "DiplomacyTrainerManagedBridgeRuntimeV5.dll"
$versionTag = if ($ReleaseVersion.StartsWith("v")) { $ReleaseVersion } else { "v$ReleaseVersion" }
$releaseBaseRoot = Join-Path $artifactRoot "release"
$releaseRoot = Join-Path $releaseBaseRoot $versionTag
$packageRoot = $releaseRoot
$devRoot = Join-Path $artifactRoot "dev\$versionTag"
$devManifestRoot = Join-Path $devRoot "manifest"
$devVerificationRoot = Join-Path $devRoot "verification"
$asciiSource = Join-Path $repoRoot "_cmake_dino_dll_release_src"
$asciiBuild = if ($BuildRoot) { $BuildRoot } else { Join-Path $repoRoot "_cmake_dino_dll_release_build" }
$asciiBuild = [System.IO.Path]::GetFullPath($asciiBuild)
$embeddedBridgeSource = Join-Path $asciiBuild "generated\embedded_bridge_payload.cpp"
$managedBridgeProject = Join-Path $sourceRoot "managed\DiplomacyTrainerManagedBridge\DiplomacyTrainerManagedBridge.csproj"
$releaseSizeLimitBytes = 50MB

function Assert-UnderPath([string]$Path, [string]$Root) {
    $full = [System.IO.Path]::GetFullPath($Path)
    $rootFull = [System.IO.Path]::GetFullPath($Root)
    if (-not $full.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to modify path outside expected root: $full"
    }
}

function Reset-Directory([string]$Path, [string]$AllowedRoot) {
    Assert-UnderPath $Path $AllowedRoot
    if (Test-Path -LiteralPath $Path) {
        Remove-Item -LiteralPath $Path -Recurse -Force
    }
    New-Item -ItemType Directory -Force -Path $Path | Out-Null
}

function New-Directory([string]$Path, [string]$AllowedRoot) {
    Assert-UnderPath $Path $AllowedRoot
    New-Item -ItemType Directory -Force -Path $Path | Out-Null
}

function Remove-WorkspacePath([string]$Path) {
    if (Test-Path -LiteralPath $Path) {
        Assert-UnderPath $Path $repoRoot
        Remove-Item -LiteralPath $Path -Recurse -Force
    }
}

function Invoke-NativeProcess([string]$Name, [string]$FilePath, [string]$ArgumentList, [string]$WorkingDirectory) {
    New-Directory $logsRoot $artifactRoot
    $stdout = New-TemporaryFile
    $stderr = New-TemporaryFile
    $logPath = Join-Path $logsRoot "$Name.log"
    try {
        $process = Start-Process -FilePath $FilePath -ArgumentList $ArgumentList -WorkingDirectory $WorkingDirectory -Wait -PassThru -NoNewWindow -RedirectStandardOutput $stdout.FullName -RedirectStandardError $stderr.FullName
        $output = @()
        $output += Get-Content -LiteralPath $stdout.FullName -ErrorAction SilentlyContinue
        $output += Get-Content -LiteralPath $stderr.FullName -ErrorAction SilentlyContinue
        $output | Set-Content -Path $logPath -Encoding UTF8
        [pscustomobject]@{
            Name = $Name
            ExitCode = $process.ExitCode
            LogPath = $logPath
            Output = $output
        }
    }
    finally {
        Remove-Item -LiteralPath $stdout.FullName, $stderr.FullName -Force -ErrorAction SilentlyContinue
    }
}

function Copy-RequiredFile([string]$Source, [string]$Destination) {
    if (-not (Test-Path -LiteralPath $Source)) {
        throw "Required file missing: $Source"
    }
    Copy-Item -LiteralPath $Source -Destination $Destination -Force
}

function Get-FirstExistingPath([string[]]$Paths) {
    foreach ($path in $Paths) {
        if (Test-Path -LiteralPath $path) {
            return $path
        }
    }
    return $null
}

function FileArtifact([string]$Path, [string]$Name) {
    $item = Get-Item -LiteralPath $Path
    $hash = Get-FileHash -Algorithm SHA256 -LiteralPath $Path
    [ordered]@{
        name = $Name
        path = $Path
        bytes = $item.Length
        sha256 = $hash.Hash
    }
}

function Write-EmbeddedBridgeSource([string]$BridgePath, [string]$OutputPath) {
    if (-not (Test-Path -LiteralPath $BridgePath)) {
        throw "Required managed bridge missing before embedding: $BridgePath"
    }
    $bytes = [System.IO.File]::ReadAllBytes($BridgePath)
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $BridgePath).Hash.ToLowerInvariant()
    $outputDir = Split-Path -Parent $OutputPath
    New-Item -ItemType Directory -Force -Path $outputDir | Out-Null

    $lines = New-Object System.Collections.Generic.List[string]
    $lines.Add('#include "diplomacy/embedded_bridge.h"')
    $lines.Add('')
    $lines.Add('namespace diplomacy {')
    $lines.Add('namespace {')
    $lines.Add('alignas(8) constexpr unsigned char kEmbeddedManagedBridge[] = {')
    for ($index = 0; $index -lt $bytes.Length; $index += 16) {
        $slice = $bytes[$index..([Math]::Min($index + 15, $bytes.Length - 1))]
        $hex = ($slice | ForEach-Object { "0x{0:X2}" -f $_ }) -join ', '
        $lines.Add("    $hex,")
    }
    $lines.Add('};')
    $lines.Add('}  // namespace')
    $lines.Add('')
    $lines.Add('const unsigned char* EmbeddedManagedBridgeData() {')
    $lines.Add('    return kEmbeddedManagedBridge;')
    $lines.Add('}')
    $lines.Add('')
    $lines.Add('std::size_t EmbeddedManagedBridgeSize() {')
    $lines.Add('    return sizeof(kEmbeddedManagedBridge);')
    $lines.Add('}')
    $lines.Add('')
    $lines.Add('const char* EmbeddedManagedBridgeSha256() {')
    $lines.Add("    return `"$hash`";")
    $lines.Add('}')
    $lines.Add('')
    $lines.Add('}  // namespace diplomacy')
    $lines | Set-Content -Path $OutputPath -Encoding UTF8
    [pscustomobject]@{
        Name = "embedded-bridge-source"
        ExitCode = 0
        LogPath = $OutputPath
        Output = @("embedded $BridgePath", "sha256 $hash", "bytes $($bytes.Length)")
    }
}

Assert-UnderPath $artifactRoot $artifactRootBase
New-Directory $artifactRoot $artifactRootBase
Reset-Directory $logsRoot $artifactRoot
Reset-Directory $reportsRoot $artifactRoot
Reset-Directory $coverageRoot $artifactRoot
Reset-Directory $manifestRoot $artifactRoot
Reset-Directory $managedRoot $artifactRoot
New-Directory $releaseBaseRoot $artifactRoot
Reset-Directory $releaseRoot $artifactRoot
Reset-Directory $devRoot $artifactRoot
New-Directory $devManifestRoot $artifactRoot
New-Directory $devVerificationRoot $artifactRoot

$steps = @()

try {
    Remove-WorkspacePath $asciiSource
    if (-not $KeepBuild) {
        Remove-WorkspacePath $asciiBuild
    }
    New-Item -ItemType Junction -Path $asciiSource -Target $sourceRoot | Out-Null

    $export = Invoke-NativeProcess "manifest-export" $PythonPath "`"$sourceRoot\tools\export_feature_manifest.py`"" $repoRoot
    $steps += $export
    if ($export.ExitCode -ne 0) {
        throw "manifest export failed; see $($export.LogPath)"
    }

    $managedBridge = Invoke-NativeProcess "managed-bridge-build" "dotnet" "build `"$managedBridgeProject`" -c Release -p:GameManagedDir=`"$GameManagedDir`" -o `"$managedBridgeOutput`" --nologo -nr:false --disable-build-servers" $repoRoot
    $steps += $managedBridge
    if ($managedBridge.ExitCode -ne 0) {
        throw "managed bridge build failed; see $($managedBridge.LogPath)"
    }

    $bridgeSource = Join-Path $managedBridgeOutput $managedBridgeRuntimeV5Name
    if (-not (Test-Path -LiteralPath $bridgeSource)) {
        throw "$managedBridgeRuntimeV5Name was not produced by the managed bridge build"
    }
    $embedded = Write-EmbeddedBridgeSource $bridgeSource $embeddedBridgeSource
    $steps += $embedded

    $configure = Invoke-NativeProcess "cmake-configure-release" "cmake" "-S `"$asciiSource`" -B `"$asciiBuild`" -G `"MinGW Makefiles`" -D CMAKE_BUILD_TYPE=Release -D DIPLOMACY_EMBEDDED_BRIDGE_SOURCE=`"$embeddedBridgeSource`"" $repoRoot
    $steps += $configure
    if ($configure.ExitCode -ne 0) {
        throw "cmake configure failed; see $($configure.LogPath)"
    }

    $releaseTargets = @(
        "DiplomacyTrainerDll",
        "DiplomacyTrainerInjector",
        "DiplomacyTrainerFeatureParamTests",
        "DiplomacyTrainerHotkeyTests",
        "DiplomacyTrainerResourceStateTests",
        "DiplomacyTrainerResolverTests",
        "DiplomacyTrainerHookTests",
        "DiplomacyTrainerSponsorProductPolicyTests"
    )
    $targetArgs = ($releaseTargets | ForEach-Object { "--target `"$_`"" }) -join " "
    $build = Invoke-NativeProcess "cmake-build-release" "cmake" "--build `"$asciiBuild`" --config Release $targetArgs --parallel $BuildParallelism" $repoRoot
    $steps += $build
    if ($build.ExitCode -ne 0) {
        throw "cmake build failed; see $($build.LogPath)"
    }

    $ctest = $null
    if (-not $SkipTests) {
        $ctest = Invoke-NativeProcess "ctest-release" "ctest" "--test-dir `"$asciiBuild`" -R `"diplomacy_(feature_param|hotkey|resource_state|resolver|hook|sponsor_product_policy)_tests`" --output-on-failure" $repoRoot
        $steps += $ctest
        if ($ctest.ExitCode -ne 0) {
            throw "release CTest failed; see $($ctest.LogPath)"
        }
    }

    $coverageRun = Invoke-NativeProcess "python-coverage-run" $PythonPath "-m coverage run --branch --data-file `"$coverageRoot\.coverage`" --source `"$sourceRoot\tools`" -m unittest discover -s `"$sourceRoot\tests`" -p `"test_*.py`"" $repoRoot
    $steps += $coverageRun
    if ($coverageRun.ExitCode -ne 0) {
        throw "python coverage run failed; see $($coverageRun.LogPath)"
    }

    $coverageReport = Invoke-NativeProcess "python-coverage-report" $PythonPath "-m coverage report --data-file `"$coverageRoot\.coverage`" -m" $repoRoot
    $steps += $coverageReport
    if ($coverageReport.ExitCode -ne 0) {
        throw "python coverage report failed; see $($coverageReport.LogPath)"
    }
    $coverageReport.Output | Set-Content -Path (Join-Path $coverageRoot "python-coverage.txt") -Encoding UTF8

    $coverageJson = Invoke-NativeProcess "python-coverage-json" $PythonPath "-m coverage json --data-file `"$coverageRoot\.coverage`" -o `"$coverageRoot\python-coverage.json`"" $repoRoot
    $steps += $coverageJson
    if ($coverageJson.ExitCode -ne 0) {
        throw "python coverage json failed; see $($coverageJson.LogPath)"
    }

    $coverageHtml = Invoke-NativeProcess "python-coverage-html" $PythonPath "-m coverage html --data-file `"$coverageRoot\.coverage`" -d `"$coverageRoot\html`"" $repoRoot
    $steps += $coverageHtml
    if ($coverageHtml.ExitCode -ne 0) {
        throw "python coverage html failed; see $($coverageHtml.LogPath)"
    }

    $dllSource = Get-FirstExistingPath @(
        (Join-Path $asciiBuild "native\DiplomacyTrainerDll\DiplomacyTrainer.dll"),
        (Join-Path $asciiBuild "native\DiplomacyTrainerDll\libDiplomacyTrainer.dll")
    )
    if (-not $dllSource) {
        throw "DiplomacyTrainer DLL was not produced by the Release build"
    }
    $injectorSource = Join-Path $asciiBuild "native\DiplomacyTrainerInjector\DiplomacyTrainerInjector.exe"
    if (-not (Test-Path -LiteralPath $injectorSource)) {
        throw "DiplomacyTrainerInjector.exe was not produced by the Release build"
    }
    $packageDll = Join-Path $packageRoot "DiplomacyTrainer.dll"
    $packageLauncher = Join-Path $packageRoot "DiplomacyTrainer.exe"
    Copy-RequiredFile $dllSource $packageDll
    Copy-RequiredFile $injectorSource $packageLauncher

    $manifestFiles = @(
        @{ Source = Join-Path $sourceRoot "ipc\feature_manifest.json"; Name = "feature_manifest.json" },
        @{ Source = Join-Path $sourceRoot "ipc\protocol.schema.json"; Name = "protocol.schema.json" },
        @{ Source = Join-Path $sourceRoot "README.md"; Name = "README.md" },
        @{ Source = Join-Path $sourceRoot "USAGE.md"; Name = "USAGE.md" }
    )
    foreach ($file in $manifestFiles) {
        Copy-RequiredFile $file.Source (Join-Path $manifestRoot $file.Name)
        Copy-RequiredFile $file.Source (Join-Path $devManifestRoot $file.Name)
    }
    Copy-RequiredFile (Join-Path $sourceRoot "tests\integration\verification_matrix.md") (Join-Path $reportsRoot "verification_matrix.md")
    Copy-RequiredFile (Join-Path $sourceRoot "tests\integration\verification_matrix.md") (Join-Path $devVerificationRoot "verification_matrix.md")

    $releaseReadme = @"
# DiplomacyTrainer DLL Release

Start the game first, then double-click `DiplomacyTrainer.exe` from this directory for one-click injection. The launcher auto-selects `DiplomacyTrainer.dll`; the native DLL extracts embedded `DiplomacyTrainerManagedBridgeRuntimeV5.dll` to the LocalAppData runtime cache for authoritative ECS Coin/Soul reads and writes plus managed sandbox feature toggles.

Package version: $versionTag

If multiple game processes are present, call the same EXE with a target PID:

````powershell
.\DiplomacyTrainer.exe --pid 13028
````

Run a safe inject/health/shutdown smoke test:

````powershell
.\DiplomacyTrainer.exe --pid 13028 --shutdown-after-health
````

Use F10 to toggle the overlay after injection.

The DLL runtime exposes `\\.\pipe\DiplomacyTrainerDll.<pid>` after injection. Full manifest, docs, and verification files are in the sibling build artifact dev/report folders, not in this minimal user package.
"@
    $releaseReadme | Set-Content -Path (Join-Path $devRoot "README_RELEASE.md") -Encoding UTF8

    $recordDir = Join-Path $sourceRoot "tests\integration\records"
    if (Test-Path -LiteralPath $recordDir) {
        $recordsOut = Join-Path $devVerificationRoot "records"
        New-Directory $recordsOut $artifactRoot
        Get-ChildItem -LiteralPath $recordDir -Filter "*.json" -File | Copy-Item -Destination $recordsOut -Force
    }

    $artifacts = @(
        (FileArtifact $packageDll "DiplomacyTrainer.dll"),
        (FileArtifact $packageLauncher "DiplomacyTrainer.exe"),
        (FileArtifact $bridgeSource $managedBridgeRuntimeV5Name),
        (FileArtifact (Join-Path $manifestRoot "feature_manifest.json") "feature_manifest.json"),
        (FileArtifact (Join-Path $manifestRoot "protocol.schema.json") "protocol.schema.json"),
        (FileArtifact (Join-Path $manifestRoot "README.md") "README.md")
    )
    $stepRecords = @(
        $steps | ForEach-Object {
            [ordered]@{
                name = $_.Name
                exitCode = $_.ExitCode
                logPath = $_.LogPath
            }
        }
    )
    $verification = [ordered]@{
        ok = $true
        phase = "release_candidate"
        configuration = "Release"
        releaseVersion = $ReleaseVersion
        versionTag = $versionTag
        generatedAt = (Get-Date).ToString("o")
        sourceRoot = $sourceRoot
        artifactRoot = $artifactRoot
        packageRoot = $packageRoot
        devRoot = $devRoot
        logsRoot = $logsRoot
        coverageRoot = $coverageRoot
        managedRoot = $managedRoot
        manifestRoot = $manifestRoot
        ctest = [ordered]@{
            skipped = [bool]$SkipTests
            ok = $(if ($ctest) { $ctest.ExitCode -eq 0 } else { $true })
            logPath = $(if ($ctest) { $ctest.LogPath } else { $null })
        }
        pythonCoverage = [ordered]@{
            ok = $true
            text = Join-Path $coverageRoot "python-coverage.txt"
            json = Join-Path $coverageRoot "python-coverage.json"
            html = Join-Path $coverageRoot "html\index.html"
        }
        artifacts = $artifacts
        steps = $stepRecords
        notes = @(
            "Release artifacts are copied only under DLL注入版\\构建产物.",
            "Third-party game binaries are not bundled as fixtures.",
            "Release CTest intentionally runs only low-risk native tests and skips runtime/dll-load smoke executables in AV-sensitive environments.",
            "The user package contains only DiplomacyTrainer.exe and DiplomacyTrainer.dll.",
            "DiplomacyTrainerManagedBridgeRuntimeV5.dll is embedded in the native DLL and extracted to LocalAppData at runtime.",
            "Manifest, schema, docs, verification records, and coverage stay in dev/report artifact folders."
        )
    }
    $verificationJson = Join-Path $reportsRoot "release-verification.json"
    $verification | ConvertTo-Json -Depth 8 | Set-Content -Path $verificationJson -Encoding UTF8
    Copy-RequiredFile $verificationJson (Join-Path $devVerificationRoot "release-verification.json")

    $verificationMd = Join-Path $reportsRoot "release-verification.md"
    @(
        "# Release Verification",
        "",
        "- Status: pass",
        "- Configuration: Release",
        "- Package: $packageRoot",
        "- Dev artifacts: $devRoot",
        "- Logs: $logsRoot",
        "- Coverage: $coverageRoot",
        "- Verification JSON: $verificationJson",
        "",
        "## Artifacts",
        "",
        ($artifacts | ForEach-Object { "- $($_.name): $($_.bytes) bytes, SHA256 $($_.sha256)" })
    ) | Set-Content -Path $verificationMd -Encoding UTF8
    Copy-RequiredFile $verificationMd (Join-Path $devVerificationRoot "release-verification.md")

    $packageSize = (Get-ChildItem -LiteralPath $packageRoot -File | Measure-Object Length -Sum).Sum
    if ($packageSize -gt $releaseSizeLimitBytes) {
        throw "Minimal release package exceeds 50MB: $packageSize bytes"
    }

    $zipPath = Join-Path $releaseBaseRoot "DiplomacyTrainerDll-$versionTag.zip"
    if (Test-Path -LiteralPath $zipPath) {
        Remove-Item -LiteralPath $zipPath -Force
    }
    Get-ChildItem -LiteralPath $packageRoot | Compress-Archive -DestinationPath $zipPath -Force

    [ordered]@{
        ok = $true
        packageRoot = $packageRoot
        devRoot = $devRoot
        zipPath = $zipPath
        verificationReport = $verificationJson
        coverageReport = Join-Path $coverageRoot "python-coverage.txt"
        logsRoot = $logsRoot
    } | ConvertTo-Json -Depth 4
}
finally {
    if (-not $KeepBuild) {
        Remove-WorkspacePath $asciiBuild
    }
    Remove-WorkspacePath $asciiSource
}
