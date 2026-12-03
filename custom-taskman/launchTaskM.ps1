$project = Split-Path -Parent $PSScriptRoot
$collectorPath = Join-Path $project "build\Debug\myapp.exe"
$frontPath = Join-Path $PSScriptRoot "front.py"
$dataPath = Join-Path $project "system_info.bin"

$collector = $null
try {
    if (-not (Test-Path -LiteralPath $collectorPath)) {
        throw "C-Programm nicht gefunden: $collectorPath"
    }
    if (-not (Test-Path -LiteralPath $frontPath)) {
        throw "Python-Datei nicht gefunden: $frontPath"
    }

    $collector = Start-Process `
        -FilePath $collectorPath `
        -WorkingDirectory $project `
        -PassThru

    py $frontPath $dataPath
}
finally {
    if ($null -ne $collector -and -not $collector.HasExited) {
        Stop-Process -Id $collector.Id
    }
}