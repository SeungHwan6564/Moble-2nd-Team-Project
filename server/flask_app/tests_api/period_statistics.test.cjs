const assert=require('node:assert/strict');
const {test}=require('node:test');
const fs=require('node:fs');
const {selection,range,donutModel,validateView,createController,loadStatistics,dailyRateRows,bind}=require('../app/static/period_statistics.js');
const q={from:'2026-10-22',to:'2026-10-22',component:'all',source:'VISION_PC'};
test('31-day statistics accept 93 daily groups including UNKNOWN holds',()=>{
  const query={...q,from:'2026-10-01',to:'2026-10-31'},data=view(query);
  data.devices.push({component:'UNKNOWN',normal:0,defect:0,hold:1,pending:0});
  data.totals.hold++;data.totals.inspected++;
  data.daily=[];
  for(let day=1;day<=31;day++)for(const device of data.devices){
    data.daily.push({day:'2026-10-'+String(day).padStart(2,'0'),component:device.component,
      normal:day===1?device.normal:0,defect:day===1?device.defect:0,hold:day===1?device.hold:0,pending:day===1?device.pending:0,rates:[]});
  }
  assert.equal(validateView(data,query).daily.length,93);
  assert.equal(data.devices[2].hold,1);
});
function view(query=q){
  const devices=[{component:'MCP3008',normal:95,defect:5,hold:10,pending:2},{component:'CAMERA_MODULE',normal:1,defect:1,hold:2,pending:1}];
  const types=[{component:'MCP3008',type:'MCP_LABEL_MISSING',valid:100,defect:0,excluded:12,rate:0},
    {component:'MCP3008',type:'MCP_PIN_MISSING',valid:100,defect:5,excluded:12,rate:5},
    {component:'CAMERA_MODULE',type:'CAM_LENS_MISSING',valid:2,defect:1,excluded:3,rate:50}];
  return {range:{...query},generatedAt:'2026-10-22T03:00:00Z',totals:{inspected:117,normal:96,defect:6,hold:12,pending:3},devices,types,
    daily:devices.map(d=>({day:query.from,...d,rates:types.filter(t=>t.component===d.component).map(t=>({type:t.type,value:t.rate,valid:t.valid,defect:t.defect}))}))};
}
test('31 inclusive days, leap dates and recent 7 days cross months correctly',()=>{
  assert.equal(selection({...q,from:'2026-10-01',to:'2026-10-31'}).days,31);
  assert.throws(()=>selection({...q,from:'2026-10-01',to:'2026-11-01'}),/31/);
  assert.throws(()=>selection({...q,from:'2026-02-30'}),/유효/);
  assert.deepEqual(range(7,'2024-03-02'),{from:'2024-02-25',to:'2024-03-02'});
});
test('donut excludes hold and pending, differentiates unknown, empty and real 0%',()=>{
  const d=donutModel({normal:95,defect:5,hold:10,pending:20});
  assert.equal(d.total,100);assert.equal(d.defectPercent,5);assert.equal(d.normalPercent,95);
  assert.equal(donutModel(null).state,'unknown');
  assert.equal(donutModel({normal:0,defect:0,hold:10,pending:0}).defectPercent,null);
  assert.equal(donutModel({normal:1,defect:0,hold:0,pending:0}).defectPercent,0);
});
test('late wrong-filter response is rejected; server rates remain unchanged',()=>{
  const data=view();data.types[1].rate=5.125;
  assert.equal(validateView(data,q).types[1].rate,5.125);
  assert.throws(()=>validateView(data,{...q,source:'all'}),/범위/);
});
test('controller prevents overlapping GETs and uses server generated_at, no automatic repeat',async()=>{
  let release,calls=0,successStamp;
  const controller=createController({load:()=>{calls++;return new Promise(r=>release=r);},loading(){},success(d,stamp){successStamp=stamp;},failure(){assert.fail('unexpected');}});
  const first=controller.refresh(q);assert.equal(await controller.refresh(q),false);assert.equal(calls,1);
  release(view());assert.equal(await first,true);assert.equal(successStamp,'2026-10-22T03:00:00Z');
  await new Promise(r=>setImmediate(r));assert.equal(calls,1);assert.equal(controller.busy,false);
});
test('network errors preserve last successful timestamp and never invoke success with zero',async()=>{
  let calls=0,successes=0,last=null;
  const controller=createController({load:async()=>{if(++calls===1)return view();throw new Error('offline');},loading(){},success(){successes++;},failure(error,stamp){last=stamp;}});
  await controller.refresh(q);await controller.refresh(q);
  assert.equal(successes,1);assert.equal(last,'2026-10-22T03:00:00Z');
});
test('network adapter uses only fixed local GET and allowed parameters',async()=>{
  const original=global.fetch;let call;
  global.fetch=async(url,options)=>{call={url,options};return {ok:true,headers:{get:()=> 'application/json'},json:async()=>({data:view()})};};
  try{
    await loadStatistics(q);const u=new URL(call.url,'http://localhost');assert.equal(u.pathname,'/api/dashboard/statistics');
    assert.deepEqual([...u.searchParams.keys()],['from_date','to_date','source']);assert.equal(call.options.method,'GET');
    await loadStatistics({...q,component:'MCP3008'});assert.match(call.url,/component_type=MCP3008/);
  }finally{global.fetch=original;}
});
class Element{
  constructor(tag,doc){this.tag=tag;this.ownerDocument=doc;this.children=[];this.style={};this.attrs={};this.dataset={};this.events={};this.textContent='';this.disabled=false;this.map={};}
  setAttribute(k,v){this.attrs[k]=v;}removeAttribute(k){delete this.attrs[k];}
  append(...children){this.children.push(...children);}prepend(...children){this.children.unshift(...children);}
  replaceChildren(...children){this.children=children;}
  addEventListener(k,v){this.events[k]=v;}
  querySelector(s){if(s==='[data-stats-donut] > span')return this.map['[data-stats-donut]'].children.at(-1);return this.map[s]||null;}
  querySelectorAll(s){return this.groups?.[s]||[];}
}
function ui(){
  const doc={createElement:t=>new Element(t,doc),createElementNS:(ns,t)=>{const e=new Element(t,doc);e.namespaceURI=ns;return e;},events:{},addEventListener(k,v){this.events[k]=v;}};
  const root=new Element('section',doc);root.dataset.statisticsMode='period';
  for(const key of ['form','from','to','component','source','refresh','range','message','success','generated','types','daily','daily-chart','types-chart','rate-chart','day'])root.map['[data-stats-'+key+']']=new Element('div',doc);
  root.map['[data-stats-component]'].value='all';root.map['[data-stats-source]'].value='VISION_PC';
  const cards=['MCP3008','CAMERA_MODULE'].map(kind=>{const card=new Element('figure',doc);card.dataset.statsDevice=kind;for(const key of ['donut','normal-percent','defect-percent','device-counts'])card.map['[data-stats-'+key+']']=new Element('div',doc);return card;});
  const counts=['inspected','normal','defect','hold'].map(key=>{const e=new Element('b',doc);e.dataset.statsCount=key;return e;});
  const controls=['from','to','component','source','refresh'].map(k=>root.map['[data-stats-'+k+']']);
  root.groups={'[data-stats-device]':cards,'[data-stats-count]':counts,'button,input,select':controls,'[data-stats-days]':[]};
  return {root,cards,counts,controls,doc};
}
test('visible UI replaces charts, excludes hold from donut and retains clearly stale display on failed refresh',async()=>{
  const {root,cards,counts,controls,doc}=ui();let calls=0,fail=false,release;
  const controller=bind(root,{load:async query=>{calls++;if(fail)throw new Error('서버 응답 시간 초과');return view(query);}});
  await new Promise(r=>setImmediate(r));assert.equal(controller.busy,false);assert.equal(calls,1);
  assert.equal(counts[0].textContent,'114개');assert.match(cards[0].map['[data-stats-device-counts]'].textContent,/보류 10개/);
  assert.equal(cards[0].map['[data-stats-defect-percent]'].textContent,'5%');
  assert.equal(root.map['[data-stats-types]'].children.length,3);
  assert.equal(counts.length,4);
  assert.equal(root.map['[data-stats-daily]'].children[0].children.length,5);
  assert.equal(root.map['[data-stats-daily-chart]'].children[0].children.filter(e=>e.tag==='rect').length,6);
  assert.equal(root.map['[data-stats-daily]'].children[0].children[0].textContent,'MCP3008');
  assert.equal(root.map['[data-stats-rate-chart]'].children.length,3);
  assert.equal(root.map['[data-stats-rate-chart]'].children[0].children[0].children[0].textContent,'MCP3008 · 라벨 누락');
  assert.equal(cards[0].map['[data-stats-donut]'].children[0].children.length,3);
  doc.events['statistics:refresh']();await new Promise(r=>setImmediate(r));assert.equal(calls,2);
  assert.equal(cards[0].map['[data-stats-donut]'].children.length,2);
  fail=true;doc.events['statistics:refresh']();await new Promise(r=>setImmediate(r));
  assert.equal(counts[0].textContent,'114개');assert.equal(root.attrs['data-stale'],'true');
  assert.match(root.map['[data-stats-message]'].textContent,/이전 조회 결과/);assert.match(root.map['[data-stats-success]'].textContent,/12:00:00/);
  assert.equal(controls.every(c=>!c.disabled),true);
});
test('first failure shows unavailable values, not zero or demo fixtures',async()=>{
  const {root,counts}=ui();bind(root,{load:async()=>{throw new Error('미적용 API');}});
  await new Promise(r=>setImmediate(r));assert.equal(counts[0].textContent,'—');
  assert.match(root.map['[data-stats-message]'].textContent,/조회 실패/);
});
test('applied source and brand stay attached to displayed statistics until a successful new query',async()=>{
  const {root}=ui();let fail=false;
  bind(root,{load:async query=>{
    if(fail)throw new Error('offline');const data=view(query);
    if(query.component!=='all')for(const key of ['devices','types','daily'])data[key]=data[key].filter(row=>row.component===query.component);
    return data;
  }});
  await new Promise(r=>setImmediate(r));
  const applied=root.map['[data-stats-range]'].textContent;
  assert.match(applied,/전체 품종 · 실제 검출/);
  root.map['[data-stats-component]'].value='MCP3008';
  root.map['[data-stats-source]'].value='SIMULATOR';
  assert.equal(root.map['[data-stats-range]'].textContent,applied);
  fail=true;root.map['[data-stats-form]'].events.submit({preventDefault(){}});
  await new Promise(r=>setImmediate(r));
  assert.equal(root.map['[data-stats-range]'].textContent,applied);
  assert.match(root.map['[data-stats-message]'].textContent,/이전 조회 결과/);
  fail=false;root.map['[data-stats-form]'].events.submit({preventDefault(){}});
  await new Promise(r=>setImmediate(r));
  assert.match(root.map['[data-stats-range]'].textContent,/MCP3008 · 시험 기록/);
});
test('dashboard no longer schedules five-second page or quality polling',()=>{
  const source=fs.readFileSync(require.resolve('../app/static/api_dashboard.js'),'utf8');
  assert.doesNotMatch(source,/setInterval|setTimeout|visibilitychange|refreshTimer/);
});

test('selected day comparison preserves server rate/counts, separates 0% from no valid data and respects component filter',()=>{
  const data=view();
  data.daily[0].rates[1].value=5.125;
  data.daily[1].rates[0]={type:'CAM_LENS_MISSING',value:null,valid:0,defect:0};
  const rows=dailyRateRows(data.daily,q.from);
  assert.equal(rows.length,3);assert.equal(rows[0].state,'ready');assert.equal(rows[0].rate,0);
  assert.equal(rows[0].valid,100);assert.equal(rows[0].defect,0);
  assert.equal(rows[1].rate,5.125);assert.equal(rows[1].defect,5);
  assert.equal(rows[2].state,'empty');assert.equal(rows[2].rate,null);
  assert.equal(dailyRateRows(data.daily,q.from,'CAMERA_MODULE').length,1);
  assert.equal(dailyRateRows(data.daily,'2026-10-23')[0].state,'unavailable');
});

test('changing comparison date replaces bars and visible counts without another GET or changing the count trend',async()=>{
  const {root}=ui();let calls=0;
  bind(root,{load:async query=>{
    calls++;const data=view(query);
    if(query.from!==query.to){
      const second=data.daily.map(row=>({...row,day:query.to,rates:row.rates.map(r=>({...r,value:null,valid:0,defect:0}))}));
      data.daily.push(...second);
    }
    return data;
  }});
  await new Promise(r=>setImmediate(r));
  root.map['[data-stats-from]'].value='2026-10-22';root.map['[data-stats-to]'].value='2026-10-23';
  root.map['[data-stats-form]'].events.submit({preventDefault(){}});
  await new Promise(r=>setImmediate(r));
  const chart=root.map['[data-stats-rate-chart]'],trend=root.map['[data-stats-daily-chart]'].children[0];
  assert.equal(chart.children[0].children[0].children[1].textContent,'집계 대상 없음');
  const before=calls;root.map['[data-stats-day]'].value='2026-10-22';root.map['[data-stats-day]'].events.change();
  assert.equal(calls,before);assert.equal(root.map['[data-stats-daily-chart]'].children[0],trend);
  assert.equal(chart.children[0].children[0].children[1].textContent,'0%');
  assert.equal(chart.children[0].children[2].textContent,'불량 0건 / 집계 대상 100건');
  assert.equal(chart.children[1].children[1].children[0].style.width,'5%');
});
