param(
    [Parameter(Mandatory=$true)][string]$ImageSource,
    [string]$Python = 'python',
    [string]$OutputDirectory = ''
)
$ErrorActionPreference = 'Stop'
# GitHub에는 소스/도구만 공유한다. 이 명령이 PC에서 USB용 실행본·사진 사본을 만든다.
$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$apiRoot = Join-Path $repoRoot 'server/api'
$webRoot = Join-Path $repoRoot 'server/flask_app'
$images = (Resolve-Path -LiteralPath $ImageSource).Path
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $OutputDirectory = Join-Path $repoRoot 'build/pi-migration/Pi_서버이전_20261024'
}
$output = [IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $output) { throw 'Output already exists; preserve it and choose a new output directory.' }
if ($output.StartsWith($images + [IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)) { throw 'Output must not be inside the source images directory.' }
if (-not (Test-Path -LiteralPath (Join-Path $apiRoot 'src/Manufacturing.Server/Manufacturing.Server.csproj'))) { throw 'Run from the full repository layout.' }
New-Item -ItemType Directory -Path $output | Out-Null
$env:DOTNET_CLI_HOME = Join-Path $repoRoot 'build/dotnet_home'
$env:DOTNET_CLI_TELEMETRY_OPTOUT = '1'
$env:DOTNET_SKIP_FIRST_TIME_EXPERIENCE = '1'
Push-Location -LiteralPath $apiRoot
try {
    & dotnet publish 'src/Manufacturing.Server/Manufacturing.Server.csproj' -c Release -r linux-arm64 --self-contained true -p:PublishTrimmed=false -p:PublishReadyToRun=false -o (Join-Path $output 'payload/api')
    if ($LASTEXITCODE -ne 0) { throw 'ARM64 publish failed. Keep the folder for diagnosis; do not copy it to Pi.' }
} finally { Pop-Location }
if (Test-Path -LiteralPath (Join-Path $output 'payload/api/appsettings.Local.json')) { throw 'Private settings must never enter the package.' }
$files = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'web-files.json') -Raw | ConvertFrom-Json
foreach ($name in $files) {
    if ($name -match '(^|/)[.][.](/|$)' -or [IO.Path]::IsPathRooted($name)) { throw 'Invalid web manifest path' }
    $target = Join-Path (Join-Path $output 'payload/web') $name
    New-Item -ItemType Directory -Path (Split-Path -Parent $target) -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $webRoot $name) -Destination $target
}
$wheels = Join-Path $output 'wheels'
foreach ($version in @('311','313')) {
    & $Python -m pip download -r (Join-Path $webRoot 'requirements-lock.txt') --dest $wheels --platform manylinux2014_aarch64 --platform manylinux_2_17_aarch64 --platform manylinux_2_28_aarch64 --python-version $version --implementation cp --abi ('cp'+$version) --only-binary=:all:
    if ($LASTEXITCODE -ne 0) { throw 'Pi Python dependency download failed.' }
}
foreach ($name in @('pi_setup.py','PC_이미지최종복사.ps1','config-defaults.json','README.md','01_처음부터_서버이전_따라하기.md','02_오류해결_백업복귀.md','검증결과_20261024.md')) {
    $sourceName = if ($name -eq 'README.md') { 'USB_README.md' } else { $name }
    $content = Get-Content -LiteralPath (Join-Path $PSScriptRoot $sourceName) -Raw -Encoding UTF8
    # 공유 문서의 경로 자리표시는 생성된 USB 문서에서만 실제 PC 경로로 바꾼다.
    $content = $content.Replace('{{PROJECT_ROOT}}',$repoRoot).Replace('{{API_ROOT}}',$apiRoot).Replace('{{IMAGE_SOURCE}}',$images).Replace('{{BUNDLE_ROOT}}',$output)
    [IO.File]::WriteAllText((Join-Path $output $name),$content,(New-Object Text.UTF8Encoding($false)))
}
# 이 로컬 경로도 실사진과 함께 USB 전용이며 Git에 추가하지 않는다.
[IO.File]::WriteAllText((Join-Path $output 'image-source.local.txt'),$images,(New-Object Text.UTF8Encoding($false)))
$info = [ordered]@{date='2026-10-24';architecture='linux-arm64';self_contained=$true;api_source='server/api';flask_source='server/flask_app';private_settings_copied=$false;actual_pi_tested=$false}
$info | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $output 'BUILD_INFO.json') -Encoding UTF8
& (Join-Path $output 'PC_이미지최종복사.ps1') -SourceDirectory $images
if (-not (Test-Path -LiteralPath (Join-Path $output 'manifest.json'))) { throw 'Bundle integrity manifest missing' }
Write-Output 'USB bundle ready. Copy this whole directory:'
Write-Output $output
Write-Output 'Before cutover, stop writers and run PC_이미지최종복사.ps1 again.'
