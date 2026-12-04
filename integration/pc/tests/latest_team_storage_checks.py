"""최신 Flask 조회 계약을 전용 시험 API/SQL 및 동결된 PNG와 대조한다."""
from pathlib import Path
from urllib.parse import urlencode, urlsplit
from urllib.request import urlopen
import hashlib,json

def verify(root,api,client,sql,mixed_ids):
    assert urlsplit(api).hostname=='127.0.0.1' and len(mixed_ids)==4
    checks=0
    def check(condition,detail):
        nonlocal checks
        assert condition,detail
        checks+=1
    def get(path):
        with urlopen(api+path,timeout=5) as response:return response.read()
    def gateway(path):
        response=client.get(path)
        check(response.status_code==200,(path,response.status_code,response.data[:350]))
        return response.get_json()['data']
    first,last=sql("SELECT DATE_FORMAT(MIN(created_at+INTERVAL 9 HOUR),'%Y-%m-%d'),DATE_FORMAT(MAX(created_at+INTERVAL 9 HOUR),'%Y-%m-%d') FROM component_inspection.passages;").split('\t')
    query=urlencode({'from_date':first,'to_date':last,'source':'VISION_PC','page_size':100})
    history=gateway('/api/dashboard/history?'+query)
    count=int(sql("SELECT COUNT(*) FROM component_inspection.passages WHERE finalization_source='VISION_PC';"))
    check(history['total_count']==count,'history count vs SQL')
    items={x['passage_id']:x for x in history['items']}
    check(set(mixed_ids).issubset(items),'mixed passages missing from history')
    check({items[x]['component_type'] for x in mixed_ids}=={'CAMERA_MODULE','MCP3008'},'mixed kinds changed')
    for pid in mixed_ids:
        item=items[pid]
        uuid=sql(f'SELECT request_id FROM component_inspection.passages WHERE id={pid};')
        check(item['product_inspection_id']==uuid and item['inspection_id']=='passage:'+str(pid),'UUID/DB id mismatch')
        detail=gateway('/api/dashboard/passages/'+str(pid))
        check(detail['passage']['work_order_id']==1 and detail['passage']['product_inspection_id']==uuid,'work binding changed')
        folders=list((root/'build/mixed-fixtures/mfc-outbox/completed').glob('*/metadata.json'))
        matches=[p.parent for p in folders if json.loads(p.read_text(encoding='utf-8'))['bundle']['inspection_id']==uuid]
        check(len(matches)==1,'frozen evidence mapping')
        for camera in detail['display']['cameras']:
            if camera['status']=='NOT_REQUIRED':continue
            rid=camera['image_url'].rsplit('/',1)[-1]
            raw=get(camera['image_url'])
            web=client.get('/api/images/'+rid)
            frozen=(matches[0]/(camera['camera_role'].lower()+'_image.png')).read_bytes()
            check(web.status_code==200 and web.data==raw==frozen,'frozen/API/Flask PNG mismatch')
    query=urlencode({'from_date':first,'to_date':last,'source':'VISION_PC'})
    stats=gateway('/api/dashboard/statistics?'+query)
    raw=json.loads(get('/api/v1/statistics/inspections?'+query))
    names={'inspected':'total_count','normal':'pass_count','defect':'defect_count','hold':'hold_count','pending':'pending_count'}
    check(all(stats['totals'][web]==raw['counts'][server] for web,server in names.items()) and stats['totals']['inspected']==count,'statistics vs API/SQL')
    for component in stats['devices']:
        raw_kind='RASPBERRY_PI_CAMERA_MODULE' if component['component']=='CAMERA_MODULE' else component['component']
        expected=int(sql("SELECT COUNT(*) FROM component_inspection.passages WHERE finalization_source='VISION_PC' AND component_type='"+raw_kind+"';"))
        check(component['inspected']==expected,'per-product count vs SQL')
    for day in sorted({first,last}):
        query=urlencode({'date':day,'source':'VISION_PC'})
        csv=client.get('/api/dashboard/export.csv?'+query)
        check(csv.status_code==200 and csv.data==get('/api/v1/passages/export.csv?'+query),'CSV gateway bytes')
    summary=gateway('/api/dashboard/quality/summary')
    alerts=gateway('/api/dashboard/quality/alerts')
    check(isinstance(summary,dict) and isinstance(alerts,dict),'quality GET contract')
    for page in ['/','/overview','/inspections','/operations','/analytics','/alerts','/criteria']:
        check(client.get(page).status_code==200,'latest page '+page)
    return {'checks':checks,'history_total':count,'mixed_passage_ids':mixed_ids,
            'images':'frozen original == API == Flask bytes','statistics':'API/Flask/SQL count match',
            'csv':'API and Flask bytes match','quality':'GET enabled locally; automatic evaluation off',
            'physical_hardware':False,'operational_database':False}
