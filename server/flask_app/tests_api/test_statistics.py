"""Statistics HTTP contract tests. Isolated responses; no operational DB or fixtures."""
import copy
from datetime import date, timedelta
from urllib.parse import urlencode

import pytest

from app.statistics_contract import KINDS, statistics_query
from test_gateway import app, client, server


def counts(normal=0, defect=0, hold=0, pending=0):
    return dict(total_count=normal + defect + hold + pending, pass_count=normal,
                defect_count=defect, hold_count=hold, pending_count=pending)


def component(kind, populated=False):
    c = counts(1, 1, 1, 1) if populated else counts()
    return {"component_type": kind, "counts": c, "defect_types": [
        {"defect_type": key, "valid_count": 2 if populated else 0,
         "defect_count": 1 if populated and key == "MCP_PIN_MISSING" else 0,
         "excluded_count": 2 if populated else 0,
         "defect_rate_percent": (50 if key == "MCP_PIN_MISSING" else 0) if populated else None,
         "sample_status": "AVAILABLE" if populated else "NO_VALID_DATA"} for key in KINDS[kind]]}


def result(q, populated=True):
    wanted = [q['component_type']] if 'component_type' in q else list(KINDS)
    parts = [component(k, populated and k == 'MCP3008') for k in wanted]
    c = counts(1, 1, 1, 1) if populated and 'MCP3008' in wanted else counts()
    daily = []
    start, end = date.fromisoformat(q['from_date']), date.fromisoformat(q['to_date'])
    while start <= end:
        first = not daily
        daily.append({'date': start.isoformat(), 'counts': copy.deepcopy(c) if first else counts(),
                      'components': copy.deepcopy(parts) if first else [component(k) for k in wanted]})
        start += timedelta(days=1)
    return dict(data_source='DATABASE', generated_at='2026-10-22T03:00:00+00:00',
                time_basis='PASSAGE_CREATED_AT_UTC', timezone='Asia/Seoul',
                from_date=q['from_date'], to_date=q['to_date'], source_filter=q['source'],
                component_filter=q.get('component_type'), maximum_days=31, maximum_products=10000,
                snapshot_max_passage_id=31 if populated else 0, refresh_mode='MANUAL',
                validity_policy='WHOLE_PRODUCT_VALID_REQUIRED', counts=c, components=parts, daily=daily)


def install(server, params=None, populated=True, **kwargs):
    q = statistics_query(params or {'from_date': '2026-10-22', 'to_date': '2026-10-22'})
    body = result(q, populated)
    server.put('/api/v1/statistics/inspections?' + urlencode(q), body, **kwargs)
    return q, body


def get(client, q):
    return client.get('/api/dashboard/statistics?' + urlencode(q))


def test_one_get_same_snapshot_preserves_server_counts_rates_no_history_scan(client, server):
    q, _ = install(server)
    response = get(client, q)
    assert response.status_code == 200
    data = response.json['data']
    assert data['totals'] == {'inspected': 4, 'normal': 1, 'defect': 1, 'hold': 1, 'pending': 1}
    assert data['types'][0]['rate'] == 0 and data['types'][1]['rate'] == 50
    assert data['types'][1]['valid'] == 2 and data['types'][1]['excluded'] == 2
    assert data['types'][2]['rate'] is None
    assert data['daily'][0]['rates'][0] == {'type':'MCP_LABEL_MISSING','value':0,'valid':2,'defect':0}
    assert data['daily'][0]['rates'][1] == {'type':'MCP_PIN_MISSING','value':50,'valid':2,'defect':1}
    assert data['daily'][1]['rates'][0] == {'type':'CAM_LENS_MISSING','value':None,'valid':0,'defect':0}
    assert data['generatedAt'] == '2026-10-22T03:00:00+00:00'
    assert len(server.requests) == 1 and server.requests[0] == ('GET', '/api/v1/statistics/inspections?' + urlencode(q))
    assert response.headers['Cache-Control'] == 'no-store'


def test_default_today_real_source_and_empty_success(client, server):
    q, _ = install(server, statistics_query({}), populated=False)
    response = client.get('/api/dashboard/statistics')
    assert response.status_code == 200
    data = response.json['data']
    assert data['totals']['inspected'] == 0 and all(t['rate'] is None for t in data['types'])
    assert data['range'] == {'from': q['from_date'], 'to': q['to_date'], 'source': 'VISION_PC', 'component': 'all'}


def test_31_inclusive_days_past_dates_daily_empty_days_included(client, server):
    q, _ = install(server, dict(from_date='2024-02-01', to_date='2024-03-02', component_type='MCP3008', source='all'))
    response = get(client, q)
    assert response.status_code == 200
    daily = response.json['data']['daily']
    assert len(daily) == 31 and daily[28]['day'] == '2024-02-29'
    assert daily[-1]['normal'] == 0 and daily[-1]['rates'][0]['value'] is None


@pytest.mark.parametrize('query', [
    'from_date=2026-10-01&to_date=2026-11-01', 'from_date=2026-10-21',
    'from_date=2026-02-30&to_date=2026-03-01', 'from_date=2026-10-22&to_date=2026-10-21',
    'source=', 'source=DEMO', 'source=all&source=VISION_PC', 'component_type=all',
    'page=1', 'snapshot_max_passage_id=1', 'final_judgment=PASS', 'from_date=&to_date=',
])
def test_invalid_query_never_calls_api(client, server, query):
    assert client.get('/api/dashboard/statistics?' + query).status_code == 400
    assert not server.requests


@pytest.mark.parametrize('change', [
    lambda v: v.update(timezone='UTC'), lambda v: v.update(data_source='DEMO'),
    lambda v: v.update(generated_at='2026-10-22T03:00:00'), lambda v: v.update(from_date='2026-10-21'),
    lambda v: v.update(source_filter='all'), lambda v: v.update(refresh_mode='AUTO'),
    lambda v: v.update(validity_policy='PARTIAL_VALID'), lambda v: v.update(maximum_products=10001),
    lambda v: v['counts'].update(total_count=10001), lambda v: v['counts'].update(pass_count=True),
    lambda v: v['components'].append(copy.deepcopy(v['components'][0])),
    lambda v: v['components'][0]['defect_types'][0].update(defect_rate_percent=None),
    lambda v: v['components'][1]['defect_types'][0].update(defect_rate_percent=0),
    lambda v: v['components'][0]['defect_types'][1].update(defect_count=3),
    lambda v: v['components'][0]['defect_types'][1].update(excluded_count=0),
    lambda v: v.update(daily=[]), lambda v: v['daily'][0].update(date='2026-10-21'),
    lambda v: v['daily'][0]['counts'].update(pass_count=0, total_count=3),
])
def test_invalid_or_partial_response_is_error_not_zero(client, server, change):
    q, body = install(server)
    change(body)
    server.put('/api/v1/statistics/inspections?' + urlencode(q), body)
    response = get(client, q)
    assert response.status_code == 502 and response.json['error']['code'] == 'API_BAD_RESPONSE'
    assert 'data' not in response.json


@pytest.mark.parametrize('status,code,expected', [
    (400, 'INVALID_STATISTICS_FILTER', 'INVALID_STATISTICS_FILTER'),
    (400, 'STATISTICS_RANGE_LIMIT', 'STATISTICS_RANGE_LIMIT'),
    (503, 'STATISTICS_RESULT_LIMIT', 'STATISTICS_RESULT_LIMIT'),
    (503, 'STATISTICS_DATABASE_UNAVAILABLE', 'STATISTICS_DATABASE_UNAVAILABLE'),
    (503, 'STATISTICS_DATA_INVALID', 'STATISTICS_DATA_INVALID'),
    (503, 'DATABASE_UNAVAILABLE', 'DATABASE_UNAVAILABLE'),
    (404, 'PASSAGE_NOT_FOUND', 'STATISTICS_API_NOT_APPLIED'),
    (403, 'FORBIDDEN', 'API_ACCESS_DENIED'),
])
def test_errors_sanitized_and_no_zero_or_demo_fallback(client, server, status, code, expected):
    q, _ = install(server)
    server.put('/api/v1/statistics/inspections?' + urlencode(q), {'code': code, 'message': 'secret-password SQL'}, status=status)
    response = get(client, q)
    assert response.status_code == status and response.json['error']['code'] == expected
    assert 'secret-password' not in response.text and 'data' not in response.json


def test_non_json_response_and_write_rejected(client, server):
    q, _ = install(server)
    server.put('/api/v1/statistics/inspections?' + urlencode(q), b'<html>error</html>', mime='text/html')
    assert get(client, q).status_code == 502
    before = len(server.requests)
    assert client.post('/api/dashboard/statistics', json={}).status_code == 405
    assert len(server.requests) == before


def test_ui_keeps_statistics_on_analytics_and_removes_overview_summary(client, server):
    overview, analytics = client.get('/overview').text, client.get('/analytics').text
    assert 'data-period-statistics' not in overview and 'period_statistics.js' not in overview
    assert 'id="record-title"' in overview and 'id="connection-open"' not in overview
    assert analytics.index('data-stats-device="MCP3008"') < analytics.index('data-stats-device="CAMERA_MODULE"')
    assert analytics.index('data-period-statistics') < analytics.index('id="workspace-cameras"') < analytics.index('id="quality-summary"')
    assert 'data-stats-rate-chart' in analytics and 'data-stats-daily' in analytics
    assert not server.requests
