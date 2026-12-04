param([string]$BaseUrl='http://127.0.0.1:5017')
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Net.Http
$client=[Net.Http.HttpClient]::new()
$client.Timeout=[TimeSpan]::FromSeconds(5)
$passed=0
function New-Bundle {
    [pscustomobject]@{
        schema_version=2; inspection_id=('1'*32); request_id=('2'*32); component_type='MCP3008'
        cameras=@('TOP','LEFT','RIGHT' | ForEach-Object {
            [pscustomobject]@{position=$_;status='PASS';criteria_version='TEST-v1';inspected_at='2026-10-19T10:00:00Z';image_path=$null;reason=$null;defects=@()}
        })
    }
}
function Set-Uninspected($camera,$status) {
    $camera.status=$status; $camera.criteria_version=$null; $camera.inspected_at=$null; $camera.image_path=$null; $camera.defects=@()
}
function Set-Module($bundle) {
    $bundle.component_type='CAMERA_MODULE'
    Set-Uninspected $bundle.cameras[1] 'NOT_REQUIRED'
    Set-Uninspected $bundle.cameras[2] 'NOT_REQUIRED'
}
function Check($name,$change,$expected=200,$final='PASS',$execution='COMPLETED') {
    $bundle=New-Bundle
    & $change $bundle
    $json=$bundle|ConvertTo-Json -Depth 12 -Compress
    $content=[Net.Http.StringContent]::new($json,[Text.Encoding]::UTF8,'application/json')
    $response=$null
    try {
        $response=$client.PostAsync("$BaseUrl/api/v1/inspection-bundles/validate",$content).GetAwaiter().GetResult()
        $text=$response.Content.ReadAsStringAsync().GetAwaiter().GetResult()
        if([int]$response.StatusCode -ne $expected){throw "$name HTTP 오류: $([int]$response.StatusCode) $text"}
        $data=$text|ConvertFrom-Json
        if($data.saved -ne $false){throw "$name 저장 여부 오류"}
        if($expected -eq 200 -and ($data.code -ne 'BUNDLE_VALIDATED_ONLY' -or $data.final_judgment -ne $final -or $data.execution_status -ne $execution)){throw "$name 판정 오류: $text"}
        if($expected -eq 400 -and $data.code -ne 'INVALID_REQUEST'){throw "$name 입력 오류 응답 오류"}
        if($expected -eq 200) {
            $expectedCodes=@($bundle.cameras | ForEach-Object {$_.defects} | ForEach-Object {$_.defect_type} | Sort-Object -Unique)
            if(@($data.defect_codes).Count -ne $expectedCodes.Count -or (@($data.defect_codes) -join ',') -ne ($expectedCodes -join ',')){throw "$name 불량코드 집계 오류"}
            if($bundle.PSObject.Properties.Name -contains 'process_context') {
                if($data.process_context.mcu_boot_session -ne $bundle.process_context.mcu_boot_session -or $data.process_context.mcu_passage_sequence -ne $bundle.process_context.mcu_passage_sequence){throw "$name MCU 연결 정보 응답 오류"}
            }
        }
        $script:passed++
    }finally{if($response){$response.Dispose()};$content.Dispose()}
}
try {
    Check 'MCP 전부 통과' {param($b)}
    Check '상단 라벨 누락 허용' {param($b) $b.cameras[0].status='DEFECT';$b.cameras[0].defects=@(@{defect_type='MCP_LABEL_MISSING'})} 200 'DEFECT'
    Check '새 좌측 끝 번호' {param($b) $b.cameras[1].status='DEFECT';$b.cameras[1].defects=@(@{defect_type='MCP_PIN_MISSING';pin_number=1},@{defect_type='MCP_PIN_MISSING';pin_number=8})} 200 'DEFECT'
    Check '새 우측 끝 번호' {param($b) $b.cameras[2].status='DEFECT';$b.cameras[2].defects=@(@{defect_type='MCP_PIN_MISSING';pin_number=9},@{defect_type='MCP_PIN_MISSING';pin_number=16})} 200 'DEFECT'
    Check '카메라 모듈 정상' {param($b) Set-Module $b}
    Check '상단 렌즈 누락 허용' {param($b) Set-Module $b;$b.cameras[0].status='DEFECT';$b.cameras[0].defects=@(@{defect_type='CAM_LENS_MISSING'})} 200 'DEFECT'
    Check '미완료는 최종 정상 금지' {param($b) Set-Uninspected $b.cameras[2] 'PENDING'} 200 $null 'PENDING'
    Check '보류' {param($b) $b.cameras[1].status='HOLD';$b.cameras[1].reason='증거 부족'} 200 'HOLD'
    Check '오류는 FAULT' {param($b) Set-Uninspected $b.cameras[1] 'ERROR';$b.cameras[1].reason='카메라 연결 끊김'} 200 $null 'FAULT'
    Check '오류와 미완료' {param($b) Set-Uninspected $b.cameras[1] 'ERROR';$b.cameras[1].reason='촬영 실패';Set-Uninspected $b.cameras[2] 'PENDING'} 200 $null 'FAULT'
    Check '완료된 검사에서 DEFECT가 HOLD보다 우선' {param($b) $b.cameras[0].status='DEFECT';$b.cameras[0].defects=@(@{defect_type='MCP_LABEL_MISSING'});$b.cameras[1].status='HOLD';$b.cameras[1].reason='증거 부족'} 200 'DEFECT'
    Check '시간대 오프셋 허용' {param($b) $b.cameras[0].inspected_at='2026-10-19T19:00:00+09:00'}
    Check '카메라 하나 빠짐' {param($b) $b.cameras=@($b.cameras[0],$b.cameras[1])} 400
    Check '카메라 역할 중복' {param($b) $b.cameras[2].position='LEFT'} 400
    Check '카메라 null 원소' {param($b) $b.cameras[1]=$null} 400
    Check '카메라 목록 null' {param($b) $b.cameras=$null} 400
    Check '필수 검사 제외 금지' {param($b) Set-Uninspected $b.cameras[1] 'NOT_REQUIRED'} 400
    Check '모듈 측면 판정 금지' {param($b) $b.component_type='CAMERA_MODULE'} 400
    Check '정상에 불량 상세 금지' {param($b) $b.cameras[0].defects=@(@{defect_type='MCP_LABEL_MISSING'})} 400
    Check '불량 상세 없음' {param($b) $b.cameras[0].status='DEFECT'} 400
    Check 'MCP 상단 렌즈 불량 금지' {param($b) $b.cameras[0].status='DEFECT';$b.cameras[0].defects=@(@{defect_type='CAM_LENS_MISSING'})} 400
    Check '모듈 상단 라벨 불량 금지' {param($b) Set-Module $b;$b.cameras[0].status='DEFECT';$b.cameras[0].defects=@(@{defect_type='MCP_LABEL_MISSING'})} 400
    Check '상단 핀 불량 금지' {param($b) $b.cameras[0].status='DEFECT';$b.cameras[0].defects=@(@{defect_type='MCP_PIN_MISSING';pin_number=1})} 400
    Check '상단 불필요한 핀 번호' {param($b) $b.cameras[0].status='DEFECT';$b.cameras[0].defects=@(@{defect_type='MCP_LABEL_MISSING';pin_number=1})} 400
    Check '우측 내부 자리 금지' {param($b) $b.cameras[2].status='DEFECT';$b.cameras[2].defects=@(@{defect_type='MCP_PIN_MISSING';pin_number=3})} 400
    Check '측면 라벨 불량 금지' {param($b) $b.cameras[1].status='DEFECT';$b.cameras[1].defects=@(@{defect_type='MCP_LABEL_MISSING'})} 400
    Check '불량 상세 null 원소' {param($b) $b.cameras[1].status='DEFECT';$b.cameras[1].defects=@($null)} 400
    Check '불량 목록 null' {param($b) $b.cameras[1].defects=$null} 400
    Check '누락 번호 중복' {param($b) $b.cameras[1].status='DEFECT';$b.cameras[1].defects=@(@{defect_type='MCP_PIN_MISSING';pin_number=3},@{defect_type='MCP_PIN_MISSING';pin_number=3})} 400
    Check '기준 버전 없음' {param($b) $b.cameras[0].criteria_version=$null} 400
    Check '검사 시각 없음' {param($b) $b.cameras[0].inspected_at=$null} 400
    Check '시간대 없는 시각' {param($b) $b.cameras[0].inspected_at='2026-10-19T10:00:00'} 400
    Check '잘못된 날짜' {param($b) $b.cameras[0].inspected_at='2026-99-19T10:00:00Z'} 400
    Check '오류 사유 없음' {param($b) Set-Uninspected $b.cameras[0] 'ERROR'} 400
    Check '대기에 이전 사진 혼입 금지' {param($b) Set-Uninspected $b.cameras[0] 'PENDING';$b.cameras[0].image_path='old.png'} 400
    Check '미지원 규약 버전' {param($b) $b.schema_version=1} 400
    Check '제품 ID 누락' {param($b) $b.inspection_id=$null} 400
    Check '요청 ID 형식' {param($b) $b.request_id='BAD-ID'} 400
    Check '알 수 없는 제품' {param($b) $b.component_type='UNKNOWN'} 400
    Check '알 수 없는 최종판정 주입' {param($b) $b|Add-Member final_judgment 'PASS'} 400
    Check '같은 자료 재검증 미저장' {param($b)}
    Check 'MCU 회차 연결 허용' {param($b) $b|Add-Member process_context @{mcu_boot_session='BOOT_A';mcu_passage_sequence=7}}
    Check 'MCU 연결 필수 짝 확인' {param($b) $b|Add-Member process_context @{mcu_boot_session='BOOT_A'}} 400
    Check 'MCU 음수 순번 금지' {param($b) $b|Add-Member process_context @{mcu_boot_session='BOOT_A';mcu_passage_sequence=-1}} 400
    Check 'MCU 부팅 세션 없음' {param($b) $b|Add-Member process_context @{mcu_passage_sequence=7}} 400
    Check '품질 FAULT 주입 금지' {param($b) $b.cameras[0].status='FAULT'} 400
    Check '좌우 모두 누락 불량코드 한 종류' {param($b)
        foreach($index in @(1,2)){$b.cameras[$index].status='DEFECT';$b.cameras[$index].defects=@(@{defect_type='MCP_PIN_MISSING';pin_number=($index*6)})}
    } 200 'DEFECT'
    Check 'v2에 구형 제품 코드 거부' {param($b) $b.component_type='RASPBERRY_PI_CAMERA_MODULE'} 400
    $ids=[Collections.Generic.HashSet[string]]::new()
    for($i=0;$i -lt 3;$i++){
        $empty=[Net.Http.StringContent]::new('')
        $response=$client.PostAsync("$BaseUrl/api/v1/inspection-bundles/identity",$empty).GetAwaiter().GetResult()
        try{
            $data=$response.Content.ReadAsStringAsync().GetAwaiter().GetResult()|ConvertFrom-Json
            if([int]$response.StatusCode -ne 200 -or $data.saved -ne $false -or $data.schema_version -ne 2){throw 'ID 생성 상태 오류'}
            foreach($id in @($data.inspection_id,$data.request_id)){
                if($id -notmatch '^[0-9a-f]{32}$' -or -not $ids.Add($id)){throw 'ID 형식·중복 오류'}
            }
            $passed++
        }finally{$response.Dispose();$empty.Dispose()}
    }
    Write-Output "통합 형식 HTTP 검증: $passed 건 통과"
}finally{$client.Dispose()}
