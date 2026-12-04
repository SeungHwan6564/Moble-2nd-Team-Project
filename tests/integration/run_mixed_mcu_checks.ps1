param([string]$FirmwareRoot='')
$ErrorActionPreference='Stop'
$repoRoot=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$firmware=if($FirmwareRoot){[IO.Path]::GetFullPath($FirmwareRoot)}else{$repoRoot}
$controller=Join-Path $firmware 'arduino/integration/main_aux_sorting/MainAuxController.cpp'
if((Get-Content -Raw $controller) -notmatch 'v0\.[34].*LABEL_SIDE_REQUIRED'){throw 'Current LABEL_SIDE_REQUIRED firmware reference required'}
$fixture=Join-Path $firmware 'tests/integration/main_aux_sorting/test.cpp'
$stubs=Join-Path $firmware 'tests/bench/main_sorting/stubs'
$out=Join-Path $repoRoot 'build/mixed-mcu-checks'
New-Item -ItemType Directory -Force $out | Out-Null
$before=(Get-FileHash $controller -Algorithm SHA256).Hash
$include='#include "'+($fixture -replace '\\','/')+'"'
[IO.File]::WriteAllText((Join-Path $out 'firmware_fixture.h'),$include,[Text.UTF8Encoding]::new($false))
$command=@"
@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "$out"
cl /nologo /std:c++17 /EHsc /utf-8 /D_CRT_SECURE_NO_WARNINGS /I "$out" /I "$stubs" /Fe:mixed_mcu_check.exe "$repoRoot\tests\integration\mixed_mcu_check.cpp"
if errorlevel 1 exit /b 1
mixed_mcu_check.exe "$repoRoot\build\mixed-fixtures\normal-wire.txt"
exit /b %errorlevel%
"@
[IO.File]::WriteAllText((Join-Path $out 'run.cmd'),$command,[Text.UTF8Encoding]::new($false))
& cmd.exe /d /c (Join-Path $out 'run.cmd')
if($LASTEXITCODE){throw 'v0.3 host checks failed'}
if((Get-FileHash $controller -Algorithm SHA256).Hash -ne $before){throw 'Reference firmware changed'}
