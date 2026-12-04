"""신규 격리 MySQL의 빈 검사 테이블에서만 실행하는 최근 목록 계약 시험."""
import json
import uuid
from datetime import datetime


def run(sql, start_api, api, check, download):
    path = '/api/v1/mfc/inspections/recent'
    prefix = 'recent-' + uuid.uuid4().hex
    check(sql('SELECT COUNT(*) FROM component_inspection.passages;') == '0', '최근 목록 전용 빈 시험 DB')
    status, empty = api('GET', path)
    check(status == 200 and empty['items'] == [] and empty['count'] == 0 and empty['limit'] == 50, '빈 목록200·빈 배열')
    check(api('GET', '/api/v1/mfc/inspections/latest')[0] == 404, '기존 최신1건 빈404 유지')
    cases = ['module', 'pass', 'defect', 'hold', 'mixed_top', 'mixed_side', 'missing', 'duplicate', 'unfinalized', 'inconsistent']

    def seed(indices, source='VISION_PC', component=None):
        statements = []
        for index in indices:
            case = cases[index % len(cases)]
            product = component or ('RASPBERRY_PI_CAMERA_MODULE' if case == 'module' else 'MCP3008')
            final = 'NULL' if case == 'unfinalized' else "'UNDECIDABLE'" if case == 'hold' else "'NG'" if case in ['defect','mixed_top','mixed_side','duplicate'] else "'OK'"
            src = 'NULL' if source is None else "'" + source + "'"
            at = '2008-01-02 01:00:00.123456' if index % 2 == 0 else '1999-01-02 01:00:00.123456'
            statements.append(f"""INSERT INTO component_inspection.passages(work_order_id,component_type,created_at,final_judgment,finalization_source,request_id,payload_hash)
                VALUES(1,'{product}','{at}',{final},{src},'{prefix}-{index}',REPEAT('a',64));SET @rp=LAST_INSERT_ID();""")
            roles = ['TOP'] if case == 'module' else ['TOP','LEFT'] if case == 'missing' else ['TOP','LEFT','RIGHT']
            if case == 'duplicate': roles.append('LEFT')
            for role in roles:
                bad = role == 'LEFT' and case in ['defect','mixed_side','duplicate','inconsistent'] or role == 'TOP' and case == 'mixed_top'
                held = role == 'LEFT' and case in ['hold','mixed_top'] or role == 'TOP' and case == 'mixed_side'
                judgment = 'NG' if bad else 'UNDECIDABLE' if held else 'OK'
                statements.append(f"""INSERT INTO component_inspection.inspection_results(passage_id,position,inspection_item,judgment,criteria_version,source,inspected_at,received_at,request_id,payload_hash)
                    VALUES(@rp,'{role}','RECENT_TEST','{judgment}','recent-v1','VISION_PC','{at}','{at}','{uuid.uuid4().hex}',REPEAT('b',64));SET @rr=LAST_INSERT_ID();""")
                if bad:
                    if role == 'TOP':
                        statements.append("INSERT INTO component_inspection.defect_details(inspection_result_id,defect_type) VALUES(@rr,'LABEL_MISSING');")
                    else:
                        statements.append("INSERT INTO component_inspection.defect_details(inspection_result_id,defect_type,pin_number) VALUES(@rr,'PIN_MISSING',3),(@rr,'PIN_MISSING',6);")
        sql(''.join(statements))

    for indices, count in [([0],1), (range(1,49),49), ([49],50), ([50],50)]:
        seed(indices)
        status, body = api('GET', path)
        check(status == 200 and body['count'] == len(body['items']) == count, f'실제 대상{max(indices)+1}건 반환{count}건')
    expected_ids = [int(x) for x in sql(f"SELECT id FROM component_inspection.passages WHERE request_id LIKE '{prefix}-%' ORDER BY id DESC LIMIT 50;").splitlines()]
    # 더 큰 번호의 시험·누락 출처·미지원 품종을 넣어도 목록 대상에 섞이지 않는다.
    seed([60], 'SIMULATOR'); seed([61], None); seed([62], 'vision_pc')
    seed([63], component='UNSUPPORTED'); seed([64], component='mcp3008')
    before = sql("SELECT (SELECT COUNT(*) FROM component_inspection.passages),(SELECT COUNT(*) FROM component_inspection.inspection_results),(SELECT COUNT(*) FROM component_inspection.defect_details),(SELECT COUNT(*) FROM component_inspection.alerts);")
    status, body = api('GET', path)
    items = body['items']
    check([x['passage_id'] for x in items] == expected_ids, '회차번호 정렬·실제 출처·지원 품종만 포함')
    check(len(set(x['created_at'] for x in items)) < len(items) and any(a['created_at'] < b['created_at'] for a,b in zip(items,items[1:])), '동일/역전 시각에도 회차 정렬')
    check(set(body) == {'data_source','source_filter','limit','count','sort','time_basis','generated_at','items'}, '최상위 JSON 계약')
    check(body['data_source'] == 'DATABASE' and body['source_filter'] == 'VISION_PC' and body['sort'] == 'PASSAGE_ID_DESC' and body['time_basis'] == 'PASSAGE_CREATED_AT_UTC', '목록 범위·정렬·시각 기준')
    check(datetime.fromisoformat(body['generated_at'].replace('Z','+00:00')).utcoffset().total_seconds() == 0, '응답 UTC 시각')
    for item in items:
        check(set(item) == {'passage_id','inspection_id','component_type','execution_status','final_judgment','created_at'}, '목록 최소 필드·이미지 없음')
        detail = api('GET', f'/api/v1/mfc/inspections/{item["passage_id"]}')[1]
        check(all(item[field] == detail[field] for field in ['passage_id','inspection_id','component_type','execution_status','final_judgment']), '목록 판정·ID와 기존 상세 일치')
        check(datetime.fromisoformat(item['created_at'].replace('Z','+00:00')).utcoffset().total_seconds() == 0, '항목 시각 UTC 오프셋')
    check({x['final_judgment'] for x in items} == {'PASS','DEFECT','HOLD',None}, 'PASS/DEFECT/HOLD/null 모두 반환')
    check(any(x['component_type'] == 'CAMERA_MODULE' for x in items), '모듈 API 이름 변환')
    for limit in [1,49,50]:
        value = api('GET', path+f'?limit={limit}')[1]
        check(value['limit'] == limit and value['count'] == limit and [x['passage_id'] for x in value['items']] == expected_ids[:limit], 'limit1/49/50 일관성')
    invalid = ['limit=0','limit=51','limit=-1','limit=','limit=1.5','limit=x','limit=2147483648','limit=1&limit=2','LIMIT=1','source=all','page=1','limit=1&extra=1','limit=%201']
    for query in invalid:
        status, failure = api('GET', path+'?'+query)
        check(status == 400 and failure['code'] == 'INVALID_RECENT_FILTER', '잘못된 목록 조건400: '+query)
    _, headers, payload = download(path)
    check('no-store' in headers.get('Cache-Control','') and headers.get_content_type() == 'application/json', 'JSON·캐시 금지 헤더')
    check(json.loads(payload)['count'] == 50, '실제 JSON 직렬화')
    # 예전 회차도 기존 상세 API로 직접 선택할 수 있다.
    oldest = int(sql(f"SELECT id FROM component_inspection.passages WHERE request_id='{prefix}-0';"))
    check(oldest not in expected_ids and api('GET', f'/api/v1/mfc/inspections/{oldest}')[0] == 200, '최근50건 밖의 직접 회차 조회')
    after = sql("SELECT (SELECT COUNT(*) FROM component_inspection.passages),(SELECT COUNT(*) FROM component_inspection.inspection_results),(SELECT COUNT(*) FROM component_inspection.defect_details),(SELECT COUNT(*) FROM component_inspection.alerts);")
    check(before == after, '목록·상세 GET으로 DB 변경 없음')
    sql("CREATE USER 'recent_reader'@'127.0.0.1' IDENTIFIED BY ''; GRANT SELECT ON component_inspection.* TO 'recent_reader'@'127.0.0.1';")
    start_api(user='recent_reader')
    check(api('GET', path)[1]['count'] == 50, 'SELECT전용 계정 조회 가능')
    sql("CREATE USER 'recent_denied'@'127.0.0.1' IDENTIFIED BY '';")
    start_api(user='recent_denied')
    status, failure = api('GET', path)
    check(status == 503 and failure['code'] == 'DATABASE_UNAVAILABLE' and failure['status'] == 'UNAVAILABLE', 'DB 권한 실패503·빈 성공 금지')
    start_api()
    # 최초 저장·품질·이력 시험에 영향을 주지 않도록 이 함수의 격리 시험 행만 정리한다.
    sql(f"""USE component_inspection;
        DELETE d FROM component_inspection.defect_details d JOIN component_inspection.inspection_results r ON r.id=d.inspection_result_id JOIN component_inspection.passages p ON p.id=r.passage_id WHERE p.request_id LIKE '{prefix}-%';
        DELETE r FROM component_inspection.inspection_results r JOIN component_inspection.passages p ON p.id=r.passage_id WHERE p.request_id LIKE '{prefix}-%';
        DELETE FROM component_inspection.passages WHERE request_id LIKE '{prefix}-%';""")
    check(api('GET', path)[1]['items'] == [], '전용 시험 자료 정리 후 빈 목록')
    print('MFC 최근 목록 SQL/HTTP·0/1/49/50/51건·공통 상세·출처·권한 시험 완료', flush=True)
