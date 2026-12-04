/* Chart the API's per-type rates; never derive an aggregate from page rows. */
(function (root) {
  'use strict';
  const names = {MCP_LABEL_MISSING:'MCP 라벨 누락',MCP_PIN_MISSING:'MCP 핀 누락',CAM_LENS_MISSING:'카메라 렌즈 누락'};
  function model(items) {
    const rows = items.map(item => ({
      label:names[item.defect_type], status:item.sample_status, severity:item.severity,
      rate:item.defect_rate_percent, valid:item.valid_count, defect:item.defect_count,
      minimum:item.minimum_count, warning:item.warning_percent, inspection:item.inspection_request_percent,
      window:item.window
    }));
    const maximum = Math.min(100, Math.max(10, Math.ceil(Math.max(0,...rows.flatMap(row=>[
      row.rate == null ? 0 : row.rate,row.warning,row.inspection]))/10)*10));
    return {maximum,rows};
  }
  function draw(container, items) {
    const chart=model(items),doc=container.ownerDocument;
    const node=(tag,text,cls)=>{const el=doc.createElement(tag);if(text!=null)el.textContent=text;if(cls)el.className=cls;return el;};
    const percent=value=>new Intl.NumberFormat('ko-KR',{maximumFractionDigits:4}).format(value)+'%';
    const time=value=>new Intl.DateTimeFormat('ko-KR',{timeZone:'Asia/Seoul',dateStyle:'short',timeStyle:'short'}).format(new Date(value));
    const rows=chart.rows.map(row=>{
      const section=node('div',null,'quality-bar-row');
      const heading=node('div',null,'quality-bar-heading');
      heading.append(node('strong',row.label),node('span',row.status==='COLLECTING'?'수집 중 · '+row.valid+'/'+row.minimum+'개':percent(row.rate)));
      section.append(heading);
      if(row.status==='READY'){
        const track=node('div',null,'quality-bar-track');track.setAttribute('role','img');
        track.setAttribute('aria-label',row.label+' '+percent(row.rate)+' · 불량 '+row.defect+' / 유효 '+row.valid+'개 · 가로축 0~'+chart.maximum+'%');
        const fill=node('span',null,'quality-bar-fill '+row.severity);fill.style.width=(row.rate/chart.maximum*100)+'%';track.append(fill);
        for(const [label,value,cls] of [['주의',row.warning,'warning'],['점검',row.inspection,'inspection']]){
          const mark=node('span',null,'quality-bar-mark '+cls);mark.style.left=(value/chart.maximum*100)+'%';mark.title=label+' '+percent(value);track.append(mark);
        }
        section.append(track,node('p','불량 '+row.defect+' / 유효 '+row.valid+'개 · 주의 '+percent(row.warning)+' · 점검 '+percent(row.inspection),'api-hint'));
      } else {

      }

      return section;
    });
    container.replaceChildren(...rows);
    return chart;
  }
  const chart={model,draw};
  if(typeof module==='object'&&module.exports)module.exports=chart;
  else root.QualityChart=chart;
})(globalThis);
