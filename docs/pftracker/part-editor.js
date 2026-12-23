// The sampler's written parts on the page: keeps every part's recording up to date (played by part-worker.js), draws it with its slices, and
// edits it in place of the pattern: a step grid for the drums, a small tracker for the others. Shares trk.js's globals.
'use strict';
const PE = (() => {
  let W = null, asked = {}, waiting = new Map(), failed = new Map(), open = 0, at = { s: 0, k: 0 }, src = null, loopAt = 0, heardN = 0, paint = null, timer = 0; const recs = {}, SL = { sample: 0, mode: 1, slices: 2, tune: 3, fine: 4 }, idx = (I, n) => KINDS.find((k) => k.id === I.kind).par.findIndex((p) => p[0] === n);
  const isS = (I) => I && (I.kind === 'sampler' || I.kind === 'turntable'), slot = (I) => Math.round(I.p[SL.sample]), part = () => S.parts[open], el = (t, c, x) => { const e = document.createElement(t); if (c) e.className = c; if (x !== undefined) e.textContent = x; return e; };
  // ---- recordings
  function worker() {
    if (W) return W; W = new Worker('part-worker.js?v=1798065083', { type: 'module' }); W.onerror = () => { for (const k of waiting.keys()) failed.set(k, 1); waiting.clear(); hint('The sampler could not start its players.'); };
    W.onmessage = ({ data: m }) => {
      if (m.k === 0) { if (!m.error && +m.key === heardN) sound(m); return; }
      if (asked[m.k] !== m.key) return; waiting.delete(m.k); if (m.error) { failed.set(m.k, 1); hint(m.error); draw(); return; }
      recs[m.k] = { l: m.l, r: m.r, sr: m.sr, key: m.key }; give(m.k); draw(); if (src && open === m.k) start(true);
    }; return W;
  }
  function sync() {     // after every change to the song: play again whatever part changed
    clearTimeout(timer); timer = 0; for (const [k, p] of Object.entries(S.parts)) { const key = PFParts.key(p); if (asked[k] === key) continue; asked[k] = key; failed.delete(+k); waiting.set(+k, 1); worker().postMessage({ k: +k, key, part: p }); }
    for (const k of Object.keys(asked)) if (!S.parts[k]) { delete asked[k]; delete recs[k]; waiting.delete(+k); failed.delete(+k); send({ t: 'sample', k: +k, n: 0 }); } draw();
  }
  const soon = () => { clearTimeout(timer); timer = setTimeout(sync, 160); };
  async function ready(wanted = () => true) {   // until every part is recorded or has failed; false: cancelled
    sync(); const n = waiting.size; let said = -1; for (let i = 0; waiting.size; i++) { if (!wanted()) return false; if (said !== waiting.size || i % 40 === 0) hint(`The players are recording the samples: ${Math.max(0, n - waiting.size)} of ${n} done`); said = waiting.size; await new Promise((r) => setTimeout(r, 50)); }
    if (n && !failed.size) hint('The samples are ready.'); if (failed.size) { hint(`Sample ${[...failed.keys()].join(', ')} could not be recorded. Change it, or reload the page to try again.`); } return wanted();
  }
  const bad = () => failed.size > 0;
  async function atRate(o, sr) { if (sr >= 40000) return o; const c = new OfflineAudioContext(o.r ? 2 : 1, Math.round(o.l.length * sr / o.sr), sr), b = buffer(c, o), s = c.createBufferSource(); s.buffer = b; s.connect(c.destination); s.start(); const q = await c.startRendering(); return { l: q.getChannelData(0), r: o.r && q.getChannelData(1), sr }; }
  async function give(k) { if (!ctx || !node || !recs[k]) return; const to = node, was = recs[k], o = await atRate(was, ctx.sampleRate); if (node !== to || recs[k] !== was) return; const l = o.l.slice(), r = o.r ? o.r.slice() : null; send({ t: 'sample', k: +k, n: l.length, sr: o.sr, grid: S.parts[k] ? S.parts[k].steps : 0, l, r }, r ? [l.buffer, r.buffer] : [l.buffer]); }
  const giveAll = () => Object.keys(recs).forEach(give), forExport = () => Object.entries(recs).map(([k, o]) => ({ k: +k, l: o.l, r: o.r, sr: o.sr, grid: S.parts[k] ? S.parts[k].steps : 0 }));
  // ---- hearing a part by itself
  const buffer = (c, o) => { const b = c.createBuffer(o.r ? 2 : 1, o.l.length, o.sr); b.copyToChannel(o.l, 0); if (o.r) b.copyToChannel(o.r, 1); return b; };
  function out() { const g = ctx.createGain(); g.gain.value = .5; g.connect(ctx.destination); return g; }
  async function sound(o) { await audio(); const s = ctx.createBufferSource(); s.buffer = buffer(ctx, o); s.connect(out()); s.start(); }
  function start(keep) { const o = recs[open]; if (!o) return; const from = keep && src ? (ctx.currentTime - loopAt) % src.buffer.duration : 0, was = src; src = ctx.createBufferSource(); src.buffer = buffer(ctx, o); src.loop = true; src.connect(out()); const p = from % src.buffer.duration; loopAt = ctx.currentTime - p; src.start(0, p); if (was) was.stop(); playText(); }
  function halt() { if (src) src.stop(); src = null; playText(); mark2(-1); } const playText = () => { const b = $('pplay'); if (b) { b.textContent = src ? 'Stop' : 'Play part'; b.classList.toggle('on', !!src); } };
  async function toggle() { if (src) { halt(); return; } if (playing) stop(); await audio(); if (await ready()) start(); }
  function hear(d, n) { const p = part(), q = PFParts.blank(p.player); Object.assign(q, { bpm: 100, beat: 4, steps: 3, take: p.take, set: { ...p.set }, d, n }); worker().postMessage({ k: 0, key: String(++heardN), part: q }); }
  // ---- the recording with its slices, in the instrument panel
  function wave(cv, o, n) {
    const d = devicePixelRatio || 1, w = cv.clientWidth, h = cv.clientHeight; if (!w) return; cv.width = w * d; cv.height = h * d; const g = cv.getContext('2d'); g.scale(d, d); g.fillStyle = '#171d24'; g.fillRect(0, 0, w, h);
    if (!o) { g.fillStyle = '#a3b1be'; g.font = '12px system-ui'; g.fillText('Recording…', 8, h / 2 + 4); return; } g.fillStyle = '#f2b84b'; const N = o.l.length; for (let x = 0; x < w; x++) { let a = 0; for (let i = Math.floor(x * N / w), e = Math.floor((x + 1) * N / w); i < e; i += 4) a = Math.max(a, Math.abs(o.l[i])); a = Math.max(.5, a * h * .47); g.fillRect(x, h / 2 - a, 1, 2 * a); }
    g.fillStyle = '#e9eef2a0'; for (let i = 1; i < n; i++) g.fillRect(Math.round(i * w / n), 0, 1, h);
  }
  function draw() { const I = S.inst[inst], c = $('wave'); if (c && isS(I)) wave(c, waiting.has(slot(I)) ? null : recs[slot(I)], I.p[SL.mode] < .5 ? Math.round(I.p[SL.slices]) : 1); const p = $('pwave'); if (p && open) wave(p, waiting.has(open) ? null : recs[open], part() ? part().steps / part().beat : 1); }
  const freeSlot = () => { for (let k = 1; k <= 32; k++) if (!S.parts[k]) return k; return 0; };
  function panel(box) {      // the top of a sampler's panel
    const I = S.inst[inst], id = inst, k = slot(I), sel2 = el('select'), row = el('div', 'row'), w = el('canvas'); w.id = 'wave'; w.title = 'Click a slice to hear it'; sel2.setAttribute('aria-label', 'Sample');
    for (const [n, p] of Object.entries(S.parts)) sel2.add(new Option(`${n}  ${p.name} (${PFParts.PLAYERS[p.player].toLowerCase()})`, n)); const g = el('optgroup'); g.label = 'New, played by'; for (const [q, n] of Object.entries(PFParts.PLAYERS)) g.append(new Option(n, 'new ' + q)); sel2.append(g); if (S.parts[k]) sel2.value = k; else sel2.selectedIndex = -1;
    sel2.onchange = () => { mark(); let n = +sel2.value; if (!n) { n = freeSlot(); if (!n) { hint('A song holds 32 samples.'); return; } S.parts[n] = PFParts.blank(sel2.value.slice(4)); S.parts[n].bpm = S.bpm; } I.p[SL.sample] = n; push(); drawInst(); if (!S.parts[n].d && !S.parts[n].n || sel2.value.startsWith('new')) edit(n); else if (open) edit(n); };
    const b = (t, f, tip) => { const x = el('button', '', t); x.title = tip; x.onclick = f; x.disabled = !S.parts[k]; row.append(x); return x; };
    b(open === k && open ? 'Close part' : 'Edit part', () => (open === k ? close() : edit(k)), 'Change what is played; it is recorded again as you edit').className = 'go';
    b('Match tempo', () => { const st = I.kind === 'sampler' && I.p[idx(I, 'Stretch')] > .5; if (st) { mark(); I.p[idx(I, 'Time')] = clamp(S.parts[k].bpm / S.bpm, .25, 16); push(); drawInst(); return; } const t = 12 * Math.log2(S.bpm / S.parts[k].bpm); if (Math.abs(t) > 24) { hint('The tempos are too far apart to match by speed.'); return; } mark(); I.p[SL.tune] = Math.round(t); I.p[SL.fine] = t - Math.round(t); push(); drawInst(); }, 'Speeds the recording up or down until it fits the song: pitch and all, or by its Stretch if that is on');
    b('Write slices', () => slicesOut(id), 'Puts the slices in order into this channel, from the cursor');
    w.onpointerdown = async (e) => { const i = Math.floor(e.offsetX / w.clientWidth * (I.p[SL.mode] < .5 ? Math.round(I.p[SL.slices]) : 1)), m = I.p[SL.mode] < .5 ? 48 + i : 60; await audio(); send({ t: 'key', inst: id, note: m, vel: .75 }); hint(m === 60 && I.p[SL.mode] >= .5 ? 'C-4 plays it as recorded' : `Slice ${i + 1} is ${noteName(m + 1)}`); addEventListener('pointerup', () => send({ t: 'key', inst: id, note: m, vel: 0 }), { once: true }); };
    box.append(sel2, w, row); if (I.kind === 'turntable') box.append(deck(id)); requestAnimationFrame(draw);
  }
  // ---- a record to put a hand on
  function deck(id) {
    const c = el('canvas'); c.id = 'deck'; c.title = 'Drag the record to scratch it'; let a = 0, v = 0, grab = null, on = false, lastA = 0, lastT = 0, then = performance.now();
    const ang = (e) => { const b = c.getBoundingClientRect(); return Math.atan2(e.clientY - b.top - b.height / 2, e.clientX - b.left - b.width / 2); }, HALF = Math.PI * 2 * 33.333 / 60, say = (held, s) => send({ t: 'hand', inst: id, held, v: s });
    c.onpointerdown = async (e) => { c.setPointerCapture(e.pointerId); lastA = ang(e); lastT = performance.now(); grab = 0; await audio(); if (!on) { send({ t: 'key', inst: id, note: S.inst[id].p[1] < .5 ? 48 : 60, vel: .75 }); on = true; stopB.disabled = false; } if (grab !== null) say(1, 0); };
    c.onpointermove = (e) => { if (grab === null) return; const q = ang(e), t = performance.now(); let d = q - lastA; d -= Math.round(d / (2 * Math.PI)) * 2 * Math.PI; if (t - lastT < 4) return; const s = clamp(d / HALF / ((t - lastT) / 1000), -12, 12); grab = .5 * grab + .5 * s; a += d; lastA = q; lastT = t; say(1, grab); };
    c.onpointerup = c.onpointercancel = () => { grab = null; say(0, 0); };
    const wrap = el('div', 'deckbox'), stopB = el('button', '', 'Stop the record'); stopB.disabled = true; stopB.onclick = () => { send({ t: 'key', inst: id, note: S.inst[id].p[1] < .5 ? 48 : 60, vel: 0 }); on = false; stopB.disabled = true; }; wrap.append(c, stopB);
    const spin = (now) => { if (!c.isConnected) { if (on) send({ t: 'key', inst: id, note: S.inst[id] && S.inst[id].p[1] < .5 ? 48 : 60, vel: 0 }); return; } requestAnimationFrame(spin); const dt = Math.min(.05, (now - then) / 1000); then = now; if (grab !== null && now - lastT > 40 && grab !== 0) { grab = 0; say(1, 0); } v += ((on && grab === null ? 1 : 0) - v) * Math.min(1, dt * 12); if (grab === null) a += v * HALF * dt;
      const d = devicePixelRatio || 1, W2 = 150; if (c.height !== W2 * d) { c.width = c.height = W2 * d; } const g = c.getContext('2d'); g.setTransform(d, 0, 0, d, 0, 0); g.clearRect(0, 0, W2, W2); g.translate(W2 / 2, W2 / 2); g.rotate(a); const disc = (r, f) => { g.fillStyle = f; g.beginPath(); g.arc(0, 0, r, 0, 7); g.fill(); }; disc(74, '#0c1014'); g.strokeStyle = '#26303a'; g.lineWidth = 1; for (let r = 32; r < 72; r += 4) { g.beginPath(); g.arc(0, 0, r, 0, 7); g.stroke(); } g.fillStyle = '#e9eef238'; for (const o of [.4, 3.5]) { g.beginPath(); g.moveTo(0, 0); g.arc(0, 0, 73, o, o + .22); g.fill(); } disc(26, '#f2b84b'); g.fillStyle = '#231a05'; g.fillRect(6, -2, 17, 4); disc(2.5, '#28313b'); }; requestAnimationFrame(spin); return wrap;
  }
  function slicesOut(id) { const I = S.inst[id], p = S.parts[slot(I)], n = Math.round(I.p[SL.slices]), gap = p.steps / p.beat * S.beat / n; mark(); I.p[SL.mode] = 0; let last = -1; for (let i = 0; i < n; i++) { const r = cur.r + Math.round(i * gap); if (r >= P().rows) break; if (r === last) continue; last = r; Object.assign(cell(r, cur.c), { n: 49 + i, i: id }); } push(); close(); drawInst(); hint('Written. Move, repeat or reverse them (effect E) to chop the part.'); }
  // ---- the part editor
  function edit(k) { if (open !== k) halt(); open = k; at = { s: 0, k: 0 }; $('wrap').hidden = true; $('part').hidden = false; build(); panel2(); $('pgrid').focus(); }
  function close() { if (!open) return; halt(); open = 0; $('part').hidden = true; $('wrap').hidden = false; panel2(); $('wrap').focus(); } const panel2 = () => drawInst();
  function change(key, f) { mark(key); f(part()); push(); }
  function field(t, input) { const l = el('label', '', t + ' '); l.append(input); return l; }
  function numb(v, lo, hi, f) { const i = el('input'); i.type = 'number'; i.min = lo; i.max = hi; i.value = v; i.onchange = () => { const x = clamp(Math.round(+i.value) || lo, lo, hi); i.value = x; f(x); }; return i; }
  function choice(list, v, f) { const s = el('select'); list.forEach(([n, x]) => s.add(new Option(n, x))); s.value = v; s.onchange = () => { f(s.value); $('pgrid').focus(); }; return s; }
  function build() {
    const p = part(), box = $('part'); if (!p) { close(); return; } const head = el('div', 'phead'), name = el('input', 'name'); name.value = p.name; name.maxLength = 30; name.setAttribute('aria-label', 'Part name'); name.onchange = () => { change('', () => (p.name = name.value.trim() || PFParts.PLAYERS[p.player])); panel2(); };
    const play2 = el('button', 'go', 'Play part'); play2.id = 'pplay'; play2.title = 'Space'; play2.onclick = toggle; const shut = el('button', '', 'Back to the pattern'); shut.onclick = close; const again = el('button', '', 'Another take'); again.title = 'The same notes played again, with different small imperfections'; again.onclick = () => { change('take', () => (p.take = p.take % 999 + 1)); build(); };
    const dbl = el('button', '', 'Double'); dbl.title = 'Twice as long, with the second half a copy'; dbl.disabled = p.steps > 64; dbl.onclick = () => { change('', () => { for (const i in p.d) p.d[i] = p.d[i].slice(0, p.steps).padEnd(p.steps, '.').repeat(2); for (const s of Object.keys(p.n).map(Number)) if (s < p.steps) p.n[s + p.steps] = { n: [...p.n[s].n], m: p.n[s].m }; else delete p.n[s]; p.steps *= 2; }); build(); };
    head.append(play2, name, field('Player', choice(Object.entries(PFParts.PLAYERS).map(([q, n]) => [n, q]), p.player, (q) => { change('', () => { const n = PFParts.blank(q); p.set = n.set; if (p.name === PFParts.PLAYERS[p.player]) p.name = n.name; p.player = q; }); build(); panel2(); })), field('Tempo', numb(p.bpm, 40, 260, (v) => change('', () => (p.bpm = v)))), field('Steps', numb(p.steps, 1, 128, (v) => { change('', () => (p.steps = v)); at.s = Math.min(at.s, v - 1); build(); })), field('to a beat', choice([2, 3, 4, 6, 8].map((n) => [n, n]), p.beat, (v) => { change('', () => (p.beat = +v)); build(); })), dbl, again, shut);
    const set = el('div', 'phead'); for (const [id, label, names] of PFParts.opts(p.player)) set.append(field(label, choice(names.map((n, i) => [n, i]), p.set[id], (v) => change('', () => (p.set[id] = +v)))));
    const w = el('canvas'); w.id = 'pwave'; const grid = el('div', p.player === 'drums' ? 'dgrid' : 'ngrid'); grid.id = 'pgrid'; grid.tabIndex = 0; grid.setAttribute('role', 'application'); grid.setAttribute('aria-label', 'Part editor');
    if (p.player === 'drums') { grid.style.gridTemplateColumns = `70px repeat(${p.steps}, minmax(11px, 1fr))`; [11, 10, 9, 8, 7, 5, 6, 4, 2, 3, 1, 0].forEach((i) => { const b = el('button', 'pad', PFParts.LABELS[i]); b.onclick = () => hear({ [i]: 'X' }, {}); grid.append(b); for (let s = 0; s < p.steps; s++) { const c = el('i', 'st'); c.dataset.i = i; c.dataset.s = s; if (s % p.beat === 0) c.classList.add('bt'); if (s % (4 * p.beat) === 0) c.classList.add('br'); grid.append(c); } }); grid.onpointerdown = (e) => dab(e, true); grid.onpointerover = (e) => dab(e, false); }
    else {
      grid.style.gridTemplateRows = `repeat(${Math.min(p.steps, 4 * p.beat)}, 21px)`; for (let s = 0; s < p.steps; s++) { const r = el('div', 'nr' + (s % p.beat === 0 ? ' bt' : '')); r.dataset.s = s; r.append(el('b', '', String(s)));
        for (let k = 0; k < 4; k++) { const c = el('span'); c.dataset.k = k; r.append(c); } grid.append(r); } grid.onpointerdown = (e) => { const r = e.target.closest('.nr'); if (!r) return; at = { s: +r.dataset.s, k: +(e.target.dataset.k || 0) }; cells(); };
      const m = el('div', 'phead'); m.id = 'pmarks'; for (const [c, t] of PFParts.marks(p.player)) { const b = el('button', '', t); b.dataset.m = c; b.title = `Key ${c} in the last column`; b.onclick = () => { flip(c); grid.focus(); }; m.append(b); } set.append(m);
    }
    box.replaceChildren(head, set, w, grid, el('p', 'fine', p.player === 'drums' ? 'Click a step for a hit, again for an accent, again for a ghost note, again to clear it. Drag to paint. Click a name to hear it.' : 'Type on the keyboard as a piano (the Octave above applies). Shift adds a note to the chord, up to three. 1 stops the sound. A note lasts until the next one.')); cells(); playText(); draw();
  }
  function cells() {
    const p = part(); if (!p) return; const g = $('pgrid'); if (p.player === 'drums') { g.querySelectorAll('.st').forEach((c) => { const v = (p.d[c.dataset.i] || '')[c.dataset.s]; c.dataset.v = v === 'X' || v === 'x' || v === 'o' ? v : ''; }); return; }
    g.querySelectorAll('.nr').forEach((r) => { const s = +r.dataset.s, c = p.n[s]; for (let k = 0; k < 4; k++) { const e = r.children[k + 1]; e.textContent = k === 3 ? (c && c.m) || '·' : c ? (c.n.length ? (c.n[k] !== undefined ? PFParts.name(c.n[k]) : '···') : k ? '···' : '===') : '···'; e.className = (s === at.s && k === at.k ? 'cu ' : '') + (c && (k === 3 ? c.m : k < c.n.length || !k && !c.n.length) ? 'on' : ''); } });
    const e = g.querySelector('.cu'); if (e) e.scrollIntoView({ block: 'nearest', inline: 'nearest' }); const c = p.n[at.s]; document.querySelectorAll('#pmarks button').forEach((b) => { b.disabled = !c || !c.n.length; b.setAttribute('aria-pressed', !!c && c.m.includes(b.dataset.m)); });
  }
  function dab(e, first) { const c = e.target; if (!c.classList.contains('st')) return; if (first) { e.preventDefault(); $('pgrid').focus(); const v = c.dataset.v; paint = v === '' ? 'x' : v === 'x' ? 'X' : v === 'X' ? 'o' : '.'; mark(); addEventListener('pointerup', () => { paint = null; }, { once: true }); } if (paint === null) return; const p = part(), i = c.dataset.i, a = [...(p.d[i] || '').padEnd(p.steps, '.')]; a[c.dataset.s] = paint; p.d[i] = a.join(''); c.dataset.v = paint === '.' ? '' : paint; push(); if (first && paint !== '.' && !src) hear({ [i]: paint }, {}); }
  function flip(m) { const c = part().n[at.s]; if (!c || !c.n.length) return; change('', () => { c.m = c.m.includes(m) ? c.m.replace(m, '') : c.m + m; }); cells(); if (!src) hear({}, { 0: { n: c.n, m: c.m.replace(/[~g]/g, '') } }); }
  const go = (d) => { at.s = (at.s + d + part().steps) % part().steps; cells(); };
  function key(e) {      // true: handled here, not by the pattern
    if (!open) return false; const k = e.key, p = part(), t = e.target; if (/^F[5-8]$/.test(k)) { halt(); return false; } if (t.matches('input:not([type=range]),select,textarea')) { if (k === 'Escape' || k === 'Enter') { $('pgrid').focus(); return true; } return false; }
    if (e.metaKey || e.ctrlKey) return !/^[zyso]$/i.test(k); if (t.tagName === 'BUTTON' && (k === ' ' || k === 'Enter')) return true; const eat = () => { e.preventDefault(); return true; };
    if (k === ' ') { if (!e.repeat) toggle(); return eat(); } if (k === 'Escape') { close(); return eat(); } if (k === 'Tab' || k === 'Shift') return true; if (p.player === 'drums') return true;
    const bar = 4 * p.beat; if (k === 'ArrowUp') go(-1); else if (k === 'ArrowDown') go(1); else if (k === 'PageUp') go(-bar % p.steps); else if (k === 'PageDown') go(bar % p.steps); else if (k === 'Home') go(-at.s); else if (k === 'End') go(p.steps - 1 - at.s);
    else if (k === 'ArrowLeft' || k === 'ArrowRight') { let q = at.k + (k === 'ArrowRight' ? 1 : -1); if (q < 0 || q > 3) { at.s = (at.s + (q < 0 ? -bar : bar) + p.steps * 2) % p.steps; q = q < 0 ? 3 : 0; } at.k = q; cells(); }
    else if (k === 'Delete' || k === 'Backspace') { change('', () => { const c = p.n[at.s]; if (c && at.k === 3) c.m = ''; else if (c && c.n.length > 1 && at.k < c.n.length) c.n.splice(at.k, 1); else delete p.n[at.s]; }); cells(); if (at.k !== 3) go(1); }
    else if (at.k === 3 && PFParts.marks(p.player).some((m) => m[0] === k)) flip(k);
    else if (e.code === 'Digit1' || e.code === 'Backquote') { change('', () => (p.n[at.s] = { n: [], m: '' })); go(clamp(+$('step').value || 0, 0, 16)); }
    else if (e.code in KEYS && at.k < 3) { if (e.repeat) return true; const [lo, hi] = PFParts.range(p); let m = 12 * (+$('oct').value + 1) + KEYS[e.code]; if (m < lo || m > hi) hint(`${PFParts.name(m)} is outside the ${PFParts.PLAYERS[p.player].toLowerCase()}'s range, so it moves by octaves.`); while (m < lo) m += 12; while (m > hi) m -= 12; let c = p.n[at.s]; change('', () => { if (!c || !c.n.length) c = p.n[at.s] = { n: [m], m: c ? c.m : '' }; else if (e.shiftKey && c.n.length < 3 && !c.n.includes(m)) c.n.push(m); else c.n[Math.min(at.k, c.n.length - 1)] = m; }); if (!src) hear({}, { 0: { n: c.n, m: '' } }); if (e.shiftKey) cells(); else go(clamp(+$('step').value || 0, 0, 16)); }
    else return true; return eat();
  }
  let lit = -1; function mark2(s) { if (s === lit) return; lit = s; const g = $('pgrid'); if (!g) return; g.querySelectorAll('.now').forEach((e) => e.classList.remove('now')); if (s >= 0) g.querySelectorAll(`[data-s="${s}"]`).forEach((e) => e.classList.add('now')); }
  function frame() { if (src && open) { const p = part(); mark2(Math.floor((ctx.currentTime - loopAt) % src.buffer.duration / src.buffer.duration * p.steps)); } }
  function add(b) {     // a sound from the bank brings its part along
    if (!isS(b)) return true; const n = freeSlot(); if (!n) { hint('A song holds 32 samples.'); return false; } const q = {}; PFParts.write(1, b.part).slice(1).forEach((l) => { q.p = q.p || PFParts.blank(b.part.player); PFParts.line(q.p, l); }); q.p.name = b.part.name; S.parts[n] = q.p; b.p[SL.sample] = n; return true;
  }
  return { sync, soon, ready, bad, giveAll, forExport, panel, draw, isS, key, frame, add, close, halt, restored: () => { if (open) { if (S.parts[open]) build(); else close(); } }, lost: () => { src = null; playText(); }, get open() { return open; } };
})();
