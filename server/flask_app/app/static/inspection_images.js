/* Images come from the fixed Flask proxy; no file paths or demo fallback. */
(function(global){
  'use strict';
  const messages={
    IMAGE_NOT_AVAILABLE:'등록된 사진 파일을 찾을 수 없습니다. 검사 서버의 저장 상태를 확인하세요.',
    API_UNAVAILABLE:'사진 서버에 연결할 수 없습니다.',API_TIMEOUT:'사진 응답 시간이 초과됐습니다.',
    API_ACCESS_DENIED:'사진 조회 권한을 확인하세요.',DATABASE_UNAVAILABLE:'사진 정보를 조회할 수 없습니다. 서버의 DB 연결을 확인하세요.',
    API_BAD_RESPONSE:'사진 형식 또는 용량을 확인하세요. JPEG·PNG·BMP, 최대 10MB를 지원합니다.'
  };
  const viewerOwners=new WeakMap(),boundViewers=new WeakSet();
  function safePath(path){
    if(typeof path!=='string'||!/^\/api\/images\/[1-9][0-9]*$/.test(path)||Number(path.split('/').at(-1))>2147483647)throw new Error('검사 사진 주소를 확인하세요.');
    return path;
  }
  async function fetchImage(path,signal){
    safePath(path);
    let response;
    try{response=await fetch(path,{method:'GET',signal,cache:'no-store',headers:{Accept:'image/jpeg,image/png,image/bmp'}});}
    catch(error){if(error.name==='AbortError')throw error;throw new Error(messages.API_UNAVAILABLE);}
    if(!response.ok){
      let code;try{code=(await response.json()).error?.code;}catch(_){}
      throw new Error(messages[code]||'검사 사진을 불러오지 못했습니다. 잠시 후 다시 조회하세요.');
    }
    const type=(response.headers.get('content-type')||'').split(';')[0].trim().toLowerCase();
    if(!['image/jpeg','image/png','image/bmp'].includes(type))throw new Error(messages.API_BAD_RESPONSE);
    let blob;try{blob=await response.blob();}catch(error){if(error.name==='AbortError')throw error;throw new Error(messages.API_UNAVAILABLE);}
    if(!blob.size||blob.size>10*1024*1024)throw new Error(messages.API_BAD_RESPONSE);
    return blob;
  }
  function attach(root,{path,status,label},{load=fetchImage,urls=URL,timeoutMs=35000}={}){
    const doc=root.ownerDocument,node=(tag,text)=>{const el=doc.createElement(tag);if(text)el.textContent=text;return el;};
    const viewer=doc.getElementById?.('image-viewer-dialog'),largeImage=doc.getElementById?.('image-viewer-image');
    let controller,busy=false,disposed=false,objectUrl=null,sequence=0;
    const message=node('span'),button=node('button','사진 다시 조회');button.type='button';button.className='button button-white image-retry';
    if(viewer&&largeImage&&!boundViewers.has(viewer)){
      boundViewers.add(viewer);
      viewer.addEventListener('close',()=>{
        if(viewer.open)return;
        viewerOwners.delete(viewer);largeImage.removeAttribute('src');largeImage.alt='';
      });
    }
    function clearViewer(){
      if(viewer&&largeImage&&viewerOwners.get(viewer)===root){
        viewerOwners.delete(viewer);if(viewer.open)viewer.close();
        largeImage.removeAttribute('src');largeImage.alt='';
      }
    }
    function enlarge(){
      if(disposed||!objectUrl||!viewer||!largeImage||viewer.open)return;
      viewerOwners.set(viewer,root);
      doc.getElementById('image-viewer-title').textContent=label+' 검사 사진';
      doc.getElementById('image-viewer-caption').textContent=doc.getElementById('record-title')?.textContent||'';
      largeImage.alt=label+' 검사 사진 크게 보기';largeImage.src=objectUrl;viewer.showModal();
    }
    function clearUrl(){clearViewer();if(objectUrl!==null){urls.revokeObjectURL(objectUrl);objectUrl=null;}}
    function show(state,text,retry=false){root.dataset.imageState=state;root.setAttribute('aria-busy','false');message.textContent=text;root.replaceChildren(message);if(retry)root.append(button);}
    async function refresh(){
      if(disposed||busy||!path||status==='NOT_REQUIRED')return false;
      busy=true;button.disabled=true;const own=++sequence;controller=new AbortController();
      clearUrl();show('loading','검사 사진 불러오는 중');root.setAttribute('aria-busy','true');
      const timer=setTimeout(()=>controller.abort(),timeoutMs);
      try{
        safePath(path);const blob=await load(path,controller.signal);if(disposed||own!==sequence)return false;
        objectUrl=urls.createObjectURL(blob);const image=node('img');image.alt=label+' 검사 사진';image.src=objectUrl;
        try{await image.decode();}catch(_){throw new Error('사진을 표시할 수 없습니다. 손상되었거나 지원하지 않는 파일입니다.');}
        if(disposed||own!==sequence)return false;
        if(viewer&&largeImage){
          const open=node('button');open.type='button';open.className='image-open';
          open.setAttribute('aria-label',label+' 검사 사진 크게 보기');open.setAttribute('aria-haspopup','dialog');open.setAttribute('aria-controls','image-viewer-dialog');
          open.append(image,node('span','크게 보기'));open.addEventListener('click',enlarge);root.replaceChildren(open);
        }else root.replaceChildren(image);
        root.dataset.imageState='ready';root.setAttribute('aria-busy','false');return true;
      }catch(error){
        if(disposed||own!==sequence)return false;
        clearUrl();show('error',error.name==='AbortError'?messages.API_TIMEOUT:error.message,true);return false;
      }finally{clearTimeout(timer);if(own===sequence){busy=false;button.disabled=false;}}
    }
    button.addEventListener('click',refresh);
    if(status==='NOT_REQUIRED')show('not-required','이 제품에는 해당 측면 검사가 필요하지 않습니다.');
    else if(!path)show('not-registered','등록된 검사 사진 없음');
    const ready=path&&status!=='NOT_REQUIRED'?refresh():Promise.resolve(false);
    return {ready,retry:refresh,dispose(){disposed=true;++sequence;controller?.abort();clearUrl();}};
  }
  const api={safePath,fetchImage,attach};
  if(typeof module==='object'&&module.exports)module.exports=api;else global.InspectionImages=api;
})(globalThis);
