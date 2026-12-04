const {test}=require('node:test');
const assert=require('node:assert/strict');
const {safePath,fetchImage,attach}=require('../app/static/inspection_images.js');
function fixture(decode=async()=>{},withViewer=false){
  const revoked=[],ids={},doc={getElementById(id){return ids[id]||null;},createElement(tag){return {tag,textContent:'',style:{},attrs:{},dataset:{},children:[],listeners:{},
    setAttribute(k,v){this.attrs[k]=v;},replaceChildren(...items){this.children=items;},append(...items){this.children.push(...items);},
    removeAttribute(k){delete this[k];delete this.attrs[k];},addEventListener(k,fn){this.listeners[k]=fn;},fire(k){return this.listeners[k]?.();},decode};}};
  if(withViewer){
    for(const id of ['image-viewer-dialog','image-viewer-image','image-viewer-title','image-viewer-caption','record-title'])ids[id]=doc.createElement('div');
    ids['record-title'].textContent='회차 #12 · MCP3008';
    ids['image-viewer-dialog'].showModal=function(){this.open=true;};
    ids['image-viewer-dialog'].close=function(){this.open=false;this.fire('close');};
  }
  const root=doc.createElement('div');root.ownerDocument=doc;
  return {root,revoked,ids,urls:{createObjectURL:()=> 'blob:test',revokeObjectURL:url=>revoked.push(url)}};
}
const camera={path:'/api/images/2',status:'DEFECT',label:'좌측 · LEFT'};
test('fixed image proxy path only; external, traversal and invalid IDs rejected',()=>{
  assert.equal(safePath('/api/images/2'),'/api/images/2');
  for(const path of ['http://example.com/a.png','/api/images/2?x=1','/api/images/0','/api/images/2147483648','C:/test.png','/api/images/../2'])assert.throws(()=>safePath(path));
});
test('GET receives real bytes with no cache; wrong content, empty and oversized bodies fail',async()=>{
  const original=global.fetch;let call,kind='image/png',size=12;
  global.fetch=async(path,options)=>{call={path,options};return {ok:true,headers:{get:()=>kind},blob:async()=>({size})};};
  try{
    assert.equal((await fetchImage('/api/images/2')).size,12);
    assert.equal(call.options.method,'GET');assert.equal(call.options.cache,'no-store');
    kind='text/html';await assert.rejects(fetchImage('/api/images/2'),/형식/);
    kind='image/png';size=0;await assert.rejects(fetchImage('/api/images/2'),/형식/);
    size=10*1024*1024+1;await assert.rejects(fetchImage('/api/images/2'),/용량/);
  }finally{global.fetch=original;}
});
test('API error code gives useful text without exposing raw server error',async()=>{
  const original=global.fetch;global.fetch=async()=>({ok:false,json:async()=>({error:{code:'IMAGE_NOT_AVAILABLE',message:'secret SQL password'}})});
  try{await assert.rejects(fetchImage('/api/images/2'),error=>/저장 상태/.test(error.message)&&!error.message.includes('secret'));}finally{global.fetch=original;}
});
test('missing and not-required images never request a file or invent a picture',async()=>{
  for(const status of ['PASS','NOT_REQUIRED']){
    const f=fixture();let calls=0;
    const result=attach(f.root,{...camera,path:null,status},{...f,load:async()=>{calls++;}});
    await result.ready;assert.equal(calls,0);assert.equal(f.root.children[0].tag,'span');
    assert.equal(f.root.dataset.imageState,status==='NOT_REQUIRED'?'not-required':'not-registered');
  }
});
test('successful browser decode displays image with matching camera label and frees URL on removal',async()=>{
  const f=fixture(),result=attach(f.root,camera,{...f,load:async()=>({size:70})});
  assert.equal(await result.ready,true);assert.equal(f.root.dataset.imageState,'ready');
  assert.equal(f.root.children[0].alt,'좌측 · LEFT 검사 사진');assert.equal(f.root.children[0].src,'blob:test');
  result.dispose();assert.deepEqual(f.revoked,['blob:test']);
});
test('missing file retry is manual and recovers; duplicate retry during loading is ignored',async()=>{
  const f=fixture();let calls=0,release;
  const result=attach(f.root,camera,{...f,load:async()=>{if(++calls===1)throw new Error('사진 파일 없음');return new Promise(r=>release=r);}});
  await result.ready;assert.equal(f.root.dataset.imageState,'error');assert.equal(calls,1);
  assert.equal(f.root.children[1].textContent,'사진 다시 조회');
  const retry=result.retry();assert.equal(await result.retry(),false);assert.equal(calls,2);
  release({size:70});await retry;assert.equal(f.root.dataset.imageState,'ready');result.dispose();
});
test('corrupt bytes fail at browser decoding; never show a broken or prior image',async()=>{
  const f=fixture(async()=>{throw new Error('decode error');});
  const result=attach(f.root,camera,{...f,load:async()=>({size:70})});
  assert.equal(await result.ready,false);assert.equal(f.root.dataset.imageState,'error');
  assert.match(f.root.children[0].textContent,/손상/);assert.equal(f.root.children.some(c=>c.tag==='img'),false);assert.equal(f.revoked.length,1);
});
test('a late previous-passage image cannot replace the current card',async()=>{
  const f=fixture();let release;
  const result=attach(f.root,camera,{...f,load:()=>new Promise(r=>release=r)});
  result.dispose();release({size:70});assert.equal(await result.ready,false);
  assert.equal(f.root.children.some(c=>c.tag==='img'),false);assert.equal(f.revoked.length,0);
});
test('request deadline gives timeout and manual retry rather than indefinite loading',async()=>{
  const f=fixture();const result=attach(f.root,camera,{...f,timeoutMs:5,load:(path,signal)=>new Promise((resolve,reject)=>signal.addEventListener('abort',()=>{const e=new Error('abort');e.name='AbortError';reject(e);} ))});
  assert.equal(await result.ready,false);assert.match(f.root.children[0].textContent,/초과/);assert.equal(f.root.dataset.imageState,'error');
});
test('enlarging uses the decoded image and preserves camera/passage identity without another request',async()=>{
  const f=fixture(async()=>{},true);let calls=0;
  const result=attach(f.root,camera,{...f,load:async()=>{calls++;return {size:70};}});
  await result.ready;
  const open=f.root.children[0],dialog=f.ids['image-viewer-dialog'],large=f.ids['image-viewer-image'];
  assert.equal(open.tag,'button');assert.equal(open.attrs['aria-haspopup'],'dialog');
  assert.equal(open.children[0].alt,'좌측 · LEFT 검사 사진');
  open.fire('click');
  assert.equal(dialog.open,true);assert.equal(large.src,open.children[0].src);
  assert.equal(f.ids['image-viewer-title'].textContent,'좌측 · LEFT 검사 사진');
  assert.equal(f.ids['image-viewer-caption'].textContent,'회차 #12 · MCP3008');
  assert.equal(calls,1);
  dialog.close();assert.equal(large.src,undefined);assert.deepEqual(f.revoked,[]);
  open.fire('click');assert.equal(dialog.open,true);assert.equal(calls,1);
  result.dispose();assert.equal(dialog.open,false);assert.equal(large.src,undefined);assert.deepEqual(f.revoked,['blob:test']);
});
test('refresh invalidates the enlarged old image and does not automatically display new bytes in it',async()=>{
  const f=fixture(async()=>{},true);let calls=0;
  const result=attach(f.root,camera,{...f,load:async()=>{calls++;return {size:70};}});
  await result.ready;f.root.children[0].fire('click');
  assert.equal(f.ids['image-viewer-dialog'].open,true);
  await result.retry();
  assert.equal(calls,2);assert.equal(f.ids['image-viewer-dialog'].open,false);
  assert.equal(f.ids['image-viewer-image'].src,undefined);assert.deepEqual(f.revoked,['blob:test']);
  result.dispose();
});
