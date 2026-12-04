/* Period export contract. The API owns CSV data and filtering. */
(function(root,factory){
  const api=factory();
  if(typeof module==='object'&&module.exports)module.exports=api;
  else root.ScopePeriodCsv=api;
})(typeof globalThis!=='undefined'?globalThis:this,function(){
  'use strict';
  const keys=['from','to','component','judgment','id','source'];
  const sources={VISION_PC:'실제 검출 · VISION_PC',SIMULATOR:'시험 기록 · SIMULATOR',all:'전체 · 시험 기록 포함'};
  const components={UNKNOWN:'보류',MCP3008:'MCP3008',CAMERA_MODULE:'Pi 카메라 모듈'};
  const judgments={PASS:'정상',DEFECT:'불량',HOLD:'보류',PENDING:'검사 대기',COMPLETED:'검사 완료'};
  function day(value){
    if(typeof value!=='string'||!/^\d{4}-\d{2}-\d{2}$/.test(value))throw new Error('유효한 날짜를 입력하세요.');
    const d=new Date(value+'T00:00:00Z');
    if(!Number.isFinite(d.getTime())||d.toISOString().slice(0,10)!==value)throw new Error('유효한 날짜를 입력하세요.');
    return d.getTime();
  }
  function same(a,b){return keys.every(key=>String(a[key]||'')===String(b[key]||''));}
  function selection(fields,result){
    if(!result)throw new Error('검사 이력을 먼저 검색해 주세요. 조회 중이거나 실패한 결과는 내보낼 수 없습니다.');
    if(!same(fields,result.filters))throw new Error('검색 조건이 바뀌었습니다. 먼저 검색한 뒤 CSV를 내려받으세요.');
    const f=result.filters,start=day(f.from),end=day(f.to);
    if(f.from<'1000-01-02'||f.to>'9998-12-31'||start>end)throw new Error('시작일과 종료일을 확인하세요.');
    if((end-start)/86400000+1>31)throw new Error('시작일과 종료일을 포함해 최대 31일까지 내보낼 수 있습니다.');
    if(!Object.hasOwn(sources,f.source)||f.component&&!Object.hasOwn(components,f.component)||f.judgment&&!Object.hasOwn(judgments,f.judgment))throw new Error('검색 조건을 확인하세요.');
    if(f.id&&(!/^[1-9][0-9]{0,9}$/.test(f.id)||Number(f.id)>2147483647))throw new Error('회차 번호를 확인하세요.');
    if(!Number.isSafeInteger(result.snapshot)||result.snapshot<0||result.snapshot>2147483647||!Number.isSafeInteger(result.count)||result.count<0||result.count>10000)throw new Error('조회 상한과 건수를 확인하려면 다시 검색하세요.');
    const query=new URLSearchParams({from_date:f.from,to_date:f.to,source:f.source,snapshot_max_passage_id:String(result.snapshot)});
    if(f.component)query.set('component_type',f.component);
    if(f.id)query.set('passage_id',f.id);
    if(f.judgment)query.set(['COMPLETED','PENDING'].includes(f.judgment)?'execution_status':'final_judgment',f.judgment);
    return {query,filename:'inspection_history_'+f.from+'_'+f.to+'_'+f.source+'.csv',summary:[
      ['기간',f.from+' ~ '+f.to],['품종',components[f.component]||'전체 품종'],
      ['판정·상태',judgments[f.judgment]||'전체 상태'],['출처',sources[f.source]],
      ['회차',f.id||'전체 회차'],['조회 상한',String(result.snapshot)],['조회 당시 건수',result.count+'건 · 모든 페이지']
    ]};
  }
  async function loadCsv(query,signal){
    const response=await fetch('/api/dashboard/export.csv?'+query,{method:'GET',cache:'no-store',signal});
    if(!response.ok){
      let message='CSV를 받지 못했습니다. API 연결과 기간 CSV 지원 여부를 확인하세요.';
      try{const body=await response.json();if(typeof body?.error?.message==='string')message=body.error.message;}catch{}
      throw new Error(message);
    }
    if(response.status!==200)throw new Error('완전한 CSV 응답이 아닙니다. 다시 다운로드해 주세요.');
    if(!response.headers.get('Content-Type')?.toLowerCase().startsWith('text/csv'))throw new Error('CSV 응답 형식이 아닙니다.');
    const blob=await response.blob();
    if(blob.size===0||blob.size>20*1024*1024)throw new Error('CSV 파일 크기를 확인하세요. 최대 20 MiB입니다.');
    return blob;
  }
  function saveCsv(blob,filename,doc){
    const url=URL.createObjectURL(blob),link=doc.createElement('a');
    try{link.href=url;link.download=filename;doc.body.append(link);link.click();}
    finally{link.remove();setTimeout(()=>URL.revokeObjectURL(url),1000);}
  }
  function bind({document:doc,getFields,today,load=loadCsv,save=saveCsv}){
    const $=id=>doc.getElementById(id),dialog=$('csv-dialog'),mode=$('csv-mode');
    let result=null,busy=false,generation=0,controller;
    const range=()=>mode.value==='range';
    const message=value=>{$('csv-count').textContent=value;};
    function request(){
      if(range())return selection(getFields(),result);
      const value=$('csv-date').value,source=$('csv-source').value;
      day(value);
      if(!Object.hasOwn(sources,source))throw new Error('출처를 확인하세요.');
      return {query:new URLSearchParams({date:value,source}),filename:'inspection_history_'+value+'_'+source+'.csv',summary:[]};
    }
    function summary(rows){
      $('csv-range-summary').replaceChildren(...rows.map(([name,value])=>{
        const row=doc.createElement('div'),label=doc.createElement('dt'),detail=doc.createElement('dd');
        label.textContent=name;detail.textContent=value;row.append(label,detail);return row;
      }));
    }
    function sync(status){
      const period=range();
      $('csv-range-controls').hidden=!period;$('csv-day-controls').hidden=period;
      $('csv-date').disabled=period||busy;$('csv-date').required=!period;
      $('csv-source').disabled=period||busy;mode.disabled=busy;
      $('csv-scope').textContent=period?'검색을 완료한 기간과 조건의 전체 기록을 저장합니다. 현재 페이지와 무관합니다.':'선택한 날짜·출처의 전체 기록을 저장합니다. 목록 검색 조건과 페이지는 적용하지 않습니다.';
      try{
        const selected=request();summary(period?selected.summary:[]);
        $('csv-download').disabled=busy;
        message(status||(busy?'서버에서 CSV를 받는 중입니다.':period?'검색한 전체 결과를 다운로드할 준비가 됐습니다.':'선택한 날짜 전체 · '+sources[$('csv-source').value]));
      }catch(error){summary([]);$('csv-download').disabled=true;message(status||error.message);}
    }
    function cancel(){++generation;controller?.abort();controller=null;busy=false;}
    $('history-csv').addEventListener('click',()=>{
      cancel();mode.value='range';$('csv-date').value=result&&result.filters.from===result.filters.to?result.filters.from:today();$('csv-source').value='VISION_PC';sync();dialog.showModal();
    });
    mode.addEventListener('change',()=>{cancel();sync();});
    $('csv-date').addEventListener('input',()=>sync());$('csv-source').addEventListener('change',()=>sync());
    for(const id of ['history-from','history-to','history-component','history-judgment','history-id','history-source']){
      for(const event of ['input','change'])$(id).addEventListener(event,()=>{
        if(range()){cancel();sync();}
      });
    }
    $('csv-cancel').addEventListener('click',()=>dialog.close());
    dialog.addEventListener('close',()=>{cancel();sync();});
    $('csv-form').addEventListener('submit',async event=>{
      event.preventDefault();if(busy)return;
      let selected;try{selected=request();}catch(error){sync(error.message);return;}
      controller=new AbortController();const own=++generation;busy=true;sync('서버에서 CSV를 받는 중입니다.');
      try{
        const blob=await load(selected.query,controller.signal);
        if(own!==generation||!dialog.open)return;
        save(blob,selected.filename,doc);message('다운로드 요청 완료 · '+selected.filename);
      }catch(error){if(own===generation&&error.name!=='AbortError')message('다운로드 실패 · '+error.message);}
      finally{if(own===generation){busy=false;sync($('csv-count').textContent);}}
    });
    return {
      setResult(filters,data){result={filters:{...filters},snapshot:data.snapshot_max_passage_id,count:data.total_count};if(dialog.open)sync();},
      invalidate(){result=null;if(range()){cancel();sync();}},
      dispose(){cancel();result=null;}
    };
  }
  return {selection,loadCsv,bind};
});
