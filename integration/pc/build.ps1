param(
    [ValidateSet('Debug','Release')][string]$Configuration='Release',
    [string]$OpenCvRoot='C:\opencv\build',
    [string]$CMakePath='',
    [string]$MSBuildPath=''
)
$ErrorActionPreference='Stop'
$repoRoot=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
if(-not $CMakePath){
    $tool=Get-Command cmake -ErrorAction SilentlyContinue
    if($tool){$CMakePath=$tool.Source}else{$CMakePath='C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'}
}
if(-not $MSBuildPath){$MSBuildPath='C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe'}
& $CMakePath -S $PSScriptRoot -B (Join-Path $repoRoot 'build/pc') "-DOpenCV_DIR=$OpenCvRoot" -A x64
if($LASTEXITCODE){throw '통합 라이브러리 구성 실패'}
& $CMakePath --build (Join-Path $repoRoot 'build/pc') --config $Configuration --parallel 4
if($LASTEXITCODE){throw '통합 라이브러리 빌드 실패'}
& $MSBuildPath (Join-Path $repoRoot 'mfc/ManufacturingHMI.sln') /t:Build "/p:Configuration=$Configuration" /p:Platform=x64 /p:EnablePcIntegration=true "/p:OpenCvRoot=$OpenCvRoot" /m:4 /v:minimal
if($LASTEXITCODE){throw 'MFC 통합 빌드 실패'}
# 빌드만 수행한다. MFC 실행·COM 연결·장비 구동·배포는 하지 않는다.
