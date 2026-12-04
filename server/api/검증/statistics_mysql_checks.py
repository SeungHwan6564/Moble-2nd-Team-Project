"""신규 임시 MySQL 인스턴스에서만 실행하는 기간 통계 SQL/HTTP 계약 시험."""
import json
import uuid
from urllib.parse import urlencode


def run(sql, start_api, api, check):
    prefix = '/api/v1/statistics/inspections'
    day = dict(from_date='2005-01-02', to_date='2005-01-02')
    start_api(quality=False)

    def get(**filters):
        return api('GET', prefix + '?' + urlencode(dict(day, **filters)))

    def seed(at='2005-01-02 01:00:00', source='VISION_PC', module=False,
             bad=None, status=None, incomplete=False, wrong_source=False, duplicate=False):
        key = uuid.uuid4().hex
        component = 'RASPBERRY_PI_CAMERA_MODULE' if module else 'MCP3008'
        final = status or ('NG' if bad else 'OK')
        encoded = 'NULL' if source is None else "CONVERT(0x" + source.encode().hex() + " USING utf8mb4)"
        statements = [f"""INSERT INTO component_inspection.passages(work_order_id,component_type,created_at,
            final_judgment,finalization_source,request_id,payload_hash)
            VALUES(1,'{component}','{at}','{final}',{encoded},'{key}',REPEAT('a',64));SET @sp=LAST_INSERT_ID();"""]
        roles = ['TOP'] if module or incomplete else ['TOP', 'LEFT', 'RIGHT']
        if duplicate: roles.append('TOP')
        for role in roles:
            bad_role = bad == 'pin' and role in ['LEFT','RIGHT'] or bad in ['label','lens'] and role == 'TOP'
            judgment = 'NG' if bad_role else ('UNDECIDABLE' if status == 'UNDECIDABLE' and role == 'TOP' else 'OK')
            channel_source = 'SIMULATOR' if wrong_source else (source or 'VISION_PC')
            statements.append(f"""INSERT INTO component_inspection.inspection_results(passage_id,position,
                inspection_item,judgment,criteria_version,source,inspected_at,received_at,request_id,payload_hash)
                VALUES(@sp,'{role}','STATISTICS_TEST','{judgment}','stats-v1','{channel_source}','{at}',
                '{at}','{uuid.uuid4().hex}',REPEAT('b',64));SET @sr=LAST_INSERT_ID();""")
            if bad_role:
                if bad == 'pin':
                    first, second = (3,6) if role == 'LEFT' else (9,14)
                    statements.append(f"INSERT INTO component_inspection.defect_details(inspection_result_id,defect_type,pin_number) VALUES(@sr,'PIN_MISSING',{first}),(@sr,'PIN_MISSING',{second});")
                else:
                    defect = 'LENS_MISSING' if module else 'LABEL_MISSING'
                    statements.append(f"INSERT INTO component_inspection.defect_details(inspection_result_id,defect_type) VALUES(@sr,'{defect}');")
        sql(''.join(statements))
        return int(sql(f"SELECT id FROM component_inspection.passages WHERE request_id='{key}';"))

    seed('2005-01-01 14:59:59.999999')  # 한국 날짜 직전
    seed('2005-01-01 15:00:00')
    seed('2005-01-02 14:59:59.999999', bad='pin')
    seed('2005-01-02 15:00:00')  # 한국 날짜 다음날 시작
    seed(bad='label')
    seed(module=True, bad='lens')
    seed(module=True)
    seed(status='UNDECIDABLE')
    seed(incomplete=True)
    seed(source='SIMULATOR')
    seed(source=None)
    seed(wrong_source=True)
    seed(status='NG')  # 최종/채널 모순
    seed(duplicate=True)

    def totals():
        return sql("SELECT (SELECT COUNT(*) FROM component_inspection.passages),"
                   "(SELECT COUNT(*) FROM component_inspection.inspection_results),"
                   "(SELECT COUNT(*) FROM component_inspection.defect_details),"
                   "(SELECT COUNT(*) FROM component_inspection.alerts),"
                   "(SELECT COUNT(*) FROM component_inspection.alert_actions);" )

    before = totals()
    status, result = get()
    check(status == 200, '품질 비활성 상태에서도 기간 통계 성공')
    check(api('GET','/api/v1/quality/summary')[1]['code'] == 'QUALITY_DISABLED', '기존 감시 비활성 유지')
    check(result['counts'] == dict(total_count=10, pass_count=3, defect_count=3, hold_count=3, pending_count=1), 'KST 날짜 경계·5상태 수량·제품 중복 제거')
    check(result['source_filter'] == 'VISION_PC' and result['component_filter'] is None, '기본 실제 출처·전체 소자')
    check(result['refresh_mode'] == 'MANUAL' and result['maximum_days'] == 31 and result['maximum_products'] == 10000, '수동 갱신·한도 응답')
    check(result['validity_policy'] == 'WHOLE_PRODUCT_VALID_REQUIRED' and result['timezone'] == 'Asia/Seoul', '집계 정책·시간대 명시')
    mcp, module, unknown = result['components']
    check(unknown['component_type']=='UNKNOWN' and unknown['counts']['total_count']==0 and unknown['defect_types']==[], '보류 그룹은 별도 수량·불량률 없음')
    label, pin = mcp['defect_types']
    lens = module['defect_types'][0]
    check(mcp['counts']['total_count'] == 8 and module['counts']['total_count'] == 2, '소자별 분리')
    check(label['valid_count'] == pin['valid_count'] == 3 and pin['excluded_count'] == 5, '보류·미완료·모순·중복·출처 불일치 제외')
    check(label['defect_count'] == pin['defect_count'] == 1, '라벨/핀 유형 분리·좌우4핀을 제품1개로 계산')
    check(abs(pin['defect_rate_percent'] - 100/3) < 1e-10 and pin['sample_status'] == 'AVAILABLE', '100개 미만도 비율 산출·반올림 강요 없음')
    check(lens['valid_count'] == 2 and lens['defect_count'] == 1 and lens['defect_rate_percent'] == 50, '렌즈 고유 분모')
    check(result['daily'][0]['counts'] == result['counts'] and result['daily'][0]['components'] == result['components'], '일별/요약 일치')
    check('severity' not in json.dumps(result) and 'minimum_count' not in json.dumps(result), '알림 판정/최소100개를 업무 통계에 혼합하지 않음')
    only = get(component_type='CAMERA_MODULE')[1]
    check(len(only['components']) == 1 and only['counts']['total_count'] == 2, '품종 필터·한 그래프만 반환')
    sim = get(source='SIMULATOR')[1]
    check(sim['counts']['total_count'] == 1 and sim['components'][0]['defect_types'][0]['valid_count'] == 1, '시험 출처 명시 선택·채널출처 일치')
    check(sim['components'][0]['defect_types'][0]['defect_rate_percent'] == 0, '유효한 정상 자료는0%')
    all_rows = get(source='all')[1]
    check(all_rows['counts']['total_count'] == 12 and all_rows['components'][0]['defect_types'][0]['valid_count'] == 4, 'all 출처·미확인 출처는 수량만 포함')
    history = api('GET','/api/v1/passages?' + urlencode(dict(day,page_size=100)))[1]
    check(history['total_count'] == result['counts']['total_count'], '기존 이력 총건수 대조')
    for name, value in [('PASS','pass_count'),('DEFECT','defect_count'),('HOLD','hold_count')]:
        check(sum(row['execution_status']=='COMPLETED' and row['final_judgment']==name for row in history['items']) == result['counts'][value], '기존 이력 판정 수량 대조:'+name)
    check('source' not in history['items'][0]['images'][0], '이력 이미지 응답 필드 유지')
    empty = get(from_date='2005-01-04',to_date='2005-01-06')[1]
    check(len(empty['daily']) == 3 and [r['date'] for r in empty['daily']] == ['2005-01-04','2005-01-05','2005-01-06'], '빈 날짜도 오름차순 모두 반환')
    check(empty['counts']['total_count'] == 0 and all(t['defect_rate_percent'] is None and t['sample_status']=='NO_VALID_DATA' for c in empty['components'] for t in c['defect_types']), '빈 분모는null·산출불가')
    week = get(to_date='2005-01-08')[1]
    check(len(week['daily']) == 7 and sum(d['counts']['total_count'] for d in week['daily']) == week['counts']['total_count'], '7일 합계와 일별 합계 일치')
    check(api('GET',prefix+'?from_date=2005-01-01&to_date=2005-01-31')[0] == 200, '정확히31일 허용')
    check(api('GET',prefix+'?from_date=2005-01-01&to_date=2005-02-01')[1]['code'] == 'STATISTICS_RANGE_LIMIT', '양끝 포함32일 거부')
    for query in ['from_date=2005-01-02','from_date=bad&to_date=2005-01-02',
                  'from_date=2005-01-03&to_date=2005-01-02','source=bad','source=vision_pc',
                  'component_type=bad','source=VISION_PC&source=all','source=',
                  'page=1','page_size=10','snapshot_max_passage_id=1','final_judgment=PASS',
                  'from_date=2005-1-02&to_date=2005-01-02','unused=1']:
        code, body = api('GET',prefix+'?'+query)
        check(code == 400 and body['code'] == 'INVALID_STATISTICS_FILTER', '기간 통계 필터 거부:'+query)
    check(api('POST',prefix,{})[0] == 405, '쓰기 메서드 거부')
    default = api('GET',prefix)[1]
    check(default['from_date'] == default['to_date'] and len(default['daily']) == 1, '날짜 생략은 한국 오늘')
    seed()
    fresh = get()[1]
    check(fresh['counts']['total_count'] == 11 and fresh['snapshot_max_passage_id'] > result['snapshot_max_passage_id'], '버튼 재조회 시 새 저장 기록 반영')
    check(tuple(map(int,totals().split())) == tuple(v + inc for v,inc in zip(map(int,before.split()),[1,3,0,0,0])), '통계 GET은 검사·알림·조치 기록 쓰기 없음')
    # 읽기 전용 계정으로 성공해야 한다. 운영 계정이 아닌 임시 인스턴스 계정.
    sql("CREATE USER 'stats_reader'@'127.0.0.1' IDENTIFIED BY '';GRANT SELECT ON component_inspection.* TO 'stats_reader'@'127.0.0.1';")
    start_api(user='stats_reader',quality=False)
    check(get()[0] == 200, 'SELECT전용 계정으로 통계 조회')
    start_api(user='root',quality=False)
    digits = '(SELECT 0 n UNION ALL SELECT 1 UNION ALL SELECT 2 UNION ALL SELECT 3 UNION ALL SELECT 4 UNION ALL SELECT 5 UNION ALL SELECT 6 UNION ALL SELECT 7 UNION ALL SELECT 8 UNION ALL SELECT 9)'
    sql(f"""INSERT INTO component_inspection.passages(work_order_id,component_type,created_at,
        final_judgment,finalization_source,request_id,payload_hash)
        SELECT 1,'MCP3008','2006-01-01 16:00:00',NULL,'VISION_PC',
        CONCAT('stats-limit-',a.n+10*b.n+100*c.n+1000*d.n+10000*e.n),REPEAT('c',64)
        FROM {digits} a CROSS JOIN {digits} b CROSS JOIN {digits} c CROSS JOIN {digits} d CROSS JOIN {digits} e LIMIT 10001;""")
    limit_day = dict(from_date='2006-01-02',to_date='2006-01-02')
    code, body = get(**limit_day)
    check(code == 503 and body['code'] == 'STATISTICS_RESULT_LIMIT', '1만 초과 부분 성공 금지')
    sql("UPDATE component_inspection.passages SET created_at='2006-01-02 16:00:00' WHERE request_id='stats-limit-0';")
    boundary = get(**limit_day)[1]
    check(boundary['counts']['total_count'] == boundary['counts']['pending_count'] == 10000, '정확히1만 제품 허용')
    check(boundary['components'][0]['defect_types'][0]['defect_rate_percent'] is None, '대량 미완료 기록은 불량0%로 표시하지 않음')
    sql("CREATE USER 'stats_denied'@'127.0.0.1' IDENTIFIED BY '';")
    start_api(user='stats_denied',quality=False)
    code, body = get()
    check(code == 503 and body['code'] == 'STATISTICS_DATABASE_UNAVAILABLE', '읽기 권한 실패를0건으로 숨기지 않음')
    print('기간 통계 SQL/HTTP·기존 이력 대조·수동갱신·읽기전용·1만제품 경계 시험 완료',flush=True)
