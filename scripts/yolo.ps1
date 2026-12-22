param(
    [ValidateSet('build', 'check', 'compiledb', 'ports', 'upload', 'monitor')]
    [string]$Action = 'build',
    [ValidatePattern('^COM[1-9][0-9]*$')]
    [string]$Port
)

$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    if ($Action -eq 'check') {
        $python = Join-Path $HOME '.platformio\penv\Scripts\python.exe'
        if (-not (Test-Path -LiteralPath $python -PathType Leaf)) {
            $python = (Get-Command python.exe -CommandType Application).Source
        }
        & $python -B -X utf8 scripts/build_firmware.py
        exit $LASTEXITCODE
    }

    # PlatformIO for VS Code installs its own Python environment on Windows.
    $pio = Join-Path $HOME '.platformio\penv\Scripts\pio.exe'
    if (-not (Test-Path -LiteralPath $pio -PathType Leaf)) {
        $pio = (Get-Command pio.exe -CommandType Application).Source
    }
    switch ($Action) {
        'build'     { $options = @('run', '-e', 'yolo_uno') }
        'compiledb' { $options = @('run', '-e', 'yolo_uno', '-t', 'compiledb') }
        'ports'     { $options = @('device', 'list') }
        'upload'    {
            $options = @('run', '-e', 'yolo_uno', '-t', 'upload')
            if ($Port) { $options += @('--upload-port', $Port) }
        }
        'monitor'   {
            $options = @('device', 'monitor', '-e', 'yolo_uno', '--echo')
            if ($Port) { $options += @('--port', $Port) }
        }
    }
    & $pio @options
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
