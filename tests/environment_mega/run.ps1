param([switch]$Regression, [string]$OutputDirectory = '')
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$out = if ($OutputDirectory) { [IO.Path]::GetFullPath($OutputDirectory) } else { Join-Path $root 'build/verification/environment-20261023/mcu-host' }
New-Item -ItemType Directory -Force $out | Out-Null
$sources = @('tests/environment_mega/test.cpp', 'tests/environment_mega/avr_irq_test.cpp')
if ($Regression) { $sources += @('tests/estop_mega/test.cpp', 'tests/final_handoff/smoke.cpp', 'tests/final_handoff/label_side.cpp', 'tests/final_handoff/manual.cpp') }
$vcvars = 'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path -LiteralPath $vcvars)) { throw 'Existing Visual Studio C++ tools not found; no installation performed.' }
foreach ($source in $sources) {
    $name = [IO.Path]::GetFileNameWithoutExtension($source)
    if ($source -eq 'tests/environment_mega/test.cpp') { $name = 'environment' }
    if ($source -eq 'tests/estop_mega/test.cpp') { $name = 'estop' }
    $command = @"
@echo off
call "$vcvars" >nul
if errorlevel 1 exit /b 1
cd /d "$out"
cl /nologo /std:c++17 /EHsc /utf-8 /D_CRT_SECURE_NO_WARNINGS /I "$root\tests\bench\main_sorting\stubs" /Fe:$name.exe "$root\$source"
if errorlevel 1 exit /b 1
$name.exe
exit /b %errorlevel%
"@
    $script = Join-Path $out ($name + '.cmd')
    [IO.File]::WriteAllText($script, $command, [Text.UTF8Encoding]::new($false))
    & cmd.exe /d /c $script 2>&1 | Tee-Object -FilePath (Join-Path $out ($name + '.log'))
    if ($LASTEXITCODE) { throw "Host MCU check failed: $source" }
}
