const assert=require('node:assert/strict');
const {test}=require('node:test');
const {model,draw}=require('../app/static/quality_chart.js');
function item(extra={}){
  return {defect_type:'MCP_PIN_MISSING',sample_status:'READY',severity:'WARNING',
    valid_count:100,defect_count:3,minimum_count:100,defect_rate_percent:3,
    warning_percent:3,inspection_request_percent:5,
    window:{start:'2026-10-21T01:00:00Z',end:'2026-10-21T02:00:00Z',minutes:60},...extra};
}
// Minimal DOM for exercising visible chart creation, without a browser or operational data.
class Element{
  constructor(tag){this.tag=tag;this.children=[];this.style={};this.attrs={};this.textContent='';this.ownerDocument={createElement:t=>new Element(t)};}
  append(...children){this.children.push(...children);}
  replaceChildren(...children){this.children=children;}
  setAttribute(k,v){this.attrs[k]=v;}
}
test('keeps server rate and per-type windows without summing or recalculating',()=>{
  const data=model([item({defect_rate_percent:3.125}),item({defect_type:'CAM_LENS_MISSING',window:{minutes:30}})]);
  assert.equal(data.rows[0].rate,3.125);
  assert.equal(data.rows[1].window.minutes,30);
  assert.equal(data.maximum,10);
  assert.equal(data.total,undefined);
});
test('collecting null never becomes a zero-percent bar',()=>{
  const root=new Element('div');
  const data=draw(root,[item({sample_status:'COLLECTING',severity:null,valid_count:40,defect_rate_percent:null})]);
  assert.equal(data.rows[0].rate,null);
  assert.equal(root.children[0].children.some(e=>e.attrs.role==='img'),false);
  assert.match(root.children[0].children[0].children[1].textContent,/40\/100/);
});
test('ready zero remains zero, full scale remains 100, with exact labels',()=>{
  const root=new Element('div');
  const data=draw(root,[item({severity:'NORMAL',defect_count:0,defect_rate_percent:0}),item({defect_count:100,defect_rate_percent:100})]);
  assert.equal(data.maximum,100);
  assert.equal(root.children[0].children[1].children[0].style.width,'0%');
  assert.equal(root.children[1].children[1].children[0].style.width,'100%');
  assert.match(root.children[0].children[1].attrs['aria-label'],/0%/);
});
test('new draw replaces old chart rather than appending prior values',()=>{
  const root=new Element('div');draw(root,[item()]);draw(root,[item({sample_status:'COLLECTING',severity:null,defect_rate_percent:null,valid_count:10})]);
  assert.equal(root.children.length,1);
  assert.equal(root.children[0].children.some(e=>e.attrs.role==='img'),false);
});
