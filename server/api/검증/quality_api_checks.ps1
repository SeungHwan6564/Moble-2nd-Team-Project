param([string]$BaseUrl = 'http://127.0.0.1:5019')
$ErrorActionPreference = 'Stop'
$requestBody = '{"request_id":"0123456789abcdef0123456789abcdef","actor":"test","note":"test"}'
$checks = 0
foreach ($path in @('summary', 'alerts', 'evaluations', 'alerts/1/acknowledgements', 'alerts/1/resolutions')) {
    $method = if ($path -in @('summary','alerts')) { 'GET' } else { 'POST' }
    $arguments = @{ Uri="$BaseUrl/api/v1/quality/$path"; Method=$method; UseBasicParsing=$true }
    if ($method -eq 'POST') { $arguments.ContentType='application/json'; if ($path -ne 'evaluations') { $arguments.Body=$requestBody } }
    try { Invoke-WebRequest @arguments | Out-Null; throw '기본 비활성503이 필요합니다.' }
    catch [System.Net.WebException] {
        $response=$_.Exception.Response
        if ([int]$response.StatusCode -ne 503) { throw }
        $reader=New-Object System.IO.StreamReader($response.GetResponseStream())
        try { $body=$reader.ReadToEnd() | ConvertFrom-Json } finally { $reader.Dispose() }
        if ($body.code -ne 'QUALITY_DISABLED' -or $body.saved -ne $false) { throw '품질 비활성 계약 불일치' }
        $checks++
    }
}
Write-Output "품질 API 기본 비활성 검증: $checks 건 통과"
