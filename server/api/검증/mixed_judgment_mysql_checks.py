"""격리 MySQL 시험의 마지막에 실행. 혼합 판정 저장·조회·통계·재전송을 함께 대조한다."""
import csv
import io
import uuid


def run(sql, start_api, api, check, new_meta, save, files, download):
    start_api()  # 자체 시험 API만 재시작. 다른 시험의 읽기 전용 계정·설정을 해제한다.
    status, current = api('GET', '/api/v1/work-orders/current')
    if status == 200:
        api('POST', f'/api/v1/work-orders/{current["work_order_id"]}/finish')
    status, work = api('POST', '/api/v1/work-orders/start', dict(
        request_id=uuid.uuid4().hex, name='혼합 판정 시험', recipe_version='mixed-v1'))
    check(status == 201, '혼합 판정 전용 작업 생성')
    work_id = work['work_order']['work_order_id']
    ids = []
    for top_bad in (True, False):
        meta = new_meta()
        meta['work_order_id'] = work_id
        cameras = meta['bundle']['cameras']
        for camera in cameras:
            camera['inspected_at'] = '2007-01-02T01:00:00Z'
        if top_bad:
            cameras[0].update(status='DEFECT', defects=[dict(defect_type='MCP_LABEL_MISSING')])
            cameras[1].update(status='HOLD', reason='uncertain')
            expected = 'LEFT:UNDECIDABLE,RIGHT:OK,TOP:NG'
        else:
            cameras[0].update(status='HOLD', reason='uncertain')
            cameras[1].update(status='DEFECT', defects=[dict(defect_type='MCP_PIN_MISSING', pin_number=3)])
            expected = 'LEFT:NG,RIGHT:OK,TOP:UNDECIDABLE'
        status, saved = save(meta, files)
        check(status == 201 and saved['final_judgment'] == 'DEFECT', '혼합 결과 신규 저장 DEFECT')
        passage = saved['passage_id']
        ids.append(passage)
        check(sql(f"SELECT CONCAT(final_judgment,':',final_policy_version) FROM component_inspection.passages WHERE id={passage};")
              == 'NG:bundle-defect-first-v1', 'DB 최종 NG·판정 정책 버전')
        check(sql(f"SELECT GROUP_CONCAT(CONCAT(position,':',judgment) ORDER BY position) FROM component_inspection.inspection_results WHERE passage_id={passage};")
              == expected, '채널별 NG·보류·정상 원본 보존')
        check(sql(f"SELECT JSON_UNQUOTE(JSON_EXTRACT(measurements,'$.reason')) FROM component_inspection.inspection_results WHERE passage_id={passage} AND judgment='UNDECIDABLE';")
              == 'uncertain', 'HOLD 사유 보존')
        check(sql(f"SELECT COUNT(*) FROM component_inspection.defect_details d JOIN component_inspection.inspection_results r ON r.id=d.inspection_result_id WHERE r.passage_id={passage};")
              == '1', '불량 상세 보존')
        view = api('GET', f'/api/v1/mfc/inspections/{passage}')[1]
        check(view['final_judgment'] == 'DEFECT' and 'HOLD' in [c['status'] for c in view['cameras']], 'MFC 조회도 DEFECT·개별 HOLD 유지')
        for camera in view['cameras']:
            check(download(camera['image_url'])[2] == dict(files)[camera['camera_role'].lower() + '_image'], '혼합 검사 PNG 조회')
        status, repeated = save(meta, files)
        check(status == 200 and repeated['passage_id'] == passage and repeated['final_judgment'] == 'DEFECT', '혼합 검사 동일 요청 재전송')
        if top_bad:
            historical = (meta, passage)

    history = api('GET', '/api/v1/passages?from_date=2007-01-02&to_date=2007-01-02&final_judgment=DEFECT')[1]
    check(history['total_count'] == 2 and {p['passage_id'] for p in history['items']} == set(ids), '이력 불량 필터와 신규 저장 판정 일치')
    raw = download('/api/v1/passages/export.csv?date=2007-01-02')[2]
    rows = list(csv.reader(io.StringIO(raw.decode('utf-8-sig'))))
    check(len(rows) == 3 and all(row[6:8] == ['DEFECT', 'NG'] for row in rows[1:]), 'CSV 표시 판정·DB 원문 일치')
    stats = api('GET', '/api/v1/statistics/inspections?from_date=2007-01-02&to_date=2007-01-02')[1]
    check(stats['counts'] == dict(total_count=2, pass_count=0, defect_count=2, hold_count=0, pending_count=0), '기간 수량에서 혼합 검사 DEFECT 집계')
    check(all(t['valid_count'] == 0 and t['excluded_count'] == 2 and t['defect_rate_percent'] is None
              for t in stats['components'][0]['defect_types']), '기존 유형별 분모의 HOLD 채널 제외 유지')

    # 이전 정책의 기록을 시험 DB에서만 재현. 재전송 때문에 과거 DB 판정을 덮어쓰지 않는다.
    meta, passage = historical
    sql(f"UPDATE component_inspection.passages SET final_judgment='UNDECIDABLE',final_policy_version='bundle-upload-v1' WHERE id={passage};")
    status, old = save(meta, files)
    check(status == 200 and old['passage_id'] == passage and old['final_judgment'] == 'HOLD', '과거 판정 재전송은 실제 저장 HOLD 반환')
    check(sql(f"SELECT CONCAT(final_judgment,':',final_policy_version) FROM component_inspection.passages WHERE id={passage};")
          == 'UNDECIDABLE:bundle-upload-v1', '과거 판정·정책 버전 덮어쓰기 없음')
    check(api('GET', f'/api/v1/mfc/inspections/{passage}')[1]['final_judgment'] == 'HOLD', '과거 HOLD 조회 보존')
    api('POST', f'/api/v1/work-orders/{work_id}/finish')
