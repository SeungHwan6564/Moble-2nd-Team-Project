"""submission_mysql_checks.py --quality에서만 실행. 격리된 신규 MySQL 시험 DB를 사용한다."""
import concurrent.futures
import time
import uuid


def run(sql, start_api, api, check):
    get = lambda path: api('GET', '/api/v1/quality/' + path)
    post = lambda path, body=None: api('POST', '/api/v1/quality/' + path, body)
    check(get('summary')[1]['code'] == 'QUALITY_DISABLED', '품질 기본 비활성')
    # 앞선 검사 시험 자료는 이 구간에서만 SIMULATOR로 분리한다. 실제 DB에는 실행하지 않는다.
    sql("UPDATE component_inspection.passages SET finalization_source='SIMULATOR';")
    status, work = api('POST', '/api/v1/work-orders/start', dict(request_id=uuid.uuid4().hex, name='품질 시험 작업'))
    check(status == 201, '품질 시험 작업 생성')
    work_id = work['work_order']['work_order_id']

    def seed(index, pin=False, module=False, top=False, source='VISION_PC', age=0, hold=False):
        component = 'RASPBERRY_PI_CAMERA_MODULE' if module else 'MCP3008'
        final = 'UNDECIDABLE' if hold else 'NG' if pin or top else 'OK'
        statements = [f"""INSERT INTO component_inspection.passages(work_order_id,component_type,created_at,
            final_judgment,finalization_source,request_id,payload_hash)
            VALUES({work_id},'{component}',DATE_SUB(UTC_TIMESTAMP(6),INTERVAL {age} MINUTE),
            '{final}','{source}','quality-p-{index}',REPEAT('a',64));SET @p=LAST_INSERT_ID();"""]
        roles = ['TOP'] if module else ['TOP', 'LEFT', 'RIGHT']
        for role in roles:
            bad = top if role == 'TOP' else pin and role == 'LEFT'
            judgment = 'UNDECIDABLE' if hold and role == 'TOP' else 'NG' if bad else 'OK'
            statements.append(f"""INSERT INTO component_inspection.inspection_results(passage_id,position,
                inspection_item,judgment,criteria_version,source,inspected_at,received_at,request_id,payload_hash)
                VALUES(@p,'{role}','QUALITY_TEST','{judgment}','quality-test','{source}',UTC_TIMESTAMP(6),
                UTC_TIMESTAMP(6),'quality-r-{index}-{role}',REPEAT('b',64));SET @r=LAST_INSERT_ID();""")
            if bad:
                defect = ('LENS_MISSING' if module else 'LABEL_MISSING') if role == 'TOP' else 'PIN_MISSING'
                pins = ['NULL'] if role == 'TOP' else ['3', '6']
                for number in pins:
                    statements.append(f"INSERT INTO component_inspection.defect_details(inspection_result_id,defect_type,pin_number) VALUES(@r,'{defect}',{number});")
        return ''.join(statements)

    sql(''.join(seed(i, pin=i <= 3) for i in range(1, 101)))
    sql(seed(201, hold=True) + seed(202, source='SIMULATOR', pin=True) + seed(203, age=61, pin=True))
    start_api(quality=True)
    summary = get('summary')[1]
    pin = next(x for x in summary['items'] if x['defect_type'] == 'MCP_PIN_MISSING')
    check(summary['policy_status'] == 'TEMPORARY', '임시 정책 표시')
    check([(x['process_code'], x['process_name']) for x in summary['items']] == [
        ('LABEL_APPLICATION', '라벨 부착 공정'), ('LEAD_PROCESSING', '리드 가공 공정'),
        ('LENS_ASSEMBLY', '렌즈 조립 공정')], '확정3개 공정명 summary JSON')
    check(pin['valid_count'] == 100 and pin['defect_count'] == 3 and pin['excluded_count'] == 1, '시간·출처·HOLD제외·다중핀 제품 집계')
    check(pin['severity'] == 'WARNING' and pin['defect_rate_percent'] == 3, '3퍼센트 주의 API')
    check(summary['items'][2]['sample_status'] == 'COLLECTING' and summary['items'][2]['severity'] is None, '비대상 품종 최소 표본 미달')
    check(sql('SELECT COUNT(*) FROM component_inspection.alert_rules;') == '0', 'GET은 규칙·알림을 생성하지 않음')
    evaluated = post('evaluations')[1]
    check(evaluated['created_count'] == 1 and evaluated['saved'], '주의 알림 최초 발생')
    alerts = get('alerts')[1]['items']
    check(len(alerts) == 1 and alerts[0]['severity'] == 'WARNING', '활성 알림 조회')
    check(alerts[0]['process_name'] == '리드 가공 공정' and '리드 가공 공정' in alerts[0]['title']
          and '리드 가공 공정' in alerts[0]['check_guide'], '신규 알림의 공정명·제목·점검 안내 보존')
    alert_id = alerts[0]['alert_id']
    repeat = post('evaluations')[1]
    check(repeat['created_count'] == 0 and repeat['updated_count'] == 1, '같은 활성 알림 중복 발생 방지')
    sql('UPDATE component_inspection.alert_rules SET enabled=0;')
    paused = post('evaluations')[1]
    check(paused['created_count'] == 0 and paused['updated_count'] == 0, 'DB에서 중지한 전용 규칙 보존')
    sql('UPDATE component_inspection.alert_rules SET enabled=1;')
    request = dict(request_id=uuid.uuid4().hex, actor='local-test', note='주의 확인')
    check(post(f'alerts/{alert_id}/acknowledgements', request)[1]['alert']['status'] == 'ACKNOWLEDGED', '읽음 처리')
    check(post(f'alerts/{alert_id}/acknowledgements', request)[1]['code'] == 'ALREADY_APPLIED', '확인 재전송')
    check(sql('SELECT COUNT(*) FROM component_inspection.alert_actions;') == '1', '확인 이력 중복 방지')
    check(post(f'alerts/{alert_id}/acknowledgements', dict(request, note='다른 내용'))[0] == 409, '조치UUID 내용 충돌')
    sql("""UPDATE component_inspection.passages p JOIN component_inspection.inspection_results r ON r.passage_id=p.id
        SET p.final_judgment='NG',r.judgment='NG' WHERE p.request_id IN ('quality-p-4','quality-p-5') AND r.position='LEFT';
        INSERT INTO component_inspection.defect_details(inspection_result_id,defect_type,pin_number)
        SELECT r.id,'PIN_MISSING',3 FROM component_inspection.inspection_results r
        JOIN component_inspection.passages p ON p.id=r.passage_id
        WHERE p.request_id IN ('quality-p-4','quality-p-5') AND r.position='LEFT';""")
    check(post('evaluations')[1]['created_count'] == 0, '5퍼센트 승격은 같은 알림')
    upgraded = get('alerts')[1]['items'][0]
    check(upgraded['severity'] == 'INSPECTION_REQUEST' and upgraded['status'] == 'OPEN' and upgraded['acknowledged_at'] is None, '확인된 주의에서 점검 요청 승격·재확인')
    check(sql('SELECT severity FROM component_inspection.alerts LIMIT 1;') == 'INSPECTION', 'DB16자 제한과 API이름 변환')
    ack = dict(request_id=uuid.uuid4().hex, actor='local-test', note='점검 요청 확인')
    post(f'alerts/{alert_id}/acknowledgements', ack)
    resolve = dict(request_id=uuid.uuid4().hex, actor='local-test', note='점검 후 해제')
    resolved = post(f'alerts/{alert_id}/resolutions', resolve)[1]
    check(resolved['alert']['status'] == 'RESOLVED', '수동 해제')
    replay = post(f'alerts/{alert_id}/resolutions', resolve)[1]
    check(replay['code'] == 'ALREADY_APPLIED' and replay['alert']['resolved_at'] == resolved['alert']['resolved_at'], '해제 재전송·최초시각 유지')
    check(not get('alerts')[1]['items'], '해제 기록은 기본 활성 목록에서 제외')
    check(post('evaluations')[1]['created_count'] == 0, '같은 자료는 해제 직후 재발하지 않음')
    check(len(get('alerts?status=all')[1]['items']) == 1, '이력 보존')
    check(post(f'alerts/{alert_id}/acknowledgements', dict(request, request_id=uuid.uuid4().hex))[0] == 409, '해제 알림 새 확인 거절')
    sql(seed(204))
    check(post('evaluations')[1]['created_count'] == 1, '새 유효 제품 이후 계속 초과하면 새 알림')
    active = get('alerts')[1]['items'][0]['alert_id']
    check(sql('SELECT COUNT(*) FROM component_inspection.alert_rules;') == '1', '같은 정책 규칙 재사용')
    check(get('alerts?limit=0')[0] == 400 and get('alerts?limit=101')[0] == 400, '목록 제한 검증')
    check(get('alerts?status=bad')[0] == 400, '목록 상태 검증')
    check(post('alerts/999999/acknowledgements', dict(ack, request_id=uuid.uuid4().hex))[0] == 404, '없는 알림')
    check(post('alerts/0/acknowledgements', ack)[0] == 400, '알림 번호 검증')
    check(post(f'alerts/{active}/acknowledgements', dict(actor='x', note='no id'))[0] == 400, '조치 DTO 검증')
    check(post(f'alerts/{active}/acknowledgements', dict(request_id=uuid.uuid4().hex, actor=' ', note=' '))[0] == 400, '공백 조치 거절')
    # 이력INSERT 실패 후 상태UPDATE도 롤백되는지 실제SQL로 확인한다.
    sql("CREATE TRIGGER component_inspection.quality_fail_action BEFORE INSERT ON component_inspection.alert_actions FOR EACH ROW SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='quality test rollback';")
    fail = dict(request_id=uuid.uuid4().hex, actor='local-test', note='실패 시험')
    check(post(f'alerts/{active}/acknowledgements', fail)[0] == 503, '이력 실패 응답')
    check(next(x for x in get('alerts')[1]['items'] if x['alert_id'] == active)['status'] == 'OPEN', '조치 중간 실패 전체 롤백')
    sql('DROP TRIGGER component_inspection.quality_fail_action;')
    same = dict(request_id=uuid.uuid4().hex, actor='local-test', note='동시 확인')
    with concurrent.futures.ThreadPoolExecutor(max_workers=5) as pool:
        replies = list(pool.map(lambda _: post(f'alerts/{active}/acknowledgements', same), range(5)))
    check(all(s == 200 for s, _ in replies), '동시 확인 요청 모두 성공')
    check(sql(f"SELECT COUNT(*) FROM component_inspection.alert_actions WHERE request_id='{same['request_id']}';") == '1', '동시 확인 한 이력')
    sql(''.join(seed(300 + i, module=True, top=i <= 5) for i in range(1, 101)))
    check(post('evaluations')[1]['created_count'] == 1, '렌즈 불량 별도 알림')
    module = next(x for x in get('summary')[1]['items'] if x['component_type'] == 'CAMERA_MODULE')
    check(module['valid_count'] == 100 and module['defect_count'] == 5 and module['severity'] == 'INSPECTION_REQUEST', '모듈 분모·렌즈5퍼센트')
    start_api(quality=True)  # API 재시작 후에도 기존 알림·조치가 유지된다.
    check(post(f'alerts/{active}/acknowledgements', same)[1]['code'] == 'ALREADY_APPLIED', '재시작 후 조치 중복 방지')
    rows = sql('SELECT COUNT(*) FROM component_inspection.alerts;')
    with concurrent.futures.ThreadPoolExecutor(max_workers=5) as pool:
        replies = list(pool.map(lambda _: post('evaluations'), range(5)))
    check(all(s == 200 for s, _ in replies) and sql('SELECT COUNT(*) FROM component_inspection.alerts;') == rows, '동시 평가·중복 알림 방지')
    # 실제 주기 평가가 새 자료를 발견하고 WARNING→점검 요청으로 승격하는지 확인한다.
    start_api(quality=True, auto=True)
    sql(seed(205, pin=True))
    for _ in range(100):
        found = next(x for x in get('alerts')[1]['items'] if x['alert_id'] == active)
        if found['severity'] == 'INSPECTION_REQUEST' and found['status'] == 'OPEN': break
        time.sleep(.1)
    else: raise AssertionError('주기 평가 승격 시간 초과')
    check(True, '자동 주기 평가로 신규 제품·알림 승격 반영')
    start_api()
    check(get('summary')[1]['code'] == 'QUALITY_DISABLED', '기본 비활성 재확인')
    print('품질 집계·알림 SQL/HTTP·주기 평가 시험 완료', flush=True)
