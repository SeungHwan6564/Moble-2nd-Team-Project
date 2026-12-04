param([string]$BaseUrl = 'http://127.0.0.1:5017')
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Net.Http
$client = [Net.Http.HttpClient]::new()
$client.Timeout = [TimeSpan]::FromSeconds(10)
$count = 0
try {
    foreach ($scenario in @('pass','defect','hold','pending','error','module')) {
        $response = $client.GetAsync("$BaseUrl/api/v1/mfc/demo/inspections/$scenario").GetAwaiter().GetResult()
        try {
            $body = $response.Content.ReadAsStringAsync().GetAwaiter().GetResult() | ConvertFrom-Json
            if ([int]$response.StatusCode -ne 200 -or $body.data_source -ne 'DEMO' -or $null -ne $body.passage_id) {throw '시험/DB 구분 오류'}
            if ($body.inspection_id -ne "demo:$scenario" -or $body.cameras.Count -ne 3) {throw '제품 ID/카메라 개수 오류'}
            if (($body.cameras.camera_role -join ',') -ne 'TOP,LEFT,RIGHT') {throw '채널 구분 오류'}
            $execution = if ($scenario -eq 'error') {'FAULT'} elseif ($scenario -eq 'pending') {'PENDING'} else {'COMPLETED'}
            $judgment = if ($scenario -in @('error','pending')) {$null} elseif ($scenario -eq 'defect') {'DEFECT'} elseif ($scenario -eq 'hold') {'HOLD'} else {'PASS'}
            if ($body.execution_status -ne $execution -or $body.final_judgment -ne $judgment) {throw '집계 상태 오류'}
            if ($scenario -eq 'defect' -and ($body.cameras[1].missing_pin_numbers -join ',') -ne '3,6') {throw '누락 번호 오류'}
            if ($scenario -eq 'module' -and ($body.cameras | Where-Object camera_role -ne 'TOP' | Where-Object status -ne 'NOT_REQUIRED')) {throw '측면 해당없음 오류'}
            foreach ($camera in $body.cameras) {
                if ($camera.status -in @('PENDING','NOT_REQUIRED','ERROR') -and $camera.image_url) {throw '이전 이미지 혼입'}
                if ($camera.image_url) {
                    $image = $client.GetAsync($BaseUrl+$camera.image_url).GetAwaiter().GetResult()
                    try {
                        $bytes = $image.Content.ReadAsByteArrayAsync().GetAwaiter().GetResult()
                        if ([int]$image.StatusCode -ne 200 -or $image.Content.Headers.ContentType.MediaType -ne 'image/bmp' -or $bytes[0] -ne 66 -or $bytes[1] -ne 77 -or $bytes.Length -ne 172854) {throw 'BMP 이미지 전송 오류'}
                    } finally {$image.Dispose()}
                }
            }
            if (-not $response.Headers.CacheControl.NoStore) {throw '화면 결과 캐시 금지 누락'}
            $count++
        } finally {$response.Dispose()}
    }
    foreach ($check in @(
        @{Path='/api/v1/mfc/inspections/latest';Code=503},
        @{Path='/api/v1/mfc/inspections/1';Code=503},
        @{Path='/api/v1/mfc/images/1';Code=503},
        @{Path='/api/v1/mfc/inspections/0';Code=400},
        @{Path='/api/v1/mfc/images/0';Code=400},
        @{Path='/api/v1/mfc/demo/inspections/invalid';Code=400},
        @{Path='/api/v1/mfc/demo/images/invalid';Code=404}
    )) {
        $response = $client.GetAsync($BaseUrl+$check.Path).GetAwaiter().GetResult()
        try {if ([int]$response.StatusCode -ne $check.Code) {throw "응답 오류: $($check.Path)"};$count++} finally {$response.Dispose()}
    }
    Write-Output "MFC HTTP 검증: $count 건 통과 (DB 미설정, 시험 모드 활성화)"
} finally {$client.Dispose()}
