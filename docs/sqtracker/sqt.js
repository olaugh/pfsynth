// SQTracker in the browser: the screen and editor run here (sqt.wasm, the sqtw_ui_* exports); the engine runs in an
// AudioWorklet (sqt-worklet.js) and high-quality renders in a worker (sqt-render.js), each with its own copy of the
// same module. The song travels as .sqt text; the engine's status comes back as raw bytes.
'use strict';
const W = 640, H = 480;
const canvas = document.getElementById('screen'), g = canvas.getContext('2d'), img = g.createImageData(W, H), view = document.getElementById('view');
const small = document.createElement('canvas'), sg = small.getContext('2d'); small.width = W; small.height = H;   // the screen as the editor draws it; the page's canvas shows it larger
const fileInput = document.getElementById('file');
const BODY_FILES = ['violin', 'viola', 'cello', 'doublebass'];   // by instrument (sqt_song.h order)
let ex = null, wasmBytes = null, bodies = [], ctx = null, node = null, audioReady = false, starting = null;
let songDirty = true, autosaveAt = 0, cpu = -1, renderWorker = null, fileName = '';
const enc = new TextEncoder(), dec = new TextDecoder();

function wasi(getMem) {
  return new Proxy({}, { get: (t, k) => k === 'proc_exit' ? (c) => { throw new Error('wasm exit ' + c); }
    : k === 'fd_write' ? (fd, iovs, n, nw) => { const dv = new DataView(getMem().buffer); let s = '', tot = 0;
        for (let i = 0; i < n; i++) { const p = dv.getUint32(iovs + 8 * i, true), l = dv.getUint32(iovs + 8 * i + 4, true); s += dec.decode(new Uint8Array(getMem().buffer, p, l)); tot += l; }
        dv.setUint32(nw, tot, true); console.log(s); return 0; }
    : () => 0 });
}
const cstr = (p) => { const u = new Uint8Array(ex.memory.buffer); let e = p; while (u[e]) e++; return dec.decode(u.subarray(p, e)); };
function withString(s, f) { const b = enc.encode(s), p = ex.sqtw_alloc(b.length + 1); const u = new Uint8Array(ex.memory.buffer, p, b.length + 1); u.set(b); u[b.length] = 0; try { return f(p); } finally { ex.sqtw_free(p); } }
const songText = () => { const p = ex.sqtw_text(); return new Uint8Array(ex.memory.buffer, p, ex.sqtw_text_len()).slice(); };
const message = (m) => withString(m, (p) => ex.sqtw_ui_message(p));

function parseWav(buf) {                       // a float32 or 16-bit PCM WAV's first channel
  const dv = new DataView(buf); let p = 12, fmt = 0, ch = 1, bits = 16, data = 0, len = 0;
  while (p + 8 <= dv.byteLength) { const id = String.fromCharCode(dv.getUint8(p), dv.getUint8(p + 1), dv.getUint8(p + 2), dv.getUint8(p + 3)), sz = dv.getUint32(p + 4, true);
    if (id === 'fmt ') { fmt = dv.getUint16(p + 8, true); ch = dv.getUint16(p + 10, true); bits = dv.getUint16(p + 22, true); } else if (id === 'data') { data = p + 8; len = sz; } p += 8 + sz + (sz & 1); }
  const n = Math.floor(len / (bits / 8 * ch)), out = new Float32Array(n);
  for (let i = 0; i < n; i++) { const q = data + i * (bits / 8) * ch; out[i] = fmt === 3 ? dv.getFloat32(q, true) : dv.getInt16(q, true) / 32768; }
  return out;
}

async function atRate(x, sr) {                 // a body response at another sample rate, equally loud
  if (sr === 44100) return x; const n = Math.ceil(x.length * sr / 44100), c = new OfflineAudioContext(1, n, sr), b = c.createBuffer(1, x.length, 44100), s = c.createBufferSource(); b.copyToChannel(x, 0); s.buffer = b; s.connect(c.destination); s.start();
  return (await c.startRendering()).getChannelData(0).map((v) => v * 44100 / sr);
}
async function ensureAudio() {
  if (audioReady) return; if (starting) return starting;
  starting = (async () => {
    const t0 = performance.now(); message('starting the sound...');
    ctx = PFPerf.context({ sampleRate: 44100, latencyHint: PFPerf.slow() ? 'playback' : 'interactive' });
    await ctx.audioWorklet.addModule('sqt-worklet.js?v=1798068450');
    node = new AudioWorkletNode(ctx, 'sqt', { numberOfInputs: 0, outputChannelCount: [2] });
    node.connect(ctx.destination);
    const ready = new Promise((res, rej) => { node.port.onmessage = (e) => { if (e.data.type === 'ready') res(); else if (e.data.type === 'failed') rej(new Error(e.data.text)); else onWorklet(e.data); }; });
    node.port.postMessage({ type: 'init', bytes: wasmBytes, bodies: await Promise.all(bodies.map(async ([i, b]) => [i, await atRate(b, ctx.sampleRate)])) });
    await Promise.race([ready, new Promise((_, no) => { node.addEventListener('processorerror', () => no(new Error('the audio engine stopped'))); })]); node.port.onmessage = (e) => onWorklet(e.data);
    audioReady = true; songDirty = true; syncSong();
    const ms = Math.round(performance.now() - t0); console.log('SQTracker: sound ready in ' + ms + ' ms'); message(`sound ready (${ms} ms)`);
  })();
  starting.catch((e) => { console.error(e); if (ctx) ctx.close(); starting = ctx = node = null; message('the sound could not start: ' + e.message + '. Press a key to try again'); });
  return starting;
}
function onWorklet(m) {
  if (m.type === 'status') { new Uint8Array(ex.memory.buffer, ex.sqtw_ui_status(), ex.sqtw_status_size()).set(new Uint8Array(m.bytes)); if (m.cpu !== undefined) cpu = m.cpu; }
  else if (m.type === 'error') message(m.text);
}
function syncSong() { if (audioReady && songDirty) { node.port.postMessage({ type: 'song', text: songText() }); songDirty = false; } }

const env = {
  js_play(mode, pat, ord, row) { ensureAudio().then(() => { if (ctx.state !== 'running') ctx.resume(); syncSong(); node.port.postMessage({ type: 'play', mode, pat, ord, row }); }); },
  js_stop() { if (audioReady) node.port.postMessage({ type: 'stop' }); },
  js_changed() { setTimeout(() => { if (!ex.sqtw_ui_dirty()) fresh = true; }, 0);   /* New leaves an unedited song */ songDirty = true; autosaveAt = performance.now() + 800; if (audioReady) syncSong(); },
  js_audition_row(ord, row, player) { ensureAudio().then(() => { if (ctx.state !== 'running') ctx.resume(); syncSong(); node.port.postMessage({ type: 'arow', ord, row, player }); }); },
  js_audition(player, note, vel) { ensureAudio().then(() => { if (ctx.state !== 'running') ctx.resume(); syncSong(); node.port.postMessage({ type: 'audition', player, note, vel }); }); },
  js_save() { const title = cstr(ex.sqtw_ui_title()) || 'quartet', name = fileName || title.replace(/[^\w\- ]+/g, '').trim().replace(/\s+/g, '-') + '.sqt';
    download(new Blob([songText()], { type: 'text/plain' }), name); ex.sqtw_ui_saved(); message('saved ' + name + ' (downloaded)'); },
  js_open() { openBrowser(browsePath); },
  js_pick(i) { pickEntry(i); },
  js_render() { startRender(); },
  js_cpu() { return cpu; },
};
function download(blob, name) { const a = document.createElement('a'); a.href = URL.createObjectURL(blob); a.download = name; document.body.appendChild(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 4000); }

/* The autosave holds one song, the edited one. When another song is about to take its place, it moves to a list of the last five. */
let fresh = false; const stored = (k) => { try { return localStorage.getItem(k); } catch (e) { return null; } };
const earlier = () => { try { const l = JSON.parse(stored('sqtracker-earlier')); return Array.isArray(l) ? l.filter((t) => typeof t === 'string') : []; } catch (e) { return []; } };
const titleOf = (t) => (/^title (.*)$/m.exec(t) || [0, 'untitled'])[1];
function autosave() {
  autosaveAt = 0; if (fresh && !ex.sqtw_ui_dirty()) return; const t = dec.decode(songText()), was = stored('sqtracker-song');
  if (fresh && was && was !== t) { try { localStorage.setItem('sqtracker-earlier', JSON.stringify([was, ...earlier().filter((x) => x !== was)].slice(0, 5))); } catch (e) { message('this browser could not keep your earlier song'); } } fresh = false;
  try { localStorage.setItem('sqtracker-song', t); } catch (e) { message('no autosave: this browser refused it. Use Save'); }
}

/* the song browser: songs/index.json (made by build.sh) holds the bundled songs as a tree; plus the autosave and the computer */
let songIndex = null, browsePath = [], browseEntries = [];
let fetching;
async function catalog() {
  if (!songIndex) {
    fetching ||= fetch('songs/index.json', { cache: 'no-store' }).then(r => {
      if (!r.ok) throw Error('Could not load the demo list');
      return r.json();
    });
    try { songIndex = await fetching; } finally { fetching = null; }
  }
  return songIndex;
}
async function demos() {
  const menu = document.getElementById('demos');
  function add(node, group) {
    if (node.songs.length) {
      const opt = document.createElement('optgroup');
      opt.label = group;
      for (const s of node.songs) opt.append(new Option(s.title || s.file, s.file));
      menu.append(opt);
    }
    for (const dir of Object.keys(node.dirs).sort()) add(node.dirs[dir], dir[0].toUpperCase() + dir.slice(1));
  }
  try { add(await catalog(), 'Examples'); }
  catch { menu.options[0].textContent = 'Demo list unavailable'; return; }
  menu.disabled = false;
  menu.onchange = async () => {
    const opt = menu.selectedOptions[0], file = opt.value;
    if (!file) return;
    menu.value = '';
    if (ex.sqtw_ui_dirty() && !confirm('Open a demo and leave your current edits in autosave?')) return;
    menu.disabled = true;
    try { await openDemo(file, opt.text); } finally { menu.disabled = false; canvas.focus(); }
  };
}
async function openDemo(file, label) {
  try {
    const r = await fetch('songs/' + file);
    if (!r.ok) throw Error();
    if (loadText(await r.text(), 'opened ' + label)) {
      fileName = file.split('/').pop(); withString(fileName, p => ex.sqtw_ui_file(p));
    }
  } catch { message('Could not open ' + file); }
}
async function openBrowser(path) {
  try { await catalog(); } catch { path = []; }
  let node = songIndex || {}; for (const d of path) node = (node.dirs || {})[d] || { dirs: {}, songs: [] };
  browsePath = path; browseEntries = [];
  if (path.length) browseEntries.push({ kind: 'up', label: '../' });
  for (const d of Object.keys(node.dirs || {}).sort()) browseEntries.push({ kind: 'dir', name: d, label: d + '/' });
  for (const s of node.songs || []) browseEntries.push({ kind: 'song', file: s.file, label: s.title || s.file.split('/').pop() });
  let saved = null; try { saved = localStorage.getItem('sqtracker-song'); } catch (e) { /* no storage */ }
  if (!path.length && saved) browseEntries.push({ kind: 'autosave', label: '[Your autosaved song]' });
  if (!path.length) earlier().forEach((text) => browseEntries.push({ kind: 'earlier', text, label: `[Your earlier song: ${titleOf(text)}]` }));
  browseEntries.push({ kind: 'computer', label: '[From your computer...]' });
  withString('Open: songs/' + path.join('/'), (t) => withString(browseEntries.map((e) => e.label).join('\n'), (l) => ex.sqtw_ui_browse(t, l)));
}
async function pickEntry(i) {
  const e = browseEntries[i]; if (!e) return;
  if (e.kind === 'up') openBrowser(browsePath.slice(0, -1));
  else if (e.kind === 'dir') openBrowser([...browsePath, e.name]);
  else if (e.kind === 'computer') { fileInput.value = ''; fileInput.click(); }
  else if (e.kind === 'autosave') { try { loadText(localStorage.getItem('sqtracker-song'), 'your autosaved song'); fresh = false; } catch (err) { message('no autosave here'); } }
  else if (e.kind === 'earlier') loadText(e.text, 'your earlier song: ' + titleOf(e.text));
  else if (e.kind === 'song') await openDemo(e.file, e.label);
}

function loadText(text, label) {
  if (autosaveAt) autosave();
  const r = withString(text, (p) => ex.sqtw_ui_load(p));
  if (r) { message(label + ': ' + cstr(ex.sqtw_error())); return false; }
  fresh = true; autosaveAt = 0; songDirty = true; if (audioReady) { node.port.postMessage({ type: 'stop' }); syncSong(); } message(label); return true;
}
fileInput.addEventListener('change', async () => {
  const f = fileInput.files[0]; if (!f) return;
  if (loadText(await f.text(), 'opened ' + f.name)) { fileName = f.name; withString(f.name, (p) => ex.sqtw_ui_file(p)); }
});

function startRender() {
  if (!renderWorker) renderWorker = new Worker('sqt-render.js?v=1798068450');
  ex.sqtw_ui_progress(0);
  renderWorker.onmessage = (e) => {
    const m = e.data;
    if (m.type === 'progress') ex.sqtw_ui_progress(Math.min(m.p, 1));
    else if (m.type === 'done') { ex.sqtw_ui_progress(-1); const name = (fileName || cstr(ex.sqtw_ui_title()) || 'quartet').replace(/\.sqt$/, '').replace(/[^\w\- ]+/g, '').trim().replace(/\s+/g, '-') + '.wav';
      download(new Blob([m.wav], { type: 'audio/wav' }), name); message(`rendered ${name}: ${m.seconds.toFixed(0)} s, 24-bit, normalized from ${m.peak.toFixed(1)} dBFS (downloaded)`); }
    else if (m.type === 'error') { ex.sqtw_ui_progress(-1); message('render: ' + m.text); }
  };
  renderWorker.postMessage({ type: 'render', bytes: wasmBytes, bodies, text: songText() });
}

const CODES = { ArrowUp: 256, ArrowDown: 257, ArrowLeft: 258, ArrowRight: 259, PageUp: 260, PageDown: 261, Home: 262, End: 263, Tab: 264, Enter: 265, NumpadEnter: 265,
  Escape: 266, Backspace: 267, Delete: 268, Insert: 269, Space: 32, Comma: 44, Period: 46, Slash: 47, Semicolon: 59, BracketLeft: 91, BracketRight: 93, Backquote: 96,
  Minus: 45, Equal: 61, Quote: 39 };
function keyOf(code) {
  if (code in CODES) return CODES[code];
  if (/^Key[A-Z]$/.test(code)) return code.charCodeAt(3) + 32;
  if (/^Digit[0-9]$/.test(code)) return code.charCodeAt(5);
  const f = /^F([0-9]+)$/.exec(code); if (f && +f[1] <= 12) return 270 + +f[1] - 1;
  return 0;
}
window.addEventListener('keydown', (e) => {
  if (!ex) return;
  if ((e.ctrlKey || e.metaKey) && !e.altKey && ['Equal', 'Minus', 'Digit0', 'NumpadAdd', 'NumpadSubtract'].includes(e.code)) { e.preventDefault(); e.code === 'Digit0' ? setSize(0) : step(/Minus|Subtract/.test(e.code) ? -1 : 1); return; }
  if (e.target.id === 'demos') return;
  if (/^(SELECT|BUTTON)$/.test(e.target.tagName) && ['Space', 'Enter', 'Tab', 'ArrowUp', 'ArrowDown'].includes(e.code)) return;   // the page's own controls
  if (e.code === 'F9') { e.preventDefault(); (e.target === canvas || e.target === document.body ? document.getElementById('zout').disabled ? document.getElementById('zin') : document.getElementById('zout') : canvas).focus(); return; }   // Tab belongs to the tracker
  if (!starting) ensureAudio();                    // the first key starts the sound (it needs a user gesture)
  const key = keyOf(e.code); if (!key) return;
  const mods = (e.shiftKey ? 1 : 0) | (e.ctrlKey || e.metaKey ? 2 : 0) | (e.altKey ? 4 : 0);
  if ((mods & 2) && !['KeyS', 'KeyO', 'KeyZ', 'KeyC', 'KeyX', 'KeyV', 'KeyA', 'KeyF', 'KeyH', 'BracketLeft', 'BracketRight', 'Enter', 'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight'].includes(e.code)) return;
  e.preventDefault();
  const ch = e.key.length === 1 ? e.key.charCodeAt(0) : 0;
  ex.sqtw_ui_key(key, ch < 128 ? ch : 0, mods);
});
const pos = (e) => { const r = canvas.getBoundingClientRect(); return [Math.floor((e.clientX - r.left) * W / r.width), Math.floor((e.clientY - r.top) * H / r.height)]; };
canvas.addEventListener('mousedown', (e) => { if (!ex) return; if (!starting) ensureAudio(); canvas.focus(); const [x, y] = pos(e); ex.sqtw_ui_mouse(x, y, e.button === 2 ? 3 : 1, 1); e.preventDefault(); });
window.addEventListener('mouseup', (e) => { if (ex) { const [x, y] = pos(e); ex.sqtw_ui_mouse(x, y, e.button === 2 ? 3 : 1, 0); } });
canvas.addEventListener('contextmenu', (e) => e.preventDefault());
let wheelAcc = 0;
canvas.addEventListener('wheel', (e) => { if (!ex) return; if (e.shiftKey || Math.abs(e.deltaX) > Math.abs(e.deltaY)) return; /* sideways moves a magnified screen */ e.preventDefault(); wheelAcc += e.deltaY; while (Math.abs(wheelAcc) >= 40) { ex.sqtw_ui_wheel(wheelAcc > 0 ? 1 : -1); wheelAcc -= 40 * Math.sign(wheelAcc); } }, { passive: false });
window.addEventListener('beforeunload', (e) => { if (ex) autosave(); });

// the screen's size: 0 fits the window, else a scale; larger than the window, the page scrolls
const SIZES = [1, 1.25, 1.5, 2, 2.5, 3, 4]; let size = 0, scale = 1; try { size = Math.max(0, Math.min(4, +localStorage.getItem('sqtracker-size') || 0)); } catch (e) { /* no storage */ }
const fitted = () => Math.max(1, Math.min(view.offsetWidth / W, view.offsetHeight / H));
function fit() {
  const d = devicePixelRatio || 1; let s = size || fitted(); const whole = Math.floor(s * d + .001) / d; if (!size && whole >= 1 && s / whole < 1.04) s = whole; scale = s;
  const k = Math.max(1, Math.min(6, Math.ceil(s * d - .001))); if (canvas.width !== W * k) { canvas.width = W * k; canvas.height = H * k; } g.imageSmoothingEnabled = false;
  canvas.style.width = W * s + 'px'; canvas.style.height = H * s + 'px'; document.getElementById('zpc').textContent = Math.round(s * 100) + '%'; document.getElementById('zfit').setAttribute('aria-pressed', !size); document.getElementById('zout').disabled = s <= 1; document.getElementById('zin').disabled = s >= 4;
}
function setSize(v) { const cx = (view.scrollLeft + view.clientWidth / 2) / scale, cy = (view.scrollTop + view.clientHeight / 2) / scale; size = v; try { localStorage.setItem('sqtracker-size', size); } catch (e) { /* no storage */ } fit(); view.scrollLeft = cx * scale - view.clientWidth / 2; view.scrollTop = cy * scale - view.clientHeight / 2; canvas.focus({ preventScroll: true }); }
const step = (d) => { const n = d > 0 ? SIZES.find((v) => v > scale + .02) : [...SIZES].reverse().find((v) => v < scale - .02); if (n) setSize(n); };
document.getElementById('zout').onclick = () => step(-1); document.getElementById('zin').onclick = () => step(1); document.getElementById('zfit').onclick = () => setSize(0);
addEventListener('resize', fit);

let drawn = 0, lastCur = -1;
function frame(t) {
  if (PFPerf.slow() && t - drawn < 48) { requestAnimationFrame(frame); return; } drawn = t;
  const p = ex.sqtw_ui_frame(t / 1000), cu = ex.sqtw_ui_cursor();
  if (cu >= 0 && cu !== lastCur) { const x = (cu >> 8) * scale, w = (cu & 255) * scale; if (lastCur >= 0) { if (x < view.scrollLeft + 8) view.scrollLeft = x - 40 * scale; else if (x + w > view.scrollLeft + view.clientWidth - 8) view.scrollLeft = x + w + 40 * scale - view.clientWidth; } lastCur = cu; }
  img.data.set(new Uint8Array(ex.memory.buffer, p, W * H * 4)); sg.putImageData(img, 0, 0); g.drawImage(small, 0, 0, canvas.width, canvas.height);
  if (autosaveAt && t > autosaveAt) autosave();
  requestAnimationFrame(frame);
}

(async function boot() {
  fit();
  const file = await fetch('sqt.wasm?v=1798068450'); if (!file.ok) throw new Error(`sqt.wasm: ${file.status}`); wasmBytes = await file.arrayBuffer();
  let mem = null;
  const { instance } = await WebAssembly.instantiate(wasmBytes, { env, wasi_snapshot_preview1: wasi(() => mem) });
  ex = instance.exports; mem = ex.memory; ex._initialize(); ex.sqtw_ui_init();
  for (let i = 0; i < BODY_FILES.length; i++) {
    try { const r = await fetch('bodies/' + BODY_FILES[i] + '.wav', { cache: 'no-cache' }); if (r.ok) bodies.push([i, parseWav(await r.arrayBuffer())]); } catch (e) { /* no body: bare strings */ }
  }
  let saved = null; try { saved = localStorage.getItem('sqtracker-song'); } catch (e) { /* no storage */ }
  if (saved && loadText(saved, 'your last song (autosaved in this browser); Ctrl+N or New for an empty one')) fresh = false;
  else message(`Welcome to SQTracker. F1 help, Space play, Esc edit. ${bodies.length} body responses${bodies.length ? '' : ' (none found: bare strings)'}.`);
  PFPerf.mount({ el: document.getElementById('perf'), load: () => (audioReady && cpu >= 0 ? cpu : null), change: async () => { const was = ctx; if (starting) await starting; if (audioReady) { node.port.postMessage({ type: 'stop' }); ctx.close(); } audioReady = false; starting = ctx = node = null; cpu = -1; canvas.focus(); if (was) ensureAudio(); } });
  demos(); canvas.focus(); requestAnimationFrame(frame);
})().catch((e) => { console.error(e); document.getElementById('note').textContent = 'SQTracker could not start (' + e.message + '). Check the connection and reload the page.'; });
