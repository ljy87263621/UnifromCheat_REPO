$ErrorActionPreference = 'Stop'

$DemoRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$TrainerUiRoot = Split-Path -Parent $DemoRoot
$StandaloneRoot = Join-Path $TrainerUiRoot 'Standalone版\源码'
$Python = 'D:\Environment\Python\Python313\python.exe'
$FrontendUrl = 'http://127.0.0.1:5173'
$BridgeUrl = 'http://127.0.0.1:8765'

function Test-Url {
    param([string]$Url)
    try {
        $response = Invoke-WebRequest -UseBasicParsing -Uri $Url -TimeoutSec 2
        return $response.StatusCode -ge 200 -and $response.StatusCode -lt 500
    }
    catch {
        return $false
    }
}

function Start-HiddenProcess {
    param(
        [string]$FilePath,
        [string[]]$ArgumentList,
        [string]$WorkingDirectory
    )
    Start-Process -FilePath $FilePath -ArgumentList $ArgumentList -WorkingDirectory $WorkingDirectory -WindowStyle Hidden | Out-Null
}

if (-not (Test-Path -LiteralPath $Python)) {
    throw "Python not found: $Python"
}

if (-not (Test-Path -LiteralPath (Join-Path $DemoRoot 'node_modules'))) {
    Write-Host 'Installing frontend dependencies...'
    Push-Location $DemoRoot
    try {
        npm install
    }
    finally {
        Pop-Location
    }
}

if (Test-Url "$BridgeUrl/health") {
    Write-Host "Bridge already online: $BridgeUrl"
}
else {
    Write-Host "Starting Python bridge: $BridgeUrl"
    Start-HiddenProcess -FilePath $Python -ArgumentList @('.\run_bridge.py', '--port', '8765') -WorkingDirectory $StandaloneRoot
}

if (Test-Url $FrontendUrl) {
    Write-Host "Frontend already online: $FrontendUrl"
}
else {
    Write-Host "Starting frontend dev server: $FrontendUrl"
    Start-HiddenProcess -FilePath 'npm.cmd' -ArgumentList @('run', 'dev', '--', '--port', '5173') -WorkingDirectory $DemoRoot
}

for ($i = 0; $i -lt 20; $i++) {
    if ((Test-Url "$BridgeUrl/health") -and (Test-Url $FrontendUrl)) {
        Write-Host "Demo ready: $FrontendUrl"
        Start-Process $FrontendUrl | Out-Null
        exit 0
    }
    Start-Sleep -Milliseconds 500
}

Write-Host "Frontend: $FrontendUrl"
Write-Host "Bridge: $BridgeUrl"
throw 'Demo services did not become ready in time.'
