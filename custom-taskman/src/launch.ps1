$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $projectRoot 'build'
$exePath = Join-Path $buildDir 'Debug\myapp.exe'
$pythonScript = Join-Path $PSScriptRoot 'front.py'
$dataFile = Join-Path $projectRoot 'system_info.bin'

$cmake = Get-Command cmake -ErrorAction Stop
$python = Get-Command python -ErrorAction Stop

Push-Location $projectRoot
$nativeProcess = $null

try {
    & $cmake.Source --build $buildDir --config Debug
    if ($LASTEXITCODE -ne 0) {
        throw "CMake build failed with exit code $LASTEXITCODE."
    }

    Remove-Item $dataFile -Force -ErrorAction SilentlyContinue
    $nativeProcess = Start-Process `
        -FilePath $exePath `
        -WorkingDirectory $projectRoot `
        -PassThru `
        -NoNewWindow

    $timer = [System.Diagnostics.Stopwatch]::StartNew()
    while (-not (Test-Path $dataFile)) {
        if ($nativeProcess.HasExited) {
            throw "The C program exited before creating system_info.bin (exit code $($nativeProcess.ExitCode))."
        }
        if ($timer.Elapsed.TotalSeconds -ge 10) {
            throw 'Timed out waiting for the C program to create system_info.bin.'
        }
        Start-Sleep -Milliseconds 100
    }

    & $python.Source $pythonScript
    if ($LASTEXITCODE -ne 0) {
        throw "Python reader exited with code $LASTEXITCODE."
    }
}
finally {
    if ($null -ne $nativeProcess) {
        if (-not $nativeProcess.HasExited) {
            Stop-Process -Id $nativeProcess.Id
        }
        $nativeProcess.Dispose()
    }
    Pop-Location
}
