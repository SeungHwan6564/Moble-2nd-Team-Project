param([switch]$SkipBuild)
$ErrorActionPreference='Stop'
$repoRoot=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$evidence=Join-Path $repoRoot 'build/verification'
New-Item -ItemType Directory -Force $evidence | Out-Null
Push-Location $repoRoot
try {
    if(-not $SkipBuild){
        # Configure sequentially: Debug and Release share one CMake cache.
        & ./integration/pc/build.ps1 -Configuration Release *> (Join-Path $evidence 'Release-build.log')
        & ./integration/pc/build.ps1 -Configuration Debug *> (Join-Path $evidence 'Debug-build.log')
    }
    foreach($configuration in @('Release','Debug')){
        & "./build/pc/$configuration/pipeline_checks.exe" $repoRoot *> (Join-Path $evidence "pc-$configuration.log")
        if($LASTEXITCODE){throw "PC $configuration 검사 실패"}
    }
    & cmd.exe /d /c integration\pc\tests\run_mfc_checks.cmd *> (Join-Path $evidence 'mfc-checks.log')
    if($LASTEXITCODE){throw 'MFC 메모리 통신·검사 회귀 실패'}
    $msbuild='C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe'
    & $msbuild mfc/ManufacturingHMI/MfcUiIntegrationChecks.vcxproj /t:Build /p:Configuration=Release /p:Platform=x64 /p:EnablePcIntegration=true /m:4 /v:minimal /nologo *> (Join-Path $evidence 'ui-build.log')
    if($LASTEXITCODE){throw '숨김 MFC 검사 프로그램 빌드 실패'}
    $process=Start-Process -FilePath (Join-Path $repoRoot 'build/ui-check/Release/MfcUiIntegrationChecks.exe') -WorkingDirectory $repoRoot -RedirectStandardOutput (Join-Path $evidence 'ui-stdout.log') -RedirectStandardError (Join-Path $evidence 'ui-stderr.log') -WindowStyle Hidden -PassThru
    if(-not $process.WaitForExit(30000)){throw "숨김 MFC 시험 제한시간 초과. 시험 프로세스 PID=$($process.Id) 확인 필요"}
    if($process.ExitCode){throw '숨김 MFC 호환성 검증 실패. build/verification 기록 확인 필요'}
    $summary=(Get-Content -Encoding UTF8 (Join-Path $evidence 'ui-compatibility-results.txt') -Tail 1)
    if($summary -notmatch 'compatibility_failures=0'){throw '최신 UI 검증 완료 기록 없음'}
    Write-Output $summary
    Write-Output 'PC 검사·메모리 통신·숨김 MFC 검증 통과. 실제 COM/카메라/서버 연결 없음.'
} finally {Pop-Location}
