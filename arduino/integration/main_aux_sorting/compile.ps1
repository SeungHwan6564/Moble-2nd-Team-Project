param(
    [string]$CliPath = '',
    [string]$BuildPath = ''
)
$ErrorActionPreference = 'Stop'
if (-not $CliPath) {
    $command = Get-Command arduino-cli -ErrorAction SilentlyContinue
    if ($command) { $CliPath = $command.Source }
    else {
        $candidate = Join-Path $env:LOCALAPPDATA 'Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'
        if (Test-Path -LiteralPath $candidate) { $CliPath = $candidate }
        else { throw 'Specify -CliPath for the existing arduino-cli executable. No installation is performed.' }
    }
}
if (-not $BuildPath) {
    $firmwareRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..'))
    $BuildPath = Join-Path $firmwareRoot 'build\mega'
}
# Arduino copies sketch .cpp files. Keep relative original-source includes valid.
# This reviewed helper uses a checkout path without spaces to avoid nested
# PowerShell -> CLI -> compiler quoting differences. It never moves the checkout.
if ($PSScriptRoot -match '\s') { throw 'Use a checkout path without spaces for this compile-only helper.' }
$includeFlag = '-I' + $PSScriptRoot.Replace('\', '/')
& $CliPath compile --fqbn arduino:avr:mega --build-property ('compiler.cpp.extra_flags=' + $includeFlag) --build-path $BuildPath $PSScriptRoot
if ($LASTEXITCODE -ne 0) { throw "Mega compile failed: $LASTEXITCODE" }
# Arduino compiles a copied .cpp in build/sketch. Its quoted relative includes
# can accidentally resolve against an older sibling tree before extra -I paths.
# Check actual compiler dependencies, rather than accepting a successful build.
$dependencyFile = Join-Path $BuildPath 'sketch\MainAuxController.cpp.d'
if (-not (Test-Path -LiteralPath $dependencyFile)) { throw 'Missing compiler dependency record; do not upload.' }
$dependencies = [IO.File]::ReadAllText($dependencyFile).Replace('\', '/').ToLowerInvariant()
foreach ($relativeSource in @(
    '..\..\bench\main_sorting_test\main_sorting_test.ino',
    '..\..\..\sorting\bench\aux_sensorless_main_bridge_D11\aux_sensorless_main_bridge_D11.ino',
    'ManualControl.inc',
    'EnvironmentMonitor.inc',
    'EstopInput.inc',
    'ContinuousRun.inc'
)) {
    $expectedSource = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot $relativeSource)).Replace('\', '/').ToLowerInvariant()
    if (-not $dependencies.Contains($expectedSource)) {
        throw "Wrong source tree compiled: $relativeSource. Use this firmware folder's build\mega path; do not upload this build."
    }
}
Write-Output 'SOURCE_TREE_VERIFIED: MAIN / AUX / ManualControl / EnvironmentMonitor / EstopInput / ContinuousRun'
# Deliberately no port selection, upload or device command.
