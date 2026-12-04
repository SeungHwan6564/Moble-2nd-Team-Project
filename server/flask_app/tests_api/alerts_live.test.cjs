"use strict";
// 실제 페이지 스크립트를 최소 DOM에서 실행한다. API는 모의 응답이며 DB에 연결하지 않는다.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const path = require('node:path');
const source = fs.readFileSync(path.join(__dirname, '../app/static/api_dashboard.js'), 'utf8');

class Element {
  constructor() { this.dataset={};this.children=[];this.listeners={};this.textContent='';this.value='';this.hidden=false;this.disabled=false;this.classes=new Set();this.classList={toggle:(name,on)=>on?this.classes.add(name):this.classes.delete(name),contains:name=>this.classes.has(name)}; }
  addEventListener(name, listener) { this.listeners[name]=listener; }
  emit(name) { this.listeners[name]?.({preventDefault(){}}); }
  append(...children) { this.children.push(...children); }
  replaceChildren(...children) { this.children=children; }
  setAttribute(name, value) { this[name]=value; }
  close() {}
}
const settle = () => new Promise(resolve => setImmediate(resolve));
function harness() {
  const ids=['quality-alerts','quality-alert-form','quality-alert-status','quality-alert-limit','quality-alert-message','quality-alert-retry','quality-alert-error-details','quality-alert-error-detail','quality-alert-content','quality-alert-rows','quality-alert-count','quality-alert-generated','quality-alert-last-success','quality-alert-facts','quality-alert-extra','quality-alert-selection','alert-evidence-dialog','refresh-button','sidebar','mobile-scrim','menu-button','menu-close'];
  const elements=Object.fromEntries(ids.map(id=>[id,new Element()]));
  elements['quality-alert-status'].value='active';elements['quality-alert-limit'].value='5';
  const evidence=new Element(), calls=[], replies=[];
  const document={body:new Element(),getElementById:id=>elements[id]||null,createElement:()=>new Element(),querySelector:selector=>selector==='.alert-evidence'?evidence:null,querySelectorAll:()=>[],addEventListener(){},dispatchEvent(){}};
  document.body.dataset.mode='live';
  const context={document,window:{addEventListener(){}},location:{href:'http://localhost/alerts',search:''},URL,URLSearchParams,AbortController,Intl,Date,CustomEvent:class {},matchMedia:()=>({matches:false,addEventListener(){}}),fetch:async(url,options)=>{calls.push({url,options});const next=replies.shift()||{items:[],filter:{limit:5},generated_at:'2026-10-24T00:00:00Z'};return next.error?{ok:false,json:async()=>({error:next.error})}:{ok:true,json:async()=>({data:next})};}};
  vm.runInNewContext(source,context);
  return {elements,evidence,calls,replies};
}
test('initial alerts page queries live API and keeps an empty response empty',async()=>{
  const h=harness();await settle();
  assert.deepEqual(h.calls.map(c=>c.url),['/api/dashboard/quality/alerts?status=active&limit=5']);
  assert.equal(h.calls[0].options.cache,'no-store');
  assert.match(h.elements['quality-alert-count'].textContent,/^0건/);
  assert.match(h.elements['quality-alert-rows'].children[0].children[0].textContent,/서버가 반환한 목록이 비어/);
  assert.equal(h.elements['quality-alert-content'].hidden,false);
});
test('filter and refresh use API results; selection shows server process and evidence',async()=>{
  const h=harness();await settle();
  const item={alert_id:42,component_type:'MCP3008',defect_type:'MCP_PIN_MISSING',status:'OPEN',severity:'WARNING',title:'서버 알림',message:'서버 발생 안내',process_name:'리드 가공 공정',valid_count:100,defect_count:3,defect_rate_percent:3,threshold_percent:3,window:{start:'2026-10-24T00:00:00Z',end:'2026-10-24T01:00:00Z',minutes:60},occurred_at:'2026-10-24T00:59:00Z'};
  const data={items:[item],filter:{limit:10},generated_at:'2026-10-24T01:00:00Z'};
  h.replies.push(data);h.elements['quality-alert-status'].value='OPEN';h.elements['quality-alert-limit'].value='10';h.elements['quality-alert-form'].emit('submit');await settle();
  assert.equal(h.calls.at(-1).url,'/api/dashboard/quality/alerts?status=OPEN&limit=10');
  assert.match(h.elements['quality-alert-count'].textContent,/^1건/);
  h.elements['quality-alert-rows'].children[0].children[5].children[0].emit('click');
  const facts=h.elements['quality-alert-extra'].children.map(row=>row.children.map(e=>e.textContent).join(':')).join('\n');
  assert.match(facts,/공정 매핑:리드 가공 공정/);assert.match(facts,/데이터 구분:실제 API 조회/);
  assert.equal(h.evidence.disabled,false);
  h.replies.push(data);h.elements['refresh-button'].emit('click');await settle();
  assert.equal(h.calls.length,3);assert.equal(h.elements['quality-alert-facts'].hidden,false);
});
test('API failure hides stale results and never substitutes simulated alerts',async()=>{
  const h=harness();await settle();
  h.replies.push({error:{code:'QUALITY_DISABLED',message:'감시 비활성'}});h.elements['refresh-button'].emit('click');await settle();
  assert.equal(h.elements['quality-alert-content'].hidden,true);
  assert.equal(h.elements['quality-alert-rows'].children.length,0);
  assert.equal(h.elements['quality-alert-message'].textContent,'품질 감시 꺼짐');
  assert.equal(h.elements['quality-alert-error-detail'].textContent,'감시 비활성');
});
