"""Proposed period CSV: isolated HTTP only; no operational DB or API writes."""
from urllib.parse import urlencode

import pytest

from test_gateway import app, client, server
from app.history_contract import history_query
from app.validation import ApiError


HEADER = '회차번호,작업번호,제품UUID,품종,기록시각(KST),실행상태,표시판정,DB원문판정,불량코드,누락핀,출처\r\n'
ROW = '"2","1","","MCP3008","2026-10-21 09:10:00.000000 +09:00","COMPLETED","DEFECT","NG","MCP_PIN_MISSING","3;6","VISION_PC"\r\n'


def query(**extra):
    return {'from_date': '2026-10-20', 'to_date': '2026-10-22',
            'snapshot_max_passage_id': '38', **extra}


def install(server, q, body=None, status=200, mime='text/csv'):
    path='/api/v1/passages/export.csv?'+urlencode(history_query(q, export=True))
    server.put(path, (HEADER+ROW).encode('utf-8-sig') if body is None else body, status=status, mime=mime)
    return path


def test_period_parser_maps_all_filters_without_page_defaults():
    result=history_query(query(component_type='CAMERA_MODULE', final_judgment='HOLD',
                               execution_status='COMPLETED', passage_id='2'), export=True)
    assert result['source']=='VISION_PC' and result['snapshot_max_passage_id']==38
    assert result['passage_id']==2 and result['component_type']=='CAMERA_MODULE'
    assert 'page' not in result and 'page_size' not in result
    assert history_query({'date':'2026-10-20'}, export=True)=={'date':'2026-10-20','source':'VISION_PC'}


@pytest.mark.parametrize('q', [
    query(from_date='2026-10-01',to_date='2026-11-01'),
    query(from_date='2026-02-30'),query(from_date='2026-10-23'),
    query(from_date='0001-01-01'),query(to_date='9999-01-01'),
    query(date='2026-10-20'), query(page='1'),query(page_size='5'),
    query(source='DEMO'),query(source=''),query(final_judgment='NG'),query(execution_status='FAULT'),
    query(snapshot_max_passage_id='-1'),query(snapshot_max_passage_id='2147483648'),
    query(snapshot_max_passage_id=''),query(component_type=''),query(component_type='BAD'),
    {'from_date':'2026-10-20','to_date':'2026-10-22'},
    {'from_date':'2026-10-20','snapshot_max_passage_id':'38'},
    {'date':'2026-10-20','snapshot_max_passage_id':'38'},
])
def test_bad_period_query_fails_before_http(q):
    with pytest.raises(ApiError) as error:
        history_query(q,export=True)
    assert error.value.status==400


def test_period_allows_31_days_and_leap_day():
    assert history_query(query(from_date='2026-10-01',to_date='2026-10-31'),export=True)
    assert history_query(query(from_date='2024-02-29',to_date='2024-03-01'),export=True)
    assert history_query(query(snapshot_max_passage_id='0'),export=True)['snapshot_max_passage_id']==0


def test_period_transfers_one_server_file_and_uses_local_filename(client,server):
    q=query(component_type='MCP3008',final_judgment='DEFECT',source='all',passage_id='2')
    body=(HEADER+ROW).encode('utf-8-sig');path=install(server,q,body)
    response=client.get('/api/dashboard/export.csv?'+urlencode(q))
    assert response.status_code==200 and response.data==body
    assert response.headers['Content-Disposition'].endswith('inspection_history_2026-10-20_2026-10-22_all.csv')
    assert response.headers['Cache-Control']=='no-store'
    assert server.requests==[('GET',path)]


def test_empty_period_is_a_header_only_file_with_one_bom(client,server):
    q=query(snapshot_max_passage_id='0');install(server,q,HEADER.encode('utf-8'))
    response=client.get('/api/dashboard/export.csv?'+urlencode(q))
    assert response.status_code==200 and response.data==HEADER.encode('utf-8-sig')


@pytest.mark.parametrize('status',[201,202,204,206])
@pytest.mark.parametrize('mode',['period','day'])
def test_non_200_csv_never_becomes_a_successful_download(client,server,status,mode):
    q=query() if mode=='period' else {'date':'2026-10-21','source':'VISION_PC'}
    path=install(server,q,status=status)
    response=client.get('/api/dashboard/export.csv?'+urlencode(q))
    assert response.status_code==502 and response.json['error']['code']=='API_BAD_RESPONSE'
    assert 'Content-Disposition' not in response.headers
    assert server.requests==[('GET',path)]


def test_csv_status_guard_does_not_change_other_get_paths(app,server):
    server.put('/api/v1/health',{'status':'RUNNING'},status=206)
    assert app.extensions['inspection_api'].get_json('/api/v1/health')=={'status':'RUNNING'}
    assert server.requests==[('GET','/api/v1/health')]


@pytest.mark.parametrize('length',['exact','missing','short','long','invalid'])
def test_csv_declared_length_must_match_even_if_cut_at_a_valid_row_boundary(app,client,monkeypatch,length):
    from email.message import Message
    from io import BytesIO

    body=(HEADER+ROW).encode('utf-8-sig')
    response=BytesIO(body)
    response.status=200
    response.headers=Message()
    response.headers['Content-Type']='text/csv; charset=utf-8'
    values={'exact':str(len(body)),'short':str(len(body)-1),'long':str(len(body)+100),'invalid':'not-a-length'}
    if length!='missing':
        response.headers['Content-Length']=values[length]
    monkeypatch.setattr(app.extensions['inspection_api'].opener,'open',lambda *args,**kwargs:response)
    result=client.get('/api/dashboard/export.csv?'+urlencode(query()))
    if length in ('exact','missing'):
        assert result.status_code==200 and result.data==body
    else:
        assert result.status_code==502 and result.json['error']['code']=='API_BAD_RESPONSE'
        assert 'Content-Disposition' not in result.headers


@pytest.mark.parametrize('status,code',[(400,'CSV_RANGE_LIMIT'),(503,'CSV_SIZE_LIMIT'),
    (503,'HISTORY_RESULT_LIMIT'),(503,'HISTORY_DATABASE_UNAVAILABLE'),(503,'HISTORY_CONFIGURATION_INVALID')])
def test_period_errors_are_sanitized_without_day_fallback(client,server,status,code):
    q=query();path=install(server,q,{'code':code,'message':'SQL private=do-not-forward'},status,'application/json')
    response=client.get('/api/dashboard/export.csv?'+urlencode(q))
    assert response.status_code==status and response.json['error']['code']==code
    assert 'do-not-forward' not in response.text and 'Content-Disposition' not in response.headers
    assert server.requests==[('GET',path)]


def test_older_api_rejection_does_not_silently_export_today(client,server):
    q=query();path=install(server,q,{'code':'INVALID_HISTORY_FILTER'},400,'application/json')
    response=client.get('/api/dashboard/export.csv?'+urlencode(q))
    assert response.status_code==400 and '지원 여부' in response.json['error']['message']
    assert server.requests==[('GET',path)]


@pytest.mark.parametrize('body',[
    '회차,출처\r\n2,VISION_PC\r\n',HEADER+'2,1\r\n',HEADER+'"unclosed',HEADER+ROW*10001,
], ids=['wrong-header','short-row','broken-quote','row-limit'])
def test_bad_period_csv_is_never_downloaded(client,server,body):
    q=query();install(server,q,body.encode('utf-8-sig'))
    response=client.get('/api/dashboard/export.csv?'+urlencode(q))
    assert response.status_code==502 and 'Content-Disposition' not in response.headers


def test_duplicate_query_and_writes_do_not_reach_api(client,server):
    assert client.get('/api/dashboard/export.csv?'+urlencode(query())+'&source=all&source=VISION_PC').status_code==400
    assert client.post('/api/dashboard/export.csv',json=query()).status_code==405
    assert not server.requests


def test_period_script_only_loads_on_actual_history(client,app):
    page=client.get('/inspections').text
    assert page.index('period_csv.js')<page.index('live_history.js')
    assert 'id="csv-mode"' in page and 'id="csv-range-summary"' in page
    assert '선택일 전체' in page
    assert 'period_csv.js' not in client.get('/overview').text
    app.config['UI_PREVIEW_ENABLED']=True
    assert 'period_csv.js' not in client.get('/preview/inspections').text
