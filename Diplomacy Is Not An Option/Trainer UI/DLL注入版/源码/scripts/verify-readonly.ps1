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

function Invoke-NativeProcess([string]$FilePath, [string]$ArgumentList) {
    $stdout = New-TemporaryFile
    $stderr = New-TemporaryFile
    try {
        $process = Start-Process -FilePath $FilePath -ArgumentList $ArgumentList -WorkingDirectory $repoRoot -Wait -PassThru -NoNewWindow -RedirectStandardOutput $stdout.FullName -RedirectStandardError $stderr.FullName
        $output = @()
        $output += Get-Content -LiteralPath $stdout.FullName -ErrorAction SilentlyContinue
        $output += Get-Content -LiteralPath $stderr.FullName -ErrorAction SilentlyContinue
        [pscustomobject]@{ ExitCode = $process.ExitCode; Output = $output }
    }
    finally {
        Remove-Item -LiteralPath $stdout.FullName, $stderr.FullName -Force -ErrorAction SilentlyContinue
    }
}

try {
    if (-not $KeepBuild) {
        if (Test-Path -LiteralPath $asciiBuild) {
            Remove-Item -LiteralPath $asciiBuild -Recurse -Force
        }
    }
    if (Test-Path -LiteralPath $asciiSource) {
        Remove-Item -LiteralPath $asciiSource -Force
    }
    New-Item -ItemType Junction -Path $asciiSource -Target $sourceRoot | Out-Null

    $configure = Invoke-NativeProcess "cmake" "-S `"$asciiSource`" -B `"$asciiBuild`" -G `"MinGW Makefiles`""
    $configure.Output | Out-Host
    if ($configure.ExitCode -ne 0) {
        Write-JsonLine @{ ok = $false; phase = "configure"; error = "cmake_configure_failed"; exitCode = $configure.ExitCode; output = ($configure.Output -join "`n") } 2
    }

    $build = Invoke-NativeProcess "cmake" "--build `"$asciiBuild`" --config Debug --parallel"
    $build.Output | Out-Host
    if ($build.ExitCode -ne 0) {
        Write-JsonLine @{ ok = $false; phase = "build"; error = "cmake_build_failed"; exitCode = $build.ExitCode; output = ($build.Output -join "`n") } 2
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
    $injectOutput = (& $injector --pid $process.Id --dll $dll --timeout-ms 8000 --verify-readonly) -join "`n"
    $injectExitCode = $LASTEXITCODE
    try {
        $injectResult = $injectOutput | ConvertFrom-Json
    }
    catch {
        Write-JsonLine @{
            ok = $false
            phase = "inject"
            error = "injector_output_parse_failed"
            injectorOutput = $injectOutput
        } 4
    }
    if ($injectExitCode -ne 0 -or -not $injectResult.ok) {
        Write-JsonLine @{
            ok = $false
            phase = "readonly_live"
            error = "readonly_verification_failed"
            injectorOutput = $injectResult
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
        pipe = $injectResult.pipe
        injectorOutput = $injectResult
        verifiedCommands = $injectResult.verifiedCommands
        requiredResolved = $injectResult.requiredResolved
        checks = $injectResult.checks
        responses = $injectResult.responses
        note = "No hook or resource write IPC commands were sent."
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
