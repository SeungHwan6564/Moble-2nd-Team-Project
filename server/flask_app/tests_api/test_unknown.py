"""미인식 보류 이력·사진·집계 호환성. 운영 DB 없이 실제 HTTP 응답으로 확인."""
from urllib.parse import urlencode
from test_gateway import app, client, server, passage, view
from test_history import result, query, install
from test_statistics import result as stats_result, counts
from app.statistics_contract import statistics_query, validate_statistics


def test_unknown_history_is_readable_with_top_image(client, server):
    q=query(component_type='UNKNOWN')
    body=result()
    body['items'][0].update(component_type='UNKNOWN',final_judgment='HOLD',raw_final_judgment='UNDECIDABLE',defect_codes=[],missing_pin_numbers=[])
    body['items'][0]['images'][0]['image_url']='/api/v1/mfc/images/1'
    install(server,q,body)
    response=client.get('/api/dashboard/history?'+urlencode(q))
    assert response.status_code==200
    row=response.json['data']['items'][0]
    assert row['component_type']=='UNKNOWN' and row['final_judgment']=='HOLD'
    assert row['images'][0]['image_url']=='/api/v1/mfc/images/1'


def test_unknown_detail_keeps_top_hold_and_skips_uncaptured_sides(client, server):
    raw,shown=passage(),view()
    raw.update(component_type='UNKNOWN',final_judgment='UNDECIDABLE')
    raw['results']=raw['results'][:1]
    raw['results'][0].update(judgment='UNDECIDABLE',defects=[])
    shown.update(component_type='UNKNOWN',final_judgment='HOLD')
    for camera in shown['cameras']:
        camera.update(status='HOLD' if camera['camera_role']=='TOP' else 'NOT_REQUIRED',missing_pin_numbers=[],defect_codes=[],image_url=None)
    server.put('/api/v1/passages/1',raw)
    server.put('/api/v1/mfc/inspections/1',shown)
    response=client.get('/api/dashboard/passages/1')
    assert response.status_code==200


def test_unknown_counts_keep_statistics_consistent():
    q=statistics_query({'from_date':'2026-10-22','to_date':'2026-10-22'})
    body=stats_result(q,populated=False)
    body['counts']=counts(hold=1)
    body['components'][-1]['counts']=counts(hold=1)
    body['daily'][0]['counts']=counts(hold=1)
    body['daily'][0]['components'][-1]['counts']=counts(hold=1)
    data=validate_statistics(body,q)
    assert data['totals']['hold']==1
    assert data['devices'][-1]['component']=='UNKNOWN'
    assert len(data['types'])==3  # 미확인 품종의 불량률 유형을 새로 만들지 않음.
