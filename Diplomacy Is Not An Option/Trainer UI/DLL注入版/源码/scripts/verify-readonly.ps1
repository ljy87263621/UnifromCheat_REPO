param(
    [string]$BuildRoot = "",
    [switch]$KeepBuild
)

$ErrorActionPreference = "Stop"

$sourceRoot = Split-Path -Parent $PSScriptRoot
$repoRoot = Resolve-Path (Join-Path $sourceRoot "..\..\..\..")
$asciiSource = Join-Path $repoRoot "_cmake_dino_dll_src"
$asciiBuild = if ($BuildRoot) { $BuildRoot } else { Join-Path $repoRoot "_cmake_dino_dll_build" }
$targetProcessName = "Diplomacy is Not an Option"

function Write-JsonLine([hashtable]$Payload, [int]$ExitCode) {
    $Payload | ConvertTo-Json -Compress -Depth 8
    exit $ExitCode
}

try {
    if (Test-Path -LiteralPath $asciiSource) {
        Remove-Item -LiteralPath $asciiSource -Force
    }
    New-Item -ItemType Junction -Path $asciiSource -Target $sourceRoot | Out-Null

    cmake -S $asciiSource -B $asciiBuild -G "MinGW Makefiles" | Out-Host
    if ($LASTEXITCODE -ne 0) {
        Write-JsonLine @{ ok = $false; phase = "configure"; error = "cmake_configure_failed" } 2
    }

    cmake --build $asciiBuild --config Debug --parallel | Out-Host
    if ($LASTEXITCODE -ne 0) {
        Write-JsonLine @{ ok = $false; phase = "build"; error = "cmake_build_failed" } 2
    }

    $process = Get-Process | Where-Object { $_.ProcessName -eq $targetProcessName } | Select-Object -First 1
    if (-not $process) {
        Write-JsonLine @{
            ok = $false
            phase = "find_process"
            error = "process_not_found"
            processName = "$targetProcessName.exe"
            note = "Start the game, then rerun this script for Phase 5 read-only live verification."
        } 3
    }

    $injector = Join-Path $asciiBuild "native\DiplomacyTrainerInjector\DiplomacyTrainerInjector.exe"
    $dll = Join-Path $asciiBuild "native\DiplomacyTrainerDll\libDiplomacyTrainer.dll"
    $injectOutput = & $injector --pid $process.Id --dll $dll --timeout-ms 8000 --shutdown-after-health
    if ($LASTEXITCODE -ne 0) {
        Write-JsonLine @{
            ok = $false
            phase = "inject"
            error = "injector_failed"
            injectorOutput = $injectOutput
        } 4
    }

    $recordDir = Join-Path $sourceRoot "tests\integration\records"
    New-Item -ItemType Directory -Force -Path $recordDir | Out-Null
    $timestamp = Get-Date -Format "yyyyMMdd-HHmmss"
    $recordPath = Join-Path $recordDir "readonly-live-$timestamp.json"
    $record = @{
        ok = $true
        phase = "readonly_live"
        processId = $process.Id
        processName = $process.ProcessName
        injectorOutput = $injectOutput
        verifiedCommands = @("health", "shutdown")
        note = "This script performs no hook.set or resource.write commands."
    }
    $record | ConvertTo-Json -Depth 8 | Set-Content -Path $recordPath -Encoding UTF8
    Write-JsonLine ($record + @{ recordPath = $recordPath }) 0
}
finally {
    if (-not $KeepBuild) {
        if (Test-Path -LiteralPath $asciiBuild) {
            Remove-Item -LiteralPath $asciiBuild -Recurse -Force
        }
    }
    if (Test-Path -LiteralPath $asciiSource) {
        Remove-Item -LiteralPath $asciiSource -Force
    }
}
