"use strict";

(() => {
  const $ = (id) => document.getElementById(id);
  const page = document.body.dataset.page;
  const config = JSON.parse($("page-config").textContent);
  const names = config.components;
  const colors = config.colors;
  const defects = config.defects;
  const positions = {TOP: "상부 · 종류 분류", LEFT: "좌측 · 불량 검사", RIGHT: "우측 · 불량 검사"};
  const labels = {OK: "정상", NG: "불량", UNDECIDABLE: "판정불가", IN_PROGRESS: "검사 중"};
  const alertLabels = {OPEN: "새 알림", ACKNOWLEDGED: "확인됨", RESOLVED: "조치 완료"};
  const state = {data: null, selected: null, position: null, page: 1, alertStatus: "ALL", eventLevel: "ALL", alertId: null, operations: null};
  let requestController, toastTimer;
  const esc = (value) => String(value ?? "").replace(/[&<>"']/g, (character) => ({"&":"&amp;", "<":"&lt;", ">":"&gt;", '"':"&quot;", "'":"&#39;"}[character]));
  const number = (value) => new Intl.NumberFormat("ko-KR").format(Number(value) || 0);
  const percent = (value) => value == null ? "—" : Number(value).toFixed(1);
  const dateTime = (value, full = false) => value ? new Intl.DateTimeFormat("ko-KR", {timeZone: "Asia/Seoul", ...(full ? {year: "numeric"} : {}), month:"2-digit",day:"2-digit",hour:"2-digit",minute:"2-digit",hour12:false}).format(new Date(value)) : "—";
  const timeOnly = (value) => value ? new Intl.DateTimeFormat("ko-KR", {timeZone:"Asia/Seoul",hour:"2-digit",minute:"2-digit",second:"2-digit",hour12:false}).format(new Date(value)) : "—";
  const dayString = (value = new Date()) => new Intl.DateTimeFormat("sv-SE", {timeZone: "Asia/Seoul", year:"numeric",month:"2-digit",day:"2-digit"}).format(value);
  const recordId = (id) => "IN-" + String(id).padStart(6, "0");
  const badge = (judgment) => `<span class="status-badge ${{OK:"ok",NG:"ng",UNDECIDABLE:"undecidable",IN_PROGRESS:"pending",OPEN:"ng",ACKNOWLEDGED:"undecidable",RESOLVED:"ok"}[judgment] || "pending"}">${esc(labels[judgment] || alertLabels[judgment] || judgment)}</span>`;
  const empty = (title, description = "조건을 바꾸거나 가상 데이터를 불러와 주세요.") => `<div class="empty-state"><strong>${esc(title)}</strong><span>${esc(description)}</span></div>`;
  const setText = (id, value) => { if ($(id)) $(id).textContent = value; };

  function toast(message, error = false) {
    clearTimeout(toastTimer); $("toast").textContent = message; $("toast").classList.toggle("error", error); $("toast").hidden = false;
    toastTimer = setTimeout(() => { $("toast").hidden = true; }, 4200);
  }

  async function api(url, options = {}) {
    const headers = {"Accept":"application/json", ...options.headers};
    if (options.method === "POST") { headers["Content-Type"] = "application/json"; headers["X-CSRF-Token"] = document.querySelector('meta[name="csrf-token"]').content; }
    const response = await fetch(url, {...options, headers});
    const body = await response.json();
    if (!response.ok) throw new Error(body.error?.message || "요청을 처리하지 못했습니다.");
    return body.data;
  }

  function parameters() {
    const params = new URLSearchParams();
    if ($("period")) params.set("range", $("period").value);
    if ($("component-filter")?.value) params.set("component", $("component-filter").value);
    if ($("policy-filter")) params.set("policy", $("policy-filter").value);
    if ($("search-input")?.value.trim()) params.set("q", $("search-input").value.trim());
    if ($("period")?.value === "custom") {params.set("start", $("start-date").value); params.set("end", $("end-date").value);}
    if ($("judgment-filter")?.value) params.set("judgment", $("judgment-filter").value);
    params.set("page", state.page); params.set("per_page", page === "inspections" ? 15 : 8);
    return params;
  }

  function connection(connected) {
    $("db-dot").className = "dot " + (connected ? "connected" : "failed");
    setText("db-state", connected ? "Flask · MySQL 연결됨" : "DB 연결 확인 필요");
  }

  async function load() {
    requestController?.abort(); requestController = new AbortController();
    const controller = requestController;
    $("refresh-button").classList.add("loading");
    try {
      const data = await api("/api/dashboard/snapshot?" + parameters(), {signal: controller.signal});
      if (controller !== requestController) return;
      state.data = data; connection(true); $("error-banner").hidden = true;
      renderMetrics(data); renderTrend(data); renderComponents(data); renderTables(data); renderAnalytics(data); renderAlerts(data); renderEvents(data);
      const active = (data.alert_counts.OPEN || 0) + (data.alert_counts.ACKNOWLEDGED || 0);
      $("nav-alert-count").textContent = active; $("nav-alert-count").hidden = active === 0;
      $("demo-button").disabled = data.demo_available;
      if (data.demo_available) $("demo-button").innerHTML = '<span aria-hidden="true">✓</span> 가상 데이터 준비됨';
      setText("updated-at", "최근 조회 " + timeOnly(data.generated_at) + " · KST");
      if (page === "overview") {
        const current = data.passages.find((item) => item.id === state.selected?.id);
        const selected = current || data.passages.find((item) => item.defects.length) || data.passages.find((item) => item.inspections.length) || data.passages[0];
        if (selected) selectPassage(selected, false); else $("inline-inspector").innerHTML = empty("조회된 검사 기록이 없습니다.");
      }
      if (page === "criteria") await renderCriteria();
      if (page === "operations") await loadOperations();
    } catch (error) {
      if (error.name !== "AbortError") {connection(false); $("error-banner").hidden = false; setText("error-message", error.message || "서버 연결을 확인해 주세요.");}
    } finally {if (controller === requestController) $("refresh-button").classList.remove("loading");}
  }

  function renderMetrics(data) {
    if (!$("metrics")) return;
    for (const [id, value, unit] of [["metric-total",data.overall.total_count,"개"],["metric-ok",data.overall.ok_count,"개"],["metric-ng",data.overall.ng_count,"개"]]) $(id).innerHTML = number(value) + `<small>${unit}</small>`;
    $("metric-rate").innerHTML = percent(data.overall.defect_rate_percent) + "<small>%</small>";
    setText("metric-pending", `검사 중 ${number(data.overall.in_progress_count)}개 · 판정불가 ${number(data.overall.undecidable_count)}개`);
    setText("metric-defects", `개별 불량 ${number(data.defects.reduce((sum,item) => sum + item.count, 0))}건 검출`);
    setText("metric-policy", `판정불가 ${data.policy === "exclude" ? "제외" : "포함"} · 회차 기준`);
  }

  function renderTrend(data) {
    if (!$("trend-chart")) return;
    const values = data.trend, width = 740, height = 220, left = 35, right = 16, top = 16, bottom = 34;
    const innerWidth = width-left-right, innerHeight = height-top-bottom;
    const max = Math.max(5, Math.ceil(Math.max(...values.map((item) => item.finalized_count), 0) / 5) * 5);
    let html = `<svg viewBox="0 0 ${width} ${height}" role="img" aria-label="일별 정상·불량·판정불가 검사 건수">`;
    for (let step = 0; step <= 4; step++) {const y = top + innerHeight * step/4; html += `<line class="chart-gridline" x1="${left}" y1="${y}" x2="${width-right}" y2="${y}"/><text class="chart-text" x="${left-10}" y="${y+3}" text-anchor="end">${Math.round(max*(1-step/4))}</text>`;}
    const slot = innerWidth / Math.max(values.length, 1), bar = Math.min(28, slot * 0.37);
    values.forEach((item,index) => {
      let y = top+innerHeight; const x = left+slot*(index+.5)-bar/2;
      for (const [key,color] of [["ok_count","#70ad99"],["ng_count","#eb8b68"],["undecidable_count","#c5ccd8"]]) {
        const h = item[key]/max*innerHeight; y-=h;
        html += `<rect x="${x}" y="${y}" width="${bar}" height="${h}" fill="${color}" rx="${h>3 ? 2 : 0}"><title>${esc(item.date)} ${key === "ok_count" ? "정상" : key === "ng_count" ? "불량" : "판정불가"} ${item[key]}개</title></rect>`;
      }
      if (values.length <= 10 || index % Math.ceil(values.length/7) === 0 || index === values.length-1) html += `<text class="chart-text" x="${x+bar/2}" y="${height-12}" text-anchor="middle">${Number(item.date.slice(5,7))}/${Number(item.date.slice(8))}</text>`;
    });
    html += "</svg>"; $("trend-chart").innerHTML = html;
    setText("trend-period", `${data.trend_start.replaceAll("-", ".")} — ${data.trend_end.replaceAll("-", ".")} · 최대 30일 표시`);
  }

  function renderComponents(data) {
    if ($("component-bars")) $("component-bars").innerHTML = data.components.map((item) => `<div><div class="component-bar-head"><span class="component-name"><i style="background:${colors[item.component_type]}"></i>${esc(item.label)}</span><span class="component-number">${percent(item.defect_rate_percent)}%<small>${number(item.ng_count)}/${number(item.denominator)}개</small></span></div><div class="bar-track"><div class="bar-fill" style="background:${colors[item.component_type]};width:${item.defect_rate_percent ?? 0}%"></div></div></div>`).join("");
    if ($("component-summary")) $("component-summary").innerHTML = '<div class="summary-component head"><span>소자 종류</span><span>정상</span><span>불량</span><span>불량률</span></div>' + data.components.map((item) => `<div class="summary-component"><span class="component-name"><i style="background:${colors[item.component_type]}"></i>${esc(item.label)}</span><span>${number(item.ok_count)}</span><span>${number(item.ng_count)}</span><span class="rate">${percent(item.defect_rate_percent)}%</span></div>`).join("");
  }

  function renderTables(data) {
    const key = page === "inspections" ? "history" : "recent";
    if (!$(key+"-rows")) return;
    $(key+"-rows").innerHTML = data.passages.length ? data.passages.map((item) => `<tr data-passage="${item.id}" tabindex="0" aria-label="${recordId(item.id)} ${esc(item.component_label)} 상세 보기" class="${item.id === state.selected?.id ? "selected" : ""}"><td><span class="record-id">${recordId(item.id)}</span><span class="record-time">${dateTime(item.created_at)}</span></td><td><i class="table-chip" style="background:${colors[item.component_type]}"></i>${esc(item.component_label)}</td><td>${badge(item.final_judgment || "IN_PROGRESS")}</td><td>${item.defects.length ? esc(defects[item.defects[0].defect_type] || item.defects[0].defect_type) + (item.defects.length > 1 ? ` <span class="muted">+${item.defects.length-1}</span>` : "") : '<span class="muted">—</span>'}</td><td class="optional-col">${routeLabel(item.sort_result)}</td><td><span class="table-chevron">›</span></td></tr>`).join("") : '<tr><td colspan="6">'+ empty("조건에 맞는 검사 기록이 없습니다.") +'</td></tr>';
    setText(key+"-range", `전체 ${number(data.pagination.total)}개 중 ${data.passages.length ? number((state.page-1)*data.pagination.per_page+1) : 0}–${number(Math.min(state.page*data.pagination.per_page,data.pagination.total))}개`);
    setText("recent-count", number(data.pagination.total));
    document.querySelectorAll("[data-page-label]").forEach((node) => {node.textContent = `${state.page} / ${Math.max(data.pagination.pages,1)}`;});
    document.querySelectorAll("[data-page-prev]").forEach((node) => {node.disabled = state.page <= 1;});
    document.querySelectorAll("[data-page-next]").forEach((node) => {node.disabled = state.page >= data.pagination.pages;});
  }

  function routeLabel(result) {
    if (!result) return '<span class="muted">대기</span>';
    const label = {UNASSIGNED:"경로 미지정",REJECT:"불량 경로",HOLD:"보류 경로"}[result.target_route] || result.target_route;
    return esc(label) + (result.discharge_confirmed ? '<span style="color:#83a994;margin-left:5px">✓</span>' : "");
  }

  function componentIllustration(code, inspection) {
    const details = inspection?.defects || [];
    const codes = details.map((item) => item.defect_type), line = "#e78b69";
    let content = "";
    if (code === "MCP3008") {
      for (let index=0;index<8;index++) {
        const missing=details.some((item)=>item.defect_type==="PIN_MISSING" && item.pin_number===index+1);
        const y=51+index*12;
        if (!(missing && inspection.position==="LEFT")) content+=`<path d="M118 ${y}h-24" stroke="#c9b486" stroke-width="6"/>`;
        if (!(missing && inspection.position==="RIGHT")) content+=`<path d="M242 ${y}h24" stroke="#c9b486" stroke-width="6"/>`;
      }
      content+='<rect x="116" y="37" width="128" height="114" rx="7" fill="#171e24" stroke="#485960"/><path d="M166 38a14 14 0 0 0 28 0" fill="#172228" stroke="#48585f"/>';
      if (!codes.includes("LABEL_MISSING")) content+='<text x="180" y="88" text-anchor="middle" fill="#b8c9c6" font-size="14" font-family="monospace">MCP3008</text><text x="180" y="105" text-anchor="middle" fill="#667c83" font-size="8">8-CHANNEL ADC</text>';
      if (codes.includes("LABEL_MISSING")) content+=`<rect x="128" y="65" width="104" height="48" fill="none" stroke="${line}" stroke-dasharray="4 2"/><text x="180" y="93" text-anchor="middle" fill="${line}" font-size="9">LABEL MISSING</text>`;
      if (codes.includes("PIN_MISSING")) content+=`<rect x="${inspection.position==="RIGHT"?236:82}" y="65" width="42" height="70" fill="none" stroke="${line}" stroke-dasharray="4 2"/><text x="180" y="173" text-anchor="middle" fill="${line}" font-size="9">PIN MISSING</text>`;
    } else if (code === "RASPBERRY_PI_CAMERA_MODULE") {
      content+='<rect x="109" y="38" width="142" height="115" rx="3" fill="#427866" stroke="#759b7e"/><rect x="141" y="62" width="78" height="71" rx="4" fill="#283638"/><rect x="149" y="151" width="62" height="17" fill="#b7b7a0"/>';
      for(const [x,y] of [[119,48],[241,48],[119,143],[241,143]]) content+=`<circle cx="${x}" cy="${y}" r="5" fill="#c5b179"/>`;
      if (!codes.includes("LENS_MISSING")) content+='<circle cx="180" cy="96" r="34" fill="#202b30" stroke="#6d7e81" stroke-width="3"/><circle cx="180" cy="96" r="24" fill="#151e26" stroke="#3c555c" stroke-width="4"/><circle cx="180" cy="96" r="13" fill="#274b5b"/>';
      else content+=`<rect x="137" y="53" width="92" height="85" fill="none" stroke="${line}" stroke-dasharray="4 2"/><text x="180" y="30" text-anchor="middle" fill="${line}" font-size="9">LENS MISSING</text>`;
    }
    return `<svg class="component-illustration" viewBox="0 0 360 190" role="img" aria-label="${esc(names[code])} 가상 도식"><ellipse cx="180" cy="174" rx="91" ry="8" fill="#111b20" opacity=".32"/>${content}</svg>`;
  }

  function inspectorHTML(record) {
    const inspections = record.inspections;
    const selected = inspections.find((item) => item.position === state.position) || inspections.find((item) => item.judgment === "NG") || inspections[0];
    state.position = selected?.position || null;
    const result = selected?.judgment || record.final_judgment || "IN_PROGRESS";
    const classification = selected?.position === "TOP";
    const stepBadge = classification ? `<span class="status-badge ${result==="OK"?"ok":"pending"}">${result==="OK"?"종류 분류 완료":"분류 확인 필요"}</span>` : badge(result);
    const sortHistory = (record.sort_results || []).slice().reverse();
    const route = (value) => ({A:"A 경로",B:"B 경로",C:"C 경로",D:"D 경로",REJECT:"불량 경로",HOLD:"보류 경로",UNASSIGNED:"미지정"}[value] || value || "미확인");
    return `
      <div class="preview-stage"><span class="preview-tag">${esc(selected?.position || "WAITING")} VIEW</span><span class="preview-status">${stepBadge}</span>${componentIllustration(record.component_type, selected)}<span class="schematic-note">가상 검사 도식 · 실제 촬영 이미지 아님</span></div>
      <div class="position-tabs">${Object.entries(positions).map(([code,label])=>`<button type="button" data-position="${code}" class="${code === state.position ? "active" : ""}" ${!inspections.some((item)=>item.position===code) ? "disabled" : ""}>${label}</button>`).join("")}</div>
      <div class="inspector-title"><strong>${esc(record.component_label)}</strong><span>${recordId(record.id)} ${record.simulated ? '<i class="source-tag">가상</i>' : ''}</span></div>
      <p class="inspection-step-note">${classification ? "상부 카메라 · 소자 종류 분류 / YOLO 연동 예정" : "좌우 카메라 · 누락 불량 검사 / OpenCV 연동 예정"}<br>현재 표시는 가상 결과입니다.</p>
      <dl class="detail-facts">
        <div><dt>위치별 검사 시각</dt><dd>${dateTime(selected?.inspected_at || record.created_at)}</dd></div>
        <div><dt>신뢰도</dt><dd>${selected?.confidence != null ? (selected.confidence*100).toFixed(1)+"%" : "—"}</dd></div>
        <div><dt>${classification ? "분류 기준 버전" : "불량 검사 기준"}</dt><dd>${esc(selected?.criteria_version || "대기")}</dd></div>
        <div><dt>회차 최종 판정</dt><dd>${badge(record.final_judgment || "IN_PROGRESS")}</dd></div>
        <div><dt>최종 판정 시각</dt><dd>${dateTime(record.finalized_at)}</dd></div>
        <div><dt>분류 결과</dt><dd>${routeLabel(record.sort_result)}</dd></div>
      </dl>
      <div class="detected-list">${(selected?.defects || []).map((item)=>`<div class="detected-item"><i class="small-dot"></i>${esc(defects[item.defect_type] || item.defect_type)}<span>${item.pin_number != null ? item.pin_number + "번 핀" : esc(item.location || "")}</span></div>`).join("")}</div>
      ${!selected?.defects.length ? '<div class="no-defects">'+(classification ? "상부는 두 소자의 종류를 분류합니다. 불량 결과는 좌우 검사에서 확인하세요." : selected ? "이 위치에서 기록된 누락 불량이 없습니다." : "검사 결과 수신 대기 중입니다.")+'</div>' : ''}
      <details class="inspection-evidence"><summary>분류·배출 이력 ${sortHistory.length}건</summary>${sortHistory.length ? sortHistory.map((item)=>`<p>목표: ${esc(route(item.target_route))} → 실제: ${esc(route(item.actual_route))}<br>배출 ${item.discharge_confirmed ? "확인" : "미확인"} · ${dateTime(item.completed_at)} · ${esc(item.source)}${item.actual_route && item.actual_route !== item.target_route ? '<br><strong class="coral-text">목표 경로와 실제 경로가 다릅니다.</strong>' : ''}</p>`).join("") : '<p>분류 결과 수신 대기 중입니다.</p>'}</details>
      <details class="inspection-evidence"><summary>작업·측정 근거와 데이터 출처</summary><p>작업: ${esc(record.work_order_name)}<br>출처: ${esc(selected?.source || "미수신")} · ${esc(selected?.inspection_item || "—")}</p>${selected?.image_path ? `<p>기록된 이미지 경로: ${esc(selected.image_path)}</p>` : ''}<pre>${esc(JSON.stringify(selected?.measurements || {},null,2))}</pre><p>최종 판정 정책: ${esc(record.final_policy_version || "미정")}</p></details>`;
  }

  function selectPassage(record, modal) {
    if (state.selected?.id !== record.id) state.position = null;
    state.selected = record;
    const html = inspectorHTML(record);
    if ($("inline-inspector")) $("inline-inspector").innerHTML = html;
    $("dialog-inspector").innerHTML = html;
    setText("preview-caption", recordId(record.id) + " · " + (record.simulated ? "가상 검사 기록" : "검사 기록"));
    document.querySelectorAll("tr[data-passage]").forEach((node)=>node.classList.toggle("selected", Number(node.dataset.passage)===record.id));
    if (modal && !$("inspection-dialog").open) $("inspection-dialog").showModal();
  }

  function renderAnalytics(data) {
    if (!$("defect-bars")) return;
    const max = Math.max(...data.defects.map((item)=>item.count),1);
    $("defect-bars").innerHTML = data.defects.length ? data.defects.map((item)=>`<div><div class="defect-bar-head"><span>${esc(item.label)}<small>${esc(item.component_label)}</small></span><strong>${number(item.count)}건</strong></div><div class="bar-track"><div class="bar-fill" style="width:${item.count/max*100}%;background:${colors[item.component_type]}"></div></div></div>`).join("") : empty("기록된 불량 상세가 없습니다.");
    $("process-guides").innerHTML = data.defects.length ? data.defects.map((item)=>`<article class="guide-card"><small>${esc(item.component_label)} · ${number(item.passage_count)}개 회차</small><h3>${esc(item.label)}</h3><p>${esc(item.check_guide)}</p></article>`).join("") : '<div class="empty-inline">불량 기록이 생기면 관련 점검 안내를 보여 줍니다.</div>';
  }

  function renderAlerts(data) {
    if ($("overview-alerts")) {
      const active = data.alerts.filter((item)=>item.status !== "RESOLVED").slice(0,3);
      $("overview-alerts").innerHTML = active.length ? active.map((item)=>`<a href="/alerts" class="attention-item"><i></i><div><strong>${esc(item.title)}</strong><p>${esc(item.check_guide)}</p></div></a>`).join("") : '<div class="empty-inline">조회 조건에 해당하는 미해제 알림이 없습니다.</div>';
    }
    if (!$("alert-list")) return;
    setText("alert-total", Object.values(data.alert_counts).reduce((sum,value)=>sum+value,0));
    const visible = data.alerts.filter((item)=>state.alertStatus === "ALL" || item.status === state.alertStatus);
    $("alert-list").innerHTML = visible.length ? visible.map((item)=>`<article class="alert-card"><div class="alert-card-top"><span class="alert-symbol">!</span><div><h3>${esc(item.title)} ${badge(item.status)}${item.source === "SIMULATOR" ? '<span class="source-tag">가상</span>' : ''}</h3><div class="alert-time">${dateTime(item.occurred_at,true)} · 알림 #${item.id}</div></div><button class="button button-white" data-alert-action="${item.id}">${item.status === "RESOLVED" ? "메모 추가" : "조치 기록"}</button></div><p>${esc(item.message)}</p><div class="alert-guide"><b>${esc(item.check_guide)}</b><span>발생 ${item.defect_count}/${item.valid_count}개 · ${percent(item.defect_rate_percent)}% / 기준 ${percent(item.threshold_percent)}%</span></div><details class="action-history" ${item.actions.length ? "open" : ""}><summary>확인·조치 이력 ${item.actions.length}건 · 판정불가 ${item.rule_snapshot?.undecidable_policy === "include" ? "포함" : "제외"}</summary><ul>${item.actions.map((action)=>`<li><strong>${esc(action.actor)}</strong> · ${{ACKNOWLEDGE:"확인",NOTE:"메모",RESOLVE:"조치 완료"}[action.action_type]} · ${dateTime(action.created_at)}<br>${esc(action.note)}</li>`).join("")}</ul></details></article>`).join("") : empty("이 상태의 알림이 없습니다.","다른 상태를 선택하거나 조회 조건을 변경해 주세요.");
  }

  function renderEvents(data) {
    if (!$("event-rows")) return;
    const visible = data.events.filter((item)=>state.eventLevel === "ALL" || item.level === state.eventLevel);
    $("event-rows").innerHTML = visible.length ? visible.map((item)=>`<tr><td>${dateTime(item.occurred_at)}<span class="record-time">${esc(item.event_type)}</span></td><td><span class="event-level ${["INFO","ERROR","WARNING"].includes(item.level) ? item.level : "INFO"}">${{INFO:"일반",ERROR:"오류",WARNING:"주의"}[item.level] || esc(item.level)}</span></td><td>${esc(item.device)}<span class="record-time">${esc(item.process_stage || "—")}</span></td><td class="event-message">${esc(item.message)}${item.error_code ? `<span class="record-time">${esc(item.error_code)}</span>` : ''}</td><td>${item.source === "SIMULATOR" ? '<span class="source-tag">가상</span>' : esc(item.source)}</td></tr>`).join("") : '<tr><td colspan="5">'+empty("조회된 설비 이벤트가 없습니다.")+'</td></tr>';
    setText("event-count", `조회 기간의 전체 이벤트 ${number(data.event_total)}건 · 최근 최대 80건 중 ${number(visible.length)}건 표시 · 설비 공통 기록`);
  }

  async function renderCriteria() {
    const [catalog, rules] = await Promise.all([api("/api/catalog"), api("/api/alert-rules")]);
    $("criteria-cards").innerHTML = Object.entries(catalog.components).map(([code,items])=>`<section class="panel criteria-card"><div class="criteria-card-head"><span class="criteria-card-icon">▧</span><div><h3>${esc(names[code])}</h3><small>${esc(code)} · 누락 검사 기준</small></div></div>${Object.entries(items).map(([defect,guide])=>`<div class="criteria-item"><span>${esc(defects[defect] || defect)}</span><span>${esc(guide)}</span></div>`).join("")}</section>`).join("");
    $("rule-list").innerHTML = rules.length ? rules.map((item)=>`<div class="rule-row"><div>${esc(item.name)}<small>${esc(names[item.component_type])} · ${esc(defects[item.defect_type] || item.defect_type)}</small></div><div>${percent(item.threshold_percent)}% 초과<small>최근 ${number(item.window_minutes)}분 · 최소 ${item.minimum_count}개 · 판정불가 ${item.undecidable_policy === "exclude" ? "제외" : "포함"}</small></div></div>`).join("") : empty("등록된 알림 규칙이 없습니다.");
  }

  function sparkline(history, key, color) {
    const values = history.map((item)=>item.sensor_state?.[key]).filter((value)=>typeof value === "number");
    if (!values.length) return "";
    const min=Math.min(...values)-1,max=Math.max(...values)+1;
    const points=values.map((value,index)=>`${8+index/Math.max(values.length-1,1)*282},${37-(value-min)/(max-min)*30}`).join(" ");
    return `<svg viewBox="0 0 300 44" preserveAspectRatio="none" role="img" aria-label="가상 ${key === "temperature_c" ? "온도" : "습도"} 기록 추이"><path d="M${points.replaceAll(" "," L")} L290 44 L8 44Z" fill="${color}0d"/><polyline points="${points}" stroke="${color}" stroke-width="1.8" fill="none"/></svg>`;
  }

  function environmentStatus(value, low, high) {
    if (typeof value !== "number") return {className:"unknown", label:"미수신", bad:false};
    if (low == null && high == null) return {className:"unknown",label:"점검 기준 미설정",bad:false};
    const bad=(low!=null && value<low)||(high!=null && value>high);
    return {className:bad?"warning":"good",label:bad?"설정 범위 이탈":"설정 범위 내",bad};
  }

  async function loadOperations() {
    const data = await api("/api/dashboard/operations"); state.operations=data;
    const event=data.telemetry;
    if(!event) {$("operations-content").innerHTML=empty("아직 설비 상태 데이터가 없습니다.","가상 데이터를 불러오거나 가상 상태 적용 버튼을 눌러 화면을 확인하세요.");setText("telemetry-time","하드웨어 미연결 · 수신 기록 없음");return;}
    const sensors=event.sensor_state||{},motors=event.motor_state||{},servo=event.servo_state||{},limits=data.limits;
    const temperature=environmentStatus(sensors.temperature_c,limits.temperature_min,limits.temperature_max);
    const humidity=environmentStatus(sensors.humidity_percent,limits.humidity_min,limits.humidity_max);
    const fault=Boolean(sensors.fault_active), mainStopped=motors.main?.state === "STOP";
    const stageIndex = fault ? 0 : ({"소자 투입":0,"소자 종류 분류":1,"누락 불량 검사":2,"분류 완료":3}[event.process_stage] ?? -1);
    const issueCount=Number(temperature.bad)+Number(humidity.bad)+Number(fault);
    const isDemo=event.source === "SIMULATOR";
    const stale=!isDemo && (Date.now()-new Date(event.occurred_at).getTime())/1000>data.stale_after_seconds;
    setText("telemetry-time",`${isDemo ? "가상 기록" : "최근 입력"} ${dateTime(event.occurred_at)} · 실제 장비 미연결`);
    const limitText=(low,high,unit)=>low==null&&high==null ? "허용 범위 미지정" : `${low==null?"제한 없음":low}${unit} ~ ${high==null?"제한 없음":high}${unit}`;
    const envCard=(kind,title,value,unit,status,low,high,color)=>`<article class="panel operation-kpi ${status.className}"><div class="metric-label">${title}<span class="tiny-badge">가상 값</span></div><div class="operation-value">${typeof value === "number" ? value.toFixed(1) : "—"}<small>${unit}</small></div><p>${esc(status.label)} · ${esc(limitText(low,high,unit))}</p><div class="mini-chart">${sparkline(data.history,kind,color)}</div></article>`;
    const motorCard=(key,label)=>{const motor=motors[key]||{},running=motor.state==="RUN";return `<div class="motor-card"><div class="motor-graphic ${running?"running":""}"><svg viewBox="0 0 36 36" fill="none" stroke="currentColor" stroke-width="1.4" aria-hidden="true"><circle cx="18" cy="18" r="4"/><path d="M18 14c-13-15-17 7-4 4M22 18c15-13-7-17-4-4M18 22c13 15 17-7 4-4M14 18C-1 31 21 35 18 22"/></svg></div><div><h3>${label}</h3><div class="motor-values"><span><b>${motor.rpm ?? "—"}</b> RPM</span><span><b>${motor.current_a ?? "—"}</b> A</span></div></div><span class="status-badge ${running?"ok":motor.state==="STOP"?"ng":"pending"}">${running?"운전 예시":motor.state==="STOP"?"정지 예시":"미수신"}</span></div>`;};
    $("operations-content").innerHTML=`${stale?'<div class="operation-warning">최근 입력이 30초 이상 갱신되지 않았습니다. 상태를 확인해 주세요.</div>':''}${issueCount?`<div class="operation-warning">가상 상태에서 ${issueCount}개 점검 항목이 있습니다. ${temperature.bad?"온도 범위 이탈 · ":""}${humidity.bad?"습도 범위 이탈 · ":""}${fault?"공정 FAULT 예시":"환경 설정 기준을 확인하세요."}</div>`:''}<div class="operations-kpis"><article class="panel operation-kpi ${fault?"warning":"good"}"><div class="metric-label">현재 공정 상태<span class="tiny-badge">가상 상태</span></div><div class="operation-value">${fault?"공정 보류":esc(event.process_stage||"검사 대기")}</div><p>${esc(event.process_stage||"공정 정보 미수신")}</p><div class="mini-chart"><span class="health-summary ${fault?"all-warning":"all-good"}"><i></i>${fault?"FAULT 발생 예시":"동작 상태 표시 예시"}</span></div></article>${envCard("temperature_c","공정 온도",sensors.temperature_c,"°C",temperature,limits.temperature_min,limits.temperature_max,"#d79a73")}${envCard("humidity_percent","상대 습도",sensors.humidity_percent,"%",humidity,limits.humidity_min,limits.humidity_max,"#7b9dbd")}<article class="panel operation-kpi ${issueCount?"warning":"unknown"}"><div class="metric-label">확인할 점검 항목<span class="tiny-badge">설정 기준</span></div><div class="operation-value">${issueCount}<small>개</small></div><p>${limits.temperature_min==null&&limits.temperature_max==null&&limits.humidity_min==null&&limits.humidity_max==null?"온습도 기준 미설정":"온습도 범위 · 공정 FAULT"}</p><div class="mini-chart"><button type="button" class="limits-button" data-open-limits>온습도 점검 기준 설정 →</button></div></article></div><div class="operation-grid"><section class="panel"><div class="panel-heading"><div><h2>공정 흐름</h2><p>상부는 종류 분류 · 좌우는 누락 검사 · 연동 예정</p></div><span class="tiny-badge">SIMULATION</span></div><div class="process-flow">${["소자 투입","소자 종류 분류","누락 불량 검사","분류·배출"].map((label,index)=>`<div class="flow-stage ${index===stageIndex?fault?"fault":"current":""}"><div class="flow-node">${index+1}</div><strong>${label}</strong><span>${["메인 벨트","상부 · YOLO 예정","좌우 · OpenCV 예정","보조 벨트"][index]}</span></div>`).join("")}</div><div class="process-state-note"><span>현재 표시 단계</span><b>${esc(event.process_stage||"미수신")} ${fault?"· 점검 필요":"· 가상 스냅샷"}</b></div></section><section class="panel"><div class="panel-heading"><div><h2>모터 상태</h2><p>메인·보조 벨트의 가상 구동 정보</p></div><span class="tiny-badge">임의 값</span></div><div class="motor-cards">${motorCard("main","메인 컨베이어 모터")}${motorCard("auxiliary","보조 컨베이어 모터")}</div></section></div><div class="operation-grid"><section class="panel"><div class="panel-heading"><div><h2>센서 상태</h2><p>감지 여부와 응답 상태를 구분합니다.</p></div><span class="tiny-badge">임의 값</span></div><div class="sensor-grid">${[["entry_sensor","투입 위치 센서"],["inspection_sensor","검사 위치 센서"],["discharge_sensor","배출 확인 센서"]].map(([key,label])=>`<div class="sensor-card"><strong>${label}</strong><span><i class="sensor-indicator ${sensors[key]===true?"on":sensors[key]==null?"error":""}"></i>${sensors[key]===true?"감지":sensors[key]===false?"미감지":"미응답"}</span></div>`).join("")}</div></section><section class="panel"><div class="panel-heading"><div><h2>서보 상태</h2><p>B/C 분류 장치의 가상 위치 정보</p></div><span class="tiny-badge">임의 값</span></div><div class="servo-list"><div class="servo-row"><span>B 경로 서보</span><strong>${servo.b_angle??"—"}<small>°</small></strong></div><div class="servo-row"><span>C 경로 서보</span><strong>${servo.c_angle??"—"}<small>°</small></strong></div></div></section></div><p class="operation-snapshot-note">${isDemo?"모든 수치는 임의로 생성한 가상 데이터입니다.":"입력된 데이터의 실제 측정 여부는 확인되지 않았습니다."} · 기록 시각 ${dateTime(event.occurred_at,true)} · ${mainStopped?"메인 모터 정지 예시":"실제 장비 제어 없음"}</p>`;
  }

  $("filters")?.addEventListener("submit",(event)=>{event.preventDefault();state.page=1;history.replaceState(null,"",location.pathname+"?"+parameters());load();});
  $("period")?.addEventListener("change",()=>{$("custom-dates").hidden=$("period").value!=="custom";});
  $("judgment-filter")?.addEventListener("change",()=>{state.page=1;load();});
  $("refresh-button").addEventListener("click",load);$("retry-button").addEventListener("click",load);
  $("demo-button").addEventListener("click",async()=>{const button=$("demo-button");button.disabled=true;try{const result=await api("/api/dashboard/demo",{method:"POST",body:"{}"});toast(result.message);state.page=1;await load();}catch(error){toast(error.message,true);button.disabled=false;}});
  $("export-button")?.addEventListener("click",async()=>{try{const response=await fetch("/api/dashboard/export.csv?"+parameters());if(!response.ok){const body=await response.json();throw new Error(body.error.message);}const blob=await response.blob();const url=URL.createObjectURL(blob),anchor=document.createElement("a");anchor.href=url;anchor.download="inspection-history.csv";anchor.click();setTimeout(()=>URL.revokeObjectURL(url),1000);toast("현재 조회 조건의 검사 이력을 내려받았습니다.");}catch(error){toast(error.message,true);}});
  $("alert-tabs")?.addEventListener("click",(event)=>{const button=event.target.closest("[data-status]");if(!button)return;state.alertStatus=button.dataset.status;$("alert-tabs").querySelectorAll("button").forEach((node)=>node.classList.toggle("active",node===button));renderAlerts(state.data);});
  $("event-level")?.addEventListener("change",()=>{state.eventLevel=$("event-level").value;renderEvents(state.data);});
  document.addEventListener("click",async(event)=>{
    const close=event.target.closest("[data-close-dialog]");if(close){close.closest("dialog").close();return;}
    const previous=event.target.closest("[data-page-prev]"),next=event.target.closest("[data-page-next]");if(previous||next){state.page+=previous?-1:1;load();return;}
    const row=event.target.closest("[data-passage]");if(row){const item=state.data?.passages.find((record)=>record.id===Number(row.dataset.passage));if(item)selectPassage(item,page!=="overview");return;}
    const position=event.target.closest("[data-position]");if(position){state.position=position.dataset.position;selectPassage(state.selected,false);return;}
    const alert=event.target.closest("[data-alert-action]");if(alert){const item=state.data.alerts.find((record)=>record.id===Number(alert.dataset.alertAction));state.alertId=item.id;setText("action-title",item.title);$("action-note").value="";$("action-type").querySelector('[value="ACKNOWLEDGE"]').disabled=item.status!=="OPEN";$("action-type").querySelector('[value="RESOLVE"]').disabled=item.status==="RESOLVED";$("action-type").value=item.status==="OPEN"?"ACKNOWLEDGE":"NOTE";$("action-dialog").showModal();return;}
    if(event.target.closest("[data-open-limits]")){const limits=state.operations?.limits||{};for(const key of ["temperature_min","temperature_max","humidity_min","humidity_max"])$(key.replace("_","-")).value=limits[key]??"";$("limits-dialog").showModal();}
  });
  document.addEventListener("keydown",(event)=>{if((event.key==="Enter"||event.key===" ")&&event.target.matches("tr[data-passage]")){event.preventDefault();event.target.click();}});
  $("action-form").addEventListener("submit",async(event)=>{event.preventDefault();const button=event.submitter;button.disabled=true;try{await api(`/api/dashboard/alerts/${state.alertId}/actions`,{method:"POST",body:JSON.stringify({request_id:crypto.randomUUID(),action_type:$("action-type").value,actor:$("action-actor").value,note:$("action-note").value})});$("action-dialog").close();toast("관리자 조치를 저장했습니다.");await load();}catch(error){toast(error.message,true);}finally{button.disabled=false;}});
  $("limits-form").addEventListener("submit",async(event)=>{event.preventDefault();const data={};for(const key of ["temperature_min","temperature_max","humidity_min","humidity_max"]){const value=$(key.replace("_","-")).value;data[key]=value===""?null:Number(value);}try{await api("/api/dashboard/monitoring/limits",{method:"POST",body:JSON.stringify(data)});$("limits-dialog").close();toast("온습도 점검 기준을 저장했습니다.");await loadOperations();}catch(error){toast(error.message,true);}});
  $("example-limits").addEventListener("click",()=>{for(const [id,value] of [["temperature-min",18],["temperature-max",32],["humidity-min",30],["humidity-max",65]])$(id).value=value;toast("예시 범위를 채웠습니다. 저장하면 화면 점검 기준에 적용됩니다.");});
  $("scenario-button")?.addEventListener("click",async()=>{const button=$("scenario-button");button.disabled=true;try{await api("/api/dashboard/monitoring/scenario",{method:"POST",body:JSON.stringify({scenario:$("scenario").value})});toast("가상 상태를 적용했습니다. 실제 장비에는 명령을 보내지 않습니다.");await load();}catch(error){toast(error.message,true);}finally{button.disabled=false;}});
  $("evaluate-rules")?.addEventListener("click",async()=>{const button=$("evaluate-rules");button.disabled=true;try{const result=await api("/api/dashboard/alerts/evaluate",{method:"POST",body:"{}"});toast(`${result.evaluated_count}개 규칙을 평가했습니다. 새 알림 ${result.created_count}개`);await load();}catch(error){toast(error.message,true);}finally{button.disabled=false;}});
  $("help-button").addEventListener("click",()=>$("help-dialog").showModal());
  $("menu-button").addEventListener("click",()=>{const open=$("sidebar").classList.toggle("open");$("mobile-scrim").hidden=!open;$("menu-button").setAttribute("aria-expanded",String(open));});
  $("mobile-scrim").addEventListener("click",()=>{$("sidebar").classList.remove("open");$("mobile-scrim").hidden=true;$("menu-button").setAttribute("aria-expanded","false");});
  document.querySelectorAll("dialog").forEach((dialog)=>dialog.addEventListener("click",(event)=>{if(event.target===dialog){const rect=dialog.getBoundingClientRect();if(event.clientX<rect.left||event.clientX>rect.right||event.clientY<rect.top||event.clientY>rect.bottom)dialog.close();}}));
  setText("today-label",new Intl.DateTimeFormat("ko-KR",{timeZone:"Asia/Seoul",year:"numeric",month:"long",day:"numeric",weekday:"short"}).format(new Date()));
  if($("period")){const initial=new URLSearchParams(location.search);for(const [id,key] of [["period","range"],["component-filter","component"],["policy-filter","policy"],["search-input","q"],["start-date","start"],["end-date","end"],["judgment-filter","judgment"]])if($(id)&&initial.has(key))$(id).value=initial.get(key);$("start-date").value||=dayString(new Date(Date.now()-6*86400000));$("end-date").value||=dayString();$("custom-dates").hidden=$("period").value!=="custom";}
  load();
  setInterval(()=>{if(document.visibilityState==="visible"&&!document.querySelector("dialog[open]")&&!$("refresh-button").classList.contains("loading"))load();},15000);
})();
