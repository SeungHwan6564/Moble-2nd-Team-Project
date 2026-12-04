/* GET-only statistics through the validated Flask gateway. No timers or demo data. */
(function (global) {
  'use strict';
  const devices={MCP3008:'MCP3008',CAMERA_MODULE:'카메라 모듈',UNKNOWN:'보류'};
  const types={MCP_LABEL_MISSING:'라벨',MCP_PIN_MISSING:'핀',CAM_LENS_MISSING:'렌즈'};
  const pairs={MCP_LABEL_MISSING:'MCP3008',MCP_PIN_MISSING:'MCP3008',CAM_LENS_MISSING:'CAMERA_MODULE'};
  const defectNames={MCP_LABEL_MISSING:'라벨 누락',MCP_PIN_MISSING:'핀 누락',CAM_LENS_MISSING:'렌즈 누락'};
  const count=value=>Number.isSafeInteger(value)&&value>=0;
  const percent=value=>value==null?'—':new Intl.NumberFormat('ko-KR',{maximumFractionDigits:2}).format(value)+'%';
  const today=()=>new Intl.DateTimeFormat('sv-SE',{timeZone:'Asia/Seoul',year:'numeric',month:'2-digit',day:'2-digit'}).format(new Date());
  const time=value=>new Intl.DateTimeFormat('ko-KR',{timeZone:'Asia/Seoul',dateStyle:'short',timeStyle:'medium'}).format(new Date(value));
  function dateValue(value){
    if(typeof value!=='string'||!/^\d{4}-\d{2}-\d{2}$/.test(value))throw new Error('날짜를 모두 입력하세요.');
    const stamp=Date.parse(value+'T00:00:00Z');
    if(!Number.isFinite(stamp)||new Date(stamp).toISOString().slice(0,10)!==value)throw new Error('유효한 날짜를 입력하세요.');
    return stamp;
  }
  function selection(value){
    const days=(dateValue(value.to)-dateValue(value.from))/86400000+1;
    if(days<1)throw new Error('시작일은 종료일보다 늦을 수 없습니다.');
    if(days>31)throw new Error('시작일과 종료일을 포함해 최대 31일까지 조회할 수 있습니다.');
    if(!['all','MCP3008','CAMERA_MODULE'].includes(value.component)||!['VISION_PC','SIMULATOR','all'].includes(value.source))throw new Error('품종·출처를 확인하세요.');
    return {...value,days};
  }
  function range(days,end=today()){
    const start=new Date(dateValue(end));start.setUTCDate(start.getUTCDate()-days+1);
    return {from:start.toISOString().slice(0,10),to:end};
  }
  function donutModel(value){
    if(!value)return {state:'unknown',normal:null,defect:null,hold:null,pending:null,total:null,normalPercent:null,defectPercent:null};
    for(const k of ['normal','defect','hold'])if(!count(value[k]))throw new Error('집계 수량 형식을 확인하세요.');
    if(value.pending!==null&&!count(value.pending))throw new Error('집계 수량 형식을 확인하세요.');
    const total=value.normal+value.defect;if(!count(total))throw new Error('집계 범위를 초과했습니다.');
    return {...value,total,state:total?'ready':'empty',normalPercent:total?value.normal/total*100:null,defectPercent:total?value.defect/total*100:null};
  }
  function validateView(data,query){
    // The Flask adapter validates the upstream contract; verify the selected view too.
    const checked=selection(data.range);
    if(['from','to','component','source'].some(k=>checked[k]!==query[k]))throw new Error('조회 조건과 집계 범위가 다릅니다.');
    if(typeof data.generatedAt!=='string'||!/(Z|\+00:00)$/.test(data.generatedAt)||!Number.isFinite(Date.parse(data.generatedAt)))throw new Error('집계 시각을 확인하세요.');
    for(const k of ['inspected','normal','defect','hold'])if(!count(data.totals[k]))throw new Error('집계 수량을 확인하세요.');
    if(data.totals.pending!==null&&!count(data.totals.pending))throw new Error('집계 수량을 확인하세요.');
    const wanted=query.component==='all'?['MCP3008','CAMERA_MODULE',...(Array.isArray(data.devices)&&data.devices.some(d=>d.component==='UNKNOWN')?['UNKNOWN']:[])]:[query.component];
    if(!Array.isArray(data.devices)||data.devices.length!==wanted.length||new Set(data.devices.map(d=>d.component)).size!==data.devices.length)throw new Error('소자별 집계를 확인하세요.');
    for(const item of data.devices){if(!wanted.includes(item.component))throw new Error('소자별 집계를 확인하세요.');donutModel(item);}
    if(!Array.isArray(data.types)||data.types.length>3||new Set(data.types.map(t=>t.type)).size!==data.types.length)throw new Error('유형별 집계를 확인하세요.');
    for(const row of data.types){
      if(pairs[row.type]!==row.component||!wanted.includes(row.component)||!count(row.valid)||!count(row.defect)||row.defect>row.valid)throw new Error('유형별 집계를 확인하세요.');
      if(row.valid===0?row.rate!==null:(!Number.isFinite(row.rate)||row.rate<0||row.rate>100))throw new Error('유형별 비율을 확인하세요.');
    }
    if(!Array.isArray(data.daily)||data.daily.length>93)throw new Error('일별 집계를 확인하세요.');
    const keys=new Set();
    for(const row of data.daily){
      dateValue(row.day);const key=row.day+'/'+row.component;
      if(keys.has(key)||row.day<query.from||row.day>query.to||!wanted.includes(row.component))throw new Error('일별 날짜·품종을 확인하세요.');
      keys.add(key);donutModel(row);
      if(!Array.isArray(row.rates)||row.rates.length>2||new Set(row.rates.map(r=>r.type)).size!==row.rates.length)throw new Error('일별 비율을 확인하세요.');
      for(const rate of row.rates)if(pairs[rate.type]!==row.component||!count(rate.valid)||!count(rate.defect)||rate.defect>rate.valid||
        (rate.valid===0?rate.value!==null:(!Number.isFinite(rate.value)||rate.value<0||rate.value>100)))throw new Error('일별 비율을 확인하세요.');
    }
    return data;
  }
  async function loadStatistics(query){
    const params=new URLSearchParams({from_date:query.from,to_date:query.to,source:query.source});
    if(query.component!=='all')params.set('component_type',query.component);
    const abort=new AbortController(),timeout=setTimeout(()=>abort.abort(),35000);
    try{
      const response=await fetch('/api/dashboard/statistics?'+params,{method:'GET',headers:{Accept:'application/json'},cache:'no-store',signal:abort.signal});
      if(!response.headers.get('content-type')?.includes('application/json'))throw new Error('통계 응답 형식을 확인하세요.');
      const body=await response.json();
      if(!response.ok){const error=new Error(body.error?.message||'통계 조회에 실패했습니다.');error.code=body.error?.code;throw error;}
      if(!body.data)throw new Error('통계 응답 형식을 확인하세요.');return body.data;
    }catch(error){if(error.name==='AbortError')throw new Error('통계 응답 시간이 초과됐습니다.');if(error instanceof TypeError)throw new Error('웹 조회에 연결할 수 없습니다. 접속 상태를 확인하세요.');if(error instanceof SyntaxError)throw new Error('통계 응답 형식을 확인하세요.');throw error;}finally{clearTimeout(timeout);}
  }
  function createController({load=loadStatistics,loading,success,failure}){
    let busy=false,lastSuccess=null;
    return {get busy(){return busy;},async refresh(query){
      if(busy)return false;
      let q;try{q=selection(query);}catch(error){failure(error,lastSuccess,true);return false;}
      busy=true;loading();
      try{
        const data=validateView(await load(q),q);lastSuccess=data.generatedAt;success(data,lastSuccess);return true;
      }catch(error){failure(error instanceof TypeError?new Error('통계 응답 형식을 확인하세요.'):error,lastSuccess,false);return false;}finally{busy=false;}
    }};
  }
  function dailyRateRows(daily,day,component='all'){
    return Object.keys(pairs).filter(type=>component==='all'||pairs[type]===component).map(type=>{
      const kind=pairs[type],rate=daily.find(row=>row.day===day&&row.component===kind)?.rates.find(row=>row.type===type);
      return {component:kind,type,label:devices[kind]+' · '+defectNames[type],
        state:!rate?'unavailable':rate.valid===0?'empty':'ready',
        rate:rate?.value??null,valid:rate?.valid??null,defect:rate?.defect??null};
    });
  }
  function bind(root,{load=loadStatistics}={}){
    const $=selector=>root.querySelector(selector),doc=root.ownerDocument;
    const node=(tag,text,cls)=>{const el=doc.createElement(tag);if(text!=null)el.textContent=text;if(cls)el.className=cls;return el;};
    const text=(selector,value)=>{const el=$(selector);if(el)el.textContent=value;};
    const mode=root.dataset.statisticsMode;
    const busy=value=>{root.querySelectorAll('button,input,select').forEach(el=>el.disabled=value);root.setAttribute('aria-busy',String(value));};
    function drawDevice(card,value){
      const m=donutModel(value),q=s=>card.querySelector(s),svg=doc.createElementNS('http://www.w3.org/2000/svg','svg');
      svg.setAttribute('viewBox','0 0 120 120');svg.setAttribute('role','img');
      svg.setAttribute('aria-label',m.state==='ready'?'정상 '+percent(m.normalPercent)+' · 불량 '+percent(m.defectPercent):m.state==='empty'?'정상·불량 판정 제품 없음':'통계 미수신');
      const circle=(color,length=null,offset=0)=>{const c=doc.createElementNS(svg.namespaceURI,'circle');for(const [k,v] of Object.entries({cx:60,cy:60,r:46,fill:'none',stroke:color,'stroke-width':14}))c.setAttribute(k,String(v));if(length!==null){c.setAttribute('stroke-dasharray',length+' '+(2*Math.PI*46-length));c.setAttribute('stroke-dashoffset',String(-offset));c.setAttribute('transform','rotate(-90 60 60)');}svg.append(c);};
      circle('#e3e7ec');
      if(m.state==='ready'){const length=2*Math.PI*46,normal=length*m.normalPercent/100;circle('#398568',normal);circle('#c15b51',length-normal,normal);}
      q('[data-stats-donut]').replaceChildren(svg,node('span',m.state==='ready'?'정상·불량 '+m.total+'개':m.state==='empty'?'정상·불량 없음':'미수신'));
      q('[data-stats-normal-percent]').textContent=m.state==='unknown'?'—':percent(m.normalPercent);
      q('[data-stats-defect-percent]').textContent=m.state==='unknown'?'—':percent(m.defectPercent);
      q('[data-stats-device-counts]').textContent=value?'정상 '+m.normal+'개 · 불량 '+m.defect+'개 · 보류 '+m.hold+'개':'정상 —개 · 불량 —개 · 보류 —개';
    }
    function table(selector,rows,columns,empty){
      const target=$(selector);if(!target)return;
      if(!rows.length){const td=node('td',empty,'history-empty');td.colSpan=columns;const tr=node('tr');tr.append(td);target.replaceChildren(tr);return;}
      target.replaceChildren(...rows.map(row=>{const tr=node('tr');for(const value of row)tr.append(node('td',value));return tr;}));
    }
    function clear(){
      root.removeAttribute('data-stale');root.querySelectorAll('[data-stats-count]').forEach(e=>e.textContent='—');
      root.querySelectorAll('[data-stats-device]').forEach(card=>drawDevice(card,null));
      table('[data-stats-types]',[],5,'유형별 통계 미수신');table('[data-stats-daily]',[],5,'일별 통계 미수신');
      $('[data-stats-daily-chart]')?.replaceChildren(node('p','일별 통계 미수신','api-hint'));
      $('[data-stats-rate-chart]')?.replaceChildren(node('p','날짜별 통계 미수신','api-hint'));
      text('[data-stats-generated]','집계 시각: 미수신');
    }
    function typeChart(data){
      const target=$('[data-stats-types-chart]');if(!target)return;
      target.replaceChildren(...data.types.map(t=>{const row=node('div',null,'statistics-day-row');row.append(node('span',devices[t.component]+' · '+types[t.type]));const track=node('div',null,'statistics-day-track rate-track'),fill=node('span');
        if(t.rate!==null){fill.style.width=t.rate+'%';track.append(fill);}row.append(track,node('span',percent(t.rate)));return row;}));
    }
    function rateChart(day){
      const target=$('[data-stats-rate-chart]');if(!target)return;
      const rows=dailyRateRows(dailyRows,day,lastView?.range.component||'all');
      target.replaceChildren(...rows.map(item=>{
        const row=node('div',null,'daily-rate-row '+item.state),heading=node('div',null,'daily-rate-heading');
        heading.append(node('span',item.label,'daily-rate-label'),node('strong',item.state==='ready'?percent(item.rate):item.state==='empty'?'집계 대상 없음':'통계 미제공','daily-rate-value'));
        const track=node('div',null,'daily-rate-track');track.setAttribute('aria-hidden','true');
        if(item.state==='ready'){const fill=node('span');fill.style.width=item.rate+'%';track.append(fill);}
        const detail=item.state==='unavailable'?'해당 날짜의 유형별 통계를 받지 못했습니다.':'불량 '+item.defect.toLocaleString('ko-KR')+'건 / 집계 대상 '+item.valid.toLocaleString('ko-KR')+'건';
        row.append(heading,track,node('p',detail,'daily-rate-counts'));return row;
      }));
    }
    let dailyRows=[];
    function dailyTable(day){
      text('[data-stats-selectedday]',day+' · 한국 시간');
      rateChart(day);
      table('[data-stats-daily]',dailyRows.filter(d=>d.day===day).map(d=>[devices[d.component],d.normal,d.defect,d.hold,d.rates.map(r=>types[r.type]+' '+percent(r.value)).join(' · ')]),5,'해당 날짜의 자료가 없습니다.');
    }
    function countChart(rows){
      const target=$('[data-stats-daily-chart]');if(!target)return;
      const ns='http://www.w3.org/2000/svg',svg=doc.createElementNS(ns,'svg');svg.setAttribute('viewBox','0 0 800 230');svg.setAttribute('role','img');svg.setAttribute('aria-label','날짜·품종별 정상·불량·보류 수량. 막대에 마우스를 올리거나 날짜를 선택해 수치 보기에서 확인하세요.');
      const add=(tag,attrs,value)=>{const e=doc.createElementNS(ns,tag);Object.entries(attrs).forEach(([k,v])=>e.setAttribute(k,String(v)));if(value!==undefined)e.textContent=value;svg.append(e);return e;};
      const days=[...new Set(rows.map(r=>r.day))],brands=[...new Set(rows.map(r=>r.component))],colors={normal:'#398568',defect:'#c15b51',hold:'#c4933e'};
      const maximum=Math.max(4,Math.ceil(Math.max(0,...rows.map(r=>r.normal+r.defect+r.hold))/4)*4),group=720/Math.max(days.length,1),width=Math.min(44,group/(brands.length+1));
      for(let i=0;i<=4;i++){const y=190-i/4*160;add('line',{x1:50,x2:780,y1:y,y2:y,stroke:'#e3e7ec'});add('text',{x:42,y:y+4,'text-anchor':'end','font-size':11,fill:'#617084'},String(maximum*i/4));}
      days.forEach((day,index)=>{
        brands.forEach((brand,b)=>{const row=rows.find(r=>r.day===day&&r.component===brand),x=50+index*group+group/2+(b-(brands.length-1)/2)*width*1.6;let y=190;
          for(const key of ['normal','defect','hold']){const height=row[key]/maximum*160;const rect=add('rect',{x:x-width/2,y:y-height,width:width,height:height,fill:colors[key],opacity:brand==='MCP3008'?1:.65});y-=height;const title=doc.createElementNS(ns,'title');title.textContent=day+' · '+devices[brand]+' · 정상 '+row.normal+' · 불량 '+row.defect+' · 보류 '+row.hold;rect.append(title);}
          if(days.length<=7)add('text',{x,y:204,'text-anchor':'middle','font-size':9,fill:'#617084'},brand==='MCP3008'?'MCP':'CAM');
        });
        if(index===0||index===days.length-1||index%Math.max(1,Math.ceil(days.length/5))===0)add('text',{x:50+index*group+group/2,y:222,'text-anchor':'middle','font-size':10,fill:'#617084'},day.slice(5));
      });
      target.replaceChildren(svg);
    }
    let lastView=null;
    const rangeLabel=q=>q.from+' ~ '+q.to+' · '+(devices[q.component]||'전체 품종')+' · '+({VISION_PC:'실제 검출',SIMULATOR:'시험 기록',all:'전체 출처'}[q.source]||q.source)+' · 한국 시간';
    function render(data,stamp){
      lastView=data;
      text('[data-stats-range]',rangeLabel(data.range));
      root.removeAttribute('data-stale');root.querySelectorAll('[data-stats-count]').forEach(e=>{const n=e.dataset.statsCount==='inspected'?data.totals.normal+data.totals.defect+data.totals.hold:data.totals[e.dataset.statsCount];e.textContent=n==null?'미집계':n.toLocaleString('ko-KR')+'개';});
      root.querySelectorAll('[data-stats-device]').forEach(card=>{const value=data.devices.find(d=>d.component===card.dataset.statsDevice);drawDevice(card,value||null);if(!value){card.querySelector('[data-stats-donut] > span').textContent='선택 품종 아님';card.querySelector('[data-stats-device-counts]').textContent='이 조회의 집계 대상이 아닙니다.';}});
      table('[data-stats-types]',data.types.map(t=>[devices[t.component]+' · '+types[t.type],t.defect,t.valid,t.excluded,percent(t.rate)]),5,'유형별 집계 미제공');typeChart(data);
      const daily=[...data.daily].sort((a,b)=>a.day.localeCompare(b.day)||Object.keys(devices).indexOf(a.component)-Object.keys(devices).indexOf(b.component));
      dailyRows=daily;
      const chooser=$('[data-stats-day]');
      if(chooser){const selected=chooser.value,days=[...new Set(daily.map(d=>d.day))];chooser.replaceChildren(...days.map(day=>{const option=node('option',day);option.value=day;return option;}));chooser.value=days.includes(selected)?selected:data.range.to;dailyTable(chooser.value);}
      countChart(daily);
      text('[data-stats-message]','');text('[data-stats-success]','조회 '+time(stamp));text('[data-stats-generated]','집계 시각: '+time(data.generatedAt)+' · 한국 시간');busy(false);
    }
    const controller=createController({load,loading(){busy(true);root.setAttribute('data-stale','true');text('[data-stats-message]',lastView?'최신 통계 조회 중 · 표시 수치는 이전 조회 결과입니다.':'최신 통계 조회 중');},success:render,failure(error,lastSuccess,input){
      busy(false);if(!lastView)clear();else root.setAttribute('data-stale','true');
      const previous=lastView?' · 이전 조회 결과 ('+lastView.range.from+' ~ '+lastView.range.to+' / '+(devices[lastView.range.component]||'전체 품종')+' / '+lastView.range.source+')를 표시합니다.':'';
      text('[data-stats-message]',(input?'조회 조건 확인: ':'통계 조회 실패: ')+error.message+previous);text('[data-stats-success]',lastSuccess?'조회 '+time(lastSuccess):'조회 전');
    }});
    let active=null;
    const read=()=>selection(mode==='today'?{...range(1),component:'all',source:'VISION_PC'}:{from:$('[data-stats-from]').value,to:$('[data-stats-to]').value,component:$('[data-stats-component]').value,source:$('[data-stats-source]').value});
    function search(){if(controller.busy)return;try{const q=read();active=q;controller.refresh(q);}catch(error){if(!lastView)clear();else root.setAttribute('data-stale','true');text('[data-stats-message]',error.message+(lastView?' · 이전 조회 결과를 표시합니다.':''));}}
    if(mode!=='today'){
      const day=range(1);$('[data-stats-from]').value=day.from;$('[data-stats-to]').value=day.to;
      $('[data-stats-form]').addEventListener('submit',e=>{e.preventDefault();search();});
      root.querySelectorAll('[data-stats-days]').forEach(button=>button.addEventListener('click',()=>{const day=range(Number(button.dataset.statsDays));$('[data-stats-from]').value=day.from;$('[data-stats-to]').value=day.to;search();}));
    }
    function refreshActive(){if(controller.busy)return;if(mode==='today'){search();return;}if(active)controller.refresh(active);else search();}
    $('[data-stats-day]')?.addEventListener('change',()=>dailyTable($('[data-stats-day]').value));
    $('[data-stats-refresh]')?.addEventListener('click',refreshActive);
    doc.addEventListener('statistics:refresh',refreshActive);
    search();return controller;
  }
  const api={selection,range,donutModel,validateView,createController,loadStatistics,dailyRateRows,bind};
  if(typeof module==='object'&&module.exports)module.exports=api;
  else {global.PeriodStatistics=api;global.document.querySelectorAll('[data-period-statistics]').forEach(element=>bind(element));}
})(globalThis);
