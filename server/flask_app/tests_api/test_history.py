"""HTTP-only history/CSV contract checks; fixtures never touch the operational DB."""
import copy
from urllib.parse import urlencode

import pytest

from test_gateway import app, client, server


def result(source="all", page=1, page_size=10, count=1, items=None):
    row = {"passage_id": 1, "work_order_id": 1, "inspection_id": "passage:1", "product_inspection_id": None,
           "source": "SIMULATOR", "component_type": "MCP3008", "created_at": "2026-10-20T01:30:00+00:00",
           "execution_status": "COMPLETED", "final_judgment": "DEFECT", "raw_final_judgment": "NG",
           "defect_codes": ["MCP_PIN_MISSING"], "missing_pin_numbers": [3, 6],
           "images": [{"camera_role": role, "image_url": None} for role in ("TOP", "LEFT", "RIGHT")]}
    return {"data_source": "DATABASE", "generated_at": "2026-10-21T09:00:00Z", "time_basis": "PASSAGE_CREATED_AT_UTC",
            "timezone": "Asia/Seoul", "from_date": "2026-10-20", "to_date": "2026-10-21", "source_filter": source,
            "snapshot_max_passage_id": 1, "page": page, "page_size": page_size, "total_count": count,
            "has_next": False, "items": [row] if items is None else items}


def query(**extra):
    return {"from_date": "2026-10-20", "to_date": "2026-10-21", "source": "all", **extra}


def install(server, params, response):
    from app.history_contract import history_query
    q = history_query(params)
    server.put('/api/v1/passages?' + urlencode(q), response)


def test_history_uses_one_list_get_no_detail_scan(client, server):
    q = query()
    install(server, q, result())
    response = client.get('/api/dashboard/history?' + urlencode(q))
    assert response.status_code == 200
    row = response.json['data']['items'][0]
    assert row['source'] == 'SIMULATOR' and row['missing_pin_numbers'] == [3, 6]
    assert len(server.requests) == 1 and server.requests[0][1].startswith('/api/v1/passages?')
    assert response.headers['Cache-Control'] == 'no-store'


def test_default_source_empty_list_never_inserts_fixture(client, server):
    q = {"from_date": "2026-10-20", "to_date": "2026-10-21"}
    data = result(source='VISION_PC', count=0, items=[])
    install(server, q, data)
    response = client.get('/api/dashboard/history?' + urlencode(q))
    assert response.status_code == 200 and response.json['data']['items'] == []
    assert 'source=VISION_PC' in server.requests[0][1]


def test_page_two_keeps_snapshot(client, server):
    first = result(page_size=1, count=2)
    first['snapshot_max_passage_id'] = 2
    first['items'][0].update(passage_id=2, inspection_id='passage:2')
    first['has_next'] = True
    q = query(page_size=1)
    install(server, q, first)
    assert client.get('/api/dashboard/history?' + urlencode(q)).json['data']['has_next'] is True
    second = result(page=2, page_size=1, count=2)
    second['snapshot_max_passage_id'] = 2
    q = query(page=2, page_size=1, snapshot_max_passage_id=2)
    install(server, q, second)
    assert client.get('/api/dashboard/history?' + urlencode(q)).status_code == 200
    assert 'snapshot_max_passage_id=2' in server.requests[-1][1]


@pytest.mark.parametrize('suffix',[
    'from_date=2026-10-21', 'from_date=2026-02-30&to_date=2026-03-01',
    'from_date=2026-10-22&to_date=2026-10-21', 'source=DEMO', 'page=0', 'page=true',
    'page_size=101','passage_id=-1','snapshot_max_passage_id=-1','final_judgment=NG',
    'execution_status=FAULT','component_type=BAD','url=http://example.invalid',
    'source=all&source=VISION_PC','page=1&page=2'])
def test_bad_filters_never_reach_api(client, server, suffix):
    assert client.get('/api/dashboard/history?' + suffix).status_code == 400
    assert not server.requests


@pytest.mark.parametrize('mutation',[
    lambda x:x.update(total_count=2), lambda x:x.update(has_next=True), lambda x:x.update(page=2),
    lambda x:x.update(source_filter='VISION_PC'), lambda x:x.update(timezone='UTC'),
    lambda x:x.update(generated_at='2026-10-21T09:00:00'),
    lambda x:x['items'][0].update(inspection_id='passage:99'),
    lambda x:x['items'][0].update(missing_pin_numbers=[17]),
    lambda x:x['items'][0].update(missing_pin_numbers=[3,3]),
    lambda x:x['items'][0].update(created_at='2026-10-19T14:59:59Z'),
    lambda x:x['items'][0]['images'][0].update(image_url='http://example.invalid/secret'),
    lambda x:x['items'][0].update(product_inspection_id='not-a-uuid'),
])
def test_malformed_list_does_not_display_as_valid(client, server, mutation):
    data = result();mutation(data);q = query();install(server,q,data)
    response = client.get('/api/dashboard/history?' + urlencode(q))
    assert response.status_code == 502 and response.json['error']['code'] == 'API_BAD_RESPONSE'


def test_duplicate_or_unordered_rows_rejected(client, server):
    data=result(page_size=2,count=2);data['items'].append(copy.deepcopy(data['items'][0]))
    q=query(page_size=2);install(server,q,data)
    assert client.get('/api/dashboard/history?'+urlencode(q)).status_code==502


def test_kst_date_boundary(client, server):
    data=result();data['items'][0]['created_at']='2026-10-19T15:00:00Z'
    q=query();install(server,q,data)
    assert client.get('/api/dashboard/history?'+urlencode(q)).status_code==200


def test_csv_is_fixed_get_server_content_bom_local_filename(client, server):
    path='/api/v1/passages/export.csv?date=2026-10-21&source=VISION_PC'
    body='회차,출처\r\n2,VISION_PC\r\n'.encode('utf-8-sig')
    server.put(path,body,mime='text/csv; charset=utf-8',headers={'Content-Disposition':'attachment; filename="untrusted.csv"'})
    response=client.get('/api/dashboard/export.csv?date=2026-10-21')
    assert response.status_code==200 and response.data==body
    assert response.headers['Content-Disposition'].endswith('inspection_history_2026-10-21_VISION_PC.csv')
    assert server.requests==[('GET',path)]
    assert response.content_type=='text/csv; charset=utf-8'


@pytest.mark.parametrize('q',['','date=2026-02-30','date=2026-10-21&source=DEMO',
    'date=2026-10-21&source=all&source=VISION_PC','date=2026-10-21&page=1','date=2026-10-21&url=http://example.invalid'])
def test_csv_invalid_queries_are_local_errors(client, server, q):
    assert client.get('/api/dashboard/export.csv?'+q).status_code==400
    assert not server.requests


@pytest.mark.parametrize('body,mime',[(b'<html>failure</html>','text/html'),(b'{"error":"bad"}','application/json'),
    (b'\xff\xfe','text/csv'),(b'<html>bad</html>','text/csv'),(b'','text/csv')])
def test_csv_never_downloads_wrong_response(client, server, body, mime):
    server.put('/api/v1/passages/export.csv?date=2026-10-21&source=VISION_PC',body,mime=mime)
    response=client.get('/api/dashboard/export.csv?date=2026-10-21')
    assert response.status_code==502 and 'Content-Disposition' not in response.headers


def test_csv_size_limit_no_partial_file(app, client, server):
    app.extensions['inspection_api'].CSV_LIMIT=10
    server.put('/api/v1/passages/export.csv?date=2026-10-21&source=all',b'column\r\nmore-than-limit\r\n',mime='text/csv')
    response=client.get('/api/dashboard/export.csv?date=2026-10-21&source=all')
    assert response.status_code==502 and 'Content-Disposition' not in response.headers


def test_history_failure_sanitized_and_no_demo_fallback(client, server):
    from app.history_contract import history_query
    q=query();path='/api/v1/passages?'+urlencode(history_query(q))
    server.put(path,{'code':'DATABASE_UNAVAILABLE','message':'SQL password=do-not-forward'},status=503)
    response=client.get('/api/dashboard/history?'+urlencode(q))
    assert response.status_code==503 and 'do-not-forward' not in response.text
    assert server.requests==[('GET',path)]


def test_live_controls_and_preview_remain_separate(app, client, server):
    page=client.get('/inspections').text
    assert '<fieldset disabled>' not in page and 'live_history.js' in page
    assert 'id="history-source"' in page and 'id="csv-source"' in page
    assert '<select id="history-source">' in page
    assert '<select id="csv-source" name="source">' in page
    assert '<option value="SIMULATOR">' not in page
    assert '<option value="all">전체 · 시험 기록 포함</option>' in page
    analytics = client.get('/analytics').text
    assert '<select id="stats-source" data-stats-source>' in analytics
    assert '<option value="SIMULATOR">' not in analytics
    assert '<option value="all">전체 출처</option>' in analytics
    assert page.index('id="history-csv"')<page.index('최신순')
    assert 'value="FAULT"' not in page and '/preview/inspections.csv' not in page
    app.config['UI_PREVIEW_ENABLED']=True
    preview=client.get('/preview/inspections').text
    assert 'live_history.js' not in preview and '/preview/inspections.csv' in preview
    assert not server.requests
