"""격리된 신규 시험DB에서만 실행. 실제 Pi·운영 API에는 연결하지 않는다."""
import csv
import io
import json
import uuid
from urllib.parse import urlencode
from urllib.error import HTTPError
from urllib.request import urlopen


def run(sql, api, check, base_url):
    prefix = '/api/v1/passages'
    day = dict(from_date='2001-01-02', to_date='2001-01-02')

    def get(**filters):
        return api('GET', prefix + '?' + urlencode(dict(day, **filters)))

    def seed(at='2001-01-02 01:00:00', source='VISION_PC', module=False, status='OK', incomplete=False):
        key = uuid.uuid4().hex
        component = 'RASPBERRY_PI_CAMERA_MODULE' if module else 'MCP3008'
        source_sql = 'NULL' if source is None else "CONVERT(0x" + source.encode().hex() + " USING utf8mb4)"
        statements = [f"""INSERT INTO component_inspection.passages(work_order_id,component_type,created_at,
            final_judgment,finalization_source,request_id,payload_hash)
            VALUES(1,'{component}','{at}','{status}',{source_sql},'{key}',REPEAT('a',64));SET @hp=LAST_INSERT_ID();"""]
        roles = ['TOP'] if module or incomplete else ['TOP', 'LEFT', 'RIGHT']
        for role in roles:
            judgment = status if role == ('TOP' if module else 'LEFT') else 'OK'
            statements.append(f"""INSERT INTO component_inspection.inspection_results(passage_id,position,
                inspection_item,judgment,criteria_version,source,inspected_at,received_at,request_id,payload_hash)
                VALUES(@hp,'{role}','HISTORY_TEST','{judgment}','history-v1','VISION_PC','{at}',
                '{at}','{uuid.uuid4().hex}',REPEAT('b',64));SET @hr=LAST_INSERT_ID();""")
            if judgment == 'NG':
                if module:
                    statements.append("INSERT INTO component_inspection.defect_details(inspection_result_id,defect_type) VALUES(@hr,'LENS_MISSING');")
                else:
                    statements.append("INSERT INTO component_inspection.defect_details(inspection_result_id,defect_type,pin_number) VALUES(@hr,'PIN_MISSING',3),(@hr,'PIN_MISSING',6);")
        sql(''.join(statements))
        return int(sql(f"SELECT id FROM component_inspection.passages WHERE request_id='{key}';")), key

    before_start, _ = seed('2001-01-01 14:59:59.999999')
    first, key = seed('2001-01-01 15:00:00')
    bad, _ = seed('2001-01-02 14:59:59.999999', status='NG')
    after_end, _ = seed('2001-01-02 15:00:00')
    module, _ = seed(module=True)
    hold, _ = seed(status='UNDECIDABLE')
    pending, _ = seed(incomplete=True)
    simulation, _ = seed(source='SIMULATOR')
    unknown, _ = seed(source=None)
    dangerous = ' =SUM(1,2)"\nnext'
    unsafe, _ = seed(source=dangerous)
    for _ in range(12): seed()
    counts = sql('SELECT COUNT(*) FROM component_inspection.passages;')
    status, result = get(page_size=100)
    check(status == 200 and result['total_count'] == 17, '실제 출처 기본·전체 제품 수')
    ids = [x['passage_id'] for x in result['items']]
    check(first in ids and bad in ids and before_start not in ids and after_end not in ids, '한국 날짜 양끝 UTC 경계')
    check(ids == sorted(ids, reverse=True) and len(ids) == len(set(ids)), '회차 내림차순·핀/채널 중복 행 방지')
    pin = next(x for x in result['items'] if x['passage_id'] == bad)
    check(pin['missing_pin_numbers'] == [3, 6] and pin['defect_codes'] == ['MCP_PIN_MISSING'], '다중핀 요약')
    check(len(pin['images']) == 3 and all(x['image_url'] is None for x in pin['images']), '3채널 이미지 미준비 표시')
    check(next(x for x in result['items'] if x['passage_id'] == first)['product_inspection_id'] == key, '제품UUID와 표시ID 구분')
    detail = api('GET', prefix + f'/{first}')[1]
    check(detail['source'] == 'VISION_PC' and detail['product_inspection_id'] == key, '단건 출처 추가 호환')
    check(get(source='SIMULATOR')[1]['total_count'] == 1, '시험 출처 명시 조회')
    all_result = get(source='all', page_size=100)[1]
    check(all_result['total_count'] == 20 and any(x['source'] is None for x in all_result['items']), 'all 출처·미확인 출처 유지')
    check(get(component_type='CAMERA_MODULE')[1]['items'][0]['passage_id'] == module, '모듈 API 이름 변환')
    check(get(final_judgment='DEFECT')[1]['total_count'] == 1, '최종 표시 판정 필터')
    check(get(final_judgment='HOLD')[1]['items'][0]['passage_id'] == hold, '보류 필터')
    check(get(execution_status='PENDING')[1]['items'][0]['passage_id'] == pending, '미완료 필터')
    check(get(passage_id=bad)[1]['total_count'] == 1, '회차 번호 필터')
    page1 = get(page_size=5)[1]
    bound = page1['snapshot_max_passage_id']
    page2 = get(page=2, page_size=5, snapshot_max_passage_id=bound)[1]
    check(page1['has_next'] and not ({x['passage_id'] for x in page1['items']} & {x['passage_id'] for x in page2['items']}), '페이지 중복 없음')
    new, _ = seed()
    frozen = get(page_size=100, snapshot_max_passage_id=bound)[1]
    check(frozen['total_count'] == 17 and new not in [x['passage_id'] for x in frozen['items']], '신규 검사 중 페이지 상한 고정')
    check(get(page_size=100)[1]['total_count'] == 18, '새 조회는 신규 검사 포함')
    check(get(page=2147483647, page_size=100)[1]['items'] == [], '큰 페이지 곱셈 오버플로 방지')
    check(get(snapshot_max_passage_id=0)[1]['total_count'] == 0, '빈 ID상한')
    for query in ['from_date=2001-01-02', 'from_date=bad&to_date=2001-01-02',
                  'from_date=2001-01-03&to_date=2001-01-02', 'page=0', 'page_size=101',
                  'page=1&page=2', 'source=bad', 'source=vision_pc', 'component_type=bad',
                  'execution_status=FAULT', 'final_judgment=NG', 'unused=1', 'page=', 'snapshot_max_passage_id=2147483647']:
        check(api('GET', prefix + '?' + query)[0] == 400, '잘못된 필터 거부: ' + query)
    check(get(passage_id=2147483647)[1]['total_count'] == 0, '없는 회차 목록은 빈 성공')
    with urlopen(base_url + prefix + '/export.csv?date=2001-01-02', timeout=10) as response:
        raw = response.read()
        check(response.status == 200 and response.headers.get_content_type() == 'text/csv' and
              'attachment' in response.headers.get('Content-Disposition', ''), '실제CSV 다운로드 헤더')
    rows = list(csv.reader(io.StringIO(raw.decode('utf-8-sig'))))
    check(raw.startswith(b'\xef\xbb\xbf') and len(rows) == 19, 'CSV BOM·현재페이지 넘는 전체18제품')
    check(len({row[0] for row in rows[1:]}) == 18 and '2001-01-02' in rows[1][4], 'CSV 제품 중복·한국시간')
    with urlopen(base_url + prefix + '/export.csv?date=2001-01-02&source=all', timeout=10) as response:
        all_rows = list(csv.reader(io.StringIO(response.read().decode('utf-8-sig'))))
    check(any(row[-1] == "'" + dangerous for row in all_rows[1:]), 'CSV 수식·인용·개행 셀 보호')
    with urlopen(base_url + prefix + '/export.csv?date=2001-01-05', timeout=10) as response:
        check(len(list(csv.reader(io.StringIO(response.read().decode('utf-8-sig'))))) == 1, '빈 날짜 CSV 헤더만')
    for query in ['', '?date=bad', '?date=2001-01-02&page=1', '?date=2001-01-02&date=2001-01-03']:
        check(api('GET', prefix + '/export.csv' + query)[0] == 400, 'CSV 입력 엄격 검증')
    def export(**filters):
        with urlopen(base_url + prefix + '/export.csv?' + urlencode(filters), timeout=15) as response:
            payload = response.read()
            check(response.status == 200 and response.headers.get_content_type() == 'text/csv'
                  and 'no-store' in response.headers.get('Cache-Control', ''), '기간 CSV 성공 헤더')
            return list(csv.reader(io.StringIO(payload.decode('utf-8-sig')))), response.headers

    period = dict(from_date='2001-01-02', to_date='2001-01-03', snapshot_max_passage_id=bound)
    for extra in [{}, dict(component_type='MCP3008'), dict(component_type='CAMERA_MODULE'),
                  dict(final_judgment='DEFECT'), dict(final_judgment='HOLD'), dict(final_judgment='PASS'),
                  dict(execution_status='PENDING'), dict(execution_status='COMPLETED'),
                  dict(passage_id=bad), dict(passage_id=2147483647), dict(snapshot_max_passage_id=0),
                  dict(source='all'), dict(source='SIMULATOR'),
                  dict(component_type='MCP3008', final_judgment='DEFECT', execution_status='COMPLETED')]:
        filters = dict(period, **extra)
        listing = api('GET', prefix + '?' + urlencode(dict(filters, page=2, page_size=5)))[1]
        full = api('GET', prefix + '?' + urlencode(dict(filters, page_size=100)))[1]
        exported, headers = export(**filters)
        check(len(exported)-1 == listing['total_count'] == full['total_count'], '필터별 CSV 행수와 목록 전체 수량 일치')
        check([int(row[0]) for row in exported[1:]] == [row['passage_id'] for row in full['items']], '기간 CSV 회차·정렬·상한·KST 경계 일치')
        check(all(row[6] == view['final_judgment'] or row[6] == '' and view['final_judgment'] is None
                  for row, view in zip(exported[1:], full['items'])), '기간 CSV 표시 판정 일치')
        check('inspection_history_2001-01-02_2001-01-03_' in headers['Content-Disposition'], '기간 파일명')
        check(all(len(row) == 11 for row in exported), '기간 CSV 11열 유지')
    frozen_rows, _ = export(**dict(period, to_date='2001-01-02'))
    check(new not in [int(row[0]) for row in frozen_rows[1:]], '검색 이후 신규 회차는 기간 CSV 제외')
    check(len(export(**dict(period, from_date='2001-01-01', to_date='2001-01-31'))[0]) > 1, '기간 CSV31일 허용')
    for query, code in [
        ('from_date=2001-01-01&to_date=2001-02-01&snapshot_max_passage_id=0', 'CSV_RANGE_LIMIT'),
        ('from_date=2001-01-01&to_date=2001-01-01', 'INVALID_HISTORY_FILTER'),
        ('date=2001-01-02&from_date=2001-01-02&to_date=2001-01-02&snapshot_max_passage_id=0', 'INVALID_HISTORY_FILTER'),
        ('from_date=2001-01-02&to_date=2001-01-03&snapshot_max_passage_id=2147483647', 'INVALID_HISTORY_FILTER'),
        (urlencode(period)+'&page=1', 'INVALID_HISTORY_FILTER'),
        (urlencode(period)+'&page_size=5', 'INVALID_HISTORY_FILTER'),
        (urlencode(period)+'&source=', 'INVALID_HISTORY_FILTER'),
        (urlencode(period)+'&snapshot_max_passage_id=0', 'INVALID_HISTORY_FILTER')]:
        try: urlopen(base_url + prefix + '/export.csv?' + query, timeout=15)
        except HTTPError as error:
            with error:
                body = json.load(error)
                check(error.code == 400 and error.headers.get_content_type() == 'application/json'
                      and body['code'] == code and body['saved'] is False, '기간 오류는 JSON·파일 아님')
        else: raise AssertionError('잘못된 기간 CSV 허용: '+query)
    after = sql('SELECT COUNT(*) FROM component_inspection.passages;')
    check(int(after) == int(counts) + 1, '조회·CSV로 DB 기록 증가 없음')
    # 상한 초과를 일부 성공/불완전CSV로 숨기지 않는다. 새 시험 날짜에만 대량 행을 만든다.
    digits = '(SELECT 0 n UNION ALL SELECT 1 UNION ALL SELECT 2 UNION ALL SELECT 3 UNION ALL SELECT 4 UNION ALL SELECT 5 UNION ALL SELECT 6 UNION ALL SELECT 7 UNION ALL SELECT 8 UNION ALL SELECT 9)'
    sql(f"""INSERT INTO component_inspection.passages(work_order_id,component_type,created_at,
        final_judgment,finalization_source,request_id,payload_hash)
        SELECT 1,'MCP3008','2002-01-01 16:00:00',NULL,'VISION_PC',
        CONCAT('history-limit-',a.n+10*b.n+100*c.n+1000*d.n+10000*e.n),REPEAT('c',64)
        FROM {digits} a CROSS JOIN {digits} b CROSS JOIN {digits} c CROSS JOIN {digits} d CROSS JOIN {digits} e LIMIT 10001;""")
    query = '?from_date=2002-01-02&to_date=2002-01-02'
    check(api('GET', prefix + query)[1]['code'] == 'HISTORY_RESULT_LIMIT', '1만 초과 후보 목록 부분 성공 금지')
    check(api('GET', prefix + '/export.csv?date=2002-01-02')[1]['code'] == 'HISTORY_RESULT_LIMIT', '1만 초과 CSV 부분 파일 금지')
    limit_bound = int(sql('SELECT MAX(id) FROM component_inspection.passages;'))
    limited = dict(from_date='2002-01-02', to_date='2002-01-02', snapshot_max_passage_id=limit_bound, final_judgment='DEFECT')
    check(api('GET', prefix + '/export.csv?' + urlencode(limited))[1]['code'] == 'HISTORY_RESULT_LIMIT', '기간 CSV도 판정 필터 전 후보10,001회차 거부')
    sql("UPDATE component_inspection.passages SET created_at='2002-01-02 16:00:00' WHERE request_id='history-limit-0';")
    check(api('GET', prefix + query)[1]['total_count'] == 10000, '1만 제품 경계 정상 조회')
    limited.pop('final_judgment')
    check(len(export(**limited)[0])-1 == 10000, '기간 CSV 후보10,000회차 허용')
    print('검사 이력·검색·출처·실제CSV SQL/HTTP 시험 완료', flush=True)
