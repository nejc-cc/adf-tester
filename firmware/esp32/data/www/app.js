'use strict';
// ADF tester web UI. Talks to the ESP32: /ws (live Pico events), /api/*, /m/<id>.jsonl (stored measurements).

const $ = (s) => document.querySelector(s);
const $$ = (s) => [...document.querySelectorAll(s)];
const TYPE = { darken: 'Zatemnitev', open: 'Odpiranje', cycle: 'Zatemnitev + odpiranje', threshold: 'Prag občutljivosti' };

let cfg = null;
let devStatus = null;
let cur = null;          // shown measurement
let busy = false;
let stateIsError = false;
let yMode = 'din';
let xMode = 'trans';
let editFor = null;  // the measurement whose mask data the correction form ("Popravi podatke o maski") holds
let renderPending = false;

// ---------------------------------------------------------------- formatting
const fin = (v) => v !== null && v !== undefined && Number.isFinite(Number(v));
const fmt = (v, d = 1, unit = '') => (fin(v) ? Number(v).toFixed(d).replace('.', lang === 'en' ? '.' : ',') + unit : '–');
const fmtPm = (a, d, unit) => {
  if (!a) return '–';
  const [m, s, n] = a;
  return n > 1 && fin(s) ? `${fmt(m, d)} ± ${fmt(s, d)}${unit}` : fmt(m, d, unit);
};
const tdate = (s) => (s > 1.7e9 ? new Date(s * 1000).toLocaleString(lang === 'en' ? 'en-GB' : 'sl-SI') : '–');
const typeName = (t) => T(TYPE[t]) || t;
const od = (r) => (r > 0 ? Math.log10(1 / r) : NaN);
const fmtShade = (s) => fmt(s, Number(s) % 1 ? 1 : 0);
const maskName = (m) => [m && m.maker, m && m.model].filter(Boolean).join(' ');
const postJson = (url, body) => fetch(url, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });

// ---------------------------------------------------------------- measurement model
// runs: darkening curves per repetition (t = 0 at IR on); openRuns: the opening of a combined test (t = 0 at IR off)
function newMeas(meta) {
  return { meta: meta || {}, runs: new Map(), openRuns: new Map(), result: null, steps: [], errors: [], id: meta && meta.id };
}

function addCurve(m, ev) {
  if (!m) return;
  const map = ev.part === 'open' ? m.openRuns : m.runs;
  let a = map.get(ev.run);
  if (!a) map.set(ev.run, (a = []));
  for (let i = 0; i < ev.t.length; i++) a.push({ t: ev.t[i] / 10, r: ev.r[i] / 1e9, c: ev.c[i] || 'L', run: ev.run });
}

function points(m, open = false) {
  const all = [];
  for (const a of (open ? m.openRuns : m.runs).values()) all.push(...a);
  all.sort((p, q) => p.t - q.t);
  return all;
}

const hasRuns = (type) => type === 'darken' || type === 'cycle';  // results with per-repetition values
const msPm = (a) => (a ? [a[0] / 1000, a[1] / 1000, a[2]] : a);    // [mean, sd, n] in us -> ms
const usMs = (v) => (fin(v) ? v / 1000 : NaN);                       // missing stays missing (null / 1000 is 0)

// --- repetitions that stand out: a value far from the median of the others, or a flag from the Pico.
// The tolerance is 4 robust standard deviations (1.4826 MAD), at least 10 % (0.15 OD for the dark state).
const RUN_KEYS = [['ts', 't_s'], ['t3x', '3×'], ['d_od', 'temno'], ['t_open50', '50 %'], ['t_open90', '90 %']];
const OPENED_R = 0.3;  // as the Pico: r above this while the IR holds the filter dark

function median(v) {
  const s = [...v].sort((a, b) => a - b);
  const h = s.length >> 1;
  return s.length % 2 ? s[h] : (s[h - 1] + s[h]) / 2;
}

// Map run index -> [{key, label, rel}] (rel = relative deviation, NaN for a flag)
function runFindings(r) {
  const runs = (r && r.runs) || [];
  const out = new Map();
  const add = (i, key, label, rel) => { if (!out.has(i)) out.set(i, []); out.get(i).push({ key, label, rel }); };
  const darkened = (x) => fin(x.t3x);  // values are compared only among repetitions where the filter darkened
  for (const [k, lab] of RUN_KEYS) {
    const v = runs.filter(darkened).map((x) => x[k]).filter(fin);
    if (v.length < 4) continue;
    const med = median(v);
    const mad = median(v.map((x) => Math.abs(x - med)));
    const tol = Math.max(4 * 1.4826 * mad, k === 'd_od' ? 0.15 : 0.1 * Math.abs(med));
    runs.forEach((x, i) => {
      if (darkened(x) && fin(x[k]) && Math.abs(x[k] - med) > tol) add(i, k, lab, k === 'd_od' ? x[k] - med : (x[k] - med) / med);
    });
  }
  const cycle = r && r.type === 'cycle';
  runs.forEach((x, i) => {
    if (!fin(x.t3x)) add(i, 't3x', L('ni zatemnila', 'did not darken'), NaN);
    else if (cycle && fin(x.r_hold_max) && x.r_hold_max > OPENED_R) add(i, 'hold', L('odprla med držanjem', 'opened while held'), NaN);
    if (cycle && fin(x.t3x) && !fin(x.t_open90)) add(i, 't_open90', L('ni se odprla', 'did not open'), NaN);
  });
  return out;
}

function findingsText(r) {
  const runs = (r && r.runs) || [];
  if (runs.length && !runs.some((x) => fin(x.t3x))) return L('nobena ponovitev ni zatemnila', 'no repetition darkened');
  const f = runFindings(r);
  if (!f.size) return L('ni', 'none');
  const MAX = 6;  // the rest is in the Repetitions table
  const all = [...f.entries()].sort((a, b) => a[0] - b[0]);
  const text = all.slice(0, MAX).map(([i, list]) => `${L('pon.', 'rep.')} ${i + 1}: ` + list.map((d) =>
    !fin(d.rel) ? d.label : d.key === 'd_od' ? `${d.label} ${d.rel > 0 ? '+' : ''}${fmt((7 / 3) * d.rel, 1)} DIN`
      : `${d.label} ${d.rel > 0 ? '+' : ''}${fmt(d.rel * 100, 0)} %`).join(', ')).join('; ');
  return all.length > MAX ? text + '; ' + L(`še ${all.length - MAX} (tabela Ponovitve)`, `${all.length - MAX} more (Repetitions table)`) : text;
}

async function fetchMeas(id) {
  let res;
  try { res = await fetch(`/m/${id}.jsonl`); } catch { return null; }
  if (!res.ok) return null;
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
  return m;
}

async function loadMeas(id) {
  const m = await fetchMeas(id);
  if (!m) return setState(() => T('Meritve ni mogoče naložiti.'), true);
  cur = m;
  showTab('meas');
  render();
}

// ---------------------------------------------------------------- summary
const MASK_ROWS = ['Maska', 'Serijska številka', 'Stranka', 'Opomba o maski'];
const verdictText = (ok) => (ok === undefined || ok === null ? '–' : T(ok ? 'ustreza' : 'ne ustreza'));

// --- comparison with the requirements: what was measured, what it is compared with and where that comes from.
// ok: true / false = verdict, null = nothing to compare with; info rows are shown but do not count for the verdict.
// The verdict itself (eval) comes from the ESP32: t_s <= limit, dark state within the set shade +- 0.5.
function requirementRows(m) {
  const r = m.result || {};
  const meta = m.meta || {};
  const type = r.type || meta.type;
  const mk = meta.mask || {};
  const prof = profileOf(mk);
  const fromProf = prof ? `${T('profil')} ${maskName(prof)}` : T('vpisano pri maski');
  const ev = r.eval || {};
  const st = r.stats || {};
  const rows = [];
  if (type === 'darken' || type === 'cycle') {
    const ts55 = prof && fin(prof.ts55_us) ? `; ${L('pri 55 °C', 'at 55 °C')} ≤ ${prof.ts55_us} µs` : '';
    rows.push({
      crit: 'Preklopni čas t_s',
      meas: fmtPm(st.ts, 1, ' µs') + (fin(r.ntc_c) ? `, ${L('kaseta', 'cassette')} ${fmt(r.ntc_c, 1, ' °C')}` : ''),
      req: ev.ts_max ? `≤ ${ev.ts_max} µs (23 °C${ts55})` : '–',
      src: !ev.ts_max ? L('ni meje: profil je nima, na zaslonu ni nastavljena', 'no limit: none in the profile, none set on the display')
        : fin(mk.ts_max_us) ? fromProf : L('meja z zaslona (Nastavitve)', 'limit from the display (Settings)'),
      ok: ev.ts_ok ?? null,
    });
    if (fin(r.din_d)) {
      const set = ev.shade_set;
      const over = r.dark_over && fin(r.din_d_min);
      const light = `${L('svetlo', 'light')} ${fmt(r.din_l, 2)} (${r.din_src === 'known' ? L('vpisano', 'entered') : T('kalibracija')}) + ΔDIN ${over ? '> ' + fmt(r.din_d_min - r.din_l, 2) : fmt(r.din_d - r.din_l, 2)}`;
      rows.push({
        crit: 'Temno stanje (DIN)',
        meas: over ? `> ${fmt(r.din_d_min, 1)} (${L('zunaj merilnega območja', 'beyond the measuring range')})` : fmt(r.din_d, 2),
        req: set ? `${fmtShade(set)} ± ${fmt(0.5, 1)} (${fmt(set - 0.5, 1)}–${fmt(set + 0.5, 1)})` : '–',
        src: (set ? L('stopnja, nastavljena na maski', 'shade set on the helmet') : L('stopnja ni vpisana', 'shade not entered')) + '; ' + light
          + (over ? '; ' + L('temno stanje je pod ~10 enotami ADC, zato ni ocenjeno', 'the dark state is below ~10 ADC counts, so it is not judged') : ''),
        ok: ev.shade_ok ?? null,
      });
    }
    // the light state that anchors the DIN scale, against the calibration without the helmet
    if (r.din_src === 'known' && fin(r.din_l_cal)) {
      const d = r.din_l_cal - r.din_l;
      rows.push({
        crit: 'Svetlo stanje (DIN)', info: true,
        meas: `${fmt(r.din_l_cal, 2)} (${T('kalibracija')}, ${d >= 0 ? '+' : ''}${fmt(d, 2)})`,
        req: fmt(r.din_l, 1), src: fromProf, ok: Math.abs(d) <= 0.5,
      });
    }
  }
  if ((type === 'cycle' || type === 'open') && prof && prof.delay_s) {
    const t50 = type === 'cycle' ? st.t_open50 && st.t_open50[0] : r.t_open50;
    if (fin(t50)) {
      const s = t50 / 1e6;
      rows.push({
        crit: 'Zakasnitev odpiranja (50 %)', info: true, meas: fmt(s, 2, ' s'),
        req: `${fmt(prof.delay_s[0], 2)}–${fmt(prof.delay_s[1], 2)} s (${L('nastavljivo', 'adjustable')})`, src: fromProf,
        ok: s >= prof.delay_s[0] * 0.9 && s <= prof.delay_s[1] * 1.1,
      });
    }
  }
  return rows;
}

// overall verdict from the rows that count: true / false, null when there is nothing to judge
function overallVerdict(rows) {
  const v = rows.filter((x) => !x.info && x.ok !== null && x.ok !== undefined).map((x) => x.ok);
  return v.length ? v.every(Boolean) : null;
}
const overallText = (ok) => (ok === null ? L('brez ocene (ni meje t_s ne nastavljene stopnje)', 'no verdict (no t_s limit, no shade set)')
  : T(ok ? 'USTREZA' : 'NE USTREZA'));
const reqVerdict = (x) => (x.ok === null || x.ok === undefined ? '–' : x.info ? L(x.ok ? 'ujema se' : 'odstopa', x.ok ? 'matches' : 'differs')
  : verdictText(x.ok));
const REQ_HEAD = () => [T('Merilo'), T('Izmerjeno'), T('Zahteva'), T('Vir'), T('Ocena')];

// rows [label, value]; labels stay Slovenian (keys for ROW_HELP and MASK_ROWS), shown with T().
// pdf: leave out what only matters for the raw data (TIA range)
function summaryRows(m, pdf = false) {
  const r = m.result || {};
  const meta = m.meta || {};
  const mk = meta.mask || {};
  const rows = [];
  const type = r.type || meta.type;
  if (maskName(mk) || mk.sn || mk.owner) {
    rows.push(['Maska', (maskName(mk) || '–') + (mk.art ? ` (${mk.art})` : '')]);
    if (mk.sn) rows.push(['Serijska številka', mk.sn]);
    if (mk.owner) rows.push(['Stranka', mk.owner]);
  }
  if (type === 'darken' || type === 'cycle') {
    const st = r.stats || {};
    const ev = r.eval || {};
    rows.push(['Preklopni čas t_s (EN 379)', fmtPm(st.ts, 1, ' µs')]);
    rows.push(['Čas do 3× temnega stanja', fmtPm(st.t3x, 1, ' µs')]);
    rows.push(['Začetek zatemnitve (−10 %)', fmtPm(st.t_start, 1, ' µs')]);
    rows.push(['Do 10 % svetlobe', fmtPm(st.t10, 1, ' µs')]);
    if (fin(r.din_l)) {
      const src = r.din_src === 'known' ? ` (${T('vpisano')})` : r.din_src === 'cal' ? ` (${T('kalibracija')})` : '';
      rows.push(['Svetlo stanje', 'DIN ' + fmt(r.din_l, 2) + src]);
      rows.push(['Temno stanje', r.dark_over && fin(r.din_d_min)
        ? `DIN > ${fmt(r.din_d_min, 1)} (${L('zunaj merilnega območja', 'beyond the measuring range')})` : 'DIN ' + fmt(r.din_d, 2)]);
    } else if (st.d_od) {
      rows.push(['Sprememba stopnje', (r.dark_over && fin(r.d_od_max) ? 'ΔDIN > ' + fmt((7 / 3) * r.d_od_max, 1)
        : 'ΔDIN ' + fmt((7 / 3) * st.d_od[0], 2)) + ` (${T('brez kalibracije')})`]);
    }
    if (type === 'cycle') {
      rows.push(['Začetek odpiranja', fmtPm(msPm(st.t_open_start), 1, ' ms')]);
      rows.push(['Do 50 % svetlobe', fmtPm(msPm(st.t_open50), 1, ' ms')]);
      rows.push(['Do 90 % svetlobe', fmtPm(msPm(st.t_open90), 1, ' ms')]);
      rows.push(['Zatemnjeno pred izklopom', fmt(st.hold_ms && st.hold_ms[0], 0, ' ms')]);
    }
    rows.push(['Ponovitve', String(st.n ?? '–')]);
    if ((r.runs || []).length > 1) rows.push(['Odstopanja', findingsText(r)]);
    if (st.ir_add && fin(st.ir_add[0])) {
      rows.push(['Svetloba IR na senzorju (odšteta)', `${fmt(st.ir_add[0] * 100, 3)} %` +
        (fin(r.i_l_na) ? ` (${fmt(st.ir_add[0] * r.i_l_na, 1)} nA)` : '')]);
    }
    rows.push(['Tok IR / utripanje', `${fmt(r.ir_ma, 0)} mA / ${r.mod_hz ? r.mod_hz + ' Hz' : T('trajno')}`]);
    if (!pdf) rows.push(['Obseg TIA', (r.range === '2k7' ? fmt(2.7, 1, ' kΩ') : '27 kΩ') + (r.range_switch ? ' → 27 kΩ' : '')]);
  } else if (type === 'open') {
    rows.push(['Začetek odpiranja', fmt(r.t_open_start / 1000, 2, ' ms')]);
    rows.push(['Do 50 % svetlobe', fmt(r.t_open50 / 1000, 2, ' ms')]);
    rows.push(['Do 90 % svetlobe', fmt(r.t_open90 / 1000, 2, ' ms')]);
    rows.push(['Temno stanje (ΔDIN)', fmt((7 / 3) * od((r.r_dark_ppb || 0) / 1e9), 2)]);
    rows.push(['Zatemnjeno pred izklopom', fmt(r.hold_ms, 0, ' ms')]);
    rows.push(['Tok IR / utripanje', `${fmt(r.ir_ma, 0)} mA / ${fmt(r.mod_hz, 0)} Hz`]);
  } else if (type === 'threshold') {
    rows.push(['Prag občutljivosti', fmt(r.thr_ma, 2, ' mA')]);
    rows.push(['Opomba', r.note ? noteText(r.note) : '–']);
    rows.push(['Utripanje', fmt(r.mod_hz, 0, ' Hz')]);
    rows.push(['Korakov', String(m.steps.length)]);
  }
  rows.push(['Temperatura kasete', fmt(r.ntc_c, 1, ' °C')]);
  if (fin(meta.amb_c)) rows.push(['Okolica', fmt(meta.amb_c, 1, ' °C') + (fin(meta.amb_rh) ? `, ${fmt(meta.amb_rh, 0)} %` : '')]);
  if (fin(r.i_l_na)) rows.push(['Fototok svetlo', fmt(r.i_l_na / 1000, 2, ' µA')]);
  if (!pdf && meta.cfg && meta.cfg.leds_off) rows.push(['LED na modulih', L('ugasnjene', 'off')]);
  if (meta.room_light) rows.push(['Luč v prostoru', meta.room_light === 'off' ? L('ugasnil tester', 'switched off by the tester')
    : meta.room_light === 'was_off' ? L('že ugasnjena', 'already off') : L('ni bila ugasnjena (Home Assistant)', 'not switched off (Home Assistant)')]);
  if (mk.note) rows.push(['Opomba o maski', mk.note]);
  for (const e of m.errors) rows.push(['Napaka', errText(e)]);
  return rows;
}

function render() {
  renderPending = false;
  const m = cur;
  if (!m) {
    $('#mtitle').textContent = T('Ni meritve');
    $('#summary').innerHTML = '';
    $('#editmask').hidden = true;
    $('#editbox').hidden = true;
    drawChart();
    return;
  }
  const type = (m.result && m.result.type) || m.meta.type;
  $('#mtitle').textContent = `${typeName(type) || T('Meritev')}${m.id ? ' #' + m.id : ''} · ${tdate(m.meta.time)}`;
  $('#summary').innerHTML = summaryRows(m)
    .map(([k, v]) => `<div><dt>${T(k)}${helpIcon(ROW_HELP[k])}</dt><dd>${escapeHtml(v)}</dd></div>`)
    .join('');
  renderRequirements(m);
  $('#editmask').hidden = !m.id;
  if (!m.id) $('#editbox').hidden = true;
  else if (!$('#editbox').hidden && editFor !== m.id) editOpen(m);  // another measurement: the form gets its data
  setOpenView(type === 'cycle');
  drawChart();
  renderPoints();
  renderRuns();
}

function renderRequirements(m) {
  const rows = m && m.result ? requirementRows(m) : [];
  $('#reqbox').hidden = !rows.length;
  if (!rows.length) return;
  const all = overallVerdict(rows);
  $('#reqall').innerHTML = `${T('Skupna ocena: ')}<span class="${all === null ? '' : all ? 'ok' : 'bad'}">${escapeHtml(overallText(all))}</span>${helpIcon('verdict')}`;
  $('#reqtable').innerHTML = `<thead><tr>${REQ_HEAD().map((h) => `<th>${h}</th>`).join('')}</tr></thead><tbody>` +
    rows.map((x) => `<tr><td${x.info ? ' class="info"' : ''}>${escapeHtml(T(x.crit))}${x.info ? ` (${L('informativno', 'for information')})` : ''}</td>` +
      `<td>${escapeHtml(x.meas)}</td><td>${escapeHtml(x.req)}</td><td>${escapeHtml(x.src)}</td>` +
      `<td class="${x.ok === null || x.ok === undefined ? '' : x.ok ? 'ok' : 'bad'}">${escapeHtml(reqVerdict(x))}</td></tr>`).join('') + '</tbody>';
}

// the "Odpiranje" view of the chart exists only for the combined test
function setOpenView(allowed) {
  const b = $('#xzoom [data-x="open"]');
  b.hidden = !allowed;
  if (!allowed && xMode === 'open') {
    xMode = 'trans';
    $$('#xzoom button').forEach((x) => x.setAttribute('aria-pressed', String(x.dataset.x === 'trans')));
  }
}

// one row per repetition (darkening, combined test); values that stand out are marked
function renderRuns() {
  const box = $('#runbox'), tbl = $('#rtable');
  const r = cur && cur.result;
  const runs = (r && r.runs) || [];
  if (!r || !hasRuns(r.type) || !runs.length) { box.hidden = true; tbl.innerHTML = ''; return; }
  box.hidden = false;
  const cycle = r.type === 'cycle';
  const f = runFindings(r);
  const din = (x) => (fin(r.din_l) ? fmt(r.din_l + (7 / 3) * x.d_od, 2) : fmt((7 / 3) * x.d_od, 2));
  const cols = [['ts', 't_s (µs)', (x) => fmt(x.ts, 1)], ['t3x', T('3× temno') + ' (µs)', (x) => fmt(x.t3x, 1)],
    ['t_start', T('začetek') + ' (µs)', (x) => fmt(x.t_start, 1)],
    ['d_od', fin(r.din_l) ? T('DIN temno') : 'ΔDIN', din]];
  if (cycle) cols.push(['t_open_start', T('odpiranje') + ' (ms)', (x) => fmt(usMs(x.t_open_start), 1)],
    ['t_open50', '50 % (ms)', (x) => fmt(usMs(x.t_open50), 1)], ['t_open90', '90 % (ms)', (x) => fmt(usMs(x.t_open90), 1)]);
  const head = `<thead><tr><th>${T('ponovitev')}</th>${cols.map((c) => `<th>${c[1]}</th>`).join('')}<th>${T('opomba')}</th></tr></thead>`;
  const body = runs.map((x, i) => {
    const list = f.get(i) || [];
    const bad = new Set(list.map((d) => d.key));
    const note = list.map((d) => d.label).join(', ');
    return `<tr${list.length ? ' class="sel"' : ''}><td>${i + 1}</td>` +
      cols.map(([k, , v]) => `<td${bad.has(k) ? ' class="bad"' : ''}>${v(x)}</td>`).join('') +
      `<td>${escapeHtml(note)}</td></tr>`;
  }).join('');
  tbl.innerHTML = head + `<tbody>${body}</tbody>`;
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
  const openView = type === 'cycle' && xMode === 'open';  // the combined test: its opening curves
  const pts = points(m, openView);
  if (type === 'threshold') {
    if (!m.steps.length) return null;
    const ys = m.steps.map((s) => s.ma);
    return {
      kind: 'steps', steps: m.steps,
      x: [0.5, m.steps.length + 0.5], y: [0, Math.max(...ys) * 1.1],
      xlab: T('korak'), ylab: T('tok IR (mA)'), marks: [],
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
  const ylab = T(yMode === 'od' ? 'optična gostota' : cal ? 'stopnja DIN' : 'ΔDIN (relativno)');
  let x0 = pts[0].t, x1 = pts[pts.length - 1].t;
  const marks = [];
  let ms = false;
  if ((type === 'darken' || type === 'cycle') && !openView) {
    const t3 = st.t3x ? st.t3x[0] : NaN;
    if (xMode === 'trans' && fin(t3)) {
      x1 = Math.max(60, 3 * t3);
      x0 = -0.1 * x1;
    }
    marks.push([0, T('IR vklop')], [st.t_start && st.t_start[0], 't_start'], [t3, T('3× temno')]);
  } else if (openView) {
    ms = true;
    const m50 = st.t_open50 && st.t_open50[0], m90 = st.t_open90 && st.t_open90[0];
    if (fin(m90) && m90 > 0) x1 = Math.min(x1, 1.5 * m90);  // up to the opening, not the whole capture
    x0 = Math.max(x0, -0.1 * x1);
    marks.push([0, T('IR izklop')], [m50, '50 %'], [m90, '90 %']);
  } else {
    ms = true;
    marks.push([0, T('IR izklop')], [r.t_open50, '50 %'], [r.t_open90, '90 %']);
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
    xlab: T(ms ? 'čas (ms)' : 'čas (µs)'), xscale: ms ? 0.001 : 1, ylab,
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
    ctx.fillText(T(cur ? 'Ni krivulje za prikaz.' : 'Začni meritev ali izberi meritev v zgodovini.'), 16, 28);
    return;
  }
  const L = 58, R = 14, TP = 12, B = 34;
  const X = (x) => L + ((x - M.x[0]) / (M.x[1] - M.x[0])) * (w - L - R);
  const Y = (y) => TP + (1 - (y - M.y[0]) / (M.y[1] - M.y[0])) * (h - TP - B);
  chartGeom = { M, X, Y, L, R, TP, B, w, h };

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
    ctx.beginPath(); ctx.moveTo(x, TP); ctx.lineTo(x, h - B); ctx.stroke();
    ctx.fillText(fmt(v * (M.xscale || 1), M.xscale && M.xscale < 1 ? 0 : v % 1 ? 1 : 0), x, h - B + 5);
  }
  ctx.textAlign = 'right';
  ctx.fillText(M.xlab, w - R, h - 15);
  ctx.save();
  ctx.translate(13, TP + (h - TP - B) / 2);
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
    ctx.beginPath(); ctx.moveTo(x, TP); ctx.lineTo(x, h - B); ctx.stroke();
    ctx.fillText(lab, x + 4, TP + 2);
  }

  ctx.save();
  ctx.beginPath(); ctx.rect(L, TP, w - L - R, h - TP - B); ctx.clip();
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
  tip.innerHTML = `t = ${ms ? fmt(best.t / 1000, 2, ' ms') : fmt(best.t, 1, ' µs')}<br>${M.ylab}: ${fmt(M.yv(best), 2)}<br>r = ${best.r.toExponential(2)} (${best.c === 'H' ? 'SIG_HI' : 'SIG_LO'}, ${T('ponovitev')} ${best.run + 1})`;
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
  tbl.innerHTML = `<thead><tr><th>t (µs)</th><th>${T('ponovitev')}</th><th>${T('kanal')}</th><th>r</th><th>${M.ylab}</th></tr></thead><tbody>${rows.join('')}</tbody>`;
}

// ---------------------------------------------------------------- exports
// Documents in a chosen language, also both: T(), L(), tdate() and csvFmt() follow `lang`, so it is switched only
// while one document is written (synchronously, nothing else runs meanwhile) and set back at once.
function inLang(l, fn) {
  const keep = lang;
  lang = l;
  try { return fn(); } finally { lang = keep; }
}
const langSfx = () => (lang === 'en' ? ' (EN)' : '');  // English files carry (EN), so both fit side by side
const DOCLANG_KEY = 'adf-doc-lang';
function docLangs() {
  const v = $('.doclang select').value;
  return v === 'both' ? ['sl', 'en'] : [v === 'en' ? 'en' : 'sl'];
}
{  // the choice is shared by the export row and the history, and remembered
  let v = null;
  try { v = localStorage.getItem(DOCLANG_KEY); } catch { /* no storage */ }
  for (const s of $$('.doclang select')) {
    s.value = v || 'en';  // English unless chosen
    s.addEventListener('change', () => {
      for (const o of $$('.doclang select')) o.value = s.value;
      try { localStorage.setItem(DOCLANG_KEY, s.value); } catch { /* no storage */ }
    });
  }
}

let collect = null;  // while attachments for an e-mail are made: the files land here instead of downloading
function download(blob, name) {
  if (collect) { collect.push({ blob, name }); return; }
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = name;
  document.body.appendChild(a);
  a.click();
  setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 1000);
}

// file names: "stranka, model, serijska številka" (model without maker and article number); one measurement adds its
// type and number ("..., zatemnitev 199"), so files of one helmet stay apart
const safeFile = (s) => s.replace(/[\\/:*?"<>|\u0000-\u001f]+/g, ' ').replace(/\s+/g, ' ').trim().replace(/[. ]+$/, '');
function maskFileName(mk) {
  return safeFile([mk.owner, mk.model, mk.sn].map((v) => String(v || '').trim()).filter(Boolean).join(', ')).slice(0, 120);
}
function baseName(m) {
  const type = (m.result && m.result.type) || m.meta.type;
  const what = `${type ? typeName(type).toLowerCase() : L('meritev', 'measurement')} ${m.id || L('nova', 'new')}`;
  const head = maskFileName((m.meta && m.meta.mask) || {});
  return safeFile(head ? `${head}, ${what}` : `ADF ${what}`);
}

function curveRows(m, open = false) {
  const r = m.result || {};
  const cal = fin(r.din_l);
  return points(m, open).map((p) => {
    const o = od(p.r);
    return { t: p.t, run: p.run + 1, ch: p.c === 'H' ? 'SIG_HI' : 'SIG_LO', r: p.r, od: o, din: cal ? r.din_l + (7 / 3) * o : NaN };
  });
}

// the comparison with the requirements as rows of text for CSV / XLSX: a blank row, the verdict, header, rows
function requirementTable(m) {
  const req = m && m.result ? requirementRows(m) : [];
  if (!req.length) return [];
  return [[], [T('Skupna ocena: ') + overallText(overallVerdict(req))], REQ_HEAD(),
    ...req.map((x) => [T(x.crit) + (x.info ? ` (${L('informativno', 'for information')})` : ''), x.meas, x.req, x.src, reqVerdict(x)])];
}

// per repetition, for the exports: header and rows of numbers (us for the darkening, ms for the opening)
function runRows(m) {
  const r = m.result || {};
  if (!hasRuns(r.type) || !(r.runs || []).length) return null;
  const cycle = r.type === 'cycle';
  const f = runFindings(r);
  const head = [T('ponovitev'), 't_s (µs)', T('3× temno') + ' (µs)', T('začetek') + ' (µs)', T('do 10 %') + ' (µs)', 'ΔOD',
    ...(fin(r.din_l) ? [T('DIN temno')] : []), T('svetloba IR (%)'),
    ...(cycle ? [T('odpiranje') + ' (ms)', '50 % (ms)', '90 % (ms)', T('držanje') + ' (ms)', T('najvišji r med držanjem')] : []),
    T('opomba')];
  const rows = r.runs.map((x, i) => [i + 1, x.ts, x.t3x, x.t_start, x.t10, x.d_od,
    ...(fin(r.din_l) ? [fin(x.d_od) ? r.din_l + (7 / 3) * x.d_od : NaN] : []), fin(x.ir_add) ? x.ir_add * 100 : NaN,
    ...(cycle ? [usMs(x.t_open_start), usMs(x.t_open50), usMs(x.t_open90), x.hold_ms, x.r_hold_max] : []),
    (f.get(i) || []).map((d) => d.label).join(', ')]);
  return { head, rows };
}

// Slovenian Excel: ";" and decimal comma; English: "," and decimal point
function csvFmt() {
  return {
    sep: lang === 'en' ? ',' : ';',
    num: (v, d) => (fin(v) ? Number(v).toFixed(d).replace('.', lang === 'en' ? '.' : ',') : ''),
    q: (s) => `"${String(s).replace(/"/g, '""')}"`,
  };
}

function csvText(m) {
  const { sep, num, q } = csvFmt();
  const lines = [[q('ADF tester'), q(baseName(m))].join(sep), [q(T('Čas')), q(tdate(m.meta.time))].join(sep)];
  for (const [k, v] of summaryRows(m)) lines.push([q(T(k)), q(v)].join(sep));
  for (const row of requirementTable(m)) lines.push(row.map(q).join(sep));
  const rr = runRows(m);
  if (rr) {
    lines.push('', rr.head.map(q).join(sep));
    for (const row of rr.rows) lines.push(row.map((v) => (typeof v !== 'number' ? q(v) : Number.isInteger(v) ? String(v) : num(v, 3))).join(sep));
  }
  const cycle = (m.result && m.result.type) === 'cycle';
  lines.push('', [cycle ? T('t od vklopa IR (µs)') : 't (µs)', T('ponovitev'), T('kanal'), 'r', T('optična gostota'), 'DIN'].map(q).join(sep));
  for (const p of curveRows(m)) lines.push([num(p.t, 2), p.run, p.ch, num(p.r, 9), num(p.od, 4), num(p.din, 3)].join(sep));
  if (cycle) {
    lines.push('', [T('t od izklopa IR (µs)'), T('ponovitev'), T('kanal'), 'r', T('optična gostota'), 'DIN'].map(q).join(sep));
    for (const p of curveRows(m, true)) lines.push([num(p.t, 1), p.run, p.ch, num(p.r, 9), num(p.od, 4), num(p.din, 3)].join(sep));
  }
  if (m.steps.length) {
    lines.push('', [T('korak'), T('tok IR (mA)'), T('zatemni'), 'r min'].map(q).join(sep));
    for (const st of m.steps) lines.push([st.n, num(st.ma, 2), T(st.dark ? 'da' : 'ne'), num(st.rmin, 4)].join(sep));
  }
  return '\ufeff' + lines.join('\r\n');
}

function exportCsv() {
  if (!cur) return;
  download(new Blob([csvText(cur)], { type: 'text/csv;charset=utf-8' }), baseName(cur) + langSfx() + '.csv');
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

function zipStore(files, type = 'application/vnd.openxmlformats-officedocument.spreadsheetml.sheet') {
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
  return new Blob([...parts, ...central, end], { type });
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
  const sum = [['ADF tester', baseName(cur)], [T('Čas'), tdate(cur.meta.time)], ...summaryRows(cur).map(([k, v]) => [T(k), v])];
  const curveHead = (t) => [t, T('ponovitev'), T('kanal'), 'r', T('optična gostota'), 'DIN'];
  const cycle = (cur.result && cur.result.type) === 'cycle';
  const sheets = [{ name: T('Povzetek'), rows: sum },
    { name: T('Krivulja'), rows: [curveHead(cycle ? T('t od vklopa IR (µs)') : 't (µs)'), ...curveRows(cur).map((p) => [p.t, p.run, p.ch, p.r, p.od, p.din])] }];
  if (cycle) sheets.push({ name: T('Odpiranje'), rows: [curveHead(T('t od izklopa IR (µs)')), ...curveRows(cur, true).map((p) => [p.t, p.run, p.ch, p.r, p.od, p.din])] });
  sum.push(...requirementTable(cur));
  const rr = runRows(cur);
  if (rr) sum.push([], rr.head, ...rr.rows);
  if (cur.steps.length) {
    sum.push([], [T('korak'), T('tok IR (mA)'), T('zatemni'), 'r min']);
    for (const s of cur.steps) sum.push([s.n, s.ma, T(s.dark ? 'da' : 'ne'), s.rmin]);
  }
  const ct = 'application/vnd.openxmlformats-officedocument.spreadsheetml';
  const rel = 'http://schemas.openxmlformats.org/officeDocument/2006/relationships';
  const n = sheets.map((_, i) => i + 1);
  download(zipStore([
    { name: '[Content_Types].xml', data: `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/xl/workbook.xml" ContentType="${ct}.sheet.main+xml"/>${n.map((i) => `<Override PartName="/xl/worksheets/sheet${i}.xml" ContentType="${ct}.worksheet+xml"/>`).join('')}</Types>` },
    { name: '_rels/.rels', data: `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="${rel}/officeDocument" Target="xl/workbook.xml"/></Relationships>` },
    { name: 'xl/workbook.xml', data: `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="${rel}"><sheets>${sheets.map((s, i) => `<sheet name="${xmlEsc(s.name)}" sheetId="${i + 1}" r:id="rId${i + 1}"/>`).join('')}</sheets></workbook>` },
    { name: 'xl/_rels/workbook.xml.rels', data: `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">${n.map((i) => `<Relationship Id="rId${i}" Type="${rel}/worksheet" Target="worksheets/sheet${i}.xml"/>`).join('')}</Relationships>` },
    ...sheets.map((s, i) => ({ name: `xl/worksheets/sheet${i + 1}.xml`, data: sheetXml(s.rows) })),
  ]), baseName(cur) + langSfx() + '.xlsx');
}

// --- PDF: A4 pages, Helvetica (WinAnsi), text and vector charts
// Helvetica and Helvetica-Bold advance widths (Adobe AFM, 1/1000 em) for the WinAnsi codes 32..255. The fonts carry
// them as /Widths, so every viewer lays the text out as pdfRun() counts it (without them a viewer took the width of
// a glyph outside WinAnsi from its substitute font, and "Čas" printed with the a over the C).
const HELV = [
  278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278,
  556, 556, 556, 556, 556, 556, 556, 556, 556, 556, 278, 278, 584, 584, 584, 556,
  1015, 667, 667, 722, 722, 667, 611, 778, 722, 278, 500, 667, 556, 833, 722, 778,
  667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 278, 278, 278, 469, 556,
  333, 556, 556, 500, 556, 556, 278, 556, 556, 222, 222, 500, 222, 833, 556, 556,
  556, 556, 333, 500, 278, 556, 500, 722, 500, 500, 500, 334, 260, 334, 584, 350,
  556, 350, 222, 556, 333, 1000, 556, 556, 333, 1000, 667, 333, 1000, 350, 611, 350,
  350, 222, 222, 333, 333, 350, 556, 1000, 333, 1000, 500, 333, 944, 350, 500, 667,
  278, 333, 556, 556, 556, 556, 260, 556, 333, 737, 370, 556, 584, 333, 737, 333,
  400, 584, 333, 333, 333, 556, 537, 278, 333, 333, 365, 556, 834, 834, 834, 611,
  667, 667, 667, 667, 667, 667, 1000, 722, 667, 667, 667, 667, 278, 278, 278, 278,
  722, 722, 778, 778, 778, 778, 778, 584, 778, 722, 722, 722, 722, 667, 667, 611,
  556, 556, 556, 556, 556, 556, 889, 500, 556, 556, 556, 556, 278, 278, 278, 278,
  556, 556, 556, 556, 556, 556, 556, 584, 611, 556, 556, 556, 556, 500, 556, 500];
const HELV_B = [
  278, 333, 474, 556, 556, 889, 722, 238, 333, 333, 389, 584, 278, 333, 278, 278,
  556, 556, 556, 556, 556, 556, 556, 556, 556, 556, 333, 333, 584, 584, 584, 611,
  975, 722, 722, 722, 722, 667, 611, 778, 722, 278, 556, 722, 611, 833, 722, 778,
  667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 333, 278, 333, 584, 556,
  333, 556, 611, 556, 611, 556, 333, 611, 611, 278, 278, 556, 278, 889, 611, 611,
  611, 611, 389, 556, 333, 611, 556, 778, 556, 556, 500, 389, 280, 389, 584, 350,
  556, 350, 278, 556, 500, 1000, 556, 556, 333, 1000, 667, 333, 1000, 350, 611, 350,
  350, 278, 278, 500, 500, 350, 556, 1000, 333, 1000, 556, 333, 944, 350, 500, 667,
  278, 333, 556, 556, 556, 556, 280, 556, 333, 737, 370, 556, 584, 333, 737, 333,
  400, 584, 333, 333, 333, 611, 556, 278, 333, 333, 365, 556, 834, 834, 834, 611,
  722, 722, 722, 722, 722, 722, 1000, 722, 667, 667, 667, 667, 278, 278, 278, 278,
  722, 722, 778, 778, 778, 778, 778, 584, 778, 722, 722, 722, 722, 667, 667, 611,
  556, 556, 556, 556, 556, 556, 889, 556, 556, 556, 556, 556, 278, 278, 278, 278,
  611, 611, 611, 611, 611, 611, 611, 584, 611, 611, 611, 611, 611, 556, 611, 556];
// WinAnsi has š ž but not č ć đ Δ ≤: the text gets the base letter (Δ two blanks) and the mark is drawn over it as
// lines (pdfMarks), so it does not depend on the viewer's substitute font.
const PDF_MARKS = { 'č': ['c', 'caron'], 'Č': ['C', 'Caron'], 'ć': ['c', 'acute'], 'Ć': ['C', 'Acute'], 'đ': ['d', 'dbar'],
  'Đ': ['D', 'Dbar'], 'Δ': ['\xa0\xa0', 'delta'], '≤': ['<', 'le'] };
const WINANSI = { 'š': '\x9a', 'Š': '\x8a', 'ž': '\x9e', 'Ž': '\x8e', 'µ': '\xb5', '°': '\xb0', '±': '\xb1', '×': '\xd7', '–': '\x96',
  '’': '\x92', '»': '\xbb', '«': '\xab', '•': '\x95', '…': '\x85', '−': '-', '→': '->', 'Ω': 'Ohm', 'τ': 't' };

// text -> WinAnsi bytes (o), the marks [kind, x, letter width] and the width w, all in em
function pdfRun(s, bold = false) {
  const W = bold ? HELV_B : HELV;
  const marks = [];
  let o = '', x = 0;
  for (const ch of String(s)) {
    const mk = PDF_MARKS[ch];
    const c = mk ? mk[0] : WINANSI[ch] !== undefined ? WINANSI[ch] : ch.charCodeAt(0) < 256 ? ch : '?';
    let w = 0;
    for (const b of c) w += (W[b.charCodeAt(0) - 32] || 0) / 1000;
    if (mk) marks.push([mk[1], x, w]);
    o += c;
    x += w;
  }
  return { o, marks, w: x };
}

// the marks of a text set at x, y in size pt, as black lines
function pdfMarks(marks, x, y, size, bold) {
  const paths = marks.map(([k, mx, mw]) => {
    const p = (a, b) => `${(x + (mx + a) * size).toFixed(2)} ${(y + b * size).toFixed(2)}`;
    const c = mw / 2;
    return k === 'caron' ? `${p(c - 0.12, 0.75)} m ${p(c, 0.63)} l ${p(c + 0.12, 0.75)} l S`
      : k === 'Caron' ? `${p(c - 0.13, 0.93)} m ${p(c, 0.81)} l ${p(c + 0.13, 0.93)} l S`
      : k === 'acute' ? `${p(c - 0.03, 0.62)} m ${p(c + 0.1, 0.76)} l S`
      : k === 'Acute' ? `${p(c - 0.03, 0.8)} m ${p(c + 0.1, 0.94)} l S`
      : k === 'dbar' ? `${p(0.28, 0.6)} m ${p(0.58, 0.6)} l S`
      : k === 'Dbar' ? `${p(0, 0.36)} m ${p(0.32, 0.36)} l S`
      : k === 'delta' ? `${p(0.04, 0)} m ${p(c, 0.71)} l ${p(mw - 0.04, 0)} l h S`
      : `${p(0.08, -0.1)} m ${p(0.5, -0.1)} l S`;  // le: the bar under <
  });
  return paths.length ? `q 0 0 0 RG ${((bold ? 0.09 : 0.065) * size).toFixed(2)} w 1 J 1 j ${paths.join(' ')} Q` : '';
}

// one page: text(x, y, size, s, bold), raw ops in .ops
function pdfPage() {
  const ops = [];
  return {
    ops,
    text: (x, y, size, s, bold = false) => {
      const r = pdfRun(s, bold);
      const tx = Math.round(x * 10) / 10, ty = Math.round(y * 10) / 10;
      ops.push(`BT /${bold ? 'F2' : 'F1'} ${size} Tf ${tx} ${ty} Td (${r.o.replace(/[\\()]/g, (c) => '\\' + c)}) Tj ET`);
      if (r.marks.length) ops.push(pdfMarks(r.marks, tx, ty, size, bold));
    },
  };
}

// chart model (chartModel) into the box x0..x1, y0..y1 of a page
function pdfChart(pg, M, x0, y0, x1, y1) {
  const { ops, text } = pg;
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
  text(x1 - 40, y0 - 24, 8, M.xlab);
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
  ops.push(`0 0 0 rg 0.5 0.5 0.5 RG 0.6 w ${x0} ${y0} m ${x1} ${y0} l S`);
}

const pdfSave = (pages, name) => download(new Blob([pdfBytes(pages)], { type: 'application/pdf' }), name);

function pdfBytes(pages) {
  const n = pages.length;
  const objs = ['<< /Type /Catalog /Pages 2 0 R >>',
    `<< /Type /Pages /Kids [${pages.map((_, i) => `${5 + 2 * i} 0 R`).join(' ')}] /Count ${n} >>`,
    ...[['Helvetica', HELV], ['Helvetica-Bold', HELV_B]].map(([f, W]) =>
      `<< /Type /Font /Subtype /Type1 /BaseFont /${f} /Encoding /WinAnsiEncoding /FirstChar 32 /LastChar 255 /Widths [${W.join(' ')}] >>`)];
  pages.forEach((pg, i) => {
    const content = pg.ops.join('\n');
    objs.push(`<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Resources << /Font << /F1 3 0 R /F2 4 0 R >> >> /Contents ${6 + 2 * i} 0 R >>`);
    objs.push(`<< /Length ${content.length} >>\nstream\n${content}\nendstream`);
  });
  let out = '%PDF-1.4\n%\xe2\xe3\xcf\xd3\n';
  const offs = [];
  objs.forEach((o, i) => { offs.push(out.length); out += `${i + 1} 0 obj\n${o}\nendobj\n`; });
  const xref = out.length;
  out += `xref\n0 ${objs.length + 1}\n0000000000 65535 f \n` + offs.map((o) => String(o).padStart(10, '0') + ' 00000 n \n').join('');
  out += `trailer\n<< /Size ${objs.length + 1} /Root 1 0 R >>\nstartxref\n${xref}\n%%EOF\n`;
  const bytes = new Uint8Array(out.length);
  for (let i = 0; i < out.length; i++) bytes[i] = out.charCodeAt(i) & 0xff;
  return bytes;
}

const TS_NOTE = 'Preklopni čas t_s po EN 379: integral relativne prepustnosti od vklopa IR do 3× temnega stanja.';

// text width in pt, as the viewer lays it out (the fonts carry these widths)
const pdfWidth = (s, size, bold = false) => pdfRun(s, bold).w * size;
function pdfWrap(s, size, width, bold = false) {
  const out = [];
  let line = '';
  for (const word of String(s).split(' ')) {
    const next = line ? line + ' ' + word : word;
    if (!line || pdfWidth(next, size, bold) <= width) line = next;
    else { out.push(line); line = word; }
  }
  out.push(line);
  return out;
}

// pages written top down; row() wraps every cell in its column and starts a new page when needed
function pdfWriter() {
  const w = { pages: [pdfPage()], y: 800 };
  w.pg = () => w.pages[w.pages.length - 1];
  w.need = (h) => { if (w.y - h < 55) { w.pages.push(pdfPage()); w.y = 800; } };
  w.text = (x, size, s, bold = false) => w.pg().text(x, w.y, size, s, bold);
  // cells: [x, width, text, bold?]
  w.row = (cells, size = 9, gap = 2) => {
    const lines = cells.map(([, width, text, bold]) => pdfWrap(text, size, width, bold));
    const n = Math.max(...lines.map((l) => l.length));
    w.need(n * (size + 3));
    for (let i = 0; i < n; i++) {
      cells.forEach(([x, , , bold], k) => { if (lines[k][i]) w.text(x, size, lines[k][i], bold); });
      w.y -= size + 3;
    }
    w.y -= gap;
  };
  return w;
}

// the comparison with the requirements as a table: verdict line, header, one row per criterion
function pdfRequirements(w, m, size = 8, overall = true) {
  const req = requirementRows(m);
  if (!req.length) return;
  w.need(40);
  if (overall) w.row([[40, 515, T('Skupna ocena: ') + overallText(overallVerdict(req)), true]], 11, 4);
  const cols = [[40, 92], [136, 100], [240, 100], [344, 166], [514, 46]];
  w.row(REQ_HEAD().map((h, i) => [cols[i][0], cols[i][1], h, true]), size);
  for (const x of req) {
    w.row([[cols[0][0], cols[0][1], T(x.crit) + (x.info ? ` (${L('informativno', 'for information')})` : '')],
      [cols[1][0], cols[1][1], x.meas], [cols[2][0], cols[2][1], x.req], [cols[3][0], cols[3][1], x.src],
      [cols[4][0], cols[4][1], reqVerdict(x), !x.info && x.ok === false]], size);
  }
  w.y -= 6;
}

function exportPdf() {
  if (cur) pdfSave(pdfPages(cur), baseName(cur) + langSfx() + '.pdf');
}

// the PDF of one measurement (also for the ZIP from the history)
function pdfPages(m) {
  const w = pdfWriter();
  const type = (m.result && m.result.type) || m.meta.type;
  w.text(40, 18, `ADF tester: ${typeName(type) || T('meritev')}${m.id ? ' #' + m.id : ''}`, true);
  w.y -= 18;
  w.text(40, 10, tdate(m.meta.time));
  w.y -= 25;
  for (const [k, v] of summaryRows(m, true)) w.row([[40, 205, T(k)], [250, 305, String(v)]], 10);
  w.y -= 6;
  pdfRequirements(w, m);
  // charts below, or on the next page (then with the whole page) when too little is left
  const fresh = w.y < 330;
  if (fresh) { w.pages.push(pdfPage()); w.y = 800; }
  const top = fresh ? 770 : Math.min(w.y - 25, 420), pg = w.pg();
  if (type === 'cycle') {  // both: the darkening and the opening
    const keep = xMode;
    xMode = 'trans';
    const Md = chartModel(m);
    xMode = 'open';
    const Mo = chartModel(m);
    xMode = keep;
    const mid = 90 + (top - 90) / 2;
    if (Md) pdfChart(pg, Md, 70, mid + 22, 555, top);
    if (Mo) pdfChart(pg, Mo, 70, 90, 555, mid - 22);
  } else {
    const M = chartModel(m);
    if (M) pdfChart(pg, M, 70, 90, 555, top);
  }
  pg.text(40, 40, 8, T(TS_NOTE));
  return w.pages;
}

// --- mask report: the latest darkening, opening and threshold test of one mask (same serial number,
// or the same model when there is none) on one page; one file per language in langs
async function exportReport(langs = docLangs()) {
  if (!cur) return setState(() => T('Najprej izberi meritev maske.'), true);
  const mk = (cur.meta && cur.meta.mask) || {};
  const name = maskName(mk);
  let list = [];
  try { list = await (await fetch('/api/list')).json(); } catch { /* only the shown one */ }
  const same = mk.sn ? list.filter((e) => e.sn === mk.sn) : name ? list.filter((e) => e.mask === name && !e.sn) : [];
  const ids = {};
  for (const t of ['darken', 'cycle', 'open', 'threshold']) {
    const c = same.filter((e) => e.type === t).sort((a, b) => b.id - a.id);
    if (c.length) ids[t] = c[0].id;
  }
  const curType = (cur.result && cur.result.type) || cur.meta.type;
  if (cur.id && curType) ids[curType] = cur.id;
  const meas = {};
  for (const [t, id] of Object.entries(ids)) meas[t] = id === cur.id ? cur : await fetchMeas(id);
  if (!cur.id && curType) meas[curType] = cur;
  for (const l of langs) inLang(l, () => writeReport(mk, name, meas));
}

function writeReport(mk, name, meas) {
  const w = pdfWriter();
  const line = (k, v) => w.row([[40, 170, T(k)], [215, 340, String(v)]], 9, 1);
  w.text(40, 16, T('Zapisnik preizkusa samodejnega varilnega filtra'), true);
  w.y -= 18;
  w.text(40, 9, `ADF tester · ${new Date().toLocaleString(lang === 'en' ? 'en-GB' : 'sl-SI')} · EN 379`);
  w.y -= 24;
  const prof = profileOf(mk);
  w.text(40, 11, T('Maska'), true);
  w.y -= 15;
  line('Proizvajalec in model', name || '–');
  if (mk.art) line('Številka artikla', mk.art);
  line('Serijska številka', mk.sn || '–');
  if (mk.owner) line('Stranka (lastnik)', mk.owner);
  if (fin(mk.din_light)) line('Svetlo stanje (podatek)', 'DIN ' + fmt(mk.din_light, 1));
  if (prof && prof.manual) line('Stopnje ročno / samodejno', `${rng(prof.manual)}${prof.auto ? ' / ' + rng(prof.auto) : ''}`);
  if (fin(mk.ts_max_us)) line('Meja preklopnega časa', `${mk.ts_max_us} µs (23 °C)`);
  if (prof && prof.en379) line('Razred EN 379', prof.en379);
  if (mk.note) line('Opomba', mk.note);
  // the verdict from the newer of the darkening and the combined test (both measure t_s and the dark state)
  const dkm = [meas.darken, meas.cycle].filter((m) => m && m.result).sort((a, b) => (b.id || 1e9) - (a.id || 1e9))[0];
  w.y -= 8;
  if (dkm) pdfRequirements(w, dkm, 8);
  else w.row([[40, 515, T('Skupna ocena: ') + overallText(null), true]], 11, 8);
  for (const t of ['darken', 'cycle', 'open', 'threshold']) {
    const m = meas[t];
    if (!m) continue;
    w.need(40);
    w.row([[40, 515, `${typeName(t)} · ${T('meritev')} #${m.id || '–'} · ${tdate(m.meta.time)}`, true]], 11, 3);
    for (const [k, v] of summaryRows(m, true)) if (!MASK_ROWS.includes(k)) line(k, v);
    if (m !== dkm && m.result) pdfRequirements(w, m, 8, false);  // the overall verdict is the one at the top
    if (t === 'darken' || t === 'cycle') {
      const keep = [yMode, xMode];
      yMode = 'din';
      xMode = 'trans';
      const M = chartModel(m);
      [yMode, xMode] = keep;
      if (M) {
        w.need(190);
        pdfChart(w.pg(), M, 70, w.y - 165, 555, w.y - 10);
        w.y -= 195;
      }
    }
    w.y -= 8;
  }
  w.pg().text(40, 30, 8, T(TS_NOTE));
  pdfSave(w.pages, `${maskFileName(mk) || safeFile(`${L('Zapisnik', 'Report')} ${name}`)}${langSfx()}.pdf`);
}
$('#report').addEventListener('click', () => exportReport());

// ---------------------------------------------------------------- e-mail
// The tester sends over SMTP; its settings come from the SD card (smtp.txt, prejemniki.txt), see firmware/README.md.
let mailCfg = null;
const mailReady = (c) => !!(c && c.host && c.user && c.pass && c.from && (c.to || []).length);

// the tester's messages are Slovenian; English by their beginning (the rest is the server's own reply)
const MAIL_EN = [
  ['Poslano: ', 'Sent: '],
  ['Nastavitve SMTP niso popolne: na kartico SD daj smtp.txt in ponovno zaženi tester.',
    'SMTP settings are incomplete: put smtp.txt on the SD card and restart the tester.'],
  ['Ni povezave s ', 'No connection to '], ['TLS ni uspel', 'TLS failed'],
  ['Strežnik ne sprejme povezave: ', 'The server refuses the connection: '],
  ['Prijava ni uspela (uporabnik ali geslo v smtp.txt): ', 'Login failed (user or password in smtp.txt): '],
  ['Strežnik zavrne pošiljatelja ', 'The server refuses the sender '],
  ['Strežnik zavrne prejemnika ', 'The server refuses the recipient '],
  ['Strežnik ne sprejme sporočila: ', 'The server does not accept the message: '],
  ['Pošiljanje se je prekinilo: ', 'Sending was interrupted: '],
];
function mailMsg(msg) {
  if (lang !== 'en' || !msg) return msg || '';
  for (const [sl, en] of MAIL_EN) if (msg.startsWith(sl)) return en + msg.slice(sl.length);
  return msg;
}
const MAIL_ERR = {
  busy: ['Pošiljanje že teče.', 'A message is already being sent.'],
  measuring: ['Med meritvijo pošiljanje ni mogoče.', 'Not possible while measuring.'],
  size: ['Priloge so prevelike (največ 1,5 MB).', 'The attachments are too large (1.5 MB at most).'],
  to: ['Izberi vsaj enega prejemnika.', 'Pick at least one recipient.'],
  lang: ['Izberi vsaj en jezik.', 'Pick at least one language.'],
};
const mailErr = (code) => L(...(MAIL_ERR[code] || ['Pošiljanje ni uspelo.', 'Sending failed.']));

async function loadMail() {
  try { mailCfg = await (await fetch('/api/mail')).json(); } catch { mailCfg = null; }
  fillMailNote();
  return mailCfg;
}

function fillMailNote() {
  const c = mailCfg;
  if (!c) { $('#mailnote').textContent = L('Nastavitev e-pošte ni bilo mogoče prebrati.', 'Could not read the e-mail settings.'); return; }
  const parts = [c.host ? L(`Strežnik ${c.host}:${c.port}`, `Server ${c.host}:${c.port}`) : L('Strežnik ni nastavljen', 'No server set')];
  if (c.user) parts.push(L(`uporabnik ${c.user}`, `user ${c.user}`));
  parts.push(c.pass ? L('geslo je nastavljeno', 'password set') : L('gesla ni', 'no password'));
  if (c.from) parts.push(L(`pošiljatelj ${c.from}`, `sender ${c.from}`));
  let s = parts.join(', ') + '. ' + ((c.to || []).length ? L('Prejemniki: ', 'Recipients: ') + c.to.join(', ') + '.'
    : L('Ni prejemnikov.', 'No recipients.'));
  if (c.loaded) s += ' ' + L(`Ob tem zagonu prebrano s kartice: ${c.loaded}.`, `Read from the card at this start: ${c.loaded}.`);
  if (!c.card) s += ' ' + L('Kartice SD ni: nastavitev ni mogoče spremeniti.', 'No SD card: the settings cannot be changed.');
  if (c.card_txt) s += ' ' + L(`Datoteke .txt na kartici: ${c.card_txt}.`, `.txt files on the card: ${c.card_txt}.`);
  if (c.last) s += ' ' + L('Zadnje pošiljanje: ', 'Last message: ') + mailMsg(c.last.msg);
  $('#mailnote').textContent = s;
  const sel = $('#mailtestto');
  const keep = sel.value;
  sel.replaceChildren(...(c.to || []).map((t, i) => new Option(t, String(i))));
  if (keep && +keep < (c.to || []).length) sel.value = keep;
  $('#mailtest').disabled = !mailReady(c) || c.busy;
}

// "maker model, SN … · type #id"
function measTitle(m) {
  const mk = (m.meta && m.meta.mask) || {};
  const type = (m.result && m.result.type) || m.meta.type;
  const who = [maskName(mk), mk.sn ? (lang === 'en' ? 'S/N ' : 'SN ') + mk.sn : ''].filter(Boolean).join(', ');
  return [who, `${typeName(type) || T('meritev')}${m.id ? ' #' + m.id : ''}`].filter(Boolean).join(' · ');
}

function mailSubject(m) {
  const req = m.result ? requirementRows(m) : [];
  const v = req.length ? overallVerdict(req) : null;
  return 'ADF tester: ' + [measTitle(m), v === null ? '' : overallText(v)].filter(Boolean).join(' · ');
}

function mailBody(m, note) {
  const lines = [];
  if (note.trim()) lines.push(note.trim(), '');
  lines.push(mailSubject(m).replace(/^ADF tester: /, ''), tdate(m.meta.time), '');
  for (const [k, v] of summaryRows(m, true)) lines.push(`${T(k)}: ${v}`);
  const req = m.result ? requirementRows(m) : [];
  if (req.length) {
    lines.push('', T('Skupna ocena: ') + overallText(overallVerdict(req)));
    for (const x of req) {
      lines.push(`- ${T(x.crit)}${x.info ? ` (${L('informativno', 'for information')})` : ''}: ${x.meas}; `
        + `${L('zahteva', 'requirement')} ${x.req}: ${reqVerdict(x)}`);
    }
  }
  lines.push('', L('Sporočilo je samodejno poslal ADF tester.', 'This message was sent automatically by the ADF tester.'));
  return lines.join('\n');
}

function mailState(s, err = false) {
  $('#mailstate').textContent = s;
  $('#mailstate').classList.toggle('err', err);
}

async function openMail() {
  if (!cur) return setState(() => T('Najprej izberi meritev maske.'), true);
  const c = await loadMail();
  let last = [];
  try { last = JSON.parse(localStorage.getItem('adf-mail-to') || '[]'); } catch { /* no storage */ }
  const box = $('#mailto');
  box.replaceChildren(...((c && c.to) || []).map((t, i) => {
    const l = document.createElement('label');
    l.className = 'chk';
    const cb = document.createElement('input');
    cb.type = 'checkbox';
    cb.value = String(i);
    cb.checked = last.includes(t);
    l.append(cb, ' ' + t);
    return l;
  }));
  let langs = null;
  try { langs = JSON.parse(localStorage.getItem('adf-mail-lang') || 'null'); } catch { /* no storage */ }
  if (!Array.isArray(langs) || !langs.length) langs = [lang];
  $('#ml_sl').checked = langs.includes('sl');
  $('#ml_en').checked = langs.includes('en');
  $('#mailwhat').textContent = mailSubject(cur);
  const ready = mailReady(c);
  mailState(ready ? '' : L('E-pošta ni nastavljena (Nastavitve → E-pošta).', 'E-mail is not set up (Settings → E-mail).'), !ready);
  $('#mailgo').disabled = !ready || c.busy;
  $('#maildlg').showModal();
}

// files: [{blob, name}]; resolves to true when the tester took the message (the result comes as {"ev":"mail"})
async function postMail(to, subject, text, files = []) {
  const fd = new FormData();
  fd.append('to', to.join(','));
  fd.append('subject', subject);
  fd.append('text', text);
  for (const f of files) fd.append('file', f.blob, f.name);
  const r = await fetch('/api/mail', { method: 'POST', body: fd }).catch(() => null);
  if (r && r.status === 202) return { ok: true };
  let code = '';
  try { code = (await r.json()).error || ''; } catch { /* no body */ }
  return { ok: false, code };
}

async function sendMail() {
  const boxes = $$('#mailto input');
  const to = boxes.filter((x) => x.checked).map((x) => x.value);
  if (!to.length) return mailState(mailErr('to'), true);
  // the documents and the text in each language ticked (Slovenian first); the subject in the first one
  const langs = ['sl', 'en'].filter((l) => $('#ml_' + l).checked);
  if (!langs.length) return mailState(mailErr('lang'), true);
  try {
    localStorage.setItem('adf-mail-to', JSON.stringify(boxes.filter((x) => x.checked).map((x) => mailCfg.to[+x.value])));
    localStorage.setItem('adf-mail-lang', JSON.stringify(langs));
  } catch { /* no storage */ }
  const files = [];
  collect = files;
  try {
    for (const l of langs) {
      if ($('#ma_pdf').checked) inLang(l, exportPdf);
      if ($('#ma_csv').checked) inLang(l, exportCsv);
    }
    if ($('#ma_rep').checked) await exportReport(langs);
  } finally { collect = null; }
  $('#mailgo').disabled = true;
  mailState(L('Pošiljam …', 'Sending …'));
  const note = $('#mailtext').value.trim();
  const text = (note ? note + '\n\n' : '') + langs.map((l) => inLang(l, () => mailBody(cur, ''))).join('\n\n----------\n\n');
  const res = await postMail(to, inLang(langs[0], () => mailSubject(cur)), text, files);
  if (!res.ok) {
    mailState(mailErr(res.code), true);
    $('#mailgo').disabled = false;
  }
}

$('#mailbtn').addEventListener('click', openMail);
$('#mailgo').addEventListener('click', sendMail);
$('#mailtest').addEventListener('click', async () => {
  $('#mailtest').disabled = true;
  $('#mailtestnote').classList.remove('err');
  $('#mailtestnote').textContent = L('Pošiljam …', 'Sending …');
  const res = await postMail([$('#mailtestto').value], L('ADF tester: preizkusno sporočilo', 'ADF tester: test message'),
    L('Preizkusno sporočilo ADF testerja: pošiljanje po e-pošti deluje.\n\nSporočilo je samodejno poslal ADF tester.',
      'A test message from the ADF tester: sending by e-mail works.\n\nThis message was sent automatically by the ADF tester.'));
  if (!res.ok) {
    $('#mailtestnote').textContent = mailErr(res.code);
    $('#mailtestnote').classList.add('err');
    $('#mailtest').disabled = false;
  }
});

function onMailEvent(ev) {
  const s = mailMsg(ev.msg);
  if ($('#maildlg').open) {
    mailState(s, !ev.ok);
    $('#mailgo').disabled = false;
  }
  if (!$('#tab-set').hidden) {
    $('#mailtestnote').textContent = s;
    $('#mailtestnote').classList.toggle('err', !ev.ok);
    loadMail();
  }
  setState(() => mailMsg(ev.msg), !ev.ok);
}

// ---------------------------------------------------------------- history
let histList = [];
let histShown = [];         // rows after the search filter, in table order
const histSel = new Set();  // ticked ids (kept across searches)
let lastSel = null;         // for shift-click ranges
let bulkBusy = false;

async function loadHistory() {
  try { histList = await (await fetch('/api/list')).json(); } catch { histList = []; }
  histList.sort((a, b) => b.id - a.id);
  const ids = new Set(histList.map((e) => e.id));
  for (const id of [...histSel]) if (!ids.has(id)) histSel.delete(id);
  renderHistory();
}

function updateBulk() {
  const n = histSel.size;
  $('#hexport').disabled = $('#hdelete').disabled = !n || bulkBusy;
  $('#hmerge').disabled = n < 2 || bulkBusy;
  if (!bulkBusy) $('#hselnote').textContent = n ? L(`Izbranih: ${n}`, `Selected: ${n}`) : '';
  const all = $('#hselall');
  if (all) {
    const k = histShown.filter((e) => histSel.has(e.id)).length;
    all.checked = k > 0 && k === histShown.length;
    all.indeterminate = k > 0 && k < histShown.length;
  }
}

function onSelClick(cb, shift) {
  if (cb.id === 'hselall') {
    for (const e of histShown) cb.checked ? histSel.add(e.id) : histSel.delete(e.id);
  } else {
    const id = +cb.dataset.sel;
    const ids = histShown.map((e) => e.id);
    if (shift && lastSel !== null && ids.includes(lastSel)) {
      const [a, b] = [ids.indexOf(lastSel), ids.indexOf(id)].sort((x, y) => x - y);
      for (const k of ids.slice(a, b + 1)) cb.checked ? histSel.add(k) : histSel.delete(k);
    } else if (cb.checked) histSel.add(id);
    else histSel.delete(id);
    lastSel = id;
  }
  for (const x of $$('#htable [data-sel]')) x.checked = histSel.has(+x.dataset.sel);
  updateBulk();
}

// one row per measurement, from the history index (what the table shows)
function historyCsv(list) {
  const { sep, num, q } = csvFmt();
  const ok = (v) => (v === true ? T('ustreza') : v === false ? T('ne ustreza') : '');
  const head = ['#', T('čas'), T('vrsta'), T('Maska'), T('Serijska številka'), T('Stranka'), 't_s (µs)', L('3× temno (µs)', '3× dark (µs)'),
    L('DIN svetlo', 'Shade light'), L('vir', 'source'), L('DIN temno', 'Shade dark'), 'ΔDIN', T('Nastavljena stopnja'),
    L('ocena stopnje', 'shade verdict'), L('ocena t_s', 't_s verdict'), L('prag (mA)', 'threshold (mA)'),
    L('odpiranje 50 % (ms)', 'opening 50 % (ms)'), L('odpiranje 90 % (ms)', 'opening 90 % (ms)'), L('kaseta (°C)', 'cassette (°C)')];
  const lines = [head.map(q).join(sep)];
  for (const e of list) {
    const src = e.din_src === 'known' ? T('vpisano') : e.din_src === 'cal' ? T('kalibracija') : '';
    lines.push([e.id, q(tdate(e.time)), q(typeName(e.type)), q(e.mask || ''), q(e.sn || ''), q(e.owner || ''), num(e.ts, 1), num(e.t3x, 1),
      num(e.din_l, 2), q(src), e.dark_over && fin(e.din_d_min) ? q('> ' + num(e.din_d_min, 2)) : num(e.din_d, 2),
      e.dark_over && fin(e.d_od_max) ? q('> ' + num((7 / 3) * e.d_od_max, 2)) : num(fin(e.d_od) ? (7 / 3) * e.d_od : NaN, 2),
      num(e.shade_set, 1),
      q(e.dark_over ? L('zunaj merilnega območja', 'beyond the measuring range') : ok(e.shade_ok)), q(ok(e.ts_ok)), num(e.thr_ma, 2), num(usMs(e.t_open50), 2), num(usMs(e.t_open90), 2),
      num(e.ntc_c, 1)].join(sep));
  }
  return '\ufeff' + lines.join('\r\n');
}

// ZIP: summary of all ticked measurements plus the CSV and / or PDF of each (fetched one by one from the ESP32)
async function exportSelected() {
  const list = histList.filter((e) => histSel.has(e.id));
  if (!list.length || bulkBusy) return;
  const csv = $('#hx_csv').checked, pdf = $('#hx_pdf').checked;
  bulkBusy = true;
  updateBulk();
  const ms = [], failed = [];
  try {
    for (let i = 0; i < list.length; i++) {
      $('#hselnote').textContent = L(`Prenašam ${i + 1}/${list.length} …`, `Fetching ${i + 1}/${list.length} …`);
      const m = await fetchMeas(list[i].id);
      if (m) ms.push(m);
      else failed.push(list[i].id);
    }
    const day = new Date().toISOString().slice(0, 10);
    const keep = [xMode, yMode];
    [xMode, yMode] = ['trans', 'din'];  // the PDF charts as in the mask report, whatever the chart shows now
    try {
      for (const l of docLangs()) {  // one ZIP per language
        inLang(l, () => {
          const files = [{ name: L('povzetek.csv', 'summary.csv'), data: historyCsv(list) }];
          for (const m of ms) {
            const base = baseName(m) + langSfx();
            if (csv) files.push({ name: base + '.csv', data: csvText(m) });
            if (pdf) files.push({ name: base + '.pdf', data: pdfBytes(pdfPages(m)) });
          }
          download(zipStore(files, 'application/zip'), `adf_${L('izvoz', 'export')}_${day}.zip`);
        });
      }
    } finally { [xMode, yMode] = keep; }
  } finally {
    bulkBusy = false;
    updateBulk();
  }
  if (failed.length) $('#hselnote').textContent = L(`Ni bilo mogoče naložiti: #${failed.join(', #')}`, `Could not load: #${failed.join(', #')}`);
}

async function deleteSelected() {
  const ids = histList.filter((e) => histSel.has(e.id)).map((e) => e.id);
  if (!ids.length || bulkBusy) return;
  if (!confirm(L(`Izbrišem izbrane meritve (${ids.length})? Tega ni mogoče razveljaviti.`,
    `Delete the selected measurements (${ids.length})? This cannot be undone.`))) return;
  let r;
  try { r = await fetch('/api/m?ids=' + ids.join(','), { method: 'DELETE' }); } catch { r = null; }
  if (!r || !r.ok) {
    $('#hselnote').textContent = r && r.status === 409 ? T('Meritev poteka, brisanje ni mogoče.') : T('Brisanje ni uspelo.');
    return;
  }
  histSel.clear();
  $('#hselnote').textContent = T('Brišem …');
  setTimeout(loadHistory, 3000);  // the "deleted" event reloads sooner
}
// Several measurements of one mask: one label goes into their serial-number field, so the mask report and the search
// put them together. The label is a serial number already among them, or ADF-<first id>. Empty mask fields that are
// the same for the whole helmet (owner, article number ...) are filled from the others; existing values stay.
const editWait = new Map();  // id -> resolve, settled by the "mask_edited" event
const nMeas = (n) => `${n} ${L([3, 4].includes(n % 100) ? 'meritve' : n % 100 === 2 ? 'meritvi' : 'meritev', n === 1 ? 'measurement' : 'measurements')}`;
const MERGE_FILL = [['maker', 'proizvajalec', 'maker'], ['model', 'model', 'model'], ['art', 'številka artikla', 'article number'],
  ['owner', 'lastnik', 'owner'], ['din_light', 'svetlo stanje', 'light state'], ['ts_max_us', 'meja t_s', 't_s limit']];
const emptyField = (v) => v === undefined || v === null || v === '';
async function mergeSelected() {
  const list = histList.filter((e) => histSel.has(e.id)).sort((a, b) => a.id - b.id);
  if (list.length < 2 || bulkBusy) return;
  const sns = [...new Set(list.map((e) => e.sn).filter(Boolean))];
  if (sns.length > 1) {
    $('#hselnote').textContent = L(`Izbrane meritve imajo različne serijske številke (${sns.join(', ')}); združim jih lahko le pod eno.`,
      `The selected measurements have different serial numbers (${sns.join(', ')}); they can only go under one.`);
    return;
  }
  const names = [...new Set(list.map((e) => e.mask || '–'))];
  if (names.length > 1 && !confirm(L(`Izbrane meritve so različnih mask (${names.join(', ')}). Vseeno združim?`,
    `The selected measurements are of different helmets (${names.join(', ')}). Merge anyway?`))) return;
  bulkBusy = true;
  updateBulk();
  let msg = '', done = 0, edited = 0, sn = '';
  try {
    const metas = [];  // the mask data of each one
    for (const e of list) {
      $('#hselnote').textContent = L(`Berem ${metas.length + 1}/${list.length} …`, `Reading ${metas.length + 1}/${list.length} …`);
      const m = await fetchMeas(e.id);
      if (!m) { msg = L(`Meritve #${e.id} ni bilo mogoče naložiti.`, `Could not load measurement #${e.id}.`); return; }
      metas.push({ id: e.id, mask: (m.meta && m.meta.mask) || {} });
    }
    // values for empty fields: from the ones that have a serial number first, then the newest
    const order = [...metas].sort((a, b) => (!!b.mask.sn - !!a.mask.sn) || b.id - a.id);
    const fill = {};
    for (const [k] of MERGE_FILL) {
      const src = order.find((x) => !emptyField(x.mask[k]));
      if (src) fill[k] = src.mask[k];
    }
    const plan = (label) => metas.map((x) => {
      const next = { ...x.mask, sn: label };
      const filled = MERGE_FILL.filter(([k]) => emptyField(next[k]) && !emptyField(fill[k]));
      for (const [k] of filled) next[k] = fill[k];
      return { ...x, next, filled, change: x.mask.sn !== label || filled.length > 0 };
    });
    if (sns.length === 1 && list.every((e) => e.sn === sns[0]) && !plan(sns[0]).some((p) => p.change)) {
      msg = L(`Izbrane meritve so že pod serijsko številko ${sns[0]} in imajo vse podatke maske; ni kaj spremeniti.`,
        `The selected measurements are already under serial number ${sns[0]} and have all helmet data; nothing to change.`);
      done = list.length;
      return;
    }
    let label = prompt(L(`Serijska številka ali oznaka za ${nMeas(list.length)} (vpiše se v polje Serijska številka):`,
      `Serial number or label for ${nMeas(list.length)} (goes into the serial number field):`), sns[0] || `ADF-${list[0].id}`);
    if (label === null || !(label = label.trim())) return;
    sn = label;
    const steps = plan(sn);
    const filledNames = new Set();
    for (const p of steps) {
      if (!p.change) { done++; continue; }
      $('#hselnote').textContent = L(`Združujem ${done + 1}/${list.length} …`, `Merging ${done + 1}/${list.length} …`);
      const ok = new Promise((res) => {
        editWait.set(p.id, res);
        setTimeout(() => res(false), 8000);
      });
      const r = await postJson('/api/editmask?id=' + p.id, p.next).catch(() => null);
      if (!r || !r.ok) {
        editWait.delete(p.id);
        msg = T(r && r.status === 409 ? 'Meritev poteka, poskusi pozneje.' : 'Popravek ni uspel.');
        break;
      }
      if (!(await ok)) { msg = L(`Meritev #${p.id} ni bila popravljena.`, `Measurement #${p.id} was not changed.`); break; }
      editWait.delete(p.id);
      for (const [, sl, en] of p.filled) filledNames.add(L(sl, en));
      done++;
      edited++;
    }
    if (!msg) {
      msg = L(`Združeno pod ${sn}: ${nMeas(list.length)}, popravljenih ${edited}.`, `Merged under ${sn}: ${nMeas(list.length)}, ${edited} changed.`);
      if (filledNames.size) msg += ' ' + L(`Dopolnjeno: ${[...filledNames].join(', ')}.`, `Filled in: ${[...filledNames].join(', ')}.`);
    }
  } finally {
    bulkBusy = false;
    if (done === list.length) histSel.clear();
    await loadHistory();  // before the message: loadHistory() resets the note under the table
    if (cur && list.some((e) => e.id === cur.id)) fetchMeas(cur.id).then((m) => { if (m && cur && cur.id === m.id) { cur = m; render(); } });
    if (msg) $('#hselnote').textContent = msg;
  }
}
$('#hexport').addEventListener('click', exportSelected);
$('#hmerge').addEventListener('click', mergeSelected);
$('#hdelete').addEventListener('click', deleteSelected);

function renderHistory() {
  const tbl = $('#htable');
  const q = $('#hfilter').value.trim().toLowerCase();
  const list = q ? histList.filter((e) => `${e.mask || ''} ${e.sn || ''} ${e.owner || ''} ${TYPE[e.type] || e.type} ${typeName(e.type)}`.toLowerCase().includes(q)) : histList;
  const res = (e) => e.type === 'darken' ? `t_s ${fmt(e.ts, 1)} µs · 3× ${fmt(e.t3x, 1)} µs`
    : e.type === 'cycle' ? `t_s ${fmt(e.ts, 1)} µs · 90 % ${fmt(usMs(e.t_open90), 0)} ms`
    : e.type === 'open' ? `50 % ${fmt(usMs(e.t_open50), 1)} ms · 90 % ${fmt(usMs(e.t_open90), 1)} ms`
    : e.type === 'threshold' ? `${T('prag')} ${fmt(e.thr_ma, 2)} mA` : '';
  const din = (e) => fin(e.din_l) ? `${fmt(e.din_l, 1)}${e.din_src === 'known' ? '*' : ''} → ${e.dark_over && fin(e.din_d_min) ? '&gt; ' + fmt(e.din_d_min, 1) : fmt(e.din_d, 1)}`
    : e.dark_over && fin(e.d_od_max) ? `Δ &gt; ${fmt((7 / 3) * e.d_od_max, 1)}` : fin(e.d_od) ? `Δ ${fmt((7 / 3) * e.d_od, 1)}` : '–';
  const verdict = (e) => e.ts_ok === false || e.shade_ok === false ? `<span class="bad">${T('ne ustreza')}</span>`
    : e.ts_ok || e.shade_ok ? `<span class="ok">${T('ustreza')}</span>` : '';
  const maskCell = (e) => escapeHtml([e.mask, e.sn && 'SN ' + e.sn, e.owner].filter(Boolean).join(' · ')) || '–';
  const th = ['#', 'čas', 'vrsta', 'maska', 'rezultat', 'DIN'].map((s) => `<th>${T(s)}</th>`).join('');
  histShown = list;
  const pick = (e) => `<td><label class="hsel"><input type="checkbox" data-sel="${e.id}"${histSel.has(e.id) ? ' checked' : ''} aria-label="${T('Izberi')} #${e.id}"></label></td>`;
  tbl.innerHTML = `<thead><tr><th><label class="hsel"><input type="checkbox" id="hselall" aria-label="${T('Izberi vse')}"></label></th>` +
    `${th}<th>${T('ocena')}${helpIcon('verdict')}</th><th>${T('kaseta')}</th><th></th></tr></thead><tbody>` +
    (list.length ? list.map((e) => `<tr data-id="${e.id}" class="${cur && cur.id === e.id ? 'sel' : ''}">${pick(e)}<td>${e.id}</td><td>${tdate(e.time)}</td><td>${typeName(e.type)}</td><td>${maskCell(e)}</td><td>${res(e)}</td><td>${din(e)}</td><td>${verdict(e)}</td><td>${fmt(e.ntc_c, 1, ' °C')}</td><td><button class="ghost" data-del="${e.id}">${T('Briši')}</button></td></tr>`).join('')
      : `<tr><td colspan="10">${T(q ? 'Ni zadetkov.' : 'Ni shranjenih meritev.')}</td></tr>`) + '</tbody>';
  updateBulk();
}
$('#hfilter').addEventListener('input', renderHistory);

$('#htable').addEventListener('click', async (ev) => {
  const cb = ev.target.closest('input[type=checkbox]');
  if (cb) { onSelClick(cb, ev.shiftKey); return; }
  if (ev.target.closest('label.hsel')) return;  // the label forwards the click to its checkbox
  const del = ev.target.closest('[data-del]');
  if (del) {
    ev.stopPropagation();
    const r = await fetch('/api/m?id=' + del.dataset.del, { method: 'DELETE' }).catch(() => null);
    if (r && r.status === 409) $('#hselnote').textContent = T('Meritev poteka, brisanje ni mogoče.');
    else setTimeout(loadHistory, 300);
    return;
  }
  const tr = ev.target.closest('tr[data-id]');
  if (tr) loadMeas(+tr.dataset.id);
});

// ---------------------------------------------------------------- settings
const CFG_NUM = ['ir_ma', 'mod_hz', 'mod_duty', 'reps', 'cap_ms', 'rf_sw_ms', 'hold_ms', 'open_ms', 'settle_ms'];
function fillSettings() {
  if (cfg) {
    for (const k of CFG_NUM) if (cfg[k] !== undefined) $('#' + k).value = cfg[k];
    $('#ets').checked = !!cfg.ets;
    $('#leds_off').checked = !!cfg.leds_off;
    $('#gain').value = cfg.gain || 'auto';
    $('#btn').value = cfg.btn || 'darken';
  }
  fillDevNotes();
  loadMail();
  loadDisplay();
  loadRoomLight();
}

// room light through Home Assistant (ESP32 /api/roomlight); address and token typed here or from ha.txt on the card
async function loadRoomLight(keepNote = false) {
  let d = null;
  try { d = await (await fetch('/api/roomlight')).json(); } catch { /* old firmware or no connection */ }
  if (!d) { $('#rlnote').textContent = L('Nastavitev luči ni bilo mogoče prebrati.', 'Could not read the room light settings.'); return null; }
  $('#rl_en').checked = !!d.en;
  $('#rl_url').value = d.url || '';
  $('#rl_tok').placeholder = d.token ? L('shranjen', 'stored') : L('ni shranjen', 'not stored');
  $('#rl_ent').value = d.entity || '';
  $('#rl_ca_del').hidden = !d.ca;
  $('#rl_wait').value = d.wait_ms;
  $('#rl_back').value = d.back_s;
  if (keepNote) return d;
  const parts = [d.url ? `Home Assistant: ${d.url}` : L('Naslov Home Assistanta ni nastavljen.', 'No Home Assistant address.'),
    d.token ? L('žeton shranjen', 'token stored') : L('žetona ni', 'no token')];
  if (d.ca) parts.push(L(`certifikat CA: ${d.ca}`, `CA certificate: ${d.ca.replace('velja do', 'valid until')}`));
  if (d.loaded) parts.push(L(`s kartice: ${d.loaded}`, `from the card: ${d.loaded}`));
  if (d.off) parts.push(L('luč je ugasnil tester', 'the tester switched the light off'));
  if (d.err) parts.push(L(`zadnja napaka: ${d.err}`, `last error: ${d.err_en || d.err}`));
  $('#rlnote').textContent = parts.join(' · ');
  return d;
}
$('#rl_save').addEventListener('click', async () => {
  const body = { en: $('#rl_en').checked, url: $('#rl_url').value.trim(), entity: $('#rl_ent').value.trim(),
    wait_ms: +$('#rl_wait').value, back_s: +$('#rl_back').value };
  const tok = $('#rl_tok').value.trim();
  if (tok) body.token = tok;  // empty: the tester keeps the stored token
  const r = await postJson('/api/roomlight', body).catch(() => null);
  let err = '';
  if (r && !r.ok) err = (await r.json().catch(() => ({}))).error || '';
  if (!r || !r.ok) {
    $('#rlnote').textContent = err === 'url' ? L('Naslov ni veljaven (http://naslov:8123).', 'Invalid address (http://host:8123).')
      : err === 'token' ? L('Žeton ni veljaven (brez presledkov in posebnih znakov).', 'Invalid token (no spaces or special characters).')
      : L('Shranjevanje ni uspelo.', 'Saving failed.');
    return;
  }
  $('#rl_tok').value = '';
  $('#rlnote').textContent = T('Shranjeno.');
  await new Promise((res) => setTimeout(res, 400));  // the tester applies it between requests to Home Assistant
  await loadRoomLight(true);
});
// the CA of a Home Assistant with its own certificate: PEM or DER file -> PEM (certificates only)
async function sendCa(pem) {
  const r = await postJson('/api/roomlight', { ca: pem }).catch(() => null);
  const err = r && !r.ok ? (await r.json().catch(() => ({}))).error : '';
  if (!r || !r.ok) {
    $('#rlnote').textContent = err === 'key' ? L('To je zasebni ključ, ne certifikat. Ključa ne nalagaj.', 'That is a private key, not a certificate. Do not upload the key.')
      : err === 'ca' ? L('Datoteka ni veljaven certifikat.', 'The file is not a valid certificate.')
      : L('Shranjevanje ni uspelo.', 'Saving failed.');
    return;
  }
  await new Promise((res) => setTimeout(res, 400));
  await loadRoomLight();
}
$('#rl_ca').addEventListener('change', async (e) => {
  const f = e.target.files[0];
  e.target.value = '';
  if (!f) return;
  const bytes = new Uint8Array(await f.arrayBuffer());
  const text = new TextDecoder().decode(bytes);
  if (/PRIVATE KEY/.test(text)) {
    $('#rlnote').textContent = L('To je zasebni ključ, ne certifikat. Ključa ne nalagaj.', 'That is a private key, not a certificate. Do not upload the key.');
    return;
  }
  let pem = (text.match(/-----BEGIN CERTIFICATE-----[\s\S]+?-----END CERTIFICATE-----/g) || []).join('\n');
  if (!pem && bytes[0] === 0x30) {  // DER
    let bin = '';
    bytes.forEach((b) => { bin += String.fromCharCode(b); });
    pem = `-----BEGIN CERTIFICATE-----\n${btoa(bin).match(/.{1,64}/g).join('\n')}\n-----END CERTIFICATE-----`;
  }
  if (!pem) { $('#rlnote').textContent = L('Datoteka ni veljaven certifikat.', 'The file is not a valid certificate.'); return; }
  await sendCa(pem);
});
$('#rl_ca_del').addEventListener('click', () => sendCa(''));
$('#rl_check').addEventListener('click', async () => {
  const before = await loadRoomLight(true);
  const t0 = before && before.check ? before.check.time : 0;
  const r = await postJson('/api/roomlight', { check: true }).catch(() => null);
  if (!r || !r.ok) { $('#rlnote').textContent = L('Preverjanje ni uspelo.', 'The check failed.'); return; }
  $('#rlnote').textContent = L('Sprašujem Home Assistant …', 'Asking Home Assistant …');
  for (let i = 0; i < 20; i++) {  // the tester asks in the background (up to ~7 s without an answer)
    await new Promise((res) => setTimeout(res, 500));
    const d = await loadRoomLight(true);
    if (d && d.check && d.check.time !== t0) {
      $('#rlnote').textContent = d.check.ok
        ? L(`Povezava deluje: luč je ${d.check.txt === 'on' ? 'prižgana' : d.check.txt === 'off' ? 'ugasnjena' : d.check.txt}.`,
          `Connection works: the light is ${d.check.txt}.`)
        : L(`Ne deluje: ${d.check.txt}`, `Not working: ${d.check.txt_en || d.check.txt}`);
      return;
    }
  }
  $('#rlnote').textContent = L('Tester ni odgovoril.', 'The tester did not answer.');
});

// display brightness and sleep (ESP32 /api/display); the slider changes the brightness while it moves
async function loadDisplay() {
  let d = null;
  try { d = await (await fetch('/api/display')).json(); } catch { /* old firmware or no connection */ }
  if (!d) { $('#dispnote').textContent = L('Nastavitev zaslona ni bilo mogoče prebrati.', 'Could not read the display settings.'); return; }
  $('#dim').value = d.dim;
  $('#dimval').textContent = d.dim + ' %';
  $('#dsleep').value = String(d.sleep_s);
  if ($('#dsleep').value !== String(d.sleep_s)) $('#dsleep').add(new Option(`${d.sleep_s} s`, String(d.sleep_s), true, true));
  $('#dlang').value = d.lang === 'sl' ? 'sl' : 'en';
  $('#dispnote').textContent = d.asleep ? L('Zaslon zdaj spi.', 'The display is asleep now.') : '';
}
let dispTimer = null;
function sendDisplay() {
  clearTimeout(dispTimer);
  dispTimer = setTimeout(async () => {
    const r = await postJson('/api/display', { dim: +$('#dim').value, sleep_s: +$('#dsleep').value, lang: $('#dlang').value })
      .catch(() => null);
    $('#dispnote').textContent = r && r.ok ? T('Shranjeno.') : L('Shranjevanje ni uspelo.', 'Saving failed.');
  }, 250);
}
$('#dim').addEventListener('input', () => { $('#dimval').textContent = $('#dim').value + ' %'; sendDisplay(); });
$('#dsleep').addEventListener('change', sendDisplay);
$('#dlang').addEventListener('change', sendDisplay);

// "used / total" in the unit that suits the total (LittleFS ~1 MB in KB, a card in GB)
const spaceText = (used, total) => {
  const [div, d, unit] = total >= 2 ** 30 ? [2 ** 30, 1, ' GB'] : total >= 2 ** 24 ? [2 ** 20, 0, ' MB'] : [1024, 0, ' KB'];
  return `${fmt(used / div, d)} / ${fmt(total / div, d, unit)}`;
};

// WiFi and device notes only: the status poll must not overwrite values being typed in the form
function fillDevNotes() {
  if (devStatus) {
    const w = devStatus.wifi || {};
    $('#wifinote').textContent = w.ap
      ? L(`Dostopna točka ${w.ssid} (geslo adf-tester), naslov ${w.ip}. Vpiši domače omrežje, da se tester poveže vanj.`,
        `Access point ${w.ssid} (password adf-tester), address ${w.ip}. Enter the home network so the tester joins it.`)
      : L(`Povezan v ${w.ssid}, naslov ${w.ip} (http://adf-tester.local).`, `Connected to ${w.ssid}, address ${w.ip} (http://adf-tester.local).`);
    const p = devStatus.pico || {};
    const fs = devStatus.fs || {};
    const space = spaceText(fs.used || 0, fs.total || 0);
    const amb = devStatus.amb && devStatus.amb.sensor;
    $('#devnote').textContent = `ESP32 ${devStatus.fw}, Pico ${p.fw || '?'}; ` + L(
      (fs.sd ? `kartica SD ${space}; ` : `prostor ${space} (brez kartice SD); `) +
        (amb ? `senzor okolice ${amb}` : 'senzor okolice ni priključen'),
      (fs.sd ? `SD card ${space}; ` : `storage ${space} (no SD card); `) + (amb ? `ambient sensor ${amb}` : 'no ambient sensor'));
    const boots = Array.isArray(devStatus.boots) ? devStatus.boots : [];
    $('#bootnote').textContent = boots.length ? L('Zadnji zagoni: ', 'Last starts: ') + boots.map(bootText).join(' · ') : '';
  }
}

// one entry of the ESP32 boot log: why it started and whether it got to 10 s of normal running
const BOOT_REASON = {
  power: ['vklop/RST', 'power-on/RST'], restart: ['ponovni zagon', 'restart'], panic: ['sesutje', 'crash'],
  int_wdt: ['watchdog', 'watchdog'], task_wdt: ['watchdog', 'watchdog'], wdt: ['watchdog', 'watchdog'],
  brownout: ['padec napetosti', 'brownout'], usb: ['USB', 'USB'], ext: ['zunanji reset', 'external reset'],
};
const BOOT_STAGE = {
  start: ['začetek', 'start'], fs: ['datotečni sistem', 'file system'], store: ['meritve', 'measurements'],
  mask: ['maska', 'helmet'], net: ['WiFi', 'WiFi'], ambient: ['senzor okolice', 'ambient sensor'], ui: ['zaslon', 'display'],
  web: ['splet', 'web'], pico: ['Pico', 'Pico'],
};
function bootText(b, i) {
  const pick = (map, k) => (map[k] ? map[k][lang === 'en' ? 1 : 0] : k);
  const head = `#${b.n} ${pick(BOOT_REASON, b.reason)}`;
  if (b.stage === 'running') return head + ' ✓';
  if (i === 0) return head + ' ' + L('(zaganja se …)', '(starting …)');
  return head + ' ✗ ' + L('ustavil pri: ', 'stopped at: ') + pick(BOOT_STAGE, b.stage);
}

$('#cfgform').addEventListener('submit', async (ev) => {
  ev.preventDefault();
  const body = { ets: $('#ets').checked, leds_off: $('#leds_off').checked, gain: $('#gain').value, btn: $('#btn').value };
  for (const k of CFG_NUM) body[k] = Number($('#' + k).value);
  const r = await fetch('/api/config', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });
  $('#cfgnote').textContent = T(r.ok ? 'Poslano Picu …' : 'Shranjevanje ni uspelo.');
});

$('#wifisave').addEventListener('click', async () => {
  const ssid = $('#ssid').value.trim();
  if (!ssid) { $('#wifinote').textContent = L('Vpiši ime omrežja.', 'Enter the network name.'); return; }
  await fetch('/api/wifi', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ ssid, pass: $('#pass').value }) });
  $('#wifinote').textContent = L(`Shranjeno. Tester se ponovno zažene in poveže v ${ssid}; poišči ga na http://adf-tester.local.`,
    `Saved. The tester restarts and joins ${ssid}; find it at http://adf-tester.local.`);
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
    x.onerror = () => reject(new Error(T('povezava prekinjena')));
    const fd = new FormData();
    fd.append('file', file, file.name);
    x.send(fd);
  });
}
function nextUp(ms = 15000) {
  return new Promise((resolve) => {
    const t = setTimeout(() => { upWait = null; resolve({ error: T('ni odziva') }); }, ms);
    upWait = (ev) => { clearTimeout(t); resolve(ev); };
  });
}
async function updateEsp() {
  const f = $('#fw_esp').files[0];
  if (!f) return fwState(T('Izberi firmware.bin za ESP32.'));
  try {
    await postFile('/api/ota/esp', f, (p) => fwState(T('Nalagam firmware ESP32 …'), p));
    fwState(T('Naloženo. ESP32 se ponovno zažene, stran se poveže sama.'));
  } catch (e) {
    fwState(e.message.includes('busy') ? T('Zaslon ali Pico se še posodablja. ESP32 posodobi, ko se konča.')
      : T('Napaka') + ': ' + e.message);
  }
}
async function updatePico() {
  const f = $('#fw_pico').files[0];
  if (!f) return fwState(T('Izberi firmware za Pico.'));
  try {
    await postFile('/api/ota/pico', f, (p) => fwState(T('Pošiljam na ESP32 …'), 0.2 * p));
    fwState(T('Prenašam na Pico …'), 0.2);  // continues with pico_up events
  } catch (e) { fwState(T('Napaka') + ': ' + e.message); }
}
async function updateNextion() {
  const f = $('#fw_nex').files[0];
  if (!f) return fwState(T('Izberi .tft za zaslon.'));
  fwState(T('Pripravljam zaslon …'), 0);
  let ev = nextUp();
  const r = await fetch('/api/nex/begin', { method: 'POST', headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ size: f.size, baud: Number($('#nexbaud').value) }) });
  if (!r.ok) { upWait = null; return fwState(T('Napaka') + ': ' + (await r.text())); }
  ev = await ev;
  let sent = 0;
  while (!ev.error && !ev.done) {
    const off = ev.next, end = Math.min(off + 4096, f.size);
    const buf = await f.slice(off, end).arrayBuffer();
    const wait = nextUp();
    await fetch('/api/nex/chunk?off=' + off, { method: 'POST', headers: { 'Content-Type': 'application/octet-stream' }, body: buf });
    sent += end - off;
    ev = await wait;
    if (!ev.error) fwState(L(`Zaslon: ${Math.round((ev.next / f.size) * 100)} %, poslano ${Math.round(sent / 1024)} KB`,
      `Display: ${Math.round((ev.next / f.size) * 100)} %, sent ${Math.round(sent / 1024)} KB`), ev.next / f.size);
  }
  fwState(ev.error ? T('Napaka') + ': ' + ev.error
    : L(`Zaslon posodobljen: poslano ${Math.round(sent / 1024)} od ${Math.round(f.size / 1024)} KB, ostalo je že imel.`,
      `Display updated: sent ${Math.round(sent / 1024)} of ${Math.round(f.size / 1024)} KB, it had the rest.`));
}
$('#fw_esp_go').addEventListener('click', updateEsp);
$('#fw_pico_go').addEventListener('click', updatePico);
$('#fw_nex_go').addEventListener('click', updateNextion);

// ---------------------------------------------------------------- live sensor view
const LIVE_SPAN_MS = 30000;
const LIVE_KEEP_MS = 20000;  // the Pico ends the view 60 s after the last live command
const live = { on: false, mine: false, pts: [], zero: 0, ref: NaN, last: null, keep: null, drawPending: false };

// current in nA -> "12,34 nA" / "1,234 µA"
function fmtI(v) {
  if (!fin(v)) return '–';
  const a = Math.abs(v);
  if (a >= 1000) return fmt(v / 1000, a >= 100000 ? 1 : a >= 10000 ? 2 : 3, ' µA');
  return fmt(v, a >= 100 ? 1 : a >= 10 ? 2 : 3, ' nA');
}

async function liveCmd(extra = {}) {
  const body = { cmd: 'live', wled: $('#live_wled').checked, gain: $('#live_gain').value, ...extra };
  try {
    const r = await fetch('/api/cmd', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });
    if (r.status === 409) $('#live_raw').textContent = T('Meritev poteka, živi pogled ni mogoč.');
    return r.ok;
  } catch { return false; }
}

function setLiveOn(on) {
  live.on = on;
  $('#live_go').textContent = T(on ? 'Ustavi' : 'Začni');
  for (const id of ['#live_zero', '#live_ref', '#live_flash']) $(id).disabled = !on;
  if (!on) {
    live.mine = false;
    clearInterval(live.keep);
    live.keep = null;
  }
}

function liveValue(ev) { return ev.i_na - live.zero; }

function renderLiveRead() {
  const ev = live.last;
  if (!ev) return;
  const v = liveValue(ev);
  $('#live_val').textContent = fmtI(v);
  let rel = '';
  if (fin(live.ref) && live.ref > 0) {
    const t = v / live.ref;
    rel = `τ ${fmt(t * 100, t >= 0.1 ? 1 : 3, ' %')}` + (t > 0 ? ` · DIN ${fmt(1 + (7 / 3) * Math.log10(1 / t), 1)}` : '');
  }
  $('#live_rel').textContent = rel;
  $('#live_raw').textContent = `SIG_LO ${fmt(ev.lo, 0)} · SIG_HI ${fmt(ev.hi, 0)} · VBIAS ${fmt(ev.vb, 0)} · ${ev.range === '2k7' ? fmt(2.7, 1, ' kΩ') : '27 kΩ'}` +
    ` · LED ${T(ev.wled ? 'vklop' : 'izklop')}` + (live.zero ? ` · ${T('ničla')} ${fmtI(live.zero)}` : '') +
    (ev.sat ? ' · ' + T('NASIČENO, preveč svetlobe') : '');
  $('#live_raw').classList.toggle('err', !!ev.sat);
}

function liveEvent(ev) {
  if (!live.on) setLiveOn(true);
  const pts = live.pts;
  if (pts.length && ev.ms < pts[pts.length - 1].ms) pts.length = 0;  // the Pico restarted
  pts.push({ ms: ev.ms, i: ev.i_na, sat: !!ev.sat, flash: !!ev.flash });
  while (pts.length && pts[0].ms < ev.ms - LIVE_SPAN_MS) pts.shift();
  live.last = ev;
  renderLiveRead();
  if (!live.drawPending) {
    live.drawPending = true;
    requestAnimationFrame(() => { live.drawPending = false; drawLive(); });
  }
}

function drawLive() {
  const box = $('#livebox'), cv = $('#livechart');
  const w = box.clientWidth, h = box.clientHeight;
  if (!w || !h) return;  // tab hidden
  const dpr = window.devicePixelRatio || 1;
  cv.width = Math.round(w * dpr);
  cv.height = Math.round(h * dpr);
  const ctx = cv.getContext('2d');
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, w, h);
  ctx.font = '12px system-ui, sans-serif';
  const pts = live.pts;
  if (!pts.length) {
    ctx.fillStyle = css('--muted');
    ctx.fillText(T('Pritisni Začni.'), 16, 28);
    return;
  }
  const logY = $('#live_log').checked;
  const now = pts[pts.length - 1].ms;
  const vals = pts.map((p) => p.i - live.zero);
  const L = 58, R = 14, TP = 12, B = 30;
  let y0, y1, unit = 1;
  if (logY) {
    const pos = vals.filter((v) => v > 0);
    const lo = pos.length ? Math.min(...pos) : 0.01, hi = pos.length ? Math.max(...pos) : 1;
    y0 = Math.floor(Math.log10(Math.max(lo, 1e-3)));
    y1 = Math.max(y0 + 1, Math.ceil(Math.log10(Math.max(hi, 1e-3))));
  } else {
    const mx = Math.max(...vals), mn = Math.min(...vals);
    unit = Math.max(Math.abs(mx), Math.abs(mn)) >= 1000 ? 1000 : 1;
    y0 = Math.min(0, mn) / unit;
    y1 = (mx > 0 ? mx * 1.1 : 1) / unit;
    if (y1 - y0 < 1e-3) y1 = y0 + 1e-3;
  }
  const X = (ms) => L + (1 - (now - ms) / LIVE_SPAN_MS) * (w - L - R);
  const yv = (v) => (logY ? Math.log10(Math.max(v, 10 ** y0)) : v / unit);
  const Y = (v) => TP + (1 - (yv(v) - y0) / (y1 - y0)) * (h - TP - B);

  ctx.strokeStyle = css('--grid');
  ctx.fillStyle = css('--muted');
  ctx.lineWidth = 1;
  ctx.textAlign = 'right';
  ctx.textBaseline = 'middle';
  const yt = logY ? Array.from({ length: y1 - y0 + 1 }, (_, k) => y0 + k) : niceTicks(y0, y1, 5);
  for (const t of yt) {
    const y = Math.round(TP + (1 - (t - y0) / (y1 - y0)) * (h - TP - B)) + 0.5;
    ctx.beginPath(); ctx.moveTo(L, y); ctx.lineTo(w - R, y); ctx.stroke();
    const dec = (k) => (k >= 3 ? `${10 ** (k - 3)} µA` : k >= 0 ? `${10 ** k} nA` : `${10 ** (k + 3)} pA`);
    ctx.fillText(logY ? dec(t) : fmt(t, Math.abs(t) < 10 && t % 1 ? 1 : 0), L - 6, y);
  }
  ctx.textAlign = 'center';
  ctx.textBaseline = 'top';
  for (let s = -30; s <= 0; s += 5) {
    const x = Math.round(X(now + s * 1000)) + 0.5;
    ctx.beginPath(); ctx.moveTo(x, TP); ctx.lineTo(x, h - B); ctx.stroke();
    ctx.fillText(String(s), x, h - B + 5);
  }
  ctx.textAlign = 'right';
  ctx.fillText('s', w - R, h - 13);
  ctx.save();
  ctx.translate(13, TP + (h - TP - B) / 2);
  ctx.rotate(-Math.PI / 2);
  ctx.textAlign = 'center';
  ctx.fillText(T(logY ? 'fototok' : unit === 1000 ? 'fototok (µA)' : 'fototok (nA)'), 0, 0);
  ctx.restore();

  ctx.save();
  ctx.beginPath(); ctx.rect(L, TP, w - L - R, h - TP - B); ctx.clip();
  ctx.strokeStyle = css('--mk');
  for (const p of pts) {
    if (!p.flash) continue;
    const x = Math.round(X(p.ms)) + 0.5;
    ctx.beginPath(); ctx.moveTo(x, TP); ctx.lineTo(x, h - B); ctx.stroke();
  }
  ctx.strokeStyle = css('--lo');
  ctx.lineWidth = 2;
  ctx.lineJoin = 'round';
  ctx.beginPath();
  pts.forEach((p, k) => (k ? ctx.lineTo(X(p.ms), Y(vals[k])) : ctx.moveTo(X(p.ms), Y(vals[k]))));
  ctx.stroke();
  ctx.fillStyle = css('--hi');
  pts.forEach((p, k) => { if (p.sat) ctx.fillRect(X(p.ms) - 3, Y(vals[k]) - 3, 6, 6); });
  ctx.restore();
}

$('#live_go').addEventListener('click', async () => {
  if (live.on) {
    await liveCmd({ stop: true });
    return;
  }
  live.pts = [];
  if (await liveCmd()) {
    live.mine = true;
    clearInterval(live.keep);
    live.keep = setInterval(() => liveCmd(), LIVE_KEEP_MS);
  }
});
$('#live_wled').addEventListener('change', () => live.on && liveCmd());
$('#live_gain').addEventListener('change', () => live.on && liveCmd());
$('#live_flash').addEventListener('click', () => liveCmd({ flash: true }));
$('#live_zero').addEventListener('click', () => {
  if (live.last) live.zero = live.last.i_na;
  live.ref = NaN;
  renderLiveRead();
  drawLive();
});
$('#live_ref').addEventListener('click', () => {
  if (live.last) live.ref = liveValue(live.last);
  renderLiveRead();
});
$('#live_log').addEventListener('change', drawLive);
new ResizeObserver(() => drawLive()).observe($('#livebox'));
// closing the page turns the white LED off at once instead of after the timeout
window.addEventListener('pagehide', () => {
  if (live.on && live.mine) navigator.sendBeacon('/api/cmd', new Blob([JSON.stringify({ cmd: 'live', stop: true })], { type: 'application/json' }));
});

// ---------------------------------------------------------------- mask under test and profiles
// The current mask goes with every new measurement (ESP32 /api/mask); a stored measurement gets corrected with
// /api/editmask. Both forms are built from MASK_FIELDS with the prefixes "m" and "e".
const MASK_FIELDS = [
  ['prof', 'Profil', 'select'],
  ['maker', 'Proizvajalec', 'text'],
  ['model', 'Model', 'text'],
  ['art', 'Številka artikla', 'text'],
  ['sn', 'Serijska številka', 'text'],
  ['owner', 'Stranka (lastnik)', 'text'],
  ['din_light', 'Svetlo stanje (DIN, znano)', 'number', '0.1', 1, 6],
  ['shade_set', 'Nastavljena stopnja (DIN)', 'number', '0.5', 1, 16],
  ['ts_max_us', 'Meja t_s (µs)', 'number', '1', 0, 100000],
  ['note', 'Opomba', 'text', null, null, null, 'wide'],
];
let profiles = [];
const profKey = (p) => `${String((p && p.maker) || '').toLowerCase()}|${String((p && p.model) || '').toLowerCase()}`;
const profileOf = (m) => profiles.find((q) => profKey(q) === profKey(m));
const rng = (a) => (a && a.length === 2 ? `${fmtShade(a[0])}–${fmtShade(a[1])}` : '');

function buildMaskForm(box) {
  const px = box.dataset.prefix;
  box.innerHTML = MASK_FIELDS.map(([k, lab, type, step, min, max, cls]) => (type === 'select'
    ? `<label class="wide">${lab}<select id="${px}_${k}"></select></label>`
    : `<label${cls ? ` class="${cls}"` : ''}>${lab}<input id="${px}_${k}" type="${type}"${step ? ` step="${step}"` : ''}${min != null ? ` min="${min}"` : ''}${max != null ? ` max="${max}"` : ''} autocomplete="off"></label>`)).join('') +
    `<p class="note wide" id="${px}_hint"></p>`;
}

function fillProfiles(px) {
  const sel = $(`#${px}_prof`);
  const list = [...profiles].sort((a, b) => maskName(a).localeCompare(maskName(b), 'sl'));
  const keep = sel.value;
  sel.innerHTML = `<option value="">${T('– brez profila –')}</option>` +
    list.map((p) => `<option value="${escapeHtml(profKey(p))}">${escapeHtml(maskName(p))}${p.art ? ' · ' + escapeHtml(p.art) : ''}</option>`).join('');
  sel.value = keep;
}

function readMask(px) {
  const m = {};
  for (const [k, , type] of MASK_FIELDS) {
    if (type === 'select') continue;
    const v = $(`#${px}_${k}`).value.trim();
    if (v) m[k] = type === 'number' ? Number(v.replace(',', '.')) : v;
  }
  return m;
}

function fillMask(px, m) {
  m = m || {};
  for (const [k, , type] of MASK_FIELDS) if (type !== 'select') $(`#${px}_${k}`).value = m[k] ?? '';
  const p = profileOf(m);
  $(`#${px}_prof`).value = p ? profKey(p) : '';
  maskHint(px);
}

function maskHint(px) {
  const m = readMask(px);
  const p = profileOf(m);
  const parts = [];
  if (p) {
    if (p.manual) parts.push(`${T('ročno')} ${rng(p.manual)}`);
    if (p.auto) parts.push(`${T('samodejno')} ${rng(p.auto)}`);
    if (p.delay_s) parts.push(`${T('odpiranje ')}${fmt(p.delay_s[0], 2)}–${fmt(p.delay_s[1], 1)} s`);
    if (p.ts55_us) parts.push(`${T('t_s pri 55 °C')} ${p.ts55_us} µs`);
    if (p.en379) parts.push(`EN 379 ${p.en379}`);
    if (p.iso16321) parts.push(`ISO 16321 ${p.iso16321}`);
    if (p.note) parts.push(p.note);
  }
  let warn = '';
  if (m.shade_set) {
    if (p && p.auto) warn += T('Za oceno stopnje na maski izklopi ShadeTronic (ročni način). ');
    if (p && p.manual && (m.shade_set < p.manual[0] || m.shade_set > p.manual[1]))
      warn += L(`Stopnja ${fmtShade(m.shade_set)} je zunaj ročnega območja ${rng(p.manual)}. `,
        `Shade ${fmtShade(m.shade_set)} is outside the manual range ${rng(p.manual)}. `);
    if (!m.din_light) warn += T('Brez znanega svetlega stanja se stopnja oceni iz kalibracije. ');
  }
  const el = $(`#${px}_hint`);
  el.textContent = warn + parts.join(' · ');
  el.classList.toggle('err', !!warn);
}

function applyProfile(px) {
  const p = profiles.find((q) => profKey(q) === $(`#${px}_prof`).value);
  if (!p) return;
  for (const k of ['maker', 'model', 'art', 'din_light', 'ts_max_us']) $(`#${px}_${k}`).value = p[k] ?? '';
}

function renderMaskSum() {
  const m = readMask('m');
  const bits = [maskName(m) || T('ni vpisana')];
  if (m.sn) bits.push('SN ' + m.sn);
  if (m.owner) bits.push(m.owner);
  if (m.shade_set) bits.push(T('nastavljena DIN') + ' ' + fmtShade(m.shade_set));
  $('#masksum').textContent = bits.join(' · ');
}

let maskTimer = null;
async function saveMask() {
  try {
    const r = await postJson('/api/mask', readMask('m'));
    $('#m_state').textContent = T(r.ok ? 'Shranjeno, velja za naslednje meritve.' : 'Shranjevanje ni uspelo.');
  } catch { $('#m_state').textContent = T('Shranjevanje ni uspelo.'); }
}

async function loadMask() {
  let d;
  try { d = await (await fetch('/api/mask')).json(); } catch { return; }
  profiles = d.profiles || [];
  fillProfiles('m');
  fillProfiles('e');
  fillMask('m', d.cur || {});
  renderMaskSum();
  if (!maskName(d.cur || {})) $('#maskbox').open = true;
}

async function profilesChanged(r, msg) {
  if (!r.ok) { $('#m_state').textContent = T('Profila ni mogoče shraniti.'); return; }
  const m = readMask('m');
  profiles = await r.json();
  fillProfiles('m');
  fillProfiles('e');
  fillMask('m', m);
  $('#m_state').textContent = msg;
}

buildMaskForm($('#maskform'));
buildMaskForm($('#editform'));
$('#maskform').addEventListener('input', (ev) => {
  if (ev.target.id === 'm_prof') applyProfile('m');
  else if (ev.target.id === 'm_maker' || ev.target.id === 'm_model') $('#m_prof').value = profileOf(readMask('m')) ? profKey(readMask('m')) : '';
  maskHint('m');
  renderMaskSum();
  $('#m_state').textContent = '';
  clearTimeout(maskTimer);
  maskTimer = setTimeout(saveMask, 600);
});
$('#m_saveprof').addEventListener('click', async () => {
  const m = readMask('m');
  if (!m.model) { $('#m_state').textContent = T('Za profil vpiši vsaj model.'); return; }
  const old = profileOf(m) || {};
  const profile = { ...old, maker: m.maker || '', model: m.model, art: m.art, din_light: m.din_light, ts_max_us: m.ts_max_us };
  profilesChanged(await postJson('/api/profiles', { op: 'save', profile }), L(`Profil ${maskName(m)} shranjen.`, `Profile ${maskName(m)} saved.`));
});
$('#m_delprof').addEventListener('click', async () => {
  const p = profileOf(readMask('m'));
  if (!p) { $('#m_state').textContent = T('Ta maska nima profila.'); return; }
  if (!confirm(L(`Izbrišem profil ${maskName(p)}?`, `Delete profile ${maskName(p)}?`))) return;
  profilesChanged(await postJson('/api/profiles', { op: 'delete', maker: p.maker, model: p.model }), T('Profil izbrisan.'));
});

// correcting the mask data of the measurement shown
function editOpen(m) {
  fillMask('e', (m.meta && m.meta.mask) || {});
  $('#e_state').textContent = '';
  editFor = m.id;
}
$('#editmask').addEventListener('click', () => {
  const box = $('#editbox');
  box.hidden = !box.hidden;
  if (!box.hidden) {
    box.open = true;
    if (cur) editOpen(cur);
  }
});
$('#editform').addEventListener('input', (ev) => {
  if (ev.target.id === 'e_prof') applyProfile('e');
  maskHint('e');
});
$('#e_save').addEventListener('click', async () => {
  if (!cur || !cur.id) return;
  let r;
  try { r = await postJson('/api/editmask?id=' + cur.id, readMask('e')); } catch { r = { ok: false, status: 0 }; }
  $('#e_state').textContent = T(r.status === 409 ? 'Meritev poteka, poskusi pozneje.' : r.ok ? 'Shranjujem …' : 'Popravek ni uspel.');
});

$('#passshow').addEventListener('change', (ev) => { $('#pass').type = ev.target.checked ? 'text' : 'password'; });

// ---------------------------------------------------------------- help: "?" with a tip on hover / tap
const HELP = {
  ts: 'Preklopni čas po EN 379: t_s = ∫ τ(t)/τ₁ dt od vklopa sprožilne svetlobe (tukaj IR) do trenutka, ko prepustnost pade na 3-kratnik temnega stanja; τ₁ je svetlo stanje. To je čas, v katerem bi skozi povsem odprt filter prišlo enako svetlobe kot med celim prehodom. Proizvajalci ga navajajo pri 23 °C in pogosto pri 55 °C.',
  ts_max: 'Meja preklopnega časa: iz profila maske (podatek proizvajalca pri 23 °C), sicer iz nastavitve »Meja t_s« na zaslonu. t_s pod mejo = ustreza.',
  t3x: 'Zgornja meja integrala za t_s: čas od vklopa IR, ko prepustnost pade na 3 × temno stanje (temno stanje = povprečje zadnje četrtine zajema).',
  t_start: 'Začetek zatemnitve: prepustnost pade pod 90 % svetlega stanja. Vsebuje zakasnitev zaznave v senzorjih maske in odziv LCD.',
  t10: 'Čas od vklopa IR, ko prepustnost pade na 10 % svetlega stanja.',
  din_l: 'Svetlo stanje (odprta maska) v stopnjah DIN: N = 1 + 7/3 · log10(1/τ). »vpisano« = iz profila maske, »kalibracija« = glede na meritev brez maske.',
  din_d: 'Temno stanje = svetlo stanje + izmerjeni ΔDIN. Merjeno v zadnji četrtini zajema, ko se maska ustali. »> N« pomeni, da je temno stanje pod ~10 enotami ADC, torej temnejše od merilnega območja te meritve; takrat stopnja ni ocenjena.',
  ddin: 'Razlika med svetlim in temnim stanjem: ΔDIN = 7/3 · log10(τ₁/τ₂). Ni odvisna od razdalje med LED in senzorjem.',
  shade_set: 'Stopnja, nastavljena na maski med preizkusom. Ustreza, če je izmerjeno temno stanje v pasu ±0,5 DIN (meje prepustnosti po EN 169 / EN 379). Samodejna stopnja (ShadeTronic) mora biti izklopljena.',
  din_light: 'Znano svetlo stanje maske (podatek proizvajalca, npr. 2,0 za CLT, 2,5, 3, 4). Vsaka meritev se umeri sama: temno = svetlo + ΔDIN. Prazno = absolutni DIN iz kalibracije.',
  prof: 'Profil izpolni proizvajalca, model, številko artikla, svetlo stanje in mejo t_s; pokaže še ročno in samodejno območje. Podatki o maski se shranijo k vsaki meritvi in jih lahko kasneje popraviš.',
  reps: 'Meritev se ponovi; z ETS je proženje vsakič zamaknjeno za 4 µs / ponovitve, kar izboljša časovno ločljivost (ADC vzorči na 2 µs). Rezultat je povprečje ± standardni odklon.',
  ir: 'Tok IR LED med bliskom in utripanje. Utripanje posnema utripanje obloka; trajen blisk strojna zaščita prekine po ~15–20 ms.',
  ir_ma: 'Tok IR LED med bliskom (0–300 mA). Dve TSAL6100 zaporedno; trajno prenesejo 100 mA, v bliskih več.',
  mod_hz: 'Frekvenca utripanja IR (posnema utripanje obloka). 0 = trajno, a strojna zaščita trajen blisk prekine po ~15–20 ms.',
  mod_duty: 'Delež časa, ko IR sveti pri utripanju.',
  ets: 'ETS (equivalent time sampling): pri ponovitvah se proženje zamakne za 4 µs / ponovitve, da se vzorci prepletejo.',
  range: 'Obseg transimpedančnega ojačevalnika: 27 kΩ za šibko, 2,7 kΩ za močno svetlobo. Samodejno izbere glede na svetlo stanje; pri temnem stanju lahko preklopi na 27 kΩ.',
  gain: 'Obseg transimpedančnega ojačevalnika: 27 kΩ za šibko, 2,7 kΩ za močno svetlobo; samodejno izbere po svetlem stanju.',
  cap_ms: 'Dolžina zajema zatemnitve (do 120 ms). Temno stanje je povprečje zadnje četrtine.',
  rf_sw_ms: 'Če se zajem začne v obsegu 2,7 kΩ, po tem času preklopi na 27 kΩ za boljšo ločljivost temnega stanja.',
  settle_ms: 'Hipni vklop bele LED lahko sproži masko, če njeni senzorji vidijo LED. Pred meritvijo svetlega stanja tester počaka, da se maska odpre: nastavi malo več od zakasnitve maske. Ko cevka tesni na zunanji leči, je lahko krajše.',
  hold_ms: 'Odpiranje: toliko časa IR drži masko temno, preden ga tester izklopi in meri odpiranje.',
  open_ms: 'Odpiranje: dolžina zajema po izklopu IR. Mora biti daljša od zakasnitve, nastavljene na maski.',
  btn: 'Katero meritev sproži tipka START na ohišju.',
  leds_off: 'Za preizkus, ali statusni LED (RGB na ESP32, utripanje na Picu) vplivata na meritev: ugasneta pri vseh meritvah, merjenju svetlobe, kalibraciji in v živem pogledu. Nastavitev se shrani k vsaki meritvi; meritve z ugasnjenimi LED imajo v povzetku in izvozu vrstico »LED na modulih: ugasnjene«.',
  open: 'Odpiranje (temno → svetlo), merjeno od izklopa IR: začetek (3 × temno stanje), 50 % in 90 % svetlega stanja. Odvisno od zakasnitve, nastavljene na maski.',
  threshold: 'Prag občutljivosti: najmanjši tok IR, pri katerem maska še zatemni (prepustnost pod 30 %). Iskanje z razpolavljanjem.',
  darken: 'Zatemnitev (svetlo → temno): preklopni čas t_s po EN 379, časi do 90 % in 10 %, temno stanje in ΔDIN.',
  cycle: 'Zatemnitev in odpiranje v vsaki ponovitvi: IR vklop (zatemnitev kot pri meritvi Zatemnitev), IR drži masko temno do »Zatemnjeno pred izklopom«, IR izklop (odpiranje), nato naslednja ponovitev, ko se maska odpre. Tabela Ponovitve pokaže vse ponovitve in označi tiste, ki odstopajo. Trajni IR tu utripa s 1 kHz. Držanje traja najmanj okoli 1 s, ker Pico med tem obdela zajem zatemnitve; dejanski čas je v povzetku.',
  ir_add: 'IR svetloba, ki mimo maske pride do senzorja, v % svetlega stanja. Tester jo izmeri v vsaki ponovitvi (IR utripa, maska ostane temna: razlika med fazama z IR in brez) in jo odšteje, ko IR sveti; temno stanje je iz faz brez IR. Pri trajnem IR primerja temno stanje pred strojnim izklopom IR in po njem. Manjša je boljša: ostanek, ki ga ni mogoče odšteti, je majhen sij IR LED tudi v fazah brez IR.',
  outliers: 'Ponovitve, ki odstopajo od ostalih: vrednost je od mediane oddaljena več kot 4 robustne standardne odklone in vsaj 10 % (temno stanje: 0,35 DIN). Ali maska ni zatemnila, se je med držanjem odprla ali se ni odprla v času zajema.',
  ntc: 'Temperatura kasete (NTC ob maski). Preklopni čas je odvisen od temperature; podatki proizvajalcev so pri 23 °C in 55 °C.',
  i_l: 'Fototok BPW21 v svetlem stanju (skozi odprto masko).',
  cal: 'Kalibracija izmeri belo LED brez maske (τ = 1) za absolutni DIN. Velja samo, če sta cevka in nos enako narazen kot z masko (postopek v Navodilih); z vpisanim svetlim stanjem v profilu je ne potrebuješ.',
  boot: 'Zadnji zagoni ESP32: vzrok (vklop/RST, padec napetosti, sesutje, watchdog …) in ali je zagon prišel do 10 s normalnega delovanja (✓). ✗ pove, pri katerem koraku se je ustavil: obesil, sesul ali je bil prej izklopljen. Zagon, pri katerem čip sploh ne zažene kode (RGB LED ostane temna), se ne zapiše.',
  live: 'Fototok 20-krat na sekundo. Ničla odšteje trenutno vrednost (pokrij senzor), Referenca jo vzame za 100 % in pokaže τ in DIN, IR blisk sproži masko.',
  od: 'DIN = stopnja zaščite, OD = optična gostota log10(1/τ). ΔDIN = 7/3 · ΔOD.',
  xzoom: 'Prehod: okolica preklopa (do 3 × t3x). Celoten zajem: vseh 120 ms, kjer se vidi ustaljeno temno stanje.',
  report: 'Zapisnik maske: zadnja zatemnitev, odpiranje in prag iste maske (ista serijska številka, brez nje isti model) z oceno, na eni strani A4.',
  verdict: 'Skupna ocena upošteva t_s (meja iz profila maske pri 23 °C, sicer meja z zaslona) in temno stanje (nastavljena stopnja ± 0,5 DIN). Kar nima zahteve, ni ocenjeno. Svetlo stanje (kalibracija proti profilu) in zakasnitev odpiranja (proti območju v profilu) sta informativna. * pri DIN pomeni vpisano svetlo stanje (profil), ne kalibracijo.',
};
const HELP_EN = {
  ts: 'Switching time per EN 379: t_s = ∫ τ(t)/τ₁ dt from the moment the triggering light comes on (here IR) until the transmittance falls to 3 times the dark state; τ₁ is the light state. It is the time in which a fully open filter would pass the same light as the whole transition. Manufacturers state it at 23 °C and often at 55 °C.',
  ts_max: 'Switching-time limit: from the helmet profile (manufacturer data at 23 °C), otherwise from the "t_s limit" setting on the display. t_s below the limit = pass.',
  t3x: 'Upper limit of the t_s integral: the time from IR on when the transmittance falls to 3 × the dark state (dark state = mean of the last quarter of the capture).',
  t_start: 'Darkening starts: transmittance falls below 90 % of the light state. Includes the detection delay of the helmet sensors and the LCD response.',
  t10: 'Time from IR on until the transmittance falls to 10 % of the light state.',
  din_l: 'Light state (open helmet) as a shade number: N = 1 + 7/3 · log10(1/τ). "entered" = from the helmet profile, "calibration" = against a measurement without the helmet.',
  din_d: 'Dark state = light state + the measured ΔDIN. Measured in the last quarter of the capture, when the helmet has settled. "> N" means the dark state is below ~10 ADC counts, darker than the measuring range of this test; the shade is not judged then.',
  ddin: 'Difference between light and dark state: ΔDIN = 7/3 · log10(τ₁/τ₂). Does not depend on the distance between LED and sensor.',
  shade_set: 'Shade set on the helmet during the test. Passes when the measured dark state is within ±0.5 (transmittance limits of EN 169 / EN 379). Automatic shade (ShadeTronic) must be off.',
  din_light: 'Known light state of the helmet (manufacturer data, e.g. 2.0 for CLT, 2.5, 3, 4). Every measurement calibrates itself: dark = light + ΔDIN. Empty = absolute shade from the calibration.',
  prof: 'A profile fills in manufacturer, model, article number, light state and t_s limit and shows the manual and automatic range. The helmet data is stored with every measurement and can be corrected later.',
  reps: 'The test is repeated; with ETS the trigger is shifted by 4 µs / repetitions each time, which improves the time resolution (the ADC samples every 2 µs). The result is mean ± standard deviation.',
  ir: 'IR LED current during the flash and modulation. Modulation imitates the flicker of an arc; a steady flash is cut by hardware after ~15–20 ms.',
  ir_ma: 'IR LED current during the flash (0–300 mA). Two TSAL6100 in series; 100 mA continuous, more in flashes.',
  mod_hz: 'IR modulation frequency (imitates the arc flicker). 0 = steady, but hardware cuts a steady flash after ~15–20 ms.',
  mod_duty: 'Share of the time the IR is on when modulated.',
  ets: 'ETS (equivalent time sampling): repetitions shift the trigger by 4 µs / repetitions so the samples interleave.',
  range: 'Transimpedance amplifier range: 27 kΩ for weak, 2.7 kΩ for strong light. Picked automatically from the light state; may switch to 27 kΩ for the dark state.',
  gain: 'Transimpedance amplifier range: 27 kΩ for weak, 2.7 kΩ for strong light; automatic picks it from the light state.',
  cap_ms: 'Darkening capture length (up to 120 ms). The dark state is the mean of its last quarter.',
  rf_sw_ms: 'If the capture starts in the 2.7 kΩ range, switch to 27 kΩ after this time for a better resolution of the dark state.',
  settle_ms: 'Switching the white LED on abruptly can trigger the helmet when its sensors see the LED. Before measuring the light state the tester waits for it to open: set a bit more than the helmet delay. With the tube sealed on the outer lens it can be shorter.',
  hold_ms: 'Opening: the IR keeps the helmet dark this long before the tester switches it off and measures the opening.',
  open_ms: 'Opening: capture length after IR off. Must be longer than the delay set on the helmet.',
  btn: 'Which test the START button on the enclosure runs.',
  leds_off: 'A test whether the status LEDs (RGB on the ESP32, the Pico blink) affect the reading: they go dark in every test, light measurement, calibration and the live view. The setting is stored with every measurement; tests with the LEDs off have a "Module LEDs: off" row in the summary and the exports.',
  open: 'Opening (dark → light), from IR off: start (3 × dark state), 50 % and 90 % of the light state. Depends on the delay set on the helmet.',
  threshold: 'Sensitivity threshold: the lowest IR current at which the helmet still darkens (transmittance below 30 %). Found by bisection.',
  darken: 'Darkening (light → dark): switching time t_s per EN 379, times to 90 % and 10 %, dark state and ΔDIN.',
  cycle: 'Darkening and opening in every repetition: IR on (darkening as in the Darkening test), the IR holds the helmet dark until "Dark before IR off", IR off (opening), then the next repetition once the helmet is open. The Repetitions table lists every repetition and marks those that stand out. Steady IR flickers at 1 kHz here. The hold lasts at least about 1 s because the Pico processes the darkening capture meanwhile; the summary shows the actual time.',
  ir_add: 'IR light that gets past the helmet to the sensor, in % of the light state. The tester measures it in every repetition (the IR flickers, the helmet stays dark: the difference between the phases with and without IR) and takes it off while the IR is on; the dark state comes from the phases without IR. With steady IR it compares the dark state before and after the hardware cuts the IR. Smaller is better: what cannot be taken off is a faint glow of the IR LEDs in the phases without IR.',
  outliers: 'Repetitions that differ from the others: a value more than 4 robust standard deviations and at least 10 % from the median (dark state: 0.35 shade). Or the helmet did not darken, opened while held dark, or did not open within the capture.',
  ntc: 'Cassette temperature (NTC next to the helmet). The switching time depends on temperature; manufacturer data is at 23 °C and 55 °C.',
  i_l: 'BPW21 photocurrent in the light state (through the open helmet).',
  cal: 'Calibration measures the white LED without a helmet (τ = 1) for an absolute shade. Valid only when the tube and the nose are as far apart as with the helmet (procedure in Instructions); not needed with a known light state in the profile.',
  boot: 'Last ESP32 starts: the cause (power-on/RST, brownout, crash, watchdog …) and whether the start reached 10 s of normal running (✓). ✗ tells at which step it stopped: hung, crashed or was switched off before. A start where the chip never runs the code (RGB LED stays dark) leaves no entry.',
  live: 'Photocurrent 20 times a second. Zero subtracts the present value (cover the sensor), Reference takes it as 100 % and shows τ and shade, IR flash triggers the helmet.',
  od: 'DIN = shade number, OD = optical density log10(1/τ). ΔDIN = 7/3 · ΔOD.',
  xzoom: 'Transition: around the switching (up to 3 × t3x). Full capture: all 120 ms, showing the settled dark state.',
  report: 'Helmet report: the latest darkening, opening and threshold test of the same helmet (same serial number, without one the same model) with the verdict, on one A4 page.',
  verdict: 'The overall verdict covers t_s (limit from the helmet profile at 23 °C, otherwise the limit set on the display) and the dark state (shade set ± 0.5). What has no requirement is not judged. The light state (calibration against the profile) and the opening delay (against the range in the profile) are for information. * at DIN means the light state was entered (profile), not calibrated.',
};
const helpText = (key) => (lang === 'en' ? HELP_EN[key] : HELP[key]) || '';
const ROW_HELP = {
  'Preklopni čas t_s (EN 379)': 'ts', 'Meja t_s': 'ts_max', 'Čas do 3× temnega stanja': 't3x', 'Začetek zatemnitve (−10 %)': 't_start',
  'Do 10 % svetlobe': 't10', 'Svetlo stanje': 'din_l', 'Temno stanje': 'din_d', 'Sprememba stopnje': 'ddin',
  'Nastavljena stopnja': 'shade_set', 'Ponovitve': 'reps', 'Tok IR / utripanje': 'ir', 'Obseg TIA': 'range',
  'Začetek odpiranja': 'open', 'Do 50 % svetlobe': 'open', 'Do 90 % svetlobe': 'open', 'Temno stanje (ΔDIN)': 'ddin',
  'Zatemnjeno pred izklopom': 'hold_ms', 'Prag občutljivosti': 'threshold', 'Temperatura kasete': 'ntc', 'Fototok svetlo': 'i_l',
  'Odstopanja': 'outliers', 'Svetloba IR na senzorju (odšteta)': 'ir_add',
};
// i18nApply() also relabels the icons already on the page
const helpIcon = (key) => (HELP[key] ? `<span class="help" data-help="${key}" tabindex="0" role="button" aria-label="${T('Pomoč')}">?</span>` : '');

// next to a form control (inside its label text), a legend or heading (at the end) or a button (after it)
function addHelp(sel, key) {
  const el = typeof sel === 'string' ? $(sel) : sel;
  if (!el) return;
  if (el.matches('input, select')) {
    const lab = el.closest('label');
    const t = lab && [...lab.childNodes].find((n) => n.nodeType === 3 && n.textContent.trim());
    if (!t) return;
    const s = document.createElement('span');
    s.textContent = t.textContent.trimEnd();
    t.replaceWith(s);
    s.insertAdjacentHTML('beforeend', helpIcon(key));
  } else if (el.matches('button, .seg')) {
    el.insertAdjacentHTML('afterend', helpIcon(key));
  } else {
    el.insertAdjacentHTML('beforeend', helpIcon(key));
  }
}
for (const k of ['ir_ma', 'mod_hz', 'mod_duty', 'reps', 'ets', 'cap_ms', 'rf_sw_ms', 'settle_ms', 'gain', 'hold_ms', 'open_ms', 'btn', 'leds_off']) addHelp('#' + k, k);
for (const px of ['m', 'e']) for (const k of ['prof', 'din_light', 'shade_set', 'ts_max_us']) addHelp(`#${px}_${k}`, k === 'ts_max_us' ? 'ts_max' : k);
addHelp('[data-cmd="darken"]', 'darken');
addHelp('[data-cmd="open"]', 'open');
addHelp('[data-cmd="cycle"]', 'cycle');
addHelp('[data-cmd="threshold"]', 'threshold');
addHelp('#yaxis', 'od');
addHelp('#xzoom', 'xzoom');
addHelp('#report', 'report');
for (const lg of $$('legend')) {
  if (lg.textContent.startsWith('Svetloba')) addHelp(lg, 'cal');
  else if (lg.textContent.startsWith('Senzor')) addHelp(lg, 'live');
  else if (lg.textContent.startsWith('Naprava')) addHelp(lg, 'boot');
}

// the tip: hover and keyboard focus on desktop, tap on touch screens
const tip = $('#helptip');
let tipFor = null;
function showTip(el) {
  tipFor = el;
  tip.textContent = helpText(el.dataset.help);
  tip.hidden = false;
  const r = el.getBoundingClientRect(), tw = tip.offsetWidth, th = tip.offsetHeight;
  const left = Math.max(8, Math.min(r.left - 10, window.innerWidth - tw - 8));
  const top = r.bottom + 6 + th > window.innerHeight - 8 ? r.top - th - 6 : r.bottom + 6;
  tip.style.left = left + 'px';
  tip.style.top = Math.max(8, top) + 'px';
}
function hideTip() { tip.hidden = true; tipFor = null; }
document.addEventListener('mouseover', (ev) => { const h = ev.target.closest('.help'); if (h) showTip(h); });
document.addEventListener('mouseout', (ev) => { if (ev.target.closest('.help') && !ev.relatedTarget?.closest?.('.help')) hideTip(); });
document.addEventListener('focusin', (ev) => { const h = ev.target.closest('.help'); if (h) showTip(h); });
document.addEventListener('focusout', (ev) => { if (ev.target.closest('.help')) hideTip(); });
document.addEventListener('click', (ev) => {
  const h = ev.target.closest('.help');
  if (h) {
    ev.preventDefault();  // inside a label: do not toggle its control
    if (tipFor === h && !tip.hidden) hideTip(); else showTip(h);
  } else if (!tip.hidden) hideTip();
}, true);
document.addEventListener('keydown', (ev) => { if (ev.key === 'Escape') hideTip(); });
window.addEventListener('scroll', hideTip, { passive: true });

// ---------------------------------------------------------------- wizard: one helmet from start to report
// Steps: maker, model, helmet data (serial number, customer, note), shade, preparation, test, result.
// Before the test the data go to /api/mask (the same as the Helmet box), so the measurement carries them.
const WIZ_STEPS = [['Proizvajalec', 'Manufacturer'], ['Model', 'Model'], ['Maska', 'Helmet'], ['Stopnja', 'Shade'],
  ['Priprava', 'Preparation'], ['Test', 'Test'], ['Rezultat', 'Result']];
const WIZ_CHECKS = [
  ['Maska ima sobno temperaturo (meja t_s velja pri 23 °C).', 'The helmet is at room temperature (the t_s limit applies at 23 °C).'],
  ['Na maski: način varjenja (ne brušenje), samodejna stopnja izklopljena, ročno nastavljena stopnja {s}.',
    'On the helmet: welding mode (not grinding), automatic shade off, manual shade set to {s}.'],
  ['Maska je na glavi, pena nosu se rahlo dotika notranje leče.', 'The helmet is on the head, the nose foam lightly touches the inner lens.'],
  ['Stojalo je potisnjeno k maski, pena cevke se dotika zunanje leče.', 'The stand is pushed to the helmet, the tube foam touches the outer lens.'],
];
const wiz = {
  step: 0, maker: '', otherMaker: false, model: '', otherModel: false, prof: null, din_light: '', ts_max_us: '',
  sn: '', owner: '', note: '', shade: null, checks: [], test: 'cycle', thr: false,
  running: false, queue: [], ids: [], err: '', progress: '', list: null,
};

function wizReset(keepModel = false) {
  Object.assign(wiz, { sn: '', note: '', checks: [], running: false, queue: [], ids: [], err: '', progress: '' });
  if (!keepModel) Object.assign(wiz, { maker: '', otherMaker: false, model: '', otherModel: false, prof: null, din_light: '', ts_max_us: '', owner: '', shade: null });
  wiz.step = keepModel ? 2 : 0;
}

const wizMakers = () => {
  const seen = new Map();
  for (const p of profiles) if (p.maker && !seen.has(p.maker.toLowerCase())) seen.set(p.maker.toLowerCase(), p.maker);
  return [...seen.values()].sort((a, b) => a.localeCompare(b, 'sl'));
};
const wizModels = () => profiles.filter((p) => String(p.maker || '').toLowerCase() === wiz.maker.toLowerCase())
  .sort((a, b) => String(a.model).localeCompare(String(b.model), 'sl'));
function wizShades() {
  const r = wiz.prof && wiz.prof.manual;
  const lo = r ? Math.ceil(r[0]) : 5, hi = r ? Math.floor(r[1]) : 14;
  const out = [];
  for (let s = lo; s <= hi; s++) out.push(s);
  return out;
}

// the data as the Helmet box keeps them
function wizMask() {
  const m = { maker: wiz.maker, model: wiz.model };
  const p = wiz.prof;
  if (p) {
    if (p.art) m.art = p.art;
    if (fin(p.din_light)) m.din_light = p.din_light;
    if (fin(p.ts_max_us)) m.ts_max_us = p.ts_max_us;
  } else {
    const dl = Number(String(wiz.din_light).replace(',', '.')), ts = Number(String(wiz.ts_max_us).replace(',', '.'));
    if (wiz.din_light !== '' && fin(dl)) m.din_light = dl;
    if (wiz.ts_max_us !== '' && fin(ts)) m.ts_max_us = ts;
  }
  if (wiz.sn.trim()) m.sn = wiz.sn.trim();
  if (wiz.owner.trim()) m.owner = wiz.owner.trim();
  if (wiz.note.trim()) m.note = wiz.note.trim();
  if (fin(wiz.shade)) m.shade_set = wiz.shade;
  return m;
}

function wizValid() {
  switch (wiz.step) {
    case 0: return !!wiz.maker.trim();
    case 1: return !!wiz.model.trim();
    case 4: return WIZ_CHECKS.every((_, i) => wiz.checks[i]);
    default: return true;
  }
}

const wizBtn = (attrs, label, on = false, cls = '') => `<button type="button" ${attrs}${on ? ' aria-pressed="true"' : ''}${cls ? ` class="${cls}"` : ''}>${escapeHtml(label)}</button>`;

function wizBody() {
  const pick = (k, v) => `data-${k}="${escapeHtml(v)}"`;
  switch (wiz.step) {
    case 0:
      return `<p class="note">${L('Izberi proizvajalca maske.', 'Pick the helmet manufacturer.')}</p><div class="wizgrid">`
        + wizMakers().map((m) => wizBtn(pick('maker', m), m, !wiz.otherMaker && m.toLowerCase() === wiz.maker.toLowerCase())).join('')
        + wizBtn('data-other="maker"', L('Drug proizvajalec', 'Other manufacturer'), wiz.otherMaker, 'ghost') + '</div>'
        + (wiz.otherMaker ? `<label class="wizfield">${T('Proizvajalec')}<input id="wz_maker" type="text" autocomplete="off" value="${escapeHtml(wiz.maker)}"></label>` : '');
    case 1:
      return `<p class="note">${L(`Izberi model (${escapeHtml(wiz.maker)}).`, `Pick the model (${escapeHtml(wiz.maker)}).`)}</p><div class="wizgrid">`
        + wizModels().map((p) => wizBtn(pick('model', p.model), p.model + (p.art ? ` · ${p.art}` : ''), !wiz.otherModel && wiz.prof === p)).join('')
        + wizBtn('data-other="model"', L('Drug model', 'Other model'), wiz.otherModel, 'ghost') + '</div>'
        + (wiz.otherModel ? `<div class="wizform"><label>${T('Model')}<input id="wz_model" type="text" autocomplete="off" value="${escapeHtml(wiz.model)}"></label>`
          + `<label>${T('Svetlo stanje (DIN, znano)')}<input id="wz_din_light" type="number" step="0.1" min="1" max="6" value="${escapeHtml(wiz.din_light)}"></label>`
          + `<label>${T('Meja t_s (µs)')}<input id="wz_ts_max_us" type="number" step="1" min="0" value="${escapeHtml(wiz.ts_max_us)}"></label>`
          + `<p class="note">${L('Svetlo stanje je prva številka oznake na kaseti (npr. 4 pri 4/9-13), mejo t_s vzemi iz podatkov proizvajalca.',
            'The light state is the first number of the cassette marking (e.g. 4 for 4/9-13); take the t_s limit from the manufacturer\'s data.')}</p></div>` : '');
    case 2: {
      const owners = [...new Set((wiz.list || []).map((e) => e.owner).filter(Boolean))].sort((a, b) => a.localeCompare(b, 'sl'));
      return `<p class="note">${escapeHtml(maskName(wizMask()))}</p><div class="wizform">`
        + `<label>${T('Serijska številka')}<input id="wz_sn" type="text" autocomplete="off" value="${escapeHtml(wiz.sn)}"></label>`
        + `<label>${T('Stranka (lastnik)')}<input id="wz_owner" type="text" autocomplete="off" list="wz_owners" value="${escapeHtml(wiz.owner)}"></label>`
        + `<datalist id="wz_owners">${owners.map((o) => `<option value="${escapeHtml(o)}">`).join('')}</datalist>`
        + `<label class="wide">${T('Opomba')}<input id="wz_note" type="text" autocomplete="off" value="${escapeHtml(wiz.note)}"`
        + ` placeholder="${escapeHtml(L('npr. občutljivost 5, zakasnitev 2', 'e.g. sensitivity 5, delay 2'))}"></label>`
        + `<p class="note wide" id="wz_seen">${escapeHtml(wizSeen())}</p></div>`;
    }
    case 3: {
      const p = wiz.prof;
      const info = [p && p.manual ? `${T('ročno')} ${rng(p.manual)}` : '', p && p.auto ? `${T('samodejno')} ${rng(p.auto)}` : ''].filter(Boolean).join(' · ');
      return `<p class="note">${L('Stopnja, ki jo nastaviš na maski za test.', 'The shade you set on the helmet for the test.')}${info ? ' ' + escapeHtml(info) + '.' : ''}`
        + (p && p.auto ? ' ' + T('Za oceno stopnje na maski izklopi ShadeTronic (ročni način). ') : '') + '</p><div class="wizgrid shades">'
        + wizShades().map((s) => wizBtn(pick('shade', s), fmtShade(s), wiz.shade === s)).join('') + '</div>'
        + `<div class="row">${wizBtn('data-noshade="1"', L('Brez stopnje (temno stanje ne bo ocenjeno)', 'No shade (the dark state is not judged)'), false, 'ghost')}</div>`;
    }
    case 4: {
      const s = fin(wiz.shade) ? fmtShade(wiz.shade) : '–';
      const pico = devStatus && devStatus.pico;
      const warn = pico && !(pico.seen_ms < 15000 && pico.ready) ? `<p class="note err">${T('Pico se ne odziva')}</p>` : '';
      return `<p class="note">${L('Preveri in odkljukaj, nato začni test. Med meritvijo se stojala in maske ne dotikaj.',
        'Check and tick, then start the test. Do not touch the stand or the helmet while measuring.')}</p><div class="wizchecks">`
        + WIZ_CHECKS.map((c, i) => `<label class="chk"><input type="checkbox" data-check="${i}"${wiz.checks[i] ? ' checked' : ''}> ${escapeHtml(L(...c).replace('{s}', s))}</label>`).join('')
        + `</div><div class="wizform"><label>${L('Test', 'Test')}<select id="wz_test">`
        + `<option value="cycle"${wiz.test === 'cycle' ? ' selected' : ''}>${T('Zatemnitev + odpiranje')}</option>`
        + `<option value="darken"${wiz.test === 'darken' ? ' selected' : ''}>${T('Zatemnitev')}</option></select></label>`
        + `<label class="chk"><input type="checkbox" id="wz_thr"${wiz.thr ? ' checked' : ''}> ${L('Nato še prag občutljivosti', 'Then also the sensitivity threshold')}</label></div>` + warn;
    }
    case 5:
      return `<p class="wizbig">${escapeHtml(wiz.progress || T('Merim …'))}</p>`
        + (wiz.err ? `<p class="note err">${escapeHtml(wiz.err)}</p><div class="row">${wizBtn('data-act="retry"', L('Ponovi test', 'Repeat the test'), false, 'primary')}`
          + wizBtn('data-act="prep"', L('Nazaj na pripravo', 'Back to the preparation'), false, 'ghost') + '</div>'
          : `<div class="row">${wizBtn('data-act="abort"', T('Prekini'), false, 'ghost')}</div>`);
    case 6: return wizResultHtml();
    default: return '';
  }
}

// earlier tests of this serial number, from the history list
function wizSeen() {
  const sn = wiz.sn.trim();
  if (!sn) return L('Brez serijske številke zapisnik združi meritve po modelu.', 'Without a serial number the report groups the tests by model.');
  const same = (wiz.list || []).filter((e) => e.sn === sn).sort((a, b) => b.time - a.time);
  if (!same.length) return L('Ta serijska številka še ni bila testirana.', 'This serial number has not been tested yet.');
  const last = same[0];
  const v = last.shade_ok === false || last.ts_ok === false ? T('NE USTREZA') : last.shade_ok || last.ts_ok ? T('USTREZA') : '';
  return L(`Že testirana ${same.length}×, zadnjič ${tdate(last.time)}`, `Tested ${same.length}× before, last on ${tdate(last.time)}`)
    + (v ? ` (${v})` : '') + (last.owner ? ` · ${last.owner}` : '') + '.';
}

let wizRes = null;  // {m, thr}: the measurements of the last wizard test
function wizResultHtml() {
  if (!wizRes || !wizRes.m) return `<p class="note">${L('Nalagam rezultat …', 'Loading the result …')}</p>`;
  const m = wizRes.m;
  const req = m.result ? requirementRows(m) : [];
  const v = req.length ? overallVerdict(req) : null;
  const rows = req.map((x) => `<tr><td>${escapeHtml(T(x.crit))}${x.info ? ` <span class="muted">(${L('informativno', 'for information')})</span>` : ''}</td>`
    + `<td>${escapeHtml(x.meas)}</td><td>${escapeHtml(x.req)}</td><td class="${x.info || x.ok == null ? '' : x.ok ? 'ok' : 'bad'}">${escapeHtml(reqVerdict(x))}</td></tr>`).join('');
  const thr = wizRes.thr && wizRes.thr.result && fin(wizRes.thr.result.thr_ma)
    ? `<p class="note">${L('Prag občutljivosti', 'Sensitivity threshold')}: ${fmt(wizRes.thr.result.thr_ma, 1, ' mA')}</p>` : '';
  return `<p class="wizbig ${v === null ? '' : v ? 'ok' : 'bad'}">${escapeHtml(overallText(v))}</p>`
    + `<p class="note">${escapeHtml(measTitle(m))}${m.meta.mask && m.meta.mask.owner ? ' · ' + escapeHtml(m.meta.mask.owner) : ''}</p>`
    + (rows ? `<div class="scrollx"><table class="wiztable"><thead><tr>${REQ_HEAD().slice(0, 3).map((h) => `<th>${escapeHtml(h)}</th>`).join('')}<th>${escapeHtml(T('Ocena'))}</th></tr></thead><tbody>${rows}</tbody></table></div>` : '')
    + thr
    + `<div class="row">${wizBtn('data-act="report"', T('Zapisnik maske (PDF)'))}${wizBtn('data-act="mail"', T('Po e-pošti'))}${wizBtn('data-act="open"', L('Odpri meritev', 'Open the measurement'), false, 'ghost')}</div>`
    + `<div class="row">${wizBtn('data-act="same"', L('Naslednja maska istega modela', 'Next helmet of the same model'), false, 'primary')}${wizBtn('data-act="new"', T('Nova maska'))}</div>`;
}

function wizRender() {
  $('#wizsteps').innerHTML = WIZ_STEPS.map(([sl, en], i) => `<li${i === wiz.step ? ' aria-current="step"' : ''}${i < wiz.step && !wiz.running && wiz.step < 5 ? ' data-goto="' + i + '"' : ''}>`
    + `<span>${i + 1}</span>${escapeHtml(L(sl, en))}</li>`).join('');
  $('#wizbody').innerHTML = wizBody();
  const nav = wiz.step <= 4;
  $('#wizback').hidden = !nav || wiz.step === 0;
  $('#wiznext').hidden = !nav;
  $('#wiznext').textContent = wiz.step === 4 ? L('Začni test', 'Start the test') : T('Naprej');
  $('#wiznext').disabled = !wizValid() || (wiz.step === 4 && busy);
  const first = $('#wizbody input[type=text]');
  if (first && !first.value && wiz.step <= 2) first.focus();
}

async function wizStart() {
  try { await postJson('/api/mask', wizMask()); } catch { /* sendCmd reports */ }
  loadMask();
  wiz.queue = wiz.thr ? [wiz.test, 'threshold'] : [wiz.test];
  wiz.ids = [];
  wiz.err = '';
  wiz.progress = T('Merim …');
  wiz.running = true;
  wiz.step = 5;
  wizRender();
  await sendCmd(wiz.queue.shift());
}

async function wizFinish() {
  wiz.running = false;
  wiz.step = 6;
  wizRes = null;
  wizRender();
  const ms = [];
  for (const id of wiz.ids) ms.push(await fetchMeas(id));
  wizRes = { m: ms.find((m) => m && m.result && m.result.type !== 'threshold') || ms[0], thr: ms.find((m) => m && m.result && m.result.type === 'threshold') };
  if (wizRes.m) { cur = wizRes.m; render(); }
  wizRender();
}

function wizOnEvent(ev) {
  if (!wiz.running) return;
  if (ev.ev === 'progress') wiz.progress = L(`Merim ${ev.run}/${ev.of}`, `Measuring ${ev.run}/${ev.of}`);
  else if (ev.ev === 'step') wiz.progress = L(`Prag: ${fmt(ev.ma, 1)} mA`, `Threshold: ${fmt(ev.ma, 1)} mA`);
  else if (ev.ev === 'error') wiz.err = errText(ev) || T('Napaka');
  else if (ev.ev === 'saved') wiz.ids.push(ev.id);
  else if (ev.ev === 'done') {
    if (wiz.err) { wiz.progress = L('Test ni uspel.', 'The test failed.'); wiz.queue = []; }
    else if (wiz.queue.length) { wiz.progress = L('Prag občutljivosti …', 'Sensitivity threshold …'); setTimeout(() => sendCmd(wiz.queue.shift()), 300); }
    else { wizFinish(); return; }
  } else return;
  if (wiz.step === 5 && !$('#tab-wiz').hidden) wizRender();
}

$('#wizbody').addEventListener('click', async (ev) => {
  const b = ev.target.closest('button');
  if (!b) return;
  const d = b.dataset;
  if (d.maker !== undefined) { if (wiz.maker !== d.maker) Object.assign(wiz, { model: '', prof: null }); Object.assign(wiz, { maker: d.maker, otherMaker: false, step: 1 }); }
  else if (d.other === 'maker') Object.assign(wiz, { otherMaker: true, maker: '', model: '', prof: null });
  else if (d.model !== undefined) { const p = wizModels().find((q) => q.model === d.model); Object.assign(wiz, { model: d.model, prof: p || null, otherModel: false, step: 2 }); }
  else if (d.other === 'model') Object.assign(wiz, { otherModel: true, model: '', prof: null });
  else if (d.shade !== undefined) Object.assign(wiz, { shade: Number(d.shade), step: 4 });
  else if (d.noshade) Object.assign(wiz, { shade: null, step: 4 });
  else if (d.act === 'abort') { sendCmd('abort'); return; }
  else if (d.act === 'retry') { wizStart(); return; }
  else if (d.act === 'prep') Object.assign(wiz, { running: false, step: 4, err: '' });
  else if (d.act === 'report') { if (wizRes && wizRes.m) { cur = wizRes.m; exportReport(); } return; }
  else if (d.act === 'mail') { if (wizRes && wizRes.m) { cur = wizRes.m; openMail(); } return; }
  else if (d.act === 'open') { showTab('meas'); return; }
  else if (d.act === 'same') { wizReset(true); wizList(); }
  else if (d.act === 'new') { wizReset(false); wizList(); }
  if (wiz.step === 2 && !wiz.list) wizList();
  wizRender();
});
$('#wizbody').addEventListener('input', (ev) => {
  const t = ev.target;
  if (t.dataset.check !== undefined) wiz.checks[+t.dataset.check] = t.checked;
  else if (t.id === 'wz_test') wiz.test = t.value;
  else if (t.id === 'wz_thr') wiz.thr = t.checked;
  else if (t.id && t.id.startsWith('wz_')) wiz[t.id.slice(3)] = t.value;
  if (t.id === 'wz_sn') {
    $('#wz_seen').textContent = wizSeen();
    const last = (wiz.list || []).filter((e) => e.sn === wiz.sn.trim() && e.owner).sort((a, b) => b.time - a.time)[0];
    if (last && !wiz.owner) { wiz.owner = last.owner; $('#wz_owner').value = last.owner; }  // known helmet: its customer
  }
  $('#wiznext').disabled = !wizValid() || (wiz.step === 4 && busy);
});
$('#wizsteps').addEventListener('click', (ev) => {
  const li = ev.target.closest('[data-goto]');
  if (li) { wiz.step = +li.dataset.goto; wizRender(); }
});
$('#wizback').addEventListener('click', () => { if (wiz.step > 0) { wiz.step--; wizRender(); } });
$('#wiznext').addEventListener('click', () => {
  if (!wizValid()) return;
  if (wiz.step === 4) { wizStart(); return; }
  if (wiz.step === 1 && !wiz.list) wizList();
  wiz.step++;
  wizRender();
});
async function wizList() {
  try { wiz.list = await (await fetch('/api/list')).json(); } catch { wiz.list = []; }
  if (wiz.step === 2 && !$('#tab-wiz').hidden) { const el = $('#wz_seen'); if (el) el.textContent = wizSeen(); }
}

// ---------------------------------------------------------------- commands, status, websocket
async function sendCmd(cmd) {
  const r = await fetch('/api/cmd', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ cmd }) });
  if (r.status === 409) setState(() => T('Meritev že poteka.'), true);
  else if (!r.ok) setState(() => T('Ukaz ni uspel.'), true);
}

document.addEventListener('click', (ev) => {
  const b = ev.target.closest('[data-cmd]');
  if (b) sendCmd(b.dataset.cmd);
  const e = ev.target.closest('[data-exp]');
  if (e) for (const l of docLangs()) inLang(l, { csv: exportCsv, xlsx: exportXlsx, pdf: exportPdf }[e.dataset.exp]);
});

// s: text or a function giving it (so it can follow a language switch)
let stateFn = () => T('Pripravljen');
function setState(s, err = false) {
  stateIsError = err;
  stateFn = typeof s === 'function' ? s : () => s;
  const el = $('#state');
  el.textContent = stateFn();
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
  parts.push(s.pico.seen_ms < 15000 ? `Pico ${s.pico.fw || ''}` : T('Pico se ne odziva'));
  if (s.amb && fin(s.amb.c)) parts.push(`${T('okolica')} ${fmt(s.amb.c, 1, ' °C')}` + (fin(s.amb.rh) ? ` ${fmt(s.amb.rh, 0, ' %')}` : ''));
  $('#conn').textContent = parts.join(' · ');
}

async function pollStatus() {
  try {
    devStatus = await (await fetch('/api/status')).json();
    renderConn();
    if (!$('#tab-set').hidden) fillDevNotes();
  } catch { /* offline */ }
}

function onEvent(ev) {
  wizOnEvent(ev);
  switch (ev.ev) {
    case 'hello_web':
      devStatus = ev.status;
      cfg = ev.cfg;
      renderConn();
      setBusy(!!(ev.status.pico && ev.status.pico.busy));
      break;
    case 'busy':
      cur = newMeas({ type: ev.what, time: Math.floor(Date.now() / 1000), mask: readMask('m') });
      setBusy(true);
      setState(() => T('Merim …'));
      if (!wiz.running) showTab('meas');  // the wizard shows its own progress
      render();
      break;
    case 'progress': setState(() => L(`Merim ${ev.run}/${ev.of}`, `Measuring ${ev.run}/${ev.of}`)); break;
    case 'curve': addCurve(cur, ev); scheduleRender(); break;
    case 'step':
      if (cur) cur.steps.push(ev);
      setState(() => L(`Prag: ${fmt(ev.ma, 1)} mA ${ev.dark ? 'zatemni' : 'ne zatemni'}`,
        `Threshold: ${fmt(ev.ma, 1)} mA ${ev.dark ? 'darkens' : 'does not darken'}`));
      scheduleRender();
      break;
    case 'result': if (cur) cur.result = ev; render(); break;
    case 'error':
      setState(() => errText(ev) || T('Napaka'), true);
      if (cur && busy) cur.errors.push(ev);
      break;
    case 'done': setBusy(false); if (!stateIsError) setState(() => T('Pripravljen')); break;
    case 'saved': if (cur) { cur.id = ev.id; render(); } break;
    case 'mail': onMailEvent(ev); break;
    case 'roomlight':  // the tester waits for the room light before it measures; msg comes with msg_en
      if (ev.state === 'wait') { setBusy(true); setState(() => T('Ugašam luč v prostoru …')); }
      else if (ev.state === 'cancel') { setBusy(false); setState(() => (ev.msg ? L(ev.msg, ev.msg_en || ev.msg) : T('Pripravljen')), !!ev.msg); }
      else if (ev.state === 'error') setState(() => L(ev.msg, ev.msg_en || ev.msg), true);
      break;
    case 'deleted': if (!$('#tab-hist').hidden) loadHistory(); break;
    case 'config': cfg = ev.cfg; $('#cfgnote').textContent = T('Shranjeno.'); if (!$('#tab-set').hidden) fillSettings(); break;
    case 'light': {
      const rg = ev.range === '2k7' ? fmt(2.7, 1, ' kΩ') : '27 kΩ', tl = fin(ev.t_l) ? fmt(ev.t_l * 100, 1, ' %') : '';
      $('#lightnote').textContent = L(`Fototok ${fmt(ev.i_l_na / 1000, 2, ' µA')}, obseg ${rg}` + (tl ? `, prepustnost ${tl}` : ''),
        `Photocurrent ${fmt(ev.i_l_na / 1000, 2, ' µA')}, range ${rg}` + (tl ? `, transmittance ${tl}` : ''));
      break;
    }
    case 'calibrated': $('#lightnote').textContent = L(`Kalibrirano: brez maske ${fmt(ev.iopen_na / 1000, 2, ' µA')}.`,
      `Calibrated: without helmet ${fmt(ev.iopen_na / 1000, 2, ' µA')}.`); break;
    case 'mask_changed': loadMask(); break;  // changed on the display
    case 'mask_edited':
      if (editWait.has(ev.id)) { editWait.get(ev.id)(!!ev.ok); break; }  // a merge in the history
      if (cur && cur.id === ev.id) {
        $('#e_state').textContent = T(ev.ok ? 'Popravek shranjen.' : 'Popravek ni uspel.');
        if (ev.ok) fetchMeas(ev.id).then((m) => { if (m && cur && cur.id === m.id) { cur = m; render(); } });
      }
      if (!$('#tab-hist').hidden) loadHistory();
      break;
    case 'live': liveEvent(ev); break;
    case 'live_end':
      setLiveOn(false);
      if (ev.why === 'timeout') $('#live_raw').textContent = T('Živi pogled se je ustavil (60 s brez odziva strani).');
      break;
    case 'nex_up': if (upWait) { const w = upWait; upWait = null; w(ev); } break;
    case 'pico_up':
      if (ev.error) fwState(T('Napaka') + ': ' + ev.error);
      else if (ev.done) fwState(L(`Pico posodobljen${ev.fw ? ' na ' + ev.fw : ''}.`, `Pico updated${ev.fw ? ' to ' + ev.fw : ''}.`));
      else fwState(`${T('Prenašam na Pico …')} ${Math.round((ev.off / ev.size) * 100)} %`, 0.2 + (0.8 * ev.off) / ev.size);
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
  ws.onclose = () => { $('#conn').textContent = T('ni povezave, ponovno povezujem …'); setTimeout(connect, 2000); };
}

// ---------------------------------------------------------------- tabs, chart controls
function showTab(t) {
  $$('.tabs button').forEach((b) => b.setAttribute('aria-selected', String(b.dataset.tab === t)));
  for (const id of ['wiz', 'meas', 'hist', 'set', 'guide']) $('#tab-' + id).hidden = id !== t;
  if (t === 'wiz') wizRender();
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
window.matchMedia('(prefers-color-scheme: dark)').addEventListener('change', () => { drawChart(); drawLive(); });

// ---------------------------------------------------------------- language (SL / EN)
// Static text is switched by i18nApply(); everything the script writes is drawn again in the new language.
function relang() {
  i18nApply();
  $('#state').textContent = stateFn();
  setLiveOn(live.on);
  renderLiveRead();
  drawLive();
  render();
  renderHistory();
  renderConn();
  fillDevNotes();
  for (const px of ['m', 'e']) { fillProfiles(px); maskHint(px); }
  renderMaskSum();
}
$('#lang').addEventListener('click', (ev) => {
  const b = ev.target.closest('button');
  if (!b || b.dataset.l === lang) return;
  lang = b.dataset.l;
  try { localStorage.setItem('adf-lang', lang); } catch { /* no storage */ }
  relang();
});

// ---------------------------------------------------------------- theme (light / dark / by the system)
// index.html sets data-theme in its head before the first paint; style.css reads it.
function themeButtons() {
  const t = document.documentElement.dataset.theme || 'auto';
  for (const b of document.querySelectorAll('#theme button')) b.setAttribute('aria-pressed', String(b.dataset.t === t));
}
$('#theme').addEventListener('click', (ev) => {
  const b = ev.target.closest('button');
  if (!b) return;
  const t = b.dataset.t;
  if (t === 'auto') delete document.documentElement.dataset.theme;
  else document.documentElement.dataset.theme = t;
  try { if (t === 'auto') localStorage.removeItem('adf-theme'); else localStorage.setItem('adf-theme', t); } catch { /* no storage */ }
  themeButtons();
  drawChart();
  drawLive();
});
themeButtons();

fetch('/api/time', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ epoch: Math.floor(Date.now() / 1000) }) });
i18nApply();  // after the mask forms and help icons exist, so their text is collected in Slovenian
$('#conn').textContent = T('povezujem …');  // index.html has them in Slovenian; the script owns these two
$('#state').textContent = stateFn();
connect();
pollStatus();
loadMask();
setInterval(pollStatus, 5000);
render();
