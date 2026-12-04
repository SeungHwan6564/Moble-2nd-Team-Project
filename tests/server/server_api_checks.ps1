param([string]$BaseUrl = 'http://127.0.0.1:5017')
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Net.Http
$client = [Net.Http.HttpClient]::new()
$client.Timeout = [TimeSpan]::FromSeconds(5)
$passed = 0
function Check-Request($name, $body, $expected, $contentType = 'application/json') {
    $content = [Net.Http.StringContent]::new($body, [Text.Encoding]::UTF8, $contentType)
    $response = $null
    try {
        $response = $client.PostAsync("$BaseUrl/api/v1/inspections/validate", $content).GetAwaiter().GetResult()
        $text = $response.Content.ReadAsStringAsync().GetAwaiter().GetResult()
        if ([int]$response.StatusCode -ne $expected) { throw "$name : 예상=$expected 실제=$([int]$response.StatusCode) $text" }
        $data = $text | ConvertFrom-Json
        if ($expected -eq 200 -and ($data.saved -ne $false -or $data.validated -ne $true -or $data.code -ne 'VALIDATED_ONLY')) { throw "$name : 저장 여부 응답 오류" }
        if ($expected -eq 400 -and ($data.saved -ne $false -or $data.code -ne 'INVALID_REQUEST')) { throw "$name : 입력 오류 응답 오류" }
        if ($data.message -notmatch '[가-힣]') { throw "$name : 한글 안내 없음" }
        $script:passed++
    } finally {
        if ($response) { $response.Dispose() }
        $content.Dispose()
    }
}
try {
    $valid = '{"inspection_id":"TEST_001","camera_role":"LEFT","judgment":"DEFECT","missing_pin_numbers":[3,6]}'
    Check-Request '좌측 누락' $valid 200
    Check-Request '우측 누락' ($valid.Replace('LEFT','RIGHT').Replace('[3,6]','[11,14]')) 200
    Check-Request '정상' ($valid.Replace('DEFECT','NORMAL').Replace('[3,6]','[]')) 200
    Check-Request '보류' ($valid.Replace('DEFECT','HOLD').Replace('[3,6]','[]')) 200
    Check-Request 'ID 없음' ($valid.Replace('"inspection_id":"TEST_001",','')) 400
    Check-Request 'ID 공백' ($valid.Replace('TEST_001',' ')) 400
    Check-Request 'ID 길이 초과' ($valid.Replace('TEST_001',('A'*65))) 400
    Check-Request '역할 없음' ($valid.Replace('"camera_role":"LEFT",','')) 400
    Check-Request '상단 미지원' ($valid.Replace('LEFT','TOP')) 400
    Check-Request '판정 오류' ($valid.Replace('DEFECT','PASS')) 400
    Check-Request '정상과 누락 모순' ($valid.Replace('DEFECT','NORMAL')) 400
    Check-Request '불량 번호 없음' ($valid.Replace('[3,6]','[]')) 400
    Check-Request '보류 번호 확정 금지' ($valid.Replace('DEFECT','HOLD')) 400
    Check-Request '우측 내부 번호' ($valid.Replace('LEFT','RIGHT')) 400
    Check-Request '범위 밖 핀' ($valid.Replace('[3,6]','[0,9]')) 400
    Check-Request '중복 핀' ($valid.Replace('[3,6]','[3,3]')) 400
    Check-Request '목록 null' ($valid.Replace('[3,6]','null')) 400
    Check-Request '목록 생략' ($valid.Replace(',"missing_pin_numbers":[3,6]','')) 400
    Check-Request '숫자 자료형 오류' ($valid.Replace('[3,6]','["abc"]')) 400
    Check-Request '알 수 없는 필드' ($valid.Replace('"camera_role"','"camera_typo"')) 400
    Check-Request 'JSON 문법 오류' '{bad' 400
    Check-Request '본문 null' 'null' 400
    Check-Request '본문 없음' '' 400
    Check-Request '미디어 형식 오류' $valid 415 'text/plain'
    Check-Request '같은 ID 재검증도 미저장' $valid 200
    $response = $client.GetAsync("$BaseUrl/api/v1/health").GetAwaiter().GetResult()
    try {
        $health = $response.Content.ReadAsStringAsync().GetAwaiter().GetResult() | ConvertFrom-Json
        if ([int]$response.StatusCode -ne 200 -or $health.ready_for_inspections -ne $false -or $health.database.status -ne 'NOT_CONFIGURED') { throw 'DB 준비 상태가 잘못 변경됨' }
        $passed++
    } finally { $response.Dispose() }
    Write-Output "서버 HTTP 검증: $passed 건 통과"
} finally { $client.Dispose() }
