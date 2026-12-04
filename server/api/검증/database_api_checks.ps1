param(
    [string]$BaseUrl = 'http://127.0.0.1:5017',
    [ValidateSet('NOT_CONFIGURED','INVALID_CONFIGURATION','UNAVAILABLE')]
    [string]$ExpectedStatus = 'NOT_CONFIGURED'
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Net.Http
$client = [Net.Http.HttpClient]::new()
$client.Timeout = [TimeSpan]::FromSeconds(8)
$checks = @(
    @{Path='/api/v1/database/health';Code=503;Status=$ExpectedStatus},
    @{Path='/api/v1/passages/1';Code=503;Status=$ExpectedStatus},
    @{Path='/api/v1/passages/0';Code=400;Status=$null},
    @{Path='/api/v1/passages/-1';Code=400;Status=$null},
    @{Path='/api/v1/passages/not-a-number';Code=404;Status=$null}
)
try {
    foreach ($check in $checks) {
        $response = $client.GetAsync($BaseUrl+$check.Path).GetAwaiter().GetResult()
        try {
            $body = $response.Content.ReadAsStringAsync().GetAwaiter().GetResult() | ConvertFrom-Json
            if ([int]$response.StatusCode -ne $check.Code) {throw "상태 코드 불일치: $($check.Path)"}
            if ($check.Status -and $body.status -ne $check.Status) {throw "DB 상태 불일치: $($body.status)"}
            if ($body.message -notmatch '[가-힣]') {throw '한글 오류 안내 없음'}
            if (($body | ConvertTo-Json -Depth 8) -match 'TEST_SECRET|Password=') {throw '오류 응답에 접속 정보 노출'}
        } finally {$response.Dispose()}
    }
    $response = $client.GetAsync($BaseUrl+'/api/v1/health').GetAwaiter().GetResult()
    try {
        $body = $response.Content.ReadAsStringAsync().GetAwaiter().GetResult() | ConvertFrom-Json
        $healthStatus = if ($ExpectedStatus -eq 'NOT_CONFIGURED') {'NOT_CONFIGURED'} else {'NOT_CHECKED'}
        if ([int]$response.StatusCode -ne 200 -or $body.database.status -ne $healthStatus -or $body.ready_for_inspections -ne $false) {throw '서버/DB 준비 상태 혼동'}
    } finally {$response.Dispose()}
    Write-Output "DB 오류 HTTP 검증: 6건 통과 ($ExpectedStatus)"
} finally {$client.Dispose()}
