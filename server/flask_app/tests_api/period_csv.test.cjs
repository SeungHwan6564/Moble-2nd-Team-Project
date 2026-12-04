const assert=require('node:assert/strict');
const {test}=require('node:test');
const {selection,loadCsv,bind}=require('../app/static/period_csv.js');
const filters={from:'2026-10-20',to:'2026-10-22',component:'MCP3008',judgment:'DEFECT',id:'',source:'VISION_PC'};
const result=(changes={})=>({filters:{...filters},snapshot:38,count:12,...changes});

test('all pages share the searched filters and snapshot; pending uses execution not judgment',()=>{
  const value=selection(filters,result()),q=value.query;
  assert.equal(q.get('snapshot_max_passage_id'),'38');assert.equal(q.get('component_type'),'MCP3008');
  assert.equal(q.get('final_judgment'),'DEFECT');assert.equal(q.has('page'),false);assert.equal(q.has('page_size'),false);
  assert.equal(value.filename,'inspection_history_2026-10-20_2026-10-22_VISION_PC.csv');
  const f={...filters,judgment:'PENDING',id:'2',source:'all'};
  const pending=selection(f,result({filters:f})).query;
  assert.equal(pending.get('execution_status'),'PENDING');assert.equal(pending.has('final_judgment'),false);
  assert.equal(pending.get('passage_id'),'2');assert.equal(pending.get('source'),'all');
});
test('no result, edited filters, invalid dates, 32 days, unknown source and missing snapshot are blocked',()=>{
  assert.throws(()=>selection(filters,null),/먼저/);
  assert.throws(()=>selection({...filters,source:'all'},result()),/바뀌/);
  for(const change of [{from:'2026-02-30'},{from:'2026-10-01',to:'2026-11-01'},
    {from:'2026-10-23'},{from:'0001-01-01'},{source:'DEMO'},{judgment:'NG'},{id:'0'}]){
    const f={...filters,...change};assert.throws(()=>selection(f,result({filters:f})));
  }
  assert.throws(()=>selection(filters,result({snapshot:null})),/상한/);
  const f={...filters,from:'2024-02-29',to:'2024-03-30'};
  assert.equal(selection(f,result({filters:f,snapshot:0,count:0})).query.get('snapshot_max_passage_id'),'0');
});

class Element{
  constructor(){this.events={};this.value='';this.disabled=false;this.hidden=false;this.open=false;this.textContent='';this.children=[];}
  addEventListener(type,fn){(this.events[type]??=[]).push(fn);}
  emit(type){return Promise.all((this.events[type]||[]).map(fn=>fn({preventDefault(){}})));}
  append(...items){this.children.push(...items);}replaceChildren(...items){this.children=items;}
  showModal(){this.open=true;}close(){this.open=false;this.emit('close');}
}
function fixture(load){
  const ids=['csv-dialog','csv-mode','csv-count','csv-range-controls','csv-day-controls','csv-date','csv-source',
    'csv-scope','csv-download','csv-range-summary','history-csv','csv-cancel','csv-form',
    'history-from','history-to','history-component','history-judgment','history-id','history-source'];
  const els=Object.fromEntries(ids.map(id=>[id,new Element()]));els['csv-mode'].value='range';
  const doc={getElementById:id=>els[id],createElement:()=>new Element()};
  let fields={...filters};const saves=[];
  const control=bind({document:doc,getFields:()=>fields,today:()=> '2026-10-23',load,
    save:(blob,name)=>saves.push({blob,name})});
  return {els,control,saves,edit:change=>{fields={...fields,...change};}};
}
test('range UI blocks before success and after edits/failure; header-only zero result stays downloadable',async()=>{
  const {els,control,edit}=fixture(async()=>new Blob(['csv']));
  await els['history-csv'].emit('click');assert.equal(els['csv-download'].disabled,true);
  control.setResult(filters,{snapshot_max_passage_id:38,total_count:12});
  assert.equal(els['csv-download'].disabled,false);assert.equal(els['csv-range-summary'].children.length,7);
  edit({component:''});await els['history-component'].emit('change');assert.equal(els['csv-download'].disabled,true);
  assert.match(els['csv-count'].textContent,/바뀌/);
  edit({component:'MCP3008'});control.setResult(filters,{snapshot_max_passage_id:0,total_count:0});
  assert.equal(els['csv-download'].disabled,false);
  control.invalidate();assert.equal(els['csv-download'].disabled,true);
});
test('double submits make one request; closing aborts and discards a late response',async()=>{
  let resolve,calls=0,signal;const {els,control,saves}=fixture((query,s)=>{calls++;signal=s;return new Promise(r=>resolve=r);});
  control.setResult(filters,{snapshot_max_passage_id:38,total_count:12});await els['history-csv'].emit('click');
  const pending=els['csv-form'].emit('submit');await els['csv-form'].emit('submit');
  assert.equal(calls,1);assert.equal(els['csv-mode'].disabled,true);assert.equal(els['csv-download'].disabled,true);
  els['csv-dialog'].close();assert.equal(signal.aborted,true);resolve(new Blob(['csv']));await pending;
  assert.equal(saves.length,0);
});
test('new search aborts period download; only a fresh result can enable it',async()=>{
  let resolve,signal;const {els,control,saves}=fixture((q,s)=>{signal=s;return new Promise(r=>resolve=r);});
  control.setResult(filters,{snapshot_max_passage_id:38,total_count:12});await els['history-csv'].emit('click');
  const pending=els['csv-form'].emit('submit');control.invalidate();assert.equal(signal.aborted,true);
  resolve(new Blob(['csv']));await pending;assert.equal(saves.length,0);assert.equal(els['csv-download'].disabled,true);
});
test('download failure has no day fallback, keeps retry available, and success uses chosen filename',async()=>{
  let fail=true,calls=0;const {els,control,saves}=fixture(async q=>{calls++;assert.equal(q.has('date'),false);if(fail)throw new Error('API 미지원');return new Blob(['csv']);});
  control.setResult(filters,{snapshot_max_passage_id:38,total_count:12});await els['history-csv'].emit('click');
  await els['csv-form'].emit('submit');assert.match(els['csv-count'].textContent,/실패.*미지원/);
  assert.equal(els['csv-download'].disabled,false);assert.equal(calls,1);assert.equal(saves.length,0);
  fail=false;await els['csv-form'].emit('submit');assert.equal(saves.length,1);
  assert.equal(saves[0].name,'inspection_history_2026-10-20_2026-10-22_VISION_PC.csv');
});
test('legacy day download remains available even when history lookup fails',async()=>{
  let call;const {els,saves}=fixture(async q=>{call=new URLSearchParams(q);return new Blob(['csv']);});
  await els['history-csv'].emit('click');els['csv-mode'].value='day';await els['csv-mode'].emit('change');
  assert.equal(els['csv-download'].disabled,false);assert.equal(els['csv-range-controls'].hidden,true);
  assert.equal(els['csv-date'].required,true);assert.equal(els['csv-date'].disabled,false);
  await els['csv-form'].emit('submit');assert.deepEqual([...call.keys()],['date','source']);
  assert.equal(saves[0].name,'inspection_history_2026-10-23_VISION_PC.csv');
});
test('transport uses a single fixed GET, handles JSON errors and never accepts HTML or empty data',async()=>{
  const original=global.fetch;let call;
  try{
    global.fetch=async(url,options)=>{call={url,options};return {ok:true,status:200,headers:{get:()=> 'text/csv; charset=utf-8'},blob:async()=>new Blob(['csv'])};};
    const q=selection(filters,result()).query;await loadCsv(q,new AbortController().signal);
    assert.match(call.url,/^\/api\/dashboard\/export\.csv\?/);assert.equal(call.options.method,'GET');assert.equal(call.options.cache,'no-store');
    global.fetch=async()=>({ok:false,json:async()=>({error:{message:'API 규격 미지원'}})});
    await assert.rejects(loadCsv(q),/미지원/);
    global.fetch=async()=>({ok:true,status:200,headers:{get:()=> 'text/html'}});await assert.rejects(loadCsv(q),/형식/);
    global.fetch=async()=>({ok:true,status:200,headers:{get:()=> 'text/csv'},blob:async()=>new Blob([])});await assert.rejects(loadCsv(q),/크기/);
  }finally{global.fetch=original;}
});

test('201, 202, 204 and 206 never read or save a CSV body, even when fetch reports ok',async()=>{
  const original=global.fetch;
  try{
    for(const status of [201,202,204,206]){
      let reads=0,calls=0;
      global.fetch=async()=>{calls++;return {ok:true,status,headers:{get:()=> 'text/csv'},blob:async()=>{reads++;return new Blob(['partial csv']);}};};
      // Observe the real controller's save calls, rather than saving a file in the test.
      const downloads=fixture(async(q,signal)=>loadCsv(q,signal));
      downloads.control.setResult(filters,{snapshot_max_passage_id:38,total_count:12});
      await downloads.els['history-csv'].emit('click');
      await downloads.els['csv-form'].emit('submit');
      assert.equal(calls,1);assert.equal(reads,0);assert.equal(downloads.saves.length,0);
      assert.match(downloads.els['csv-count'].textContent,/다운로드 실패.*완전한 CSV/);
      assert.equal(downloads.els['csv-download'].disabled,false);
    }
  }finally{global.fetch=original;}
});
