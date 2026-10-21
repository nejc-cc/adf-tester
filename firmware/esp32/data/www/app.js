'use strict';
// ADF tester web UI. Talks to the ESP32: /ws (live Pico events), /api/*, /m/<id>.jsonl (stored measurements).

const $ = (s) => document.querySelector(s);
const $$ = (s) => [...document.querySelectorAll(s)];
const TYPE = { darken: 'Zatemnitev', open: 'Odpiranje', threshold: 'Prag občutljivosti' };

let cfg = null;
let devStatus = null;
let cur = null;          // shown measurement
let busy = false;
let stateIsError = false;
let yMode = 'din';
let xMode = 'trans';
let renderPending = false;

// ---------------------------------------------------------------- formatting
const fin = (v) => v !== null && v !== undefined && Number.isFinite(Number(v));
const fmt = (v, d = 1, unit = '') => (fin(v) ? Number(v).toFixed(d).replace('.', ',') + unit : '–');
const fmtPm = (a, d, unit) => {
  if (!a) return '–';
  const [m, s, n] = a;
  return n > 1 && fin(s) ? `${fmt(m, d)} ± ${fmt(s, d)}${unit}` : fmt(m, d, unit);
};
const tdate = (s) => (s > 1.7e9 ? new Date(s * 1000).toLocaleString('sl-SI') : '–');
const od = (r) => (r > 0 ? Math.log10(1 / r) : NaN);

// ---------------------------------------------------------------- measurement model
function newMeas(meta) {
  return { meta: meta || {}, runs: new Map(), result: null, steps: [], errors: [], id: meta && meta.id };
}

function addCurve(m, ev) {
  if (!m) return;
  let a = m.runs.get(ev.run);
  if (!a) m.runs.set(ev.run, (a = []));
  for (let i = 0; i < ev.t.length; i++) a.push({ t: ev.t[i] / 10, r: ev.r[i] / 1e9, c: ev.c[i] || 'L', run: ev.run });
}

function points(m) {
  const all = [];
  for (const a of m.runs.values()) all.push(...a);
  all.sort((p, q) => p.t - q.t);
  return all;
}

async function loadMeas(id) {
  const res = await fetch(`/m/${id}.jsonl`);
  if (!res.ok) return setState('Meritve ni mogoče naložiti.', true);
  const m = newMeas({ id });
  for (const line of (await res.text()).split('\n')) {
    if (!line.trim()) continue;
    let ev;
    try { ev = JSON.parse(line); } catch { continue; }
    if (ev.ev === 'meta') { m.meta = ev; m.id = ev.id; }
    else if (ev.ev === 'curve') addCurve(m, ev);
    else if (ev.ev === 'result') m.result = ev;
    else if (ev.ev === 'step') m.steps.push(ev);
    else if (ev.ev === 'error') m.errors.push(ev);
  }
  cur = m;
  showTab('meas');
  render();
}

// ---------------------------------------------------------------- summary
function summaryRows(m) {
  const r = m.result || {};
  const meta = m.meta || {};
  const rows = [];
  const type = r.type || meta.type;
  if (type === 'darken') {
    const st = r.stats || {};
    rows.push(['Preklopni čas t_s (EN 379)', fmtPm(st.ts, 1, ' µs')]);
    rows.push(['Čas do 3× temnega stanja', fmtPm(st.t3x, 1, ' µs')]);
    rows.push(['Začetek zatemnitve (−10 %)', fmtPm(st.t_start, 1, ' µs')]);
    rows.push(['Do 10 % svetlobe', fmtPm(st.t10, 1, ' µs')]);
    if (fin(r.din_l)) {
      rows.push(['Svetlo stanje', 'DIN ' + fmt(r.din_l, 2)]);
      rows.push(['Temno stanje', 'DIN ' + fmt(r.din_d, 2)]);
    } else if (st.d_od) {
      rows.push(['Sprememba stopnje', 'ΔDIN ' + fmt((7 / 3) * st.d_od[0], 2) + ' (brez kalibracije)']);
    }
    rows.push(['Ponovitve', String(st.n ?? '–')]);
    rows.push(['Tok IR / utripanje', `${fmt(r.ir_ma, 0)} mA / ${r.mod_hz ? r.mod_hz + ' Hz' : 'trajno'}`]);
    rows.push(['Obseg TIA', (r.range === '2k7' ? '2,7 kΩ' : '27 kΩ') + (r.range_switch ? ' → 27 kΩ' : '')]);
  } else if (type === 'open') {
    rows.push(['Začetek odpiranja', fmt(r.t_open_start / 1000, 2, ' ms')]);
    rows.push(['Do 50 % svetlobe', fmt(r.t_open50 / 1000, 2, ' ms')]);
    rows.push(['Do 90 % svetlobe', fmt(r.t_open90 / 1000, 2, ' ms')]);
    rows.push(['Temno stanje (ΔDIN)', fmt((7 / 3) * od((r.r_dark_ppb || 0) / 1e9), 2)]);
    rows.push(['Zatemnjeno pred izklopom', fmt(r.hold_ms, 0, ' ms')]);
    rows.push(['Tok IR / utripanje', `${fmt(r.ir_ma, 0)} mA / ${fmt(r.mod_hz, 0)} Hz`]);
  } else if (type === 'threshold') {
    rows.push(['Prag občutljivosti', fmt(r.thr_ma, 2, ' mA')]);
    rows.push(['Opomba', r.note || '–']);
    rows.push(['Utripanje', fmt(r.mod_hz, 0, ' Hz')]);
    rows.push(['Korakov', String(m.steps.length)]);
  }
  rows.push(['Temperatura kasete', fmt(r.ntc_c, 1, ' °C')]);
  if (fin(meta.amb_c)) rows.push(['Okolica', fmt(meta.amb_c, 1, ' °C') + (fin(meta.amb_rh) ? `, ${fmt(meta.amb_rh, 0)} %` : '')]);
  if (fin(r.i_l_na)) rows.push(['Fototok svetlo', fmt(r.i_l_na / 1000, 2, ' µA')]);
  for (const e of m.errors) rows.push(['Napaka', e.msg]);
  return rows;
}

function render() {
  renderPending = false;
  const m = cur;
  if (!m) {
    $('#mtitle').textContent = 'Ni meritve';
    $('#summary').innerHTML = '';
    drawChart();
    return;
  }
  const type = (m.result && m.result.type) || m.meta.type;
  $('#mtitle').textContent = `${TYPE[type] || 'Meritev'}${m.id ? ' #' + m.id : ''} · ${tdate(m.meta.time)}`;
  $('#summary').innerHTML = summaryRows(m)
    .map(([k, v]) => `<div><dt>${k}</dt><dd>${escapeHtml(v)}</dd></div>`)
    .join('');
  drawChart();
  renderPoints();
}

function scheduleRender() {
  if (!renderPending) {
    renderPending = true;
    requestAnimationFrame(render);
  }
}

function escapeHtml(s) {
  return String(s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
}

// ---------------------------------------------------------------- chart model (shared by canvas and PDF)
function chartModel(m) {
  if (!m) return null;
  const r = m.result || {};
  const type = r.type || m.meta.type;
  const pts = points(m);
  if (type === 'threshold') {
    if (!m.steps.length) return null;
    const ys = m.steps.map((s) => s.ma);
    return {
      kind: 'steps', steps: m.steps,
      x: [0.5, m.steps.length + 0.5], y: [0, Math.max(...ys) * 1.1],
      xlab: 'korak', ylab: 'tok IR (mA)', marks: [],
    };
  }
  if (pts.length < 2) return null;
  const st = r.stats || {};
  const cal = fin(r.din_l);
  const yv = (p) => {
    const o = od(p.r);
    if (yMode === 'od') return o;
    return cal ? r.din_l + (7 / 3) * o : (7 / 3) * o;
  };
  const ylab = yMode === 'od' ? 'optična gostota' : cal ? 'stopnja DIN' : 'ΔDIN (relativno)';
  let x0 = pts[0].t, x1 = pts[pts.length - 1].t;
  const marks = [];
  let ms = false;
  if (type === 'darken') {
    const t3 = st.t3x ? st.t3x[0] : NaN;
    if (xMode === 'trans' && fin(t3)) {
      x1 = Math.max(60, 3 * t3);
      x0 = -0.1 * x1;
    }
    marks.push([0, 'IR vklop'], [st.t_start && st.t_start[0], 't_start'], [t3, '3× temno']);
  } else {
    ms = true;
    marks.push([0, 'IR izklop'], [r.t_open50, '50 %'], [r.t_open90, '90 %']);
  }
  const vis = pts.filter((p) => p.t >= x0 && p.t <= x1);
  let lo = Infinity, hi = -Infinity;
  for (const p of vis) {
    const v = yv(p);
    if (fin(v)) { lo = Math.min(lo, v); hi = Math.max(hi, v); }
  }
  if (!fin(lo)) { lo = 0; hi = 1; }
  const pad = Math.max(0.2, (hi - lo) * 0.06);
  return {
    kind: 'curve', pts: vis, yv, x: [x0, x1], y: [Math.floor(lo - pad), Math.ceil(hi + pad)],
    xlab: ms ? 'čas (ms)' : 'čas (µs)', xscale: ms ? 0.001 : 1, ylab,
    marks: marks.filter((k) => fin(k[0])),
  };
}

function niceTicks(a, b, n) {
  const span = b - a;
  if (!(span > 0)) return [a];
  const raw = span / n, p = Math.pow(10, Math.floor(Math.log10(raw))), f = raw / p;
  const step = (f < 1.5 ? 1 : f < 3.5 ? 2 : f < 7.5 ? 5 : 10) * p;
  const out = [];
  for (let v = Math.ceil(a / step) * step; v <= b + 1e-9; v += step) out.push(+v.toFixed(10));
  return out;
}

// ---------------------------------------------------------------- canvas chart
const css = (n) => getComputedStyle(document.documentElement).getPropertyValue(n).trim();
let chartGeom = null;

function drawChart() {
  const box = $('#chartbox'), cv = $('#chart');
  const dpr = window.devicePixelRatio || 1;
  const w = box.clientWidth, h = box.clientHeight;
  cv.width = Math.round(w * dpr);
  cv.height = Math.round(h * dpr);
  const ctx = cv.getContext('2d');
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, w, h);
  const M = chartModel(cur);
  chartGeom = null;
  ctx.font = '12px system-ui, sans-serif';
  if (!M) {
    ctx.fillStyle = css('--muted');
    ctx.fillText(cur ? 'Ni krivulje za prikaz.' : 'Začni meritev ali izberi meritev v zgodovini.', 16, 28);
    return;
  }
  const L = 58, R = 14, T = 12, B = 34;
  const X = (x) => L + ((x - M.x[0]) / (M.x[1] - M.x[0])) * (w - L - R);
  const Y = (y) => T + (1 - (y - M.y[0]) / (M.y[1] - M.y[0])) * (h - T - B);
  chartGeom = { M, X, Y, L, R, T, B, w, h };

  ctx.strokeStyle = css('--grid');
  ctx.fillStyle = css('--muted');
  ctx.lineWidth = 1;
  ctx.textAlign = 'right';
  ctx.textBaseline = 'middle';
  for (const v of niceTicks(M.y[0], M.y[1], 6)) {
    const y = Math.round(Y(v)) + 0.5;
    ctx.beginPath(); ctx.moveTo(L, y); ctx.lineTo(w - R, y); ctx.stroke();
    ctx.fillText(fmt(v, Math.abs(v) < 10 && v % 1 ? 1 : 0), L - 6, y);
  }
  ctx.textAlign = 'center';
  ctx.textBaseline = 'top';
  for (const v of niceTicks(M.x[0], M.x[1], Math.max(3, Math.floor((w - L) / 90)))) {
    const x = Math.round(X(v)) + 0.5;
    ctx.beginPath(); ctx.moveTo(x, T); ctx.lineTo(x, h - B); ctx.stroke();
    ctx.fillText(fmt(v * (M.xscale || 1), M.xscale && M.xscale < 1 ? 0 : v % 1 ? 1 : 0), x, h - B + 5);
  }
  ctx.textAlign = 'right';
  ctx.fillText(M.xlab, w - R, h - 15);
  ctx.save();
  ctx.translate(13, T + (h - T - B) / 2);
  ctx.rotate(-Math.PI / 2);
  ctx.textAlign = 'center';
  ctx.fillText(M.ylab, 0, 0);
  ctx.restore();
  ctx.strokeStyle = css('--axis');
  ctx.beginPath(); ctx.moveTo(L, h - B + 0.5); ctx.lineTo(w - R, h - B + 0.5); ctx.stroke();

  // marks
  ctx.strokeStyle = css('--mk');
  ctx.fillStyle = css('--ink2');
  ctx.textAlign = 'left';
  ctx.textBaseline = 'top';
  for (const [t, lab] of M.marks) {
    const x = Math.round(X(t)) + 0.5;
    if (x < L || x > w - R) continue;
    ctx.beginPath(); ctx.moveTo(x, T); ctx.lineTo(x, h - B); ctx.stroke();
    ctx.fillText(lab, x + 4, T + 2);
  }

  ctx.save();
  ctx.beginPath(); ctx.rect(L, T, w - L - R, h - T - B); ctx.clip();
  if (M.kind === 'steps') {
    M.steps.forEach((s, i) => {
      ctx.fillStyle = s.dark ? css('--hi') : css('--lo');
      ctx.beginPath(); ctx.arc(X(i + 1), Y(s.ma), 5, 0, 2 * Math.PI); ctx.fill();
    });
  } else {
    const col = { L: css('--lo'), H: css('--hi') };
    const r = M.pts.length > 3000 ? 1.4 : 2;
    for (const p of M.pts) {
      const v = M.yv(p);
      if (!fin(v)) continue;
      ctx.fillStyle = col[p.c] || col.L;
      ctx.fillRect(X(p.t) - r, Y(v) - r, 2 * r, 2 * r);
    }
  }
  ctx.restore();
}

function onHover(ev) {
  const tip = $('#tip');
  if (!chartGeom || chartGeom.M.kind !== 'curve') { tip.hidden = true; return; }
  const { M, X, L, R, w } = chartGeom;
  const rect = $('#chartbox').getBoundingClientRect();
  const x = ev.clientX - rect.left;
  if (x < L || x > w - R) { tip.hidden = true; return; }
  const t = M.x[0] + ((x - L) / (w - L - R)) * (M.x[1] - M.x[0]);
  let best = null, bd = Infinity;
  for (const p of M.pts) { const d = Math.abs(p.t - t); if (d < bd) { bd = d; best = p; } }
  if (!best) { tip.hidden = true; return; }
  const ms = M.xscale && M.xscale < 1;
  tip.innerHTML = `t = ${ms ? fmt(best.t / 1000, 2, ' ms') : fmt(best.t, 1, ' µs')}<br>${M.ylab}: ${fmt(M.yv(best), 2)}<br>r = ${best.r.toExponential(2)} (${best.c === 'H' ? 'SIG_HI' : 'SIG_LO'}, ponovitev ${best.run + 1})`;
  tip.hidden = false;
  const tw = tip.offsetWidth;
  tip.style.left = (X(best.t) + 12 + tw > w ? X(best.t) - tw - 12 : X(best.t) + 12) + 'px';
  tip.style.top = '14px';
}

function renderPoints() {
  const M = chartModel(cur);
  const tbl = $('#ptable');
  if (!M || M.kind !== 'curve') { tbl.innerHTML = ''; return; }
  const rows = M.pts.slice(0, 2000).map((p) =>
    `<tr><td>${fmt(p.t, 1)}</td><td>${p.run + 1}</td><td>${p.c === 'H' ? 'SIG_HI' : 'SIG_LO'}</td><td>${p.r.toExponential(3)}</td><td>${fmt(M.yv(p), 3)}</td></tr>`);
  tbl.innerHTML = `<thead><tr><th>t (µs)</th><th>ponovitev</th><th>kanal</th><th>r</th><th>${M.ylab}</th></tr></thead><tbody>${rows.join('')}</tbody>`;
}

// ---------------------------------------------------------------- exports
function download(blob, name) {
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = name;
  document.body.appendChild(a);
  a.click();
  setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 1000);
}

function baseName(m) {
  const type = (m.result && m.result.type) || m.meta.type || 'meritev';
  return `adf_${m.id || 'nova'}_${type}`;
}

function curveRows(m) {
  const r = m.result || {};
  const cal = fin(r.din_l);
  return points(m).map((p) => {
    const o = od(p.r);
    return { t: p.t, run: p.run + 1, ch: p.c === 'H' ? 'SIG_HI' : 'SIG_LO', r: p.r, od: o, din: cal ? r.din_l + (7 / 3) * o : NaN };
  });
}

function exportCsv() {
  if (!cur) return;
  const num = (v, d) => (fin(v) ? Number(v).toFixed(d).replace('.', ',') : '');
  const lines = [`"ADF tester";"${baseName(cur)}"`, `"Čas";"${tdate(cur.meta.time)}"`];
  for (const [k, v] of summaryRows(cur)) lines.push(`"${k}";"${String(v).replace(/"/g, '""')}"`);
  lines.push('', '"t (µs)";"ponovitev";"kanal";"r";"optična gostota";"DIN"');
  for (const p of curveRows(cur)) lines.push([num(p.t, 2), p.run, p.ch, num(p.r, 9), num(p.od, 4), num(p.din, 3)].join(';'));
  if (cur.steps.length) {
    lines.push('', '"korak";"tok IR (mA)";"zatemni";"r min"');
    for (const s of cur.steps) lines.push([s.n, num(s.ma, 2), s.dark ? 'da' : 'ne', num(s.rmin, 4)].join(';'));
  }
  download(new Blob(['﻿' + lines.join('\r\n')], { type: 'text/csv;charset=utf-8' }), baseName(cur) + '.csv');
}

// --- XLSX: two sheets, inline strings, stored (uncompressed) ZIP
const CRC_TABLE = (() => {
  const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    t[n] = c >>> 0;
  }
  return t;
})();

function crc32(b) {
  let c = 0xffffffff;
  for (let i = 0; i < b.length; i++) c = CRC_TABLE[(c ^ b[i]) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}

function zipStore(files) {
  const enc = new TextEncoder();
  const parts = [], central = [];
  let off = 0;
  const u16 = (v) => [v & 255, (v >>> 8) & 255];
  const u32 = (v) => [v & 255, (v >>> 8) & 255, (v >>> 16) & 255, (v >>> 24) & 255];
  for (const f of files) {
    const name = enc.encode(f.name);
    const data = typeof f.data === 'string' ? enc.encode(f.data) : f.data;
    const crc = crc32(data);
    const head = [0x50, 0x4b, 3, 4, ...u16(20), ...u16(0x0800), ...u16(0), ...u16(0), ...u16(0x21),
      ...u32(crc), ...u32(data.length), ...u32(data.length), ...u16(name.length), ...u16(0)];
    parts.push(new Uint8Array(head), name, data);
    central.push(new Uint8Array([0x50, 0x4b, 1, 2, ...u16(20), ...u16(20), ...u16(0x0800), ...u16(0), ...u16(0),
      ...u16(0x21), ...u32(crc), ...u32(data.length), ...u32(data.length), ...u16(name.length), ...u16(0), ...u16(0),
      ...u16(0), ...u16(0), ...u32(0), ...u32(off)]), name);
    off += head.length + name.length + data.length;
  }
  const csize = central.reduce((s, a) => s + a.length, 0);
  const end = new Uint8Array([0x50, 0x4b, 5, 6, ...u16(0), ...u16(0), ...u16(files.length), ...u16(files.length),
    ...u32(csize), ...u32(off), ...u16(0)]);
  return new Blob([...parts, ...central, end], { type: 'application/vnd.openxmlformats-officedocument.spreadsheetml.sheet' });
}

const xmlEsc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);

function sheetXml(rows) {
  const col = (i) => String.fromCharCode(65 + i);
  const body = rows.map((row, ri) => `<row r="${ri + 1}">` + row.map((v, ci) => {
    const ref = col(ci) + (ri + 1);
    if (typeof v === 'number') return fin(v) ? `<c r="${ref}"><v>${v}</v></c>` : '';
    return `<c r="${ref}" t="inlineStr"><is><t>${xmlEsc(v)}</t></is></c>`;
  }).join('') + '</row>').join('');
  return `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>${body}</sheetData></worksheet>`;
}

function exportXlsx() {
  if (!cur) return;
  const sum = [['ADF tester', baseName(cur)], ['Čas', tdate(cur.meta.time)], ...summaryRows(cur)];
  const curve = [['t (µs)', 'ponovitev', 'kanal', 'r', 'optična gostota', 'DIN'],
    ...curveRows(cur).map((p) => [p.t, p.run, p.ch, p.r, p.od, p.din])];
  if (cur.steps.length) {
    sum.push([], ['korak', 'tok IR (mA)', 'zatemni', 'r min']);
    for (const s of cur.steps) sum.push([s.n, s.ma, s.dark ? 'da' : 'ne', s.rmin]);
  }
  const ct = 'application/vnd.openxmlformats-officedocument.spreadsheetml';
  const rel = 'http://schemas.openxmlformats.org/officeDocument/2006/relationships';
  download(zipStore([
    { name: '[Content_Types].xml', data: `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/xl/workbook.xml" ContentType="${ct}.sheet.main+xml"/><Override PartName="/xl/worksheets/sheet1.xml" ContentType="${ct}.worksheet+xml"/><Override PartName="/xl/worksheets/sheet2.xml" ContentType="${ct}.worksheet+xml"/></Types>` },
    { name: '_rels/.rels', data: `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="${rel}/officeDocument" Target="xl/workbook.xml"/></Relationships>` },
    { name: 'xl/workbook.xml', data: `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="${rel}"><sheets><sheet name="Povzetek" sheetId="1" r:id="rId1"/><sheet name="Krivulja" sheetId="2" r:id="rId2"/></sheets></workbook>` },
    { name: 'xl/_rels/workbook.xml.rels', data: `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="${rel}/worksheet" Target="worksheets/sheet1.xml"/><Relationship Id="rId2" Type="${rel}/worksheet" Target="worksheets/sheet2.xml"/></Relationships>` },
    { name: 'xl/worksheets/sheet1.xml', data: sheetXml(sum) },
    { name: 'xl/worksheets/sheet2.xml', data: sheetXml(curve) },
  ]), baseName(cur) + '.xlsx');
}

// --- PDF: one A4 page, Helvetica (WinAnsi), summary and vector chart
const WINANSI = { 'š': '\x9a', 'Š': '\x8a', 'ž': '\x9e', 'Ž': '\x8e', 'č': 'c', 'Č': 'C', 'ć': 'c', 'Ć': 'C', 'đ': 'd', 'Đ': 'D',
  'µ': '\xb5', '°': '\xb0', '±': '\xb1', '×': '\xd7', '–': '\x96', '−': '-', '→': '->', 'Δ': 'D', 'Ω': 'Ohm' };
function pdfStr(s) {
  let o = '';
  for (const ch of String(s)) {
    const m = WINANSI[ch];
    const c = m !== undefined ? m : ch.charCodeAt(0) < 256 ? ch : '?';
    o += c.replace(/[\\()]/g, (x) => '\\' + x);
  }
  return `(${o})`;
}

function exportPdf() {
  if (!cur) return;
  const ops = [];
  const text = (x, y, size, s, bold = false) => ops.push(`BT /${bold ? 'F2' : 'F1'} ${size} Tf ${x.toFixed(1)} ${y.toFixed(1)} Td ${pdfStr(s)} Tj ET`);
  const type = (cur.result && cur.result.type) || cur.meta.type;
  text(40, 800, 18, `ADF tester: ${TYPE[type] || 'meritev'}${cur.id ? ' #' + cur.id : ''}`, true);
  text(40, 782, 10, tdate(cur.meta.time));
  let y = 755;
  for (const [k, v] of summaryRows(cur)) {
    text(40, y, 10, k);
    text(250, y, 10, String(v));
    y -= 15;
  }
  const M = chartModel(cur);
  if (M) {
    const x0 = 70, x1 = 555, y0 = 90, y1 = Math.min(y - 25, 420);
    const X = (v) => x0 + ((v - M.x[0]) / (M.x[1] - M.x[0])) * (x1 - x0);
    const Y = (v) => y0 + ((v - M.y[0]) / (M.y[1] - M.y[0])) * (y1 - y0);
    ops.push('0.85 0.85 0.85 RG 0.5 w');
    for (const v of niceTicks(M.y[0], M.y[1], 6)) {
      ops.push(`${x0} ${Y(v).toFixed(1)} m ${x1} ${Y(v).toFixed(1)} l S`);
      text(x0 - 30, Y(v) - 3, 8, fmt(v, Math.abs(v) < 10 && v % 1 ? 1 : 0));
    }
    for (const v of niceTicks(M.x[0], M.x[1], 6)) {
      ops.push(`${X(v).toFixed(1)} ${y0} m ${X(v).toFixed(1)} ${y1} l S`);
      text(X(v) - 10, y0 - 12, 8, fmt(v * (M.xscale || 1), M.xscale && M.xscale < 1 ? 0 : v % 1 ? 1 : 0));
    }
    text(x1 - 40, y0 - 26, 8, M.xlab);
    text(x0 - 30, y1 + 8, 8, M.ylab);
    ops.push('0.1 0.6 0.45 RG 0.8 w');
    for (const [t, lab] of M.marks) {
      if (t < M.x[0] || t > M.x[1]) continue;
      ops.push(`${X(t).toFixed(1)} ${y0} m ${X(t).toFixed(1)} ${y1} l S`);
      text(X(t) + 2, y1 - 10, 7, lab);
    }
    if (M.kind === 'curve') {
      ops.push('0.16 0.47 0.84 rg');
      for (const p of M.pts) {
        const v = M.yv(p);
        if (!fin(v) || v < M.y[0] || v > M.y[1]) continue;
        ops.push(`${(X(p.t) - 0.7).toFixed(1)} ${(Y(v) - 0.7).toFixed(1)} 1.4 1.4 re f`);
      }
    } else {
      for (const [i, s] of M.steps.entries()) {
        ops.push(s.dark ? '0.92 0.41 0.2 rg' : '0.16 0.47 0.84 rg');
        ops.push(`${(X(i + 1) - 3).toFixed(1)} ${(Y(s.ma) - 3).toFixed(1)} 6 6 re f`);
      }
    }
    ops.push(`0.5 0.5 0.5 RG 0.6 w ${x0} ${y0} m ${x1} ${y0} l S`);
  }
  text(40, 40, 8, 'Preklopni čas t_s po EN 379: integral relativne prepustnosti od vklopa IR do 3× temnega stanja.');
  const content = ops.join('\n');
  const objs = [
    '<< /Type /Catalog /Pages 2 0 R >>',
    '<< /Type /Pages /Kids [3 0 R] /Count 1 >>',
    '<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Resources << /Font << /F1 4 0 R /F2 5 0 R >> >> /Contents 6 0 R >>',
    '<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>',
    '<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold /Encoding /WinAnsiEncoding >>',
    `<< /Length ${content.length} >>\nstream\n${content}\nendstream`,
  ];
  let out = '%PDF-1.4\n%\xe2\xe3\xcf\xd3\n';
  const offs = [];
  objs.forEach((o, i) => { offs.push(out.length); out += `${i + 1} 0 obj\n${o}\nendobj\n`; });
  const xref = out.length;
  out += `xref\n0 ${objs.length + 1}\n0000000000 65535 f \n` + offs.map((o) => String(o).padStart(10, '0') + ' 00000 n \n').join('');
  out += `trailer\n<< /Size ${objs.length + 1} /Root 1 0 R >>\nstartxref\n${xref}\n%%EOF\n`;
  const bytes = new Uint8Array(out.length);
  for (let i = 0; i < out.length; i++) bytes[i] = out.charCodeAt(i) & 0xff;
  download(new Blob([bytes], { type: 'application/pdf' }), baseName(cur) + '.pdf');
}

// ---------------------------------------------------------------- history
async function loadHistory() {
  const tbl = $('#htable');
  let list = [];
  try { list = await (await fetch('/api/list')).json(); } catch { /* empty */ }
  list.sort((a, b) => b.id - a.id);
  const res = (e) => e.type === 'darken' ? `t_s ${fmt(e.ts, 1)} µs · 3× ${fmt(e.t3x, 1)} µs`
    : e.type === 'open' ? `50 % ${fmt(e.t_open50 / 1000, 1)} ms · 90 % ${fmt(e.t_open90 / 1000, 1)} ms`
    : e.type === 'threshold' ? `prag ${fmt(e.thr_ma, 2)} mA` : '';
  const din = (e) => fin(e.din_l) ? `${fmt(e.din_l, 1)} → ${fmt(e.din_d, 1)}` : fin(e.d_od) ? `Δ ${fmt((7 / 3) * e.d_od, 1)}` : '–';
  tbl.innerHTML = '<thead><tr><th>#</th><th>čas</th><th>vrsta</th><th>rezultat</th><th>DIN</th><th>kaseta</th><th></th></tr></thead><tbody>' +
    (list.length ? list.map((e) => `<tr data-id="${e.id}" class="${cur && cur.id === e.id ? 'sel' : ''}"><td>${e.id}</td><td>${tdate(e.time)}</td><td>${TYPE[e.type] || e.type}</td><td>${res(e)}</td><td>${din(e)}</td><td>${fmt(e.ntc_c, 1, ' °C')}</td><td><button class="ghost" data-del="${e.id}">Briši</button></td></tr>`).join('')
      : '<tr><td colspan="7">Ni shranjenih meritev.</td></tr>') + '</tbody>';
}

$('#htable').addEventListener('click', async (ev) => {
  const del = ev.target.closest('[data-del]');
  if (del) {
    ev.stopPropagation();
    await fetch('/api/m?id=' + del.dataset.del, { method: 'DELETE' });
    setTimeout(loadHistory, 300);
    return;
  }
  const tr = ev.target.closest('tr[data-id]');
  if (tr) loadMeas(+tr.dataset.id);
});

// ---------------------------------------------------------------- settings
const CFG_NUM = ['ir_ma', 'mod_hz', 'mod_duty', 'reps', 'cap_ms', 'rf_sw_ms', 'hold_ms', 'open_ms'];
function fillSettings() {
  if (cfg) {
    for (const k of CFG_NUM) if (cfg[k] !== undefined) $('#' + k).value = cfg[k];
    $('#ets').checked = !!cfg.ets;
    $('#gain').value = cfg.gain || 'auto';
    $('#btn').value = cfg.btn || 'darken';
  }
  if (devStatus) {
    const w = devStatus.wifi || {};
    $('#wifinote').textContent = w.ap
      ? `Dostopna točka ${w.ssid} (geslo adf-tester), naslov ${w.ip}. Vpiši domače omrežje, da se tester poveže vanj.`
      : `Povezan v ${w.ssid}, naslov ${w.ip} (http://adf-tester.local).`;
    const p = devStatus.pico || {};
    const fs = devStatus.fs || {};
    $('#devnote').textContent = `ESP32 ${devStatus.fw}, Pico ${p.fw || '?'}; prostor ${Math.round((fs.used || 0) / 1024)} / ${Math.round((fs.total || 0) / 1024)} KB` +
      (devStatus.amb && devStatus.amb.sensor ? `; senzor okolice ${devStatus.amb.sensor}` : '; senzor okolice ni priključen');
  }
}

$('#cfgform').addEventListener('submit', async (ev) => {
  ev.preventDefault();
  const body = { ets: $('#ets').checked, gain: $('#gain').value, btn: $('#btn').value };
  for (const k of CFG_NUM) body[k] = Number($('#' + k).value);
  const r = await fetch('/api/config', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });
  $('#cfgnote').textContent = r.ok ? 'Poslano Picu …' : 'Shranjevanje ni uspelo.';
});

$('#wifisave').addEventListener('click', async () => {
  const ssid = $('#ssid').value.trim();
  if (!ssid) { $('#wifinote').textContent = 'Vpiši ime omrežja.'; return; }
  await fetch('/api/wifi', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ ssid, pass: $('#pass').value }) });
  $('#wifinote').textContent = `Shranjeno. Tester se ponovno zažene in poveže v ${ssid}; poišči ga na http://adf-tester.local.`;
});

$('#picoreset').addEventListener('click', () => fetch('/api/pico_reset', { method: 'POST' }));

// ---------------------------------------------------------------- updates over WiFi (ESP32, Pico, Nextion)
let upWait = null;  // resolves with the next nex_up event
function fwState(text, frac) {
  $('#fwstate').textContent = text;
  $('#fwprog').hidden = frac === undefined;
  if (frac !== undefined) $('#fwprog').value = frac;
}
function postFile(url, file, onProgress) {
  return new Promise((resolve, reject) => {
    const x = new XMLHttpRequest();
    x.open('POST', url);
    x.upload.onprogress = (e) => e.lengthComputable && onProgress(e.loaded / e.total);
    x.onload = () => (x.status < 300 ? resolve(x.responseText) : reject(new Error(x.responseText || String(x.status))));
    x.onerror = () => reject(new Error('povezava prekinjena'));
    const fd = new FormData();
    fd.append('file', file, file.name);
    x.send(fd);
  });
}
function nextUp(ms = 15000) {
  return new Promise((resolve) => {
    const t = setTimeout(() => { upWait = null; resolve({ error: 'ni odziva' }); }, ms);
    upWait = (ev) => { clearTimeout(t); resolve(ev); };
  });
}
async function updateEsp() {
  const f = $('#fw_esp').files[0];
  if (!f) return fwState('Izberi firmware.bin za ESP32.');
  try {
    await postFile('/api/ota/esp', f, (p) => fwState('Nalagam firmware ESP32 …', p));
    fwState('Naloženo. ESP32 se ponovno zažene, stran se poveže sama.');
  } catch (e) { fwState('Napaka: ' + e.message); }
}
async function updatePico() {
  const f = $('#fw_pico').files[0];
  if (!f) return fwState('Izberi firmware za Pico.');
  try {
    await postFile('/api/ota/pico', f, (p) => fwState('Pošiljam na ESP32 …', 0.2 * p));
    fwState('Prenašam na Pico …', 0.2);  // continues with pico_up events
  } catch (e) { fwState('Napaka: ' + e.message); }
}
async function updateNextion() {
  const f = $('#fw_nex').files[0];
  if (!f) return fwState('Izberi .tft za zaslon.');
  fwState('Pripravljam zaslon …', 0);
  let ev = nextUp();
  const r = await fetch('/api/nex/begin', { method: 'POST', headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ size: f.size, baud: Number($('#nexbaud').value) }) });
  if (!r.ok) { upWait = null; return fwState('Napaka: ' + (await r.text())); }
  ev = await ev;
  let sent = 0;
  while (!ev.error && !ev.done) {
    const off = ev.next, end = Math.min(off + 4096, f.size);
    const buf = await f.slice(off, end).arrayBuffer();
    const wait = nextUp();
    await fetch('/api/nex/chunk?off=' + off, { method: 'POST', headers: { 'Content-Type': 'application/octet-stream' }, body: buf });
    sent += end - off;
    ev = await wait;
    if (!ev.error) fwState(`Zaslon: ${Math.round((ev.next / f.size) * 100)} %, poslano ${Math.round(sent / 1024)} KB`, ev.next / f.size);
  }
  fwState(ev.error ? 'Napaka: ' + ev.error
    : `Zaslon posodobljen: poslano ${Math.round(sent / 1024)} od ${Math.round(f.size / 1024)} KB, ostalo je že imel.`);
}
$('#fw_esp_go').addEventListener('click', updateEsp);
$('#fw_pico_go').addEventListener('click', updatePico);
$('#fw_nex_go').addEventListener('click', updateNextion);

// ---------------------------------------------------------------- commands, status, websocket
async function sendCmd(cmd) {
  const r = await fetch('/api/cmd', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ cmd }) });
  if (r.status === 409) setState('Meritev že poteka.', true);
  else if (!r.ok) setState('Ukaz ni uspel.', true);
}

document.addEventListener('click', (ev) => {
  const b = ev.target.closest('[data-cmd]');
  if (b) sendCmd(b.dataset.cmd);
  const e = ev.target.closest('[data-exp]');
  if (e) ({ csv: exportCsv, xlsx: exportXlsx, pdf: exportPdf })[e.dataset.exp]();
});

function setState(s, err = false) {
  stateIsError = err;
  const el = $('#state');
  el.textContent = s;
  el.classList.toggle('err', err);
}

function setBusy(b) {
  busy = b;
  $$('.actions [data-cmd]').forEach((x) => { if (x.dataset.cmd !== 'abort') x.disabled = b; });
}

function renderConn() {
  const s = devStatus;
  if (!s) return;
  const parts = [s.wifi.ap ? `AP ${s.wifi.ssid}` : s.wifi.ssid, s.wifi.ip];
  parts.push(s.pico.seen_ms < 15000 ? `Pico ${s.pico.fw || ''}` : 'Pico se ne odziva');
  if (s.amb && fin(s.amb.c)) parts.push(`okolica ${fmt(s.amb.c, 1, ' °C')}` + (fin(s.amb.rh) ? ` ${fmt(s.amb.rh, 0, ' %')}` : ''));
  $('#conn').textContent = parts.join(' · ');
}

async function pollStatus() {
  try {
    devStatus = await (await fetch('/api/status')).json();
    renderConn();
    if (!$('#tab-set').hidden) fillSettings();
  } catch { /* offline */ }
}

function onEvent(ev) {
  switch (ev.ev) {
    case 'hello_web':
      devStatus = ev.status;
      cfg = ev.cfg;
      renderConn();
      setBusy(!!(ev.status.pico && ev.status.pico.busy));
      break;
    case 'busy':
      cur = newMeas({ type: ev.what, time: Math.floor(Date.now() / 1000) });
      setBusy(true);
      setState('Merim …');
      showTab('meas');
      render();
      break;
    case 'progress': setState(`Merim ${ev.run}/${ev.of}`); break;
    case 'curve': addCurve(cur, ev); scheduleRender(); break;
    case 'step':
      if (cur) cur.steps.push(ev);
      setState(`Prag: ${fmt(ev.ma, 1)} mA ${ev.dark ? 'zatemni' : 'ne zatemni'}`);
      scheduleRender();
      break;
    case 'result': if (cur) cur.result = ev; render(); break;
    case 'error':
      setState(ev.msg || 'Napaka', true);
      if (cur && busy) cur.errors.push(ev);
      break;
    case 'done': setBusy(false); if (!stateIsError) setState('Pripravljen'); break;
    case 'saved': if (cur) { cur.id = ev.id; render(); } break;
    case 'config': cfg = ev.cfg; $('#cfgnote').textContent = 'Shranjeno.'; if (!$('#tab-set').hidden) fillSettings(); break;
    case 'light':
      $('#lightnote').textContent = `Fototok ${fmt(ev.i_l_na / 1000, 2, ' µA')}, obseg ${ev.range === '2k7' ? '2,7 kΩ' : '27 kΩ'}` +
        (fin(ev.t_l) ? `, prepustnost ${fmt(ev.t_l * 100, 1, ' %')}` : '');
      break;
    case 'calibrated': $('#lightnote').textContent = `Kalibrirano: brez maske ${fmt(ev.iopen_na / 1000, 2, ' µA')}.`; break;
    case 'nex_up': if (upWait) { const w = upWait; upWait = null; w(ev); } break;
    case 'pico_up':
      if (ev.error) fwState('Napaka: ' + ev.error);
      else if (ev.done) fwState(`Pico posodobljen${ev.fw ? ' na ' + ev.fw : ''}.`);
      else fwState(`Prenašam na Pico … ${Math.round((ev.off / ev.size) * 100)} %`, 0.2 + (0.8 * ev.off) / ev.size);
      break;
    default: break;
  }
}

function connect() {
  const ws = new WebSocket(`ws://${location.host}/ws`);
  ws.onmessage = (m) => {
    let ev;
    try { ev = JSON.parse(m.data); } catch { return; }
    onEvent(ev);
  };
  ws.onclose = () => { $('#conn').textContent = 'ni povezave, ponovno povezujem …'; setTimeout(connect, 2000); };
}

// ---------------------------------------------------------------- tabs, chart controls
function showTab(t) {
  $$('.tabs button').forEach((b) => b.setAttribute('aria-selected', String(b.dataset.tab === t)));
  for (const id of ['meas', 'hist', 'set']) $('#tab-' + id).hidden = id !== t;
  if (t === 'hist') loadHistory();
  if (t === 'set') fillSettings();
  if (t === 'meas') drawChart();
}
$$('.tabs button').forEach((b) => b.addEventListener('click', () => showTab(b.dataset.tab)));

function segment(id, key, set) {
  $(id).addEventListener('click', (ev) => {
    const b = ev.target.closest('button');
    if (!b) return;
    $$(id + ' button').forEach((x) => x.setAttribute('aria-pressed', String(x === b)));
    set(b.dataset[key]);
    render();
  });
}
segment('#yaxis', 'y', (v) => (yMode = v));
segment('#xzoom', 'x', (v) => (xMode = v));

$('#chartbox').addEventListener('pointermove', onHover);
$('#chartbox').addEventListener('pointerleave', () => ($('#tip').hidden = true));
new ResizeObserver(() => drawChart()).observe($('#chartbox'));
window.matchMedia('(prefers-color-scheme: dark)').addEventListener('change', () => drawChart());

fetch('/api/time', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ epoch: Math.floor(Date.now() / 1000) }) });
connect();
pollStatus();
setInterval(pollStatus, 5000);
render();
