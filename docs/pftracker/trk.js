// PFTracker: the editor. The song is a plain object here; the engine gets it as the same text that Save writes.
'use strict';
const $ = (i) => document.getElementById(i), hex = (v, n = 2) => v.toString(16).toUpperCase().padStart(n, '0'), clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const NAMES = ['C-', 'C#', 'D-', 'D#', 'E-', 'F-', 'F#', 'G-', 'G#', 'A-', 'A#', 'B-'], OFF = 255, CUT = 254, MAXCH = 16;
const FX = { 0: ['arpeggio', 'x and y semitones above, in turn'], 1: ['slide up', 'sixteenths of a semitone a tick'], 2: ['slide down', 'sixteenths of a semitone a tick'], 3: ['slide into this note', 'no new attack; the 303’s slide, the synth’s Glide'], 4: ['vibrato', 'x speed, y depth'], 8: ['pan', '00 left, 80 middle, FF right'], A: ['volume slide', 'x up, y down'], B: ['jump to order', ''], D: ['next pattern', 'from this row'],
  F: ['speed or tempo', 'below 20: ticks a row, else BPM'], K: ['release after', 'ticks'], P: ['chance', 'FF always, 80 half the time'], R: ['retrigger', 'every xx ticks'], S: ['start late', 'ticks'], V: ['reverb send', '00 to FF, replaces the instrument’s'], W: ['delay send', '00 to FF, replaces the instrument’s'], X: ['filter slide', 'x opens, y closes'], Y: ['resonance', '00 to FF'], Z: ['filter position', '80 as the instrument, 20 = one octave'] };
Object.assign(FX, { E: ['backwards, or scratch', '01: a sample in reverse; on a record, the number of the scratch'], O: ['sample offset', 'start xx/100 (hex) of the way in'], G: ['kill switch', 'x ticks on, y ticks off, over and over; 00 stops'], H: ['hand on the record', '80 holds it still, A0 forward, 60 back at normal speed, 00 lets go'], T: ['stretch time', '80 as the instrument, A0 twice as long, 60 half'] });
let KINDS = [], BANK = [], S, cur = { r: 0, c: 0, k: 0 }, sel = null, ord = 0, pat = 0, inst = 1, editing = true, follow = true, clip = null, undo = [], redo = [], muted = 0, solo = -1, st = null, cpu = 0, ctx = null, node = null, module = null, playing = 0, lastKey = '';
const cellNew = () => ({ n: 0, i: 0, v: -1, f: [0, 0], p: [0, 0] }), empty = (c) => !c.n && !c.i && c.v < 0 && !c.f[0] && !c.f[1];
const patNew = (rows = 64) => ({ rows, c: Array.from({ length: 256 }, () => Array.from({ length: MAXCH }, cellNew)) });
const songNew = () => ({ title: 'untitled', bpm: 130, speed: 6, beat: 4, channels: 8, swing: 0, master: -2, chorus: .5, delay: [3, .45, .6], reverb: [.7, .4], restart: 0, order: [0], inst: {}, parts: {}, pat: { 0: patNew() } });
const noteName = (n) => n === 0 ? '···' : n === OFF ? '===' : n === CUT ? '^^^' : NAMES[(n - 1) % 12] + (Math.floor((n - 1) / 12) - 1);
const num = (v) => +(+v).toFixed(5);
function write(s) {
  const o = ['PFTRACKER 1', 'title ' + s.title, 'bpm ' + s.bpm, 'speed ' + s.speed, 'beat ' + s.beat, 'channels ' + s.channels, 'swing ' + num(s.swing), 'master ' + num(s.master), 'chorus ' + num(s.chorus), 'delay ' + s.delay.map(num).join(' '), 'reverb ' + s.reverb.map(num).join(' '), 'restart ' + s.restart];
  for (let i = 0; i < s.order.length; i += 32) o.push('order ' + s.order.slice(i, i + 32).join(' '));   // the engine reads lines of up to 255 characters and joins these
  for (const [n, i] of Object.entries(s.inst)) { o.push(`inst ${hex(+n)} ${i.kind} ${i.name}`); kind(i).par.forEach((p, k) => { if (Math.abs(i.p[k] - p[4]) > 1e-6) o.push(` ${p[0]} ${num(i.p[k])}`); }); }
  for (const [n, p] of Object.entries(s.parts)) o.push(...PFParts.write(n, p));
  for (const [n, p] of Object.entries(s.pat)) { o.push(`pattern ${n} ${p.rows}`); for (let r = 0; r < p.rows; r++) p.c[r].forEach((c, k) => { if (!empty(c)) o.push([String(r).padStart(2, '0'), k + 1, c.n ? noteName(c.n) : '...', c.i ? hex(c.i) : '..', c.v < 0 ? '..' : hex(c.v), ...[0, 1].map((e) => c.f[e] ? c.f[e] + hex(c.p[e]) : '...')].join(' ')); }); }
  return o.join('\n') + '\n';
}
const kind = (i) => KINDS.find((k) => k.id === i.kind);
function read(text) {   // the same rules as trk_song.c
  const s = songNew(), L = text.split(/\r?\n/); if (!L[0].startsWith('PFTRACKER 1')) throw Error('This is not a PFTracker song.'); s.pat = {}; s.order = []; let I = null, P = null, Q = null;
  for (const l of L.slice(1)) {
    if (!l.trim() || l[0] === '#') continue;
    if (l[0] === ' ' && Q) { PFParts.line(Q, l); continue; }
    if (l[0] === ' ' && I) { const m = l.trim().match(/^(.*) (\S+)$/); if (m) { const k = kind(I).par.findIndex((p) => p[0] === m[1]); if (k >= 0 && isFinite(+m[2])) I.p[k] = clamp(+m[2], kind(I).par[k][2], kind(I).par[k][3]); } continue; }
    if (/^\d/.test(l) && P) { const [r, c, n, i, v, a, b] = l.trim().split(/\s+/); if (!P.c[+r] || !P.c[+r][c - 1]) throw Error('A row or channel is out of range: ' + l); const C = P.c[+r][c - 1], q = NAMES.indexOf(n.slice(0, 2)); C.n = n === '===' ? OFF : n === '^^^' ? CUT : q >= 0 ? q + 12 * (+n[2] + 1) + 1 : 0; C.i = i[0] === '.' ? 0 : parseInt(i, 16); C.v = v[0] === '.' ? -1 : clamp(parseInt(v, 16), 0, 64); [a, b].forEach((e, k) => { if (e && e[0] !== '.') { C.f[k] = e[0]; C.p[k] = parseInt(e.slice(1), 16) & 255; } }); continue; }
    const [, k, a] = l.match(/^(\S+)\s*(.*)$/), t = a.split(/\s+/).map(Number); I = Q = null;
    if (k === 'title') s.title = a; else if (k === 'inst') { const m = a.match(/^(\S+) (\S+) ?(.*)$/), K = KINDS.find((q) => q.id === m[2]); if (!K) throw Error(`This version has no “${m[2]}” instrument.`); I = s.inst[parseInt(m[1], 16)] = { kind: m[2], name: m[3], p: K.par.map((p) => p[4]) }; }
    else if (k === 'part') { const [n, p] = PFParts.head(a); Q = s.parts[n] = p; } else if (k !== 'title' && !t.every(isFinite)) throw Error('A number is missing: ' + l); else if (k === 'pattern') { if (t.length < 2) throw Error('A pattern needs its number of rows: ' + l); P = s.pat[t[0]] = patNew(clamp(Math.round(t[1]), 1, 256)); } else if (k === 'order') s.order.push(...t); else if (k === 'delay' || k === 'reverb') { if (t.length < s[k].length) throw Error('A number is missing: ' + l); s[k] = t; } else if (k in s) s[k] = t[0]; else throw Error('Unknown word in the song: ' + k);
  }
  if (!s.order.length) s.order = [0]; for (const o of s.order) if (!s.pat[o]) s.pat[o] = patNew(); return s;
}
// ---- engine
const send = (m, tr) => { if (node) node.port.postMessage(m, tr || []); };
let pushT = 0; const enc = new TextEncoder();
function push(now) { clearTimeout(pushT); const go = () => { const t = write(S); send({ t: 'song', bytes: enc.encode(t) }); try { localStorage.setItem('pftracker-song', t); } catch { /* storage full or blocked: Save still works */ } }; if (now) go(); else pushT = setTimeout(go, 40); PE.soon(); }
async function audio() {
  if (ctx) { if (ctx.state !== 'running') await ctx.resume(); return; }
  ctx = PFPerf.context({ latencyHint: PFPerf.slow() ? 'playback' : 'interactive' }); await ctx.audioWorklet.addModule('trk-worklet.js?v=1798065083'); node = new AudioWorkletNode(ctx, 'trk', { numberOfInputs: 0, outputChannelCount: [2] });
  node.port.onmessage = ({ data: m }) => { if (m.t === 'st') { st = m.a; if (m.cpu >= 0) cpu = m.cpu; if (playing && !st[0] && playing < performance.now() - 400) stopped(); } else if (m.t === 'error') hint('The engine could not read the song.'); };
  node.connect(ctx.destination); send({ t: 'init', bytes: wasmBytes }); push(true); mutes(); PE.giveAll(); await ctx.resume();
}
let wasmBytes;
let wanted = 0;
async function play(mode, row = 0) { const me = ++wanted; PE.halt(); $('play').textContent = 'Stop'; $('play').classList.add('on'); playing = Infinity; try { await audio(); if (!await PE.ready(() => me === wanted)) return; } catch (e) { if (me === wanted) stopped(); hint('The sound could not start: ' + e.message); return; } push(true); send({ t: 'play', mode, ord, pat, row }); playing = performance.now(); playMode = mode; follow = true; $('play').textContent = 'Stop'; $('play').classList.add('on'); }
let playMode = 1;
function stopped() { playing = 0; $('play').textContent = 'Play song'; $('play').classList.remove('on'); drawOrder(); }
function stop() { wanted++; send({ t: 'stop' }); stopped(); }
function mutes() { let m = muted; if (solo >= 0) m = ~(1 << solo) & 0xffff; send({ t: 'mute', mask: m }); }
// ---- editing
const P = () => S.pat[pat], cell = (r = cur.r, c = cur.c) => P().c[r][c], copyCell = (c) => ({ n: c.n, i: c.i, v: c.v, f: [...c.f], p: [...c.p] });
let undoKey = '';
function mark(key = '') { if (key && key === undoKey) return; undoKey = key; undo.push(write(S)); if (undo.length > 100) undo.shift(); redo = []; }
function restore(t) { S = read(t); if (!S.pat[pat]) pat = S.order[0]; ord = Math.min(ord, S.order.length - 1); cur.r = Math.min(cur.r, P().rows - 1); cur.c = Math.min(cur.c, S.channels - 1); undoKey = ''; all(); push(); PE.restored(); }
function doUndo(a, b) { if (a.length) { b.push(write(S)); restore(a.pop()); } }
function box() { if (!sel) return { r0: cur.r, r1: cur.r, c0: cur.c, c1: cur.c }; return { r0: Math.min(sel.r, cur.r), r1: Math.max(sel.r, cur.r), c0: Math.min(sel.c, cur.c), c1: Math.max(sel.c, cur.c) }; }
function each(f) { const b = box(); for (let r = b.r0; r <= b.r1; r++) for (let c = b.c0; c <= b.c1; c++) f(cell(r, c), r, c); }
function move(dr, dc = 0, extend = false) {
  if (extend && !sel) sel = { r: cur.r, c: cur.c }; if (!extend) sel = null; const n = P().rows; if (dr) { cur.r = extend ? clamp(cur.r + dr, 0, n - 1) : (cur.r + dr % n + n) % n; follow = !playing ? follow : false; }
  if (dc) { if (extend) cur.c = clamp(cur.c + dc, 0, S.channels - 1); else { let q = cur.c * 11 + cur.k + dc, t = S.channels * 11; q = (q + t) % t; cur.c = Math.floor(q / 11); cur.k = q % 11; } }
}
const KEYS = {}; 'KeyZ KeyS KeyX KeyD KeyC KeyV KeyG KeyB KeyH KeyN KeyJ KeyM Comma KeyL Period Semicolon Slash'.split(' ').forEach((k, i) => (KEYS[k] = i)); 'KeyQ Digit2 KeyW Digit3 KeyE KeyR Digit5 KeyT Digit6 KeyY Digit7 KeyU KeyI Digit9 KeyO Digit0 KeyP'.split(' ').forEach((k, i) => (KEYS[k] = 12 + i));
const held = {}; const step = () => clamp(+$('step').value || 0, 0, 16);
async function noteKey(code, off) { const m = 12 * (+$('oct').value + 1) + KEYS[code]; if (off) { if (held[code] !== undefined) { const n = held[code]; delete held[code]; send({ t: 'key', inst, note: n, vel: 0 }); } return; } if (m > 119) return; if (!S.inst[inst]) { hint('Add a sound first, on the right.'); return; } held[code] = m; await audio(); if (held[code] !== m) return m; send({ t: 'key', inst, note: m, vel: .75 }); return m; }
function put(f) { mark(); f(cell()); push(); if (!(playing && follow && st && st[0])) move(step()); }
document.addEventListener('keyup', (e) => { if (e.code in held) noteKey(e.code, true); });
document.addEventListener('keydown', (e) => {
  const t = e.target; if ($('help').open || PE.key(e)) return; const typing = t.matches('input:not([type=range]),select,textarea'), M = e.metaKey || e.ctrlKey, k = e.key;
  if (/^F[5-8]$/.test(k)) { e.preventDefault(); if (k === 'F5') play(1); if (k === 'F6') play(2); if (k === 'F7') play(1, cur.r); if (k === 'F8') stop(); return; }
  if (typing) { if (k === 'Escape' || k === 'Enter') $('wrap').focus(); return; } if (t.tagName === 'BUTTON' && (k === ' ' || k === 'Enter')) return; if (t.type === 'range' && /^(Arrow|Page|Home|End)/.test(k)) return;
  const eat = () => e.preventDefault();
  if (M) {
    const l = k.toLowerCase();
    if (l === 'z') { eat(); e.shiftKey ? doUndo(redo, undo) : doUndo(undo, redo); } else if (l === 'y') { eat(); doUndo(redo, undo); }
    else if (l === 'c' || l === 'x') { eat(); const b = box(); clip = []; for (let r = b.r0; r <= b.r1; r++) clip.push(P().c[r].slice(b.c0, b.c1 + 1).map(copyCell)); if (l === 'x') { mark(); each((c) => Object.assign(c, cellNew())); push(); } hint(`${l === 'x' ? 'Cut' : 'Copied'} ${clip.length} rows, ${clip[0].length} channel${clip[0].length > 1 ? 's' : ''}`); }
    else if (l === 'v' && clip) { eat(); mark(); const b = box(); clip.forEach((row, r) => row.forEach((c, k2) => { if (b.r0 + r < P().rows && b.c0 + k2 < S.channels) P().c[b.r0 + r][b.c0 + k2] = copyCell(c); })); sel = null; cur.r = Math.min(P().rows - 1, b.r0 + clip.length) % P().rows; push(); }
    else if (l === 'a') { eat(); const b = box(), whole = sel && b.r0 === 0 && b.r1 === P().rows - 1; sel = { r: 0, c: whole ? 0 : cur.c }; cur.r = P().rows - 1; if (whole) cur.c = S.channels - 1; }
    else if (l === 'i') { eat(); fill(); } else if (l === 's') { eat(); $('save').click(); } else if (l === 'o') { eat(); $('open').click(); }
    return;
  }
  if (k === ' ') { eat(); if (e.repeat) return; playing ? stop() : play(1); return; } if (k === 'Escape') { sel ? (sel = null) : $('rec').click(); return; }
  if (e.altKey && (k === 'ArrowUp' || k === 'ArrowDown')) { eat(); mark('tr' + JSON.stringify(box())); const d = (k === 'ArrowUp' ? 1 : -1) * (e.shiftKey ? 12 : 1); each((c) => { if (c.n && c.n < CUT) c.n = clamp(c.n + d, 1, 120); }); push(); return; }
  if (e.altKey && (k === 'ArrowLeft' || k === 'ArrowRight')) { eat(); const d = k === 'ArrowLeft' ? -1 : 1; cur.c = clamp(cur.c + d * vis, 0, S.channels - 1); cur.k = 0; sel = null; x0 = clamp(x0 + d * vis, 0, Math.max(0, S.channels - vis)); return; }
  const mv = { ArrowUp: [-1, 0], ArrowDown: [1, 0], ArrowLeft: [0, -1], ArrowRight: [0, 1], PageUp: [-16, 0], PageDown: [16, 0] }[k]; if (mv) { eat(); if (k === 'PageUp') mv[0] = -Math.min(16, cur.r || 1); if (k === 'PageDown') mv[0] = Math.min(16, P().rows - 1 - cur.r || 1); move(...mv, e.shiftKey); return; }
  if (k === 'Tab' && t.id === 'wrap') { const n = cur.c + (e.shiftKey ? -1 : 1); if (n < 0 || n >= S.channels) return; eat(); cur.c = n; cur.k = 0; sel = null; return; }
  if (k === 'Home') { eat(); move(-cur.r); return; } if (k === 'End') { eat(); move(P().rows - 1 - cur.r); return; }
  if (k === '[' || k === '<') { pick(-1); return; } if (k === ']' || k === '>') { pick(1); return; }
  if (k === 'Enter') { eat(); audio().then(() => send({ t: 'row', pat, row: cur.r })); if (!playing) move(1); return; }
  if (e.repeat && e.code in KEYS) return;
  const C = cell(), K = cur.k;
  if (editing) {
    if (k === 'Delete') { eat(); mark(); if (sel) each((c) => Object.assign(c, cellNew())); else { if (K === 0) Object.assign(C, { n: 0, i: 0, v: -1 }); else if (K < 3) C.i = 0; else if (K < 5) C.v = -1; else { const f = K < 8 ? 0 : 1; C.f[f] = 0; C.p[f] = 0; } } push(); if (!sel) move(step()); return; }
    if (k === 'Insert' || k === 'Backspace') { eat(); mark(); const c = P().c, n = P().rows; if (k === 'Insert') { for (let r = n - 1; r > cur.r; r--) c[r][cur.c] = c[r - 1][cur.c]; c[cur.r][cur.c] = cellNew(); } else if (cur.r) { for (let r = cur.r - 1; r < n - 1; r++) c[r][cur.c] = c[r + 1][cur.c]; c[n - 1][cur.c] = cellNew(); move(-1); } push(); return; }
  }
  if (K === 0) {
    if (e.code === 'Digit1' || e.code === 'Backquote' || e.code === 'Backslash') { eat(); if (editing) put((c) => { Object.assign(c, { n: e.code === 'Backslash' ? CUT : OFF, i: 0, v: -1 }); }); return; }
    if (e.code in KEYS) { eat(); noteKey(e.code).then((m) => { if (m === undefined || !editing) return; if (playing && follow && st && st[0]) cur.r = Math.min(P().rows - 1, st[3]); put((c) => { c.n = m + 1; c.i = inst; }); }); } return;
  }
  if (!editing) return; const h = parseInt(k, 16), dig = k.length === 1 && !isNaN(h);
  if (K === 5 || K === 8) { const L = k.toUpperCase(); if (L in FX && k.length === 1) { mark(); const f = K === 5 ? 0 : 1; C.f[f] = L; push(); cur.k++; } return; }
  if (!dig) return; const nib = (old, hi) => hi ? (h << 4) | (old & 15) : (old & 240) | h; mark();
  if (K < 3) { C.i = clamp(nib(C.i, K === 1), 0, 64); } else if (K < 5) C.v = clamp(nib(C.v < 0 ? 0 : C.v, K === 3), 0, 64); else { const f = K < 8 ? 0 : 1; if (!C.f[f]) C.f[f] = 'Z'; C.p[f] = nib(C.p[f], K === 6 || K === 9); }
  push(); if ([1, 3, 6, 9].includes(K)) cur.k++; else { cur.k--; if (!(playing && follow && st && st[0])) move(step()); }
});
function fill() {   // even steps between the ends of a selection, in the cursor's column
  const b = box(); if (b.r1 - b.r0 < 2) { hint('Select at least three rows first.'); return; } const a = cell(b.r0, cur.c), z = cell(b.r1, cur.c), f = cur.k >= 8 ? 1 : 0; mark();
  if (cur.k >= 5) { const L = a.f[f] || z.f[f]; if (!L) { hint('Put an effect on the first and last row first.'); return; } for (let r = b.r0; r <= b.r1; r++) { const c = cell(r, cur.c); c.f[f] = L; c.p[f] = Math.round(a.p[f] + (z.p[f] - a.p[f]) * (r - b.r0) / (b.r1 - b.r0)); } }
  else { const x = a.v < 0 ? 48 : a.v, y = z.v < 0 ? 48 : z.v; for (let r = b.r0; r <= b.r1; r++) { const c = cell(r, cur.c); if (c.n && c.n < CUT) c.v = Math.round(x + (y - x) * (r - b.r0) / (b.r1 - b.r0)); } } push();
}
// ---- pattern view
const cv = $('cv'), g = cv.getContext('2d'), FONT = 'ui-monospace,SFMono-Regular,Menlo,Consolas,monospace', RH = 18, HEAD = 58, RN = 38; let CW = 8, chw = 150, x0 = 0, dpr = 1, topRow = 0, Z = 1, vis = 1, seenC = -1, navKey = ''; try { Z = clamp(+localStorage.getItem('pftracker-zoom') || 1, .6, 2.5); } catch { /* blocked */ }
const COLX = [0, 4, 5, 7, 8, 10, 11, 12, 14, 15, 16], hue = (i) => `hsl(${(i * 47 + 180) % 360} 62% 74%)`;
function size() { const w = $('wrap').clientWidth, h = $('wrap').clientHeight; dpr = devicePixelRatio || 1; cv.width = w * dpr; cv.height = h * dpr; cv.style.width = w + 'px'; cv.style.height = h + 'px'; }
let drawn = 0;
function draw(now = performance.now()) {
  requestAnimationFrame(draw); PE.frame(); if (!S || PE.open || (PFPerf.slow() && now - drawn < 48)) return; drawn = now; const w = cv.width / dpr / Z, h = cv.height / dpr / Z; g.setTransform(dpr * Z, 0, 0, dpr * Z, 0, 0); g.fillStyle = '#171d24'; g.fillRect(0, 0, w, h);
  const live = playing && st && st[0]; if (live) { const o = st[1], p = st[2]; if (follow && playMode === 1 && S.order[o] === p && (o !== ord || p !== pat)) { ord = o; pat = p; sel = null; drawOrder(); fields(); } if (follow && p === pat) cur.r = Math.min(P().rows - 1, st[3]); }
  g.font = `13px ${FONT}`; CW = g.measureText('0').width; chw = Math.max(CW * 17 + 14, 0); vis = Math.max(1, Math.floor((w - RN + 3) / chw)); if (cur.c !== seenC) { seenC = cur.c; if (cur.c < x0) x0 = cur.c; if (cur.c >= x0 + vis) x0 = cur.c - vis + 1; } x0 = clamp(x0, 0, Math.max(0, S.channels - vis)); nav();
  const rows = Math.floor((h - HEAD) / RH), pr = P(), mid = Math.floor(rows / 2); topRow = pr.rows <= rows ? 0 : clamp(cur.r - mid, 0, pr.rows - rows); const b = box(), beat = S.beat; g.textBaseline = 'middle';
  for (let q = 0; q < rows + 1; q++) {
    const r = topRow + q; if (r >= pr.rows) break; const y = HEAD + q * RH; g.fillStyle = r % (beat * 4) === 0 ? '#2a3743' : r % beat === 0 ? '#202a34' : '#171d24'; g.fillRect(0, y, w, RH); if (r === cur.r) { g.fillStyle = editing ? '#5a3038' : '#34475a'; g.fillRect(0, y, w, RH); }
    if (live && st[2] === pat && st[3] === r && r !== cur.r) { g.fillStyle = '#f2b84b40'; g.fillRect(0, y, w, RH); } g.fillStyle = r % beat === 0 ? '#cbd6df' : '#8595a4'; g.fillText(String(r).padStart(3, ' '), 6, y + RH / 2 + 1);
    for (let c = x0; c < S.channels; c++) {
      const x = RN + (c - x0) * chw; if (x > w) break; const C = pr.c[r][c]; if (sel && r >= b.r0 && r <= b.r1 && c >= b.c0 && c <= b.c1) { g.fillStyle = '#4b8fc460'; g.fillRect(x, y, chw - 3, RH); }
      if (r === cur.r && c === cur.c) { g.fillStyle = '#f2b84b'; g.fillRect(x + 6 + COLX[cur.k] * CW - 1, y + 1, (cur.k ? 1 : 3) * CW + 2, RH - 2); }
      const T = (s, k, col) => { const on = r === cur.r && c === cur.c, ty = y + RH / 2 + 1; for (let i = 0; i < s.length; i++) { const cc = k === 0 ? 0 : COLX.indexOf(COLX[k] + i); g.fillStyle = on && cur.k === (k === 0 ? 0 : cc) ? '#231a05' : col; g.fillText(s[i], x + 6 + (COLX[k] + i) * CW, ty); } }, no = '#4d5b69', ic = hue(C.i || 0);
      T(noteName(C.n), 0, C.n ? (C.n >= CUT ? '#a3b1be' : C.i ? ic : '#e9eef2') : no); T(C.i ? hex(C.i) : '··', 1, C.i ? ic : no); T(C.v < 0 ? '··' : hex(C.v), 3, C.v < 0 ? no : C.v >= 52 ? '#ffd27a' : '#b9dcae'); for (const e of [0, 1]) T(C.f[e] ? C.f[e] + hex(C.p[e]) : '···', e ? 8 : 5, C.f[e] ? '#cbb8ee' : no);
    }
  }
  g.fillStyle = '#28313b'; g.fillRect(0, 0, w, HEAD); for (let c = x0; c < S.channels; c++) {
    const x = RN + (c - x0) * chw; if (x > w) break; const off = solo >= 0 ? solo !== c : muted >> c & 1; g.fillStyle = '#171d24'; g.fillRect(x, 22, chw - 3, 32); g.fillStyle = off ? '#7e8b98' : '#e9eef2'; g.fillText('Channel ' + (c + 1), x + 6, 12); g.fillStyle = solo === c ? '#f2b84b' : '#7e8b98'; g.fillText('S', x + chw - 36, 12); g.fillStyle = muted >> c & 1 ? '#ee8573' : '#7e8b98'; g.fillText('M', x + chw - 18, 12);
    g.strokeStyle = off ? '#56636f' : st && st[25 + c] ? hue(st[25 + c]) : '#56636f'; g.beginPath(); for (let i = 0; i < 128; i++) { const v = st ? st[57 + c * 128 + i] : 0, px = x + 2 + i * (chw - 7) / 127, py = 38 - clamp(v * 26, -15, 15); i ? g.lineTo(px, py) : g.moveTo(px, py); } g.stroke(); g.fillStyle = '#465463'; g.fillRect(x + chw - 3, HEAD, 1, h);
  }
  const C = cell(), kk = cur.k + '|' + JSON.stringify(C) + editing; if (kk !== lastKey) { lastKey = kk; colHint(C); } $('cpu').textContent = st && ctx ? `${st[5]} voices` : '';
}
let hintT = 0; function hint(t) { $('htext').textContent = t; hintT = performance.now() + 3500; lastKey = ''; }
function colHint(C) { if (performance.now() < hintT) { lastKey = ''; return; } const k = cur.k; let t = ''; if (k === 0) t = editing ? (C.n && C.n < CUT && PE.isS(S.inst[C.i]) && S.inst[C.i].p[1] < .5 ? `Slice ${C.n - 48} of ${S.inst[C.i].name}. ` : '') + 'Note: type on the keyboard as a piano. 1 releases, \\ cuts.' : 'Editing is off: play freely. Esc turns it on.'; else if (k < 3) t = 'Instrument' + (S.inst[C.i] ? ': ' + S.inst[C.i].name : ''); else if (k < 5) t = 'Volume 00 to 40. Empty plays at 30; 34 and up is an accent.'; else { const f = C.f[k < 8 ? 0 : 1]; t = f ? `${f}: ${FX[f][0]}${FX[f][1] ? ' (' + FX[f][1] + ')' : ''}` : 'Effect: ' + Object.entries(FX).map(([a, b]) => a + ' ' + b[0]).slice(0, 19).filter((_, i) => [3, 15, 17, 18, 9, 0, 4].includes(i)).join(', ') + ' … see Help'; } $('htext').textContent = t; }
function at(e) { const b = cv.getBoundingClientRect(), x = (e.clientX - b.left) / Z, y = (e.clientY - b.top) / Z, c = clamp(x0 + Math.floor((x - RN) / chw), 0, S.channels - 1), cx = (x - RN - (c - x0) * chw - 6) / CW; let k = 0; COLX.forEach((q, i) => { if (cx >= q - .3) k = i; }); return { y, x: x - RN - (c - x0) * chw, r: clamp(topRow + Math.floor((y - HEAD) / RH), 0, P().rows - 1), c, k }; }
let drag = false; cv.addEventListener('pointerdown', (e) => { $('wrap').focus(); const p = at(e); if (p.y < HEAD) { if (p.x > chw - 24) { muted ^= 1 << p.c; solo = -1; } else if (p.x > chw - 42) solo = solo === p.c ? -1 : p.c; mutes(); return; } follow = false; if (e.shiftKey) { if (!sel) sel = { r: cur.r, c: cur.c }; } else sel = null; Object.assign(cur, { r: p.r, c: p.c, k: p.k }); drag = true; cv.setPointerCapture(e.pointerId); });
cv.addEventListener('pointermove', (e) => { if (!drag) return; const p = at(e); if (p.r !== cur.r || p.c !== cur.c) { if (!sel) sel = { r: cur.r, c: cur.c }; cur.r = p.r; cur.c = p.c; } }); cv.addEventListener('pointerup', () => { drag = false; });
// which channels are in sight, and the way to the others
const shift = (d) => { x0 = clamp(x0 + d, 0, Math.max(0, S.channels - vis)); };
function setZoom(z) { Z = clamp(Math.round(z * 100) / 100, .6, 2.5); seenC = -1; try { localStorage.setItem('pftracker-zoom', Z); } catch { /* blocked */ } }
function nav() {
  const n = S.channels, last = Math.min(n, x0 + vis), live = playing && st ? Array.from({ length: n }, (_, c) => (st[25 + c] ? 1 : 0)).join('') : '', key = [x0, last, n, cur.c, Z, muted, solo].join(); if (key + live === navKey) return; navKey = key + live;
  const box = $('chs'); if (box.children.length !== n) box.replaceChildren(...Array.from({ length: n }, (_, c) => { const b = document.createElement('button'); b.textContent = c + 1; b.title = 'Go to channel ' + (c + 1); b.setAttribute('aria-label', b.title); b.tabIndex = -1; b.onclick = () => { cur.c = c; cur.k = 0; sel = null; seenC = -1; $('wrap').focus(); }; return b; }));
  [...box.children].forEach((b, c) => { b.classList.toggle('see', c >= x0 && c < last); b.classList.toggle('cur', c === cur.c); b.classList.toggle('live', live[c] === '1'); b.classList.toggle('off', solo >= 0 ? solo !== c : !!(muted >> c & 1)); });
  $('chpos').textContent = vis >= n ? `All ${n} channels` : `Channels ${x0 + 1}–${last} of ${n}`; $('chl').disabled = x0 <= 0; $('chr').disabled = last >= n; $('zpc').textContent = Math.round(Z * 100) + '%'; $('zout').disabled = Z <= .6; $('zin').disabled = Z >= 2.5;
}
let wheel = 0, wheelX = 0; cv.addEventListener('wheel', (e) => { e.preventDefault(); if (e.ctrlKey || e.metaKey) { setZoom(Z * Math.exp(-e.deltaY * .01)); return; } const dx = e.shiftKey ? e.deltaX || e.deltaY : e.deltaX; if (e.shiftKey || Math.abs(dx) > Math.abs(e.deltaY)) { wheelX += dx; const n = Math.trunc(wheelX / 60); if (n) { wheelX -= n * 60; shift(n); } return; } wheel += e.deltaY; const n = Math.trunc(wheel / 24); if (n) { wheel -= n * 24; follow = false; sel = null; cur.r = clamp(cur.r + n, 0, P().rows - 1); } }, { passive: false });
// ---- panels
function drawOrder() { $('order').replaceChildren(...S.order.map((p, i) => { const d = document.createElement('div'); d.className = (i === ord ? 'on ' : '') + (playing && st && st[1] === i ? 'now' : ''); d.setAttribute('role', 'option'); d.setAttribute('aria-selected', i === ord); d.innerHTML = `<span>${String(i + 1).padStart(2, '0')}</span><span>Pattern ${p}</span>`; d.onclick = () => { goTo(i); if (playing && playMode === 1) play(1); }; return d; })); const a = $('order').children[ord]; if (a) a.scrollIntoView({ block: 'nearest' }); }
function goTo(i) { ord = clamp(i, 0, S.order.length - 1); pat = S.order[ord]; cur.r = Math.min(cur.r, P().rows - 1); sel = null; drawOrder(); fields(); }
function fields() { $('title').value = S.title; $('bpm').value = S.bpm; $('swing').value = Math.round(S.swing * 100); $('rows').value = P().rows; $('nch').value = S.channels; }
function pick(d) { const k = Object.keys(S.inst).map(Number); if (!k.length) return; inst = k[(k.indexOf(inst) + d + k.length) % k.length]; drawInst(); }
function drawInst() { $('insts').replaceChildren(...Object.entries(S.inst).map(([n, i]) => { const d = document.createElement('div'); d.className = +n === inst ? 'on' : ''; d.setAttribute('role', 'option'); d.setAttribute('aria-selected', +n === inst); const a = document.createElement('span'), dot = document.createElement('i'), b = document.createElement('span'); a.textContent = hex(+n); dot.style.background = hue(+n); b.textContent = i.name; d.append(a, dot, b); d.onclick = () => { inst = +n; drawInst(); $('wrap').focus(); }; return d; })); const a = $('insts').querySelector('.on'); if (a) a.scrollIntoView({ block: 'nearest' }); panel(); }
const show = (p, v) => p[0].startsWith('Cutoff') || p[0] === 'High-pass' ? (v <= .001 && p[0] === 'High-pass' ? 'off' : (() => { const f = 20 * 2 ** (10 * v); return f < 1000 ? Math.round(f) + ' Hz' : (f / 1000).toFixed(1) + ' k'; })()) : p[0] === 'Time' && p[1] === 'Stretch' ? '×' + v.toFixed(2) : p[0] === 'Stroke rows' ? v.toFixed(1) : p[0] === 'Level' ? v.toFixed(1) + ' dB' : p[6] === 1 && !p[0].includes('rate') && p[0] !== 'Length' ? (v < 1 ? Math.round(v * 1000) + ' ms' : v.toFixed(2) + ' s') : p[0] === 'Unison' || p[0] === 'Slices' || p[0].endsWith('pitch') && p[3] <= 36 || p[0] === 'Tune' ? String(Math.round(v)) : Math.abs(p[3]) >= 20 ? v.toFixed(0) : v.toFixed(2);
function slider(p, get, set) {   // p: [name, group, lo, hi, default, choices, curve]
  const d = document.createElement('label'); d.className = 'par'; const s = document.createElement('span'); s.textContent = p[0]; d.append(s);
  if (p[5]) { const c = document.createElement('select'); p[5].split('|').forEach((t, i) => c.add(new Option(t, i))); c.value = Math.round(get()); c.onchange = () => set(+c.value); d.append(c); return d; }
  const whole = p[0] === 'Unison' || p[0] === 'Osc 2 pitch' || p[0] === 'Tune' || p[0] === 'Slices', to = (v) => p[6] ? Math.log(v / p[2]) / Math.log(p[3] / p[2]) : (v - p[2]) / (p[3] - p[2]), from = (x) => { const v = p[6] ? p[2] * (p[3] / p[2]) ** x : p[2] + x * (p[3] - p[2]); return whole ? Math.round(v) : v; };
  const r = document.createElement('input'), o = document.createElement('output'); r.type = 'range'; r.min = 0; r.max = 1; r.step = .002; r.value = to(get()); o.textContent = show(p, get()); r.oninput = () => { const v = from(+r.value); set(v); o.textContent = show(p, v); }; r.ondblclick = () => { set(p[4]); r.value = to(p[4]); o.textContent = show(p, p[4]); }; r.title = 'Double-click for the default'; d.append(r, o); return d;
}
function panel() {
  const I = S.inst[inst], el = $('panel'); el.replaceChildren(); if (!I) { el.textContent = 'Add a sound to start.'; return; } const K = kind(I), n = document.createElement('input'); n.className = 'name'; n.value = I.name; n.maxLength = 30; n.setAttribute('aria-label', 'Instrument name'); n.onchange = () => { mark(); I.name = n.value.trim() || K.label; push(); drawInst(); }; el.append(n); if (PE.isS(I)) PE.panel(el); let grp = '';
  K.par.forEach((p, i) => { if (p[0] === 'Sample') return; if (p[1] !== grp) { grp = p[1]; const h = document.createElement('h2'); h.textContent = grp; el.append(h); } const id = inst; el.append(slider(p, () => I.p[i], (v) => { mark(`p${id}.${i}`); I.p[i] = v; send({ t: 'param', inst: id, i, v }); push(); if (PE.isS(I)) PE.draw(); })); });
}
function shared() { const f = [[['Delay', '', .5, 16, 3, '', 0], 'delay', 0], [['Repeats', '', 0, .9, .45, '', 0], 'delay', 1], [['Tone', '', 0, 1, .6, '', 0], 'delay', 2], [['Reverb', '', 0, 1, .7, '', 0], 'reverb', 0], [['Damping', '', 0, 1, .4, '', 0], 'reverb', 1], [['Chorus', '', .05, 4, .5, '', 0], 'chorus'], [['Volume', '', -24, 6, -2, '', 0], 'master']]; $('fx').replaceChildren(...f.map(([p, k, i]) => slider(p, () => i === undefined ? S[k] : S[k][i], (v) => { mark('fx' + k + i); if (k === 'delay' && i === 0) v = Math.round(v * 2) / 2; if (i === undefined) S[k] = v; else S[k][i] = v; push(); }))); }
function all() { fields(); drawOrder(); if (!S.inst[inst]) inst = +Object.keys(S.inst)[0] || 1; drawInst(); shared(); }
function load(t, keep) { try { const s = read(t); if (keep && S) mark(); if (playing) stop(); if (S) PE.close(); S = s; ord = 0; pat = S.order[0]; cur = { r: 0, c: 0, k: 0 }; sel = null; muted = 0; solo = -1; inst = +Object.keys(S.inst)[0] || 1; mutes(); all(); push(); return true; } catch (e) { hint(e.message); return false; } }
const freePat = () => { let n = 0; while (S.pat[n]) n++; return n; }, blankish = () => { const s = songNew(); s.channels = 8; ['Glass sequence', 'Slow pad', 'Round bass', 'Reed flute', 'Acid 303', 'Kick', 'Clap', 'Closed hat', 'Open hat'].forEach((n, k) => { const b = BANK.find((q) => q.name === n); s.inst[k + 1] = { ...b, p: [...b.p] }; }); return write(s); };
function insertOrder(n) { if (n > 99) { hint('A song holds 100 patterns.'); return; } S.order.splice(ord + 1, 0, n); goTo(ord + 1); push(); }
function save(name, data, type) { const a = document.createElement('a'); a.href = URL.createObjectURL(new Blob([data], { type })); a.download = (S.title.replace(/[^\w -]+/g, '').trim() || 'song') + name; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 5000); }
function wire() {
  $('play').onclick = () => (playing ? stop() : play(1)); $('playpat').onclick = () => play(2); $('rec').onclick = () => { editing = !editing; $('rec').setAttribute('aria-pressed', editing); }; $('helpb').onclick = () => $('help').showModal();
  $('title').onchange = (e) => { mark(); S.title = e.target.value.trim().slice(0, 90) || 'untitled'; push(); }; $('bpm').onchange = (e) => { mark(); S.bpm = clamp(+e.target.value || 130, 32, 400); fields(); push(); }; $('swing').onchange = (e) => { mark(); S.swing = clamp(+e.target.value || 0, 0, 75) / 100; fields(); push(); };
  $('rows').onchange = (e) => { mark(); P().rows = clamp(Math.round(+e.target.value) || 64, 1, 256); cur.r = Math.min(cur.r, P().rows - 1); fields(); push(); }; $('nch').onchange = (e) => { mark(); S.channels = clamp(Math.round(+e.target.value) || 8, 1, 16); cur.c = Math.min(cur.c, S.channels - 1); fields(); push(); };
  $('oadd').onclick = () => { mark(); insertOrder(pat); }; $('onew').onclick = () => { mark(); const n = freePat(); if (n < 100) S.pat[n] = patNew(P().rows); insertOrder(n); }; $('odup').onclick = () => { mark(); const n = freePat(); if (n < 100) S.pat[n] = { rows: P().rows, c: P().c.map((r) => r.map(copyCell)) }; insertOrder(n); }; $('odel').onclick = () => { if (S.order.length < 2) { hint('A song needs at least one pattern.'); return; } mark(); S.order.splice(ord, 1); goTo(Math.min(ord, S.order.length - 1)); push(); };
  $('idel').onclick = () => { if (!S.inst[inst]) return; mark(); hint(`Removed ${S.inst[inst].name}. Undo brings it back.`); delete S.inst[inst]; all(); push(); };
  KINDS.forEach((k) => { const o = document.createElement('optgroup'); o.label = k.label; BANK.forEach((b, i) => { if (b.kind === k.id) o.append(new Option(b.name, i)); }); $('bank').append(o); }); $('bank').onchange = (e) => { const b = BANK[+e.target.value]; e.target.value = ''; if (!b) return; let n = 1; while (S.inst[n]) n++; if (n > 64) { hint('A song holds 64 instruments.'); return; } mark(); const c = { ...b, p: [...b.p] }; if (!PE.add(c)) return; delete c.part; S.inst[n] = c; inst = n; drawInst(); push(); $('wrap').focus(); };
  $('examples').onchange = async (e) => { const v = e.target.value; e.target.value = ''; if (v && load(await (await fetch(`songs/${v}.pft?v=1798065083`)).text(), true)) hint('Opened. Undo returns to your song.'); $('wrap').focus(); }; $('new').onclick = () => { if (load(blankish(), true)) hint('New song. Undo returns to the last one.'); $('wrap').focus(); };
  $('open').onclick = () => $('file').click(); $('file').onchange = async (e) => { const f = e.target.files[0]; if (f) load(await f.text(), true); e.target.value = ''; }; $('save').onclick = () => save('.pft', write(S), 'text/plain');
  $('wav').onclick = async () => { $('wav').disabled = true; if (!await PE.ready() || PE.bad()) { $('wav').disabled = false; return; } const w = new Worker('trk-render.js?v=1798065083'), b = $('wav'); b.disabled = true; w.onmessage = ({ data: m }) => { if (m.wav) { save('.wav', m.wav, 'audio/wav'); hint(`Exported ${Math.round(m.sec)} seconds.`); } else if (m.error) hint(m.error); else { b.textContent = `Rendering ${Math.round(m.sec)} s`; return; } b.textContent = 'Export WAV'; b.disabled = false; w.terminate(); }; w.onerror = () => { hint('The export failed.'); b.textContent = 'Export WAV'; b.disabled = false; }; w.postMessage({ module, bytes: enc.encode(write(S)), samples: PE.forExport() }); };
  const back = (f) => () => { f(); $('wrap').focus(); }; $('chl').onclick = back(() => shift(-Math.max(1, vis))); $('chr').onclick = back(() => shift(Math.max(1, vis))); $('zout').onclick = back(() => setZoom(Z / 1.2)); $('zin').onclick = back(() => setZoom(Z * 1.2));
  const wide = (on) => { document.body.classList.toggle('wide', on); $('wide').setAttribute('aria-pressed', on); try { localStorage.setItem('pftracker-wide', on ? 1 : ''); } catch { /* blocked */ } }; $('wide').onclick = back(() => wide(!document.body.classList.contains('wide'))); try { wide(!!localStorage.getItem('pftracker-wide')); } catch { /* blocked */ }
  $('fxhelp').tBodies[0].innerHTML = Object.entries(FX).map(([k, v]) => `<tr><td>${k}xx</td><td>${v[0]}${v[1] ? ': ' + v[1] : ''}</td></tr>`).join(''); addEventListener('blur', () => Object.keys(held).forEach((k) => noteKey(k, true))); new ResizeObserver(size).observe($('wrap'));
}
(async () => {
  PFPerf.mount({ el: $('perf'), load: () => (playing ? cpu : null), change: () => { const on = playing; stop(); PE.lost(); if (ctx) ctx.close(); ctx = node = null; if (on) play(playMode); } });
  $('hint').innerHTML = '<span id="htext"></span><span id="cpu"></span>'; wasmBytes = await (await fetch('trk.wasm?v=1798065083')).arrayBuffer(); module = await WebAssembly.compile(wasmBytes); const stub = new Proxy({}, { get: () => () => 0 }), x = (await WebAssembly.instantiate(module, { env: stub, wasi_snapshot_preview1: stub })).exports; x._initialize();
  const p = x.trkw_kinds(), m = new Uint8Array(x.memory.buffer, p); KINDS = JSON.parse(new TextDecoder().decode(m.subarray(0, m.indexOf(0)))); const B = read(await (await fetch('songs/bank.pft?v=1798065083')).text()); BANK = Object.values(B.inst); BANK.forEach((b) => { if (PE.isS(b)) b.part = B.parts[Math.round(b.p[0])]; }); wire();
  let t = null; const q = new URLSearchParams(location.search).get('song'); try { t = localStorage.getItem('pftracker-song'); } catch { /* blocked */ } const mine = t && load(t); if (!mine || q) load(await (await fetch(`songs/${/^[\w-]+$/.test(q || '') ? q : 'glasshouse'}.pft?v=1798065083`)).text(), mine);   // Undo brings the visitor's own song back
  size(); draw(); $('wrap').focus();
})().catch((e) => { document.body.insertAdjacentText('beforeend', 'PFTracker could not start: ' + e.message); });
