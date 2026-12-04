"use strict";
(() => {
  const $ = id => document.getElementById(id);
  const labels = {OK:"정상 · OK", NG:"불량 · NG", UNDECIDABLE:"판정불가", PASS:"정상", DEFECT:"불량", HOLD:"보류", PENDING:"검사 대기", COMPLETED:"검사 완료", NOT_REQUIRED:"검사 대상 아님", ERROR:"실행 오류", FAULT:"설비·실행 오류"};
  const roles = {TOP:"상부 · TOP", LEFT:"좌측 · LEFT", RIGHT:"우측 · RIGHT"};
  const components = {UNKNOWN:"보류", MCP3008:"MCP3008", CAMERA_MODULE:"Pi 카메라 모듈", RASPBERRY_PI_CAMERA_MODULE:"Pi 카메라 모듈"};
  const sourceText=data=>preview?'가상 UI 예시 · DB 미저장':data.inspection_source_available?({VISION_PC:'실제 검출 · VISION_PC',SIMULATOR:'시험 기록 · SIMULATOR',DEMO:'시험 기록 · DEMO'}[data.passage.source]||'출처: '+data.passage.source):'출처 미제공';
  const defectLabels = {MCP_PIN_MISSING:"핀 누락", MCP_LABEL_MISSING:"라벨 누락", CAM_LENS_MISSING:"렌즈 누락"};
  const preview = document.body.dataset.mode === 'preview';
  const historyPage = document.body.dataset.history === 'true';
  let generation = 0, controller;
  let refreshBusy=false;
  let diagnosticBusy=false, diagnosticController;
  let selectedAlertId=null;
  let alertFilters={status:'active',limit:5};
  let selected = document.body.dataset.detailId || new URL(location.href).searchParams.get("passage_id") || "";
  const workspacePassage = Boolean($('workspace-lookup-form'));
  let workspaceRequested = Boolean(selected);
  let workOrderId = new URL(location.href).searchParams.get('work_order_id') || '';
  let previewRecords = [], filteredRecords = [], pageNumber = 1;
  let activeFilters = {};
  let cameraImages=[];
  function disposeCameraImages(){cameraImages.forEach(image=>image.dispose());cameraImages=[];}
  const time = value => { const date = new Date(value); return value && Number.isFinite(date.getTime()) ? new Intl.DateTimeFormat("ko-KR", {timeZone:"Asia/Seoul",dateStyle:"short",timeStyle:"medium"}).format(date) : "시각 미제공"; };
  const text = (id, value) => {if ($(id)) $(id).textContent = value;};
  function node(tag, value, className) {const element = document.createElement(tag);if(value!=null)element.textContent=value;if(className)element.className=className;return element;}
  const validId = value => /^[1-9][0-9]*$/.test(value) && Number(value)<=2147483647;
  function facts(id, values) {
    const render=(target,rows)=>$(target)?.replaceChildren(...rows.map(([label,value])=>{const item=node('div');item.append(node('dt',label),node('dd',value));return item;}));
    if(id==='quality-alert-facts'){
      const primary=new Set(['품종 / 불량 유형','처리 상태','등급','제목','발생 안내','점검 안내']);
      render(id,values.filter(([label])=>primary.has(label)));
      render('quality-alert-extra',values.filter(([label])=>!primary.has(label)));
    }else render(id,values);
  }
  function tableRows(id, values, columns, empty) {
    const rows=values.map(values=>{const row=node('tr');for(const value of values)row.append(node('td',value));return row;});
    if(!rows.length){const row=node('tr'),cell=node('td',empty,'history-empty');cell.colSpan=columns;row.append(cell);rows.push(row);}
    $(id)?.replaceChildren(...rows);
  }
  const percentText=value=>value==null?'—':new Intl.NumberFormat('ko-KR',{maximumFractionDigits:4}).format(value)+'%';
  const qualityLabels={COLLECTING:'표본 수집 중',NORMAL:'정상',WARNING:'주의',INSPECTION_REQUEST:'점검 요청',OPEN:'미확인',ACKNOWLEDGED:'확인',RESOLVED:'해제'};
  const qualityWindow=w=>time(w.start)+' ~ '+time(w.end)+' · '+w.minutes+'분 · 생성 시각 기준 [시작, 종료)';
  function setRefreshBusy(value){
    document.querySelectorAll('#refresh-button,[data-retry],#lookup-form input,#lookup-form button,#work-order-form input,#work-order-form button,#workspace-lookup-form input,#workspace-lookup-form button,#quality-alert-form input,#quality-alert-form select,#quality-alert-form button').forEach(el=>el.disabled=value);
  }
  function beginQuality(kind,message){
    const prefix=kind==='alerts'?'quality-alert':'quality',content=$(prefix+'-content');
    text(prefix+'-message',message);$(prefix+'-message').hidden=false;$(prefix+'-message').className='query-status';
    $(prefix+'-retry').hidden=true;$(prefix+'-error-details').hidden=true;
    content.dataset.stale='true';content.inert=true;
    if(kind==='alerts'){
      $('quality-alert-facts').dataset.stale='true';
      const evidence=document.querySelector('.alert-evidence');if(evidence)evidence.disabled=true;
      $('alert-evidence-dialog')?.close();
    }
  }
  function resetAlertDetail(message='목록 조회 후 알림을 선택하세요.'){
    selectedAlertId=null;
    $('quality-alert-facts').hidden=true;$('quality-alert-facts').replaceChildren();
    $('quality-alert-extra')?.replaceChildren();$('alert-evidence-dialog')?.close();
    const evidence=document.querySelector('.alert-evidence');if(evidence)evidence.disabled=true;
    $('quality-alert-selection').hidden=false;text('quality-alert-selection',message);
  }
  function clearQuality(kind,message,error=false,detail=''){
    const alerts=kind==='alerts',prefix=alerts?'quality-alert':'quality';
    $(prefix+'-retry').hidden=!error;
    $(prefix+'-content').hidden=true;$(prefix+'-rows').replaceChildren();
    $(prefix+'-content').inert=false;delete $(prefix+'-content').dataset.stale;
    if(!alerts){$('quality-chart-bars').replaceChildren();text('quality-chart-scale','');}
    text(prefix+'-message',message);$(prefix+'-message').hidden=false;$(prefix+'-message').className='query-status'+(error?' error':'');
    $(prefix+'-error-details').hidden=!error;text(prefix+'-error-detail',detail);
    if(alerts)resetAlertDetail();
  }
  function alertDetail(item){
    selectedAlertId=item.alert_id;
    const evidence=document.querySelector('.alert-evidence');if(evidence)evidence.disabled=false;
    delete $('quality-alert-facts').dataset.stale;
    facts('quality-alert-facts',[
      ['알림 번호','#'+item.alert_id],['품종 / 불량 유형',(components[item.component_type]||item.component_type)+' / '+(defectLabels[item.defect_type]||item.defect_type)],
      ['처리 상태',qualityLabels[item.status]],['등급',qualityLabels[item.severity]],['제목',item.title||'미제공'],['발생 안내',item.message||'미제공'],
      ['점검 안내',item.check_guide||'미제공'],...(item.process_name?[['공정 매핑',item.process_name]]:[]),
      ['유효 / 불량 제품',item.valid_count+' / '+item.defect_count],['불량률 / 적용 기준',percentText(item.defect_rate_percent)+' / '+percentText(item.threshold_percent)],
      ['평가 구간',qualityWindow(item.window)],['최초 발생 시각',time(item.occurred_at)],
      ['확인 시각',item.acknowledged_at?time(item.acknowledged_at):'미기록'],['해제 시각',item.resolved_at?time(item.resolved_at):'미기록'],
      ['정책 상태','임시 시험 기준'],
      ['데이터 구분','실제 API 조회']
    ]);
    $('quality-alert-selection').hidden=true;$('quality-alert-facts').hidden=false;
  }
  async function loadQualitySummary(signal,current){
    beginQuality('summary','최신 품질 현황 조회 중 · 기존 값은 갱신 전 자료입니다.');
    try{
      const data=await api('/api/dashboard/quality/summary',signal);if(current!==generation)return;
      const chart=QualityChart.draw($('quality-chart-bars'),data.items);
      text('quality-chart-scale',data.items[0].window.minutes+'분 · 실제 검출 · 임시 · 0~'+chart.maximum+'%');
      tableRows('quality-rows',data.items.map(item=>[
        (components[item.component_type]||item.component_type)+' / '+(defectLabels[item.defect_type]||item.defect_type)+' · '+(item.process_name||'공정 매핑 미정'),
        item.sample_status==='COLLECTING'?'수집 중 · 유효 검사 '+item.valid_count+'/'+item.minimum_count+'개':qualityLabels[item.severity],
        item.valid_count+' / '+item.minimum_count,item.defect_count+' / '+item.excluded_count,percentText(item.defect_rate_percent),
        percentText(item.warning_percent)+' / '+percentText(item.inspection_request_percent),qualityWindow(item.window)
      ]),7,'품질 현황 미수신');
      text('quality-generated','평가 '+time(data.generated_at));
      text('quality-last-success','마지막 성공 조회: '+time(new Date().toISOString()));
      $('quality-message').hidden=true;$('quality-content').hidden=false;
      $('quality-content').inert=false;delete $('quality-content').dataset.stale;
    }catch(error){if(error.name==='AbortError'||current!==generation)return;clearQuality('summary',error.code==='QUALITY_DISABLED'?'품질 감시 꺼짐':'품질 현황 조회 실패',true,error.message);}
  }
  async function loadQualityAlerts(signal,current){
    beginQuality('alerts','최신 알림 조회 중 · 기존 목록은 갱신 전 자료입니다.');
    try{
      const params=new URLSearchParams({status:alertFilters.status,limit:String(alertFilters.limit)});
      const data=await api('/api/dashboard/quality/alerts?'+params,signal);if(current!==generation)return;
      const rows=data.items.map(item=>{
        const row=node('tr');for(const value of [time(item.occurred_at),(components[item.component_type]||item.component_type)+' / '+(defectLabels[item.defect_type]||item.defect_type),qualityLabels[item.severity],item.title,qualityLabels[item.status]])row.append(node('td',value));
        const cell=node('td'),button=node('button','상세 보기','button button-white');button.type='button';button.setAttribute('aria-label','알림 #'+item.alert_id+' 상세 조회');button.addEventListener('click',()=>alertDetail(item));cell.append(button);row.append(cell);return row;
      });
      if(rows.length)$('quality-alert-rows').replaceChildren(...rows);else tableRows('quality-alert-rows',[],6,'서버가 반환한 목록이 비어 있습니다. 선택한 상태·조회 한도에 대한 응답입니다.');
      text('quality-alert-count',data.items.length+'건 · 최근 '+data.filter.limit+'건 조회');
      text('quality-alert-generated','조회 '+time(data.generated_at));
      text('quality-alert-last-success','마지막 성공 조회: '+time(new Date().toISOString()));
      $('quality-alert-message').hidden=true;$('quality-alert-content').hidden=false;
      $('quality-alert-content').inert=false;delete $('quality-alert-content').dataset.stale;
      if(selectedAlertId!=null){const item=data.items.find(item=>item.alert_id===selectedAlertId);if(item)alertDetail(item);else resetAlertDetail('선택했던 알림이 이번 조회 목록에 없습니다. 새 목록에서 선택하세요.');}
    }catch(error){if(error.name==='AbortError'||current!==generation)return;clearQuality('alerts',error.code==='QUALITY_DISABLED'?'품질 감시 꺼짐':'점검 알림 조회 실패',true,error.message);}
  }
  function workspaceMessage(message, error=false) {
    $('workspace-record').hidden=true;
    for(const id of ['workspace-cameras','workspace-defects','workspace-versions'])$(id)?.replaceChildren();
    const link=$('workspace-detail');link.removeAttribute('href');
    text('workspace-title','—');text('workspace-meta','—');
    text('workspace-message',error?'검사 기록 조회 실패':message);$('workspace-message').hidden=false;$('workspace-message').className='query-status'+(error?' error':'');
    $('workspace-error-details').hidden=!error;text('workspace-error-detail',error?message:'');
  }
  async function loadWorkspacePassage(signal,current) {
    text('workspace-message','최신 검사 기록 조회 중');$('workspace-message').hidden=false;$('workspace-record').dataset.stale='true';
    if(selected&&!validId(selected)){workspaceMessage('회차 번호는 1~2147483647의 정수로 입력하세요.',true);return;}
    try {
      const data=await api('/api/dashboard/passages/'+(selected||'latest'),signal);if(current!==generation)return;
      const raw=data.passage,view=data.display;
      text('workspace-title','회차 #'+raw.passage_id+' · '+(components[raw.component_type]||raw.component_type));
      text('workspace-meta',time(raw.created_at)+' · '+(labels[view.final_judgment]||'미확정'));
      text('workspace-source',sourceText(data));
      tableRows('workspace-cameras',[...view.cameras].sort((a,b)=>['TOP','LEFT','RIGHT'].indexOf(a.camera_role)-['TOP','LEFT','RIGHT'].indexOf(b.camera_role)).map(c=>[c.camera_role,labels[c.status]||c.status,[...new Set([
        ...c.defect_codes.map(code=>defectLabels[code]||code),
        c.missing_pin_numbers.length?'핀 '+c.missing_pin_numbers.join(', '):'',c.reason
      ].filter(Boolean))].join(' · ')||'—']),3,'결과 없음');
      const defectRows=raw.results.flatMap(r=>r.defects.map(d=>['#'+r.result_id+' / '+r.position,r.inspection_item,labels[r.judgment]||r.judgment,d.defect_type,(d.location||'위치 미제공')+(d.pin_number!=null?' / 핀 '+d.pin_number:'')]));
      tableRows('workspace-defects',defectRows,5,'이 회차에 저장된 불량 상세가 없습니다. 검사 완료·정상 여부는 위 판정을 확인하세요.');
      tableRows('workspace-versions',raw.results.map(r=>['#'+r.result_id+' / '+r.position,r.inspection_item,typeof r.criteria_version==='string'&&r.criteria_version?r.criteria_version:'버전 미제공',labels[r.judgment]||r.judgment,time(r.inspected_at)]),5,'저장된 검사 항목이 없습니다.');
      $('workspace-detail').href='/inspections/'+raw.passage_id;
      $('workspace-message').hidden=true;$('workspace-record').hidden=false;
      delete $('workspace-record').dataset.stale;
    }catch(error){if(error.name==='AbortError'||current!==generation)return;workspaceMessage(error.message,true);}
  }
  async function loadWorkOrder(signal,current) {
    $('work-order-facts').dataset.stale='true';
    text('work-order-message','작업 기록 조회 중');$('work-order-message').hidden=false;$('work-order-message').className='query-status';$('work-order-error-details').hidden=true;text('work-order-error-detail','');
    if(workOrderId&&!validId(workOrderId)){text('work-order-message','작업 번호는 1~2147483647의 정수로 입력하세요.');return;}
    try {
      const data=await api('/api/dashboard/work-orders/'+(workOrderId||'current'),signal);if(current!==generation)return;
      const w=data.work_order,status={RUNNING:'진행 중 · DB 작업 기록',COMPLETED:'완료 · DB 작업 기록',CANCELLED:'취소 · DB 작업 기록'};
      facts('work-order-facts',[['작업 번호','#'+w.work_order_id],['작업명',w.name],['레시피 버전',w.recipe_version||'미제공'],['작업 상태',status[w.status]],['시작 시각',time(w.started_at)],['종료 시각',w.ended_at?time(w.ended_at):'종료 시각 미기록'],['생성 시각',time(w.created_at)]]);
      $('work-order-message').hidden=true;$('work-order-facts').hidden=false;
      delete $('work-order-facts').dataset.stale;
    }catch(error){if(error.name==='AbortError'||current!==generation)return;$('work-order-facts').hidden=true;$('work-order-facts').replaceChildren();delete $('work-order-facts').dataset.stale;const empty=['NO_RUNNING_WORK_ORDER','WORK_ORDER_NOT_FOUND'].includes(error.code);text('work-order-message',empty?(error.code==='NO_RUNNING_WORK_ORDER'?'진행 중인 작업 기록이 없습니다.':'해당 작업 기록이 없습니다.'):'작업 기록 조회 실패');$('work-order-message').className='query-status'+(empty?'':' error');$('work-order-error-details').hidden=empty;text('work-order-error-detail',empty?'':error.message);}
  }
  async function api(path, signal) {
    const response = await fetch(path, {signal,cache:"no-store",headers:{Accept:"application/json"}});
    let body;
    try {body = await response.json();} catch (_) {throw new Error("웹 서버 응답 형식을 확인해 주세요.");}
    if (!response.ok) {const error = new Error(body.error?.message || "조회 요청을 처리하지 못했습니다.");error.code=body.error?.code;throw error;}
    return body.data;
  }
  function clearRecord(message, style="") {
    if (!$('record-content')) return;
    disposeCameraImages();
    $('record-content').hidden=true;$('camera-grid').replaceChildren();$('result-rows')?.replaceChildren();
    delete $('record-content').dataset.stale;
    $('record-message').hidden=false;$('record-message').className='query-status '+style;text('record-message',style==='error'?'검사 기록 조회 실패':message);
    $('record-error-details').hidden=style!=='error';text('record-error-detail',style==='error'?message:'');
    $('record-retry').hidden=style!=='error';
  }
  function cameraCard(camera) {
    const card=node('section',null,'panel api-camera'),header=node('div',null,'api-camera-header');
    card.dataset.status=camera.status;
    header.append(node('h2',roles[camera.camera_role]),node('span',labels[camera.status] || camera.status,'api-chip '+camera.status));card.append(header);
    const preview=node('div',null,'api-image');
    cameraImages.push(InspectionImages.attach(preview,{path:camera.image_proxy_url,status:camera.status,label:roles[camera.camera_role]}));
    card.append(preview);
    const pins=camera.missing_pin_numbers.join(', ');
    card.append(node('p',pins?'누락 핀: '+pins:'제공된 누락 핀 번호 없음','api-pin'));
    if(camera.reason)card.append(node('p',camera.reason,'api-reason'));
    card.append(node('p',camera.defect_codes.length?camera.defect_codes.join(' · '):'불량 코드 없음','api-code'));
    card.append(node('p',time(camera.inspected_at),'api-hint'));return card;
  }
  function showRecord(data) {
    const raw=data.passage,view=data.display;
    if($('record-detail-link'))$('record-detail-link').href='/inspections/'+raw.passage_id;
    text('record-source',sourceText(data));
    text('record-title','회차 #'+raw.passage_id+' · '+(components[raw.component_type] || raw.component_type));
    text('record-meta','작업 #'+raw.work_order_id+' · '+time(raw.created_at)+' · '+(labels[view.execution_status] || view.execution_status));
    text('raw-judgment',labels[raw.final_judgment] || '최종 판정 대기');
    text('display-judgment',labels[view.final_judgment] || '종합 판정 대기');
    $('raw-judgment').dataset.judgment=raw.final_judgment || 'PENDING';
    $('display-judgment').dataset.judgment=view.final_judgment || 'PENDING';
    const facts=[['회차 번호','#'+raw.passage_id],['작업 번호','#'+raw.work_order_id],['검사 ID',view.inspection_id],['기록 생성 시각',time(raw.created_at)],['데이터 출처',sourceText(data)],['제품 UUID',raw.product_inspection_id||'미기록'],['실제 배출 확인','정보 미제공']];
    $('record-facts')?.replaceChildren(...facts.map(([label,value])=>{const item=node('div');item.append(node('dt',label),node('dd',value));return item;}));
    const cards=[...view.cameras].sort((a,b)=>['TOP','LEFT','RIGHT'].indexOf(a.camera_role)-['TOP','LEFT','RIGHT'].indexOf(b.camera_role));
    disposeCameraImages();$('camera-grid').replaceChildren(...cards.map(cameraCard));
    const rows=raw.results.map(result=>{
      const row=node('tr'),details=result.defects.map(d=>d.defect_type+(d.pin_number!=null?' · 핀 '+d.pin_number:'')+(d.location?' · '+d.location:''));
      for(const value of [result.position+' / #'+result.result_id,result.inspection_item,labels[result.judgment] || result.judgment,details.join(' / ') || '불량 상세 없음',time(result.inspected_at)])row.append(node('td',value));
      return row;
    });
    if(!rows.length){const row=node('tr'),cell=node('td','저장된 개별 검사 결과가 없습니다.');cell.colSpan=5;row.append(cell);rows.push(row);}
    $('result-rows')?.replaceChildren(...rows);$('record-message').hidden=true;$('record-retry').hidden=true;$('record-content').hidden=false;
    delete $('record-content').dataset.stale;
  }
  async function connection() {
    if(diagnosticBusy)return;
    diagnosticBusy=true;diagnosticController=new AbortController();$('diagnostic-refresh').disabled=true;
    const signal=diagnosticController.signal;
    for(const id of ['api','db']){text('connection-'+id,'확인 중');$('connection-'+id).className='';text('connection-'+id+'-note','');}
    text('connection-summary','연결 확인 중');$('connection-summary').className='diagnostic-status';
    facts('service-diagnostics',[['진단 결과','확인 중 · 이전 결과는 표시하지 않습니다.']]);
    try {
      const data=await api('/api/dashboard/connection',signal);
      text('connection-summary',data.api.ok&&data.database.ok?'읽기 연결 정상':'연결 확인 필요');
      $('connection-summary').className='diagnostic-status '+(data.api.ok&&data.database.ok?'ok':'error');
      for(const [key,id] of [['api','api'],['database','db']]){
        const state=data[key];text('connection-'+id,state.ok?'연결됨':'확인 필요');$('connection-'+id).className=state.ok?'ok':'error';
        text('connection-'+id+'-note',state.ok?(key==='api'?'서버 실행 응답 확인':'읽기 연결 확인 · 저장 준비와 별개'):state.error.message);
      }
      facts('service-diagnostics',[
        ['스키마 검증',data.database.ok?(data.database.data.schema_verified===true?'API에서 확인됨':'API 검증 미확인'):'연결 실패로 확인 불가'],
        ['검사 저장 준비',data.database.ok?(data.database.data.ready_for_inspections===true?'API 보고값: 준비됨 · 실제 저장 시험과 별개':'API 준비 미확인'):'연결 실패로 확인 불가'],
        ['장비·센서 상태','미수신 · 서비스 연결로 정상 판정하지 않음'],['확인 시각',time(new Date().toISOString())]
      ]);
    } catch(error) {if(error.name==='AbortError')return;for(const id of ['api','db']){text('connection-'+id,'확인 실패');text('connection-'+id+'-note',error.message);$('connection-'+id).className='error';}text('connection-summary','연결 확인 필요');$('connection-summary').className='diagnostic-status error';facts('service-diagnostics',[['진단 실패',error.message]]);}
    finally{diagnosticBusy=false;$('diagnostic-refresh').disabled=false;}
  }
  async function refresh() {
    if(refreshBusy)return;
    refreshBusy=true;
    const current=++generation;controller?.abort();controller=new AbortController();const signal=controller.signal;
    setRefreshBusy(true);
    if(preview&&historyPage)$('history-csv').disabled=true;
    if(preview&&!historyPage)clearRecord('가상 예시를 불러오고 있습니다.');
    const tasks=[];
    if(!preview&&$('quality-summary'))tasks.push(loadQualitySummary(signal,current));
    if(!preview&&$('quality-alerts'))tasks.push(loadQualityAlerts(signal,current));
    if(!preview&&$('work-order-form'))tasks.push(loadWorkOrder(signal,current));
    if(!preview&&workspacePassage&&workspaceRequested)tasks.push(loadWorkspacePassage(signal,current));
    if (preview) tasks.push((async()=>{try{
      const data=await api('/preview/data',signal);if(current!==generation)return;
      if(data.source!=='UI_PREVIEW'||data.persisted!==false||!Array.isArray(data.records))throw new Error('가상 예시 형식을 확인해 주세요.');
      previewRecords=data.records;
      if(historyPage){applyFilters(false);$('history-csv').disabled=!previewRecords.length;return;}
      clearRecord('가상 예시를 불러오고 있습니다.');
      const record=previewRecords.find(item=>String(item.passage.passage_id)===selected);
      if(record)showRecord(record);else clearRecord('해당 번호의 가상 예시가 없습니다. 실제 API나 다른 회차로 대체하지 않습니다.','empty');
    }catch(error){if(error.name==='AbortError'||current!==generation)return;if(historyPage){previewRecords=[];$('history-rows').replaceChildren(emptyRow(error.message));text('history-count','가상 예시 조회 실패');filteredRecords=[];renderPagination();}else clearRecord(error.message,'error');}})());
    if(!preview && document.body.dataset.records==='true'){
      text('record-message','최신 검사 기록 조회 중');$('record-message').hidden=false;$('record-content').dataset.stale='true';
      if(selected && (!/^[1-9][0-9]*$/.test(selected)||Number(selected)>2147483647)){
        clearRecord('회차 번호는 1~2147483647의 정수로 입력하세요.','error');
      } else tasks.push((async()=>{try{
        const data=await api('/api/dashboard/passages/'+(selected||'latest'),signal);if(current!==generation)return;showRecord(data);
      }catch(error){if(error.name==='AbortError'||current!==generation)return;const empty=['NO_INSPECTIONS','PASSAGE_NOT_FOUND'].includes(error.code);clearRecord(error.message,empty?'empty':'error');}})());
    }
    await Promise.allSettled(tasks);refreshBusy=false;
    if(current===generation){setRefreshBusy(false);text('checked-at','조회 '+time(new Date().toISOString()));}
  }
  function emptyRow(message){const row=node('tr'),cell=node('td',message,'history-empty');cell.colSpan=6;row.append(cell);return row;}
  function recordState(record){return record.display.execution_status==='FAULT'?'FAULT':record.display.final_judgment||'PENDING';}
  function localDay(stamp){return new Intl.DateTimeFormat('sv-SE',{timeZone:'Asia/Seoul',year:'numeric',month:'2-digit',day:'2-digit'}).format(new Date(stamp));}
  const filterIds={from:'history-from',to:'history-to',component:'history-component',judgment:'history-judgment',id:'history-id'};
  function storeFilters(){
    const params=new URLSearchParams();for(const [key,value] of Object.entries(activeFilters))if(value)params.set(key,value);
    params.set('page',String(pageNumber));params.set('size',$('history-size').value);
    history.replaceState(null,'',location.pathname+'?'+params.toString());
  }
  function applyFilters(resetPage=true){
    if(!preview||!historyPage)return;
    const values=Object.fromEntries(Object.entries(filterIds).map(([key,id])=>[key,$(id).value.trim()]));
    let message='';if(values.from&&values.to&&values.from>values.to)message='시작일은 종료일보다 늦을 수 없습니다.';
    if(values.id&&(!/^[1-9][0-9]*$/.test(values.id)||Number(values.id)>2147483647))message='회차 번호는 1~2147483647의 정수로 입력하세요.';
    $('history-error').hidden=!message;text('history-error',message);if(message)return;
    activeFilters=values;if(resetPage)pageNumber=1;
    filteredRecords=previewRecords.filter(record=>{
      const day=localDay(record.passage.created_at);
      return (!values.from||day>=values.from)&&(!values.to||day<=values.to)&&(!values.component||record.display.component_type===values.component)&&(!values.judgment||recordState(record)===values.judgment)&&(!values.id||String(record.passage.passage_id)===values.id);
    });renderHistory();
  }
  function renderPagination(){
    const size=Number($('history-size').value),pages=Math.max(1,Math.ceil(filteredRecords.length/size));pageNumber=Math.max(1,Math.min(pageNumber,pages));
    text('history-page',filteredRecords.length?pageNumber+' / '+pages+' 페이지':'검색 결과 없음');$('history-prev').disabled=pageNumber<=1;$('history-next').disabled=pageNumber>=pages;
  }
  function renderHistory(){
    renderPagination();storeFilters();const size=Number($('history-size').value),start=(pageNumber-1)*size;
    const rows=filteredRecords.slice(start,start+size).map(record=>{
      const raw=record.passage,view=record.display,row=node('tr'),identity=node('td');identity.append(node('strong','#'+raw.passage_id),node('small',time(raw.created_at),'history-time'));row.append(identity,node('td',components[raw.component_type]||raw.component_type));
      const state=recordState(record),status=node('td');status.append(node('span',labels[state]||state,'api-chip '+state));row.append(status);
      const defects=[...new Set(view.cameras.flatMap(camera=>camera.defect_codes))];
      const summary=defects.length?defects.map(code=>defectLabels[code]||code).join(' · '):state==='PASS'?'불량 없음':state==='FAULT'?'실행 오류 · 품질 판정 미확정':state==='PENDING'?'필수 검사 결과 대기':'품질 판정 보류';
      row.append(node('td',summary),node('td','미준비','history-muted'));
      const action=node('td'),link=node('a','상세 보기 →','text-link');link.href='/preview/inspections/'+raw.passage_id+location.search;link.setAttribute('aria-label','가상 회차 '+raw.passage_id+' 상세 보기');action.append(link);row.append(action);return row;
    });
    $('history-rows').replaceChildren(...(rows.length?rows:[emptyRow('검색 조건에 맞는 가상 예시가 없습니다. 조건을 바꾸거나 초기화해 주세요.')]));
    text('history-count','검색 결과 '+filteredRecords.length+'건 / 가상 예시 '+previewRecords.length+'건 · 실제 생산 실적 아님');
  }
  function select(value) {
    selected=value;workspaceRequested=true;const url=new URL(location.href);if(value)url.searchParams.set('passage_id',value);else url.searchParams.delete('passage_id');history.replaceState(null,'',url);refresh();
  }
  $('workspace-lookup-form')?.addEventListener('submit',event=>{event.preventDefault();select($('workspace-passage-id').value.trim());});
  $('workspace-latest')?.addEventListener('click',()=>{$('workspace-passage-id').value='';select('');});
  function selectWorkOrder(value){workOrderId=value;const url=new URL(location.href);if(value)url.searchParams.set('work_order_id',value);else url.searchParams.delete('work_order_id');history.replaceState(null,'',url);refresh();}
  $('work-order-form')?.addEventListener('submit',event=>{event.preventDefault();selectWorkOrder($('work-order-id').value.trim());});
  $('work-order-current')?.addEventListener('click',()=>{$('work-order-id').value='';selectWorkOrder('');});
  $('diagnostic-refresh')?.addEventListener('click',connection);
  $('connection-open')?.addEventListener('click',()=>{$('connection-dialog').showModal();connection();});
  $('connection-close')?.addEventListener('click',()=>$('connection-dialog').close());
  $('quality-alert-form')?.addEventListener('submit',event=>{event.preventDefault();alertFilters={status:$('quality-alert-status').value,limit:Number($('quality-alert-limit').value)};resetAlertDetail();refresh();});
  $('lookup-form')?.addEventListener('submit',event=>{event.preventDefault();select($('passage-id').value.trim());});
  $('latest-button')?.addEventListener('click',()=>{$('passage-id').value='';select('');});
  $('detail-lookup-form')?.addEventListener('submit',event=>{event.preventDefault();const value=$('detail-passage-id').value.trim();if(/^[1-9][0-9]*$/.test(value)&&Number(value)<=2147483647)location.assign('/inspections/'+value);});
  if(preview&&historyPage){
    const params=new URLSearchParams(location.search);
    for(const [key,id] of Object.entries(filterIds))$(id).value=params.get(key)||'';
    $('history-size').value=params.get('size')==='10'?'10':'5';const requestedPage=Number(params.get('page'));pageNumber=Number.isSafeInteger(requestedPage)&&requestedPage>0?requestedPage:1;
    $('history-form').addEventListener('submit',event=>{event.preventDefault();applyFilters();});
    $('history-reset').addEventListener('click',()=>{$('history-form').reset();applyFilters();});
    $('history-size').addEventListener('change',()=>{pageNumber=1;renderHistory();});
    $('history-prev').addEventListener('click',()=>{pageNumber--;renderHistory();});$('history-next').addEventListener('click',()=>{pageNumber++;renderHistory();});
    const csvDialog=$('csv-dialog');
    const updateCsvCount=()=>{
      const day=$('csv-date').value;
      const count=day?previewRecords.filter(record=>localDay(record.passage.created_at)===day).length:0;
      text('csv-count',!day?'날짜를 선택하세요.':count?count+'건을 내보냅니다.':'선택한 날짜에 가상 검사 이력이 없습니다.');
      $('csv-download').disabled=!count;
    };
    $('history-csv').addEventListener('click',()=>{
      const from=$('history-from').value,to=$('history-to').value;
      $('csv-date').value=from&&from===to?from:localDay(previewRecords[0].passage.created_at);
      updateCsvCount();csvDialog.showModal();
    });
    $('csv-date').addEventListener('input',updateCsvCount);
    $('csv-cancel').addEventListener('click',()=>csvDialog.close());
    $('csv-form').addEventListener('submit',event=>{
      updateCsvCount();if($('csv-download').disabled)event.preventDefault();
    });
  }
  if($('history-back'))$('history-back').href=(preview?'/preview/inspections':'/inspections')+location.search;
  $('refresh-button').addEventListener('click',()=>{if(refreshBusy)return;refresh();document.dispatchEvent(new CustomEvent('statistics:refresh'));});
  document.querySelectorAll('[data-retry]').forEach(button=>button.addEventListener('click',refresh));
  const officeToday=new Intl.DateTimeFormat('sv-SE',{timeZone:'Asia/Seoul',year:'numeric',month:'2-digit',day:'2-digit'}).format(new Date());
  document.querySelectorAll('[data-history-range]').forEach(link=>{
    const start=new Date(officeToday+'T00:00:00Z');start.setUTCDate(start.getUTCDate()-Number(link.dataset.historyRange)+1);
    link.href='/inspections?'+new URLSearchParams({from:start.toISOString().slice(0,10),to:officeToday,source:'VISION_PC'});
  });
  const mobileLayout=matchMedia('(max-width: 980px)');
  const setMenu=(open,restoreFocus=true)=>{
    const sidebar=$('sidebar');
    sidebar.inert=mobileLayout.matches&&!open;
    sidebar.classList.toggle('open',open);
    document.body.classList.toggle('menu-open',open);
    $('mobile-scrim').hidden=!open;
    $('menu-button').setAttribute('aria-expanded',String(open));
    if(open)$('menu-close').focus();
    else if(restoreFocus&&mobileLayout.matches)$('menu-button').focus();
  };
  $('menu-button').addEventListener('click',()=>setMenu(!$('sidebar').classList.contains('open')));
  $('menu-close').addEventListener('click',()=>setMenu(false));
  $('mobile-scrim').addEventListener('click',()=>setMenu(false));
  document.addEventListener('keydown',event=>{
    if(!$('sidebar').classList.contains('open'))return;
    if(event.key==='Escape'){event.preventDefault();setMenu(false);return;}
    if(event.key==='Tab'){
      const items=[...$('sidebar').querySelectorAll('a[href],button:not(:disabled)')].filter(item=>item.getClientRects().length);
      const first=items[0],last=items.at(-1);
      if(event.shiftKey&&document.activeElement===first){event.preventDefault();last.focus();}
      else if(!event.shiftKey&&document.activeElement===last){event.preventDefault();first.focus();}
    }
  });
  mobileLayout.addEventListener('change',()=>setMenu(false,false));
  setMenu(false,false);
  if($('passage-id'))$('passage-id').value=selected;
  if($('workspace-passage-id'))$('workspace-passage-id').value=selected;
  if($('work-order-id'))$('work-order-id').value=workOrderId;
  text('today-label',new Intl.DateTimeFormat('ko-KR',{timeZone:'Asia/Seoul',dateStyle:'long'}).format(new Date()));
  window.addEventListener('pagehide',()=>{++generation;controller?.abort();diagnosticController?.abort();disposeCameraImages();});
  refresh();
})();
