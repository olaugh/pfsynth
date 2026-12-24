// PFScratch: the page. A scratch is two rows of numbers, 192 a beat: where the needle is on the record (seconds into the sound) and the fader level (0 to 1).
import { Engine, TPB, FREE, wasmImports } from './scratch-engine.js?v=1798068338';
const $ = (i) => document.getElementById(i), clamp = (v, a, b) => Math.max(a, Math.min(b, v)), el = (t, x, c) => { const e = document.createElement(t); if (x !== undefined) e.textContent = x; if (c) e.className = c; return e; };
const TOOLS = [['Draw', 0, 'Freehand: drag the line'], ['Baby', 1, 'Push and pull with the fader open'], ['Forward', 2, 'Only the push is heard'], ['Backward', 3, 'Only the pull is heard'], ['Stab', 12, 'The start of the push, cut short'], ['Chirp', 4, 'The fader hides the turn: the start of the push, the end of the pull'], ['Tear', 9, 'The pull halts half way and goes on'], ['Transformer', 5, 'The fader chops a push and a pull into pieces'], ['1-click flare', 6, 'One quick cut in each direction'], ['2-click flare', 7, 'Two quick cuts in each direction'], ['Crab', 8, 'Four fingers roll the fader during the push'], ['Drag', 13, 'A long slow push, a quick silent return'], ['Scribble', 10, 'Tiny movements from a tensed arm, 20 turns a second'], ['Hydroplane', 11, 'A finger skips over the surface, 30 times a second'], ['Let it play', -1, 'The hand lets go and the record runs'], ['Hold', -2, 'The hand holds still, the fader shut']];
const id = Object.fromEntries(TOOLS.map(([n, k]) => [n, k]));
// phrases: [scratch, beats a stroke, how many beats, hand speed], filling two bars
const PHRASES = {
  'First steps': [['Baby', 1, 2], ['Baby', .5, 1], ['Let it play', 1, 1], ['Baby', 1, 2], ['Baby', .5, 1.5], ['Hold', .5, .5]],
  'Chirp walk': [['Chirp', .5, 2], ['Forward', .5, 1], ['Let it play', 1, 1], ['Chirp', .5, 1], ['Chirp', .25, 1, 1.5], ['Stab', .5, 1], ['Let it play', 1, 1]],
  'Flare groove': [['1-click flare', 1, 2], ['Chirp', .5, 1], ['Tear', 1, 1], ['1-click flare', 1, 1], ['2-click flare', 1, 1], ['Stab', .25, .5, 1.4], ['Hold', .5, .5], ['Let it play', 1, 1]],
  'Transformer': [['Transformer', 2, 2, .8], ['Stab', .5, 1], ['Let it play', 1, 1], ['Transformer', 1, 2], ['Crab', 1, 1], ['Let it play', 1, 1]],
  'Crab run': [['Crab', 1, 1], ['Crab', 1, 1], ['Chirp', .5, 1], ['Baby', .5, .5], ['Hold', .5, .5], ['Crab', .5, 2, 1.3], ['Scribble', 1, .75], ['Hold', .25, .25], ['Let it play', 1, 1]],
  'Old school': [['Forward', .5, .5], ['Forward', .5, .5], ['Baby', .25, .5, 1.6], ['Forward', .5, .5], ['Drag', 2, 2, .7], ['Forward', .5, .5], ['Forward', .5, .5], ['Scribble', 1, 1], ['Let it play', 1, 2]] };
const BEATS = {
  'Boom bap': { drums: { kit: 0, snare: 3, d: { kick: 'X......x..x.....X..x....x.x.....', snare: '....X.......X..o....X..o....X...', hat: 'x.x.x.x.x.x.x.x.x.x.x.x.x.o.x.xo' } }, bass: '0:D-2! 7:D-2 10:F-2 14:=== 16:D-2! 19:C-2 24:A-1 26:C-2 30:===' },
  'Electro': { drums: { kit: 1, snare: 1, d: { kick: 'X.....x...X..x..X.....x...X.....', snare: '....X.......X.......X.......X.x.', hat: 'x.xxx.x.x.xxx.x.x.xxx.x.x.x.xxxx', open: '..............x...............x.' } }, bass: '0:D-2! 3:D-2 6:D-3 10:C-2! 13:C-2 16:D-2! 19:D-2 22:D-3 26:F-2! 29:E-2 31:===' },
  'Break': { drums: { kit: 0, snare: 4, d: { kick: 'X.x.......xx....X.x.......x.....', snare: '....X..o.o..X..o....X..o.o....X.', ride: 'X.x.X.x.X.x.X.x.X.x.X.x.X.x.X.x.' } }, bass: '0:D-2! 6:F-2 10:G-2 12:=== 16:D-2! 22:C-2 26:A-1 28:===' } };
const PLAYED = { 'Guitar stab': ['guitar', { amp: 3, hand: 1 }, '0:D-3+A-3+F-4! 6:===', 8, 100], 'Violin': ['violin', { room: 1 }, '0:A-4+F-5! 6:===', 8, 100], 'Drum break': ['drums', { kit: 0, snare: 4 }, BEATS.Break.drums.d, 32, 96] };
const KN = [['Record', 'deck', 0, 1.4, 1], ['Beat', 'beat', 0, 1.2, .6], ['Echo', 'echo', 0, .8, .12], ['Pitch', 'tune', -12, 12, 0], ['Human', 'human', 0, 1, .5], ['Crackle', 'Crackle', 0, 1, .15], ['Hiss', 'Surface noise', 0, 1, .25], ['Wear', 'Wear', 0, 1, .2], ['Wow', 'Wow', 0, 1, .1]];
let D, tool = 1, undo = [], redo = [], playing = false, recording = false, ctx = null, node = null, bytes, X, PAR, st = { pos: 0, speed: 0, beat: -1 }, cpu = 0, snd = null, bt = null, W = null, wid = 0, motor = true, making = 0, hand = null, angle = 0, seen = performance.now(); const jobs = {};
const blank = () => ({ v: 1, bpm: 92, beats: 8, beatName: 'Boom bap', loopBars: 2, sound: 'Ahh', phrase: '', speed: 1.1, ...Object.fromEntries(KN.map((k) => [k[1], k[4]])), pos: Array(8 * TPB).fill(0), gate: Array(8 * TPB).fill(0) });
const hint = (t) => { $('hint').textContent = t; };
// ---- writing
function stamp(k, a, b, len, speed) {       // scratch k from beat a to beat b, len beats a stroke
  const n = D.pos.length, i0 = Math.round(a * TPB), i1 = Math.min(n, Math.round(b * TPB)), sec = 60 / D.bpm / TPB; if (k === -2) { for (let i = i0; i < i1; i++) { D.pos[i] = 0; D.gate[i] = 0; } return; } if (k === -1) { for (let i = i0; i < i1; i++) { D.pos[i] = i < i0 + 2 ? 0 : FREE; D.gate[i] = 1; } for (let i = Math.max(i0 + 2, i1 - 24); i < i1; i++) { D.gate[i] = 0; } return; }
  const L = k === 10 ? .1 * D.bpm / 60 * TPB : len * TPB, reach = speed * L * sec * (k === 13 ? .8 : .5) * (k === 10 ? .8 : 1), reps = k === 10 ? Math.max(1, Math.round((i1 - i0) / L)) : 1, LL = k === 10 ? (i1 - i0) / reps : L; let p = 0;
  let drift = 0; for (let j = 0; j < LL; j++) drift += X.sw_hand(k, (j + .5) / LL, j * sec) * reach / LL; if (k === 11) drift = 0;       // the hand ends each stroke where it began
  for (let i = i0; i < i1; i++) { const f = ((i - i0) % LL) / LL; if (i > i0 && f < 1 / LL) p = 0; D.pos[i] = p - drift * Math.max(0, f * 2 - 1); const v = X.sw_hand(k, f + .5 / LL, (i - i0) * sec); D.gate[i] = X.sw_open(); p += v * reach / LL; }
}
function phrase(name) { mark(); D.pos.fill(0); D.gate.fill(0); for (let o = 0; o < D.beats; o += 8) { let t = o; for (const [n, len, b, sp] of PHRASES[name]) { if (t >= D.beats) break; stamp(id[n], t, Math.min(D.beats, t + b), len, (sp || 1) * D.speed); t += b; } } D.phrase = name; push(); }
const snap = () => JSON.stringify(D); let mk = '';
function mark(key = '') { if (key && key === mk) return; mk = key; undo.push(snap()); if (undo.length > 80) undo.shift(); redo = []; buttons(); } const buttons = () => { $('undo').disabled = recording || !undo.length; $('redo').disabled = recording || !redo.length; };
function step(a, b) { if (recording || !a.length) return; b.push(snap()); const o = D; D = JSON.parse(a.pop()); mk = ''; all(); push(); if (o.sound !== D.sound || o.tune !== D.tune) sound(); if (o.beatName !== D.beatName || o.bpm !== D.bpm || o.loopBars !== D.loopBars) beat(); buttons(); }
// ---- to the engine
const send = (m, t) => { if (node) node.port.postMessage(m, t || []); };
const song = () => ({ bpm: D.bpm, beats: D.beats, pos: Float32Array.from(D.pos), gate: Float32Array.from(D.gate), deck: D.deck, beat: D.beat, echo: D.echo, human: D.human, knobs: PAR.map((p, i) => [i, p[0] in D ? D[p[0]] : null]).filter((q) => q[1] !== null) });
let pt = 0; function push() { shade = null; if (pt) return; pt = setTimeout(() => {
    pt = 0;
    if (recording) send({ t: 'mix', s: song() });
    else send({ t: 'song', s: song() }); try { localStorage.setItem('pfscratch', snap()); } catch { /* full or blocked */ } }, 25); }
function player(part) { if (!W) { W = new Worker('../pftracker/part-worker.js', { type: 'module' }); W.onmessage = ({ data: m }) => { const j = jobs[m.key]; delete jobs[m.key]; if (j) m.error ? j[1](Error(m.error)) : j[0](m); }; W.onerror = () => { for (const k in jobs) { jobs[k][1](Error('the players did not load')); delete jobs[k]; } }; } return new Promise((a, b) => { jobs[++wid] = [a, b]; W.postMessage({ k: 1, key: String(wid), part }); }); }
function partOf(who, set, notes, steps, bpm) { const p = PFParts.blank(who); Object.assign(p, { bpm, beat: 4, steps }); Object.assign(p.set, set); if (who === 'drums') for (const k in notes) PFParts.line(p, `play ${k} ${notes[k]}`); else PFParts.line(p, 'notes ' + notes); return p; }
// The project stores file references, never audio. Keep the decoded buffers
// separate from editable pattern snapshots, including undo and redo.
const files = new Map(), imports = { sound: 0, beat: 0 };
const local = n => typeof n === 'string' && n.startsWith('file:');
const label = n => local(n) ? n.slice(n.indexOf('/', 5) + 1) : n;
function sources() {
  for (const [id, name] of [['sound', D.sound], ['beat', D.beatName]]) {
    const menu = $(id);
    for (const opt of Array.from(menu.options)) if (local(opt.value) && !files.has(opt.value)) opt.remove();
    if (local(name) && !files.has(name)) menu.add(new Option('Reload ' + label(name), name));
    menu.value = name;
  }
  $('barsRow').hidden = !local(D.beatName);
  $('bars').value = D.loopBars;
  const absent = [D.sound, D.beatName].filter(n => local(n) && !files.has(n));
  $('missing').textContent = absent.length ? 'Load again to hear ' + absent.map(label).join(' and ') + '.' : '';
}
function picker(id, button, input) {
  $(button).onclick = () => $(input).click();
  $(input).onchange = async e => {
    const f = e.target.files[0], serial = ++imports[id]; e.target.value = '';
    if (!f) return;
    const loop = id === 'beat', key = loop ? 'beatName' : 'sound';
    const old = D[key], limit = loop ? 60 : 30;
    making++;
    try {
      if (f.size > 64 * 1024 * 1024) throw Error('Choose a clip under 64 MB.');
      const a = await new OfflineAudioContext(2, 1, 48000).decodeAudioData(await f.arrayBuffer());
      if (serial !== imports[id] || old !== D[key]) return;
      if (a.duration > limit || a.duration < .02) throw Error('Choose a clip between 20 ms and ' + limit + ' seconds.');
      const reconnect = local(old) && !files.has(old) && label(old) === f.name;
      const name = reconnect ? old : 'file:' + crypto.randomUUID() + '/' + f.name;
      const entry = { l: a.getChannelData(0), r: a.numberOfChannels > 1 ? a.getChannelData(1) : null, sr: a.sampleRate };
      if (!reconnect) mark();
      files.set(name, entry);
      if (!reconnect) $(id).add(new Option(f.name, name));
      D[key] = name;
      if (loop && !reconnect) D.loopBars = [1, 2, 4, 8, 16].reduce((x,y) =>
        Math.abs(Math.log2(y * 240 / a.duration / D.bpm)) < Math.abs(Math.log2(x * 240 / a.duration / D.bpm)) ? y : x);
      sources(); push();
      if (loop) beat(); else sound();
      hint(loop ? 'Check Loop bars against the file. Tempo follows the pattern.' : 'Loaded ' + f.name + ' on the record.');
    } catch (err) { hint('Could not load ' + f.name + '. ' + err.message); }
    finally { making--; }
  };
}
let soundID = 0;
async function sound() {
  const n = D.sound, serial = ++soundID;
  making++;
  try {
    let o;
    if (local(n)) o = files.get(n);
    else if (Object.hasOwn(PLAYED, n)) {
      const [w, set, notes, steps, bpm] = PLAYED[n];
      o = await player(partOf(w, set, notes, steps, bpm));
    } else o = { l: PFVox.render(n, n === 'Siren' ? 69 : 50, n === 'Ahh' ? 1 : .8, 48000), sr: 48000 };
    if (serial !== soundID) return;
    snd = o ? { l: o.l, r: o.r || null, sr: o.sr * 2 ** (D.tune / 12) } : null;
    shade = null; give();
  } catch (e) { hint('Could not make the record. ' + e.message); }
  finally { making--; }
}
function give() {
  send({ t: 'sound', ...(snd || { l: new Float32Array(1), sr: 48000 }) });
}
let beatT = 0, beatID = 0, loopWorker = null, pendingBeat = false;
function beat() {
  const serial = ++beatID;
  clearTimeout(beatT);
  if (loopWorker) { loopWorker.terminate(); loopWorker = null; }
  const n = D.beatName, bpm = D.bpm, b = BEATS[n], src = files.get(n);
  const finish = result => {
    if (serial !== beatID) return;
    bt = result; pendingBeat = false; send({ t: 'beat', b: bt });
    if (loopWorker) { loopWorker.terminate(); loopWorker = null; }
  };
  const fail = err => {
    if (serial !== beatID) return;
    finish(null); hint('Could not make the beat. ' + err.message);
  };
  if (!src && !Object.hasOwn(BEATS, n)) return finish(null);
  pendingBeat = true;
  if (src) {
    const beats = D.loopBars * 4;
    // Follow tempo immediately while the pitch-preserving version is prepared.
    bt = { ...src, beats }; send({ t: 'beat', b: bt });
    if (src.l.length === Math.round(src.sr * beats * 60 / bpm)) return finish(bt);
    loopWorker = new Worker('scratch-loop.js?v=1798068338', { type: 'module' });
    loopWorker.onmessage = e => finish(e.data);
    loopWorker.onerror = fail;
    loopWorker.postMessage({ audio: src, beats, bpm });
    return;
  }
  beatT = setTimeout(async () => {
    try {
      const [d, s] = await Promise.all([
        player(partOf('drums', { kit: b.drums.kit, snare: b.drums.snare }, b.drums.d, 32, bpm)),
        player(partOf('bass', { hand: 0 }, b.bass, 32, bpm))]);
      if (serial !== beatID) return;
      const l = d.l.slice(), r = (d.r || d.l).slice();
      for (let i = 0; i < l.length; i++) { const v = (s.l[i] || 0) * .42; l[i] += v; r[i] += v; }
      finish({ l, r, sr: d.sr, beats: 8 });
    } catch (err) { fail(err); }
  }, 80);
}

async function audio() {
  if (ctx) { if (ctx.state !== 'running') await ctx.resume(); return; } ctx = PFPerf.context({ latencyHint: 'interactive' }); await ctx.audioWorklet.addModule('scratch-worklet.js?v=1798068338'); node = new AudioWorkletNode(ctx, 'scratch-deck', { numberOfInputs: 0, outputChannelCount: [2] });
  const activeNode = node;
  node.port.onmessage = ({ data: m }) => { if (node !== activeNode) return; if (m.t === 'st') { st = m; seen = performance.now(); if (m.cpu >= 0) cpu = m.cpu; } else if (m.t === 'rec') {
      mark('take'); D.pos = Array.from(m.pos);
      D.phrase = ''; $('phrase').value = ''; shade = null;
    } else if (m.t === 'done') {
      finishing = false; recording = false;
      push(); ui();
      hint('Drag across the Fader lane to edit cuts. Undo restores the previous take.');
    }
  };
  node.connect(ctx.destination); send({ t: 'init', bytes }); send({ t: 'song', s: song() }); give(); send({ t: 'beat', b: bt }); send({ t: 'spin', on: motor ? 1 : 0 }); await ctx.resume();
}
let finishing = false;
function arm(on) {
  if (on) {
    mk = '';
    hint('Recording platter motion. Press R to finish. The fader curve stays as drawn.');
  }
  recording = on; ui();
}
async function play(rec) {
  await audio();
  send({ t: 'song', s: song() }); playing = true; arm(!!rec);
  send({ t: 'play', rec: recording });
}
function toggleRecord() {
  if (finishing) return;
  if (!playing) return play(true);
  if (!recording) send({ t: 'song', s: song() });
  if (recording) finishing = true;
  else arm(true);
  send({ t: 'record', on: !finishing }); ui();
}
function stop() {
  if (recording) finishing = true;
  send({ t: 'stop' }); playing = false; ui();
}
function ui() {
  $('play').textContent = playing ? 'Stop' : 'Play';
  $('play').classList.toggle('on', playing && !recording);
  $('rec').classList.toggle('on', recording);
  $('rec').textContent = recording ? 'Finish take' : 'Record';
  $('rec').disabled = finishing;
  $('play').disabled = finishing;
  for (const id of ['beats','open','phrase','clear','resetCuts','save','wav','speed']) $(id).disabled = recording;
  buttons();
}

// ---- the hands
const TURN = 1.8, C = $('deck'); let da = 0, dd = 0, acc = 0, wheelT = 0; const ang = (e) => { const b = C.getBoundingClientRect(); return Math.atan2(e.clientY - b.top - b.height / 2, e.clientX - b.left - b.width / 2); };
C.addEventListener('pointerdown', async (e) => { C.setPointerCapture(e.pointerId); hand = e.pointerId; da = ang(e); acc = 0; await audio(); if (hand !== null) send({ t: 'grab', on: true }); }); C.addEventListener('pointermove', (e) => { if (hand !== e.pointerId) return; for (const q of e.getCoalescedEvents ? [...e.getCoalescedEvents(), e] : [e]) { const a = ang(q); let d = a - da; d -= Math.round(d / (2 * Math.PI)) * 2 * Math.PI; acc += d / (2 * Math.PI) * TURN; da = a; } send({ t: 'move', d: acc }); });
const drop = () => { if (hand === null) return; hand = null; send({ t: 'grab', on: false }); }; C.addEventListener('pointerup', drop); C.addEventListener('pointercancel', drop);
C.addEventListener('wheel', async (e) => { e.preventDefault(); if (hand !== null && hand !== 'w') return; if (hand === null) { hand = 'w'; acc = 0; await audio(); send({ t: 'grab', on: true }); } acc -= e.deltaY / 900; send({ t: 'move', d: acc }); clearTimeout(wheelT); wheelT = setTimeout(() => { if (hand === 'w') drop(); }, 130); }, { passive: false });
document.addEventListener('keydown', e => {
  if (!D || $('help').open) return;
  const M = e.metaKey || e.ctrlKey, t = e.target;
  if (M && e.key.toLowerCase() === 'z') {
    e.preventDefault(); e.shiftKey ? step(redo, undo) : step(undo, redo); return;
  }
  if (M || e.altKey || e.isComposing) return;
  if (finishing || t.matches('input:not([type=range]):not([type=checkbox]),select')) return;
  if (e.code === 'KeyR' && !e.repeat) toggleRecord();
  if (e.key === ' ' && t.type !== 'checkbox' && t.tagName !== 'BUTTON') { e.preventDefault(); if (!e.repeat) playing ? stop() : play(); }
});
addEventListener('blur', drop);
// ---- drawings
let shade = null, box = { y0: -.1, y1: .5 }; const V = $('chart'), LANE = 62;
function limits() { let hi = .25, lo = -.06, f = 0; for (const p of D.pos) { if (p > -1e8) { f = p; } else f += 60 / D.bpm / TPB; if (f > hi) hi = f; if (f < lo) lo = f; } const len = snd ? snd.l.length / snd.sr : 1; box = { y0: lo - .03, y1: Math.min(hi, Math.max(.5, len)) + .04 }; }
function draw() {
  requestAnimationFrame(draw); if (!D || (PFPerf.slow() && (draw.k = !draw.k))) return; const d = devicePixelRatio || 1, now = performance.now(), dt = Math.min(.1, (now - seen) / 1000), pos = st.pos + st.speed * dt * (ctx ? 1 : 0);
  if (ctx) $('now').textContent = `Record ${st.speed >= 0 ? 'forward' : 'back'} at ${Math.abs(st.speed).toFixed(1)}× speed`;
  { const S = 264, pixels = Math.round(S * d); if (C.height !== pixels || C.width !== pixels) C.width = C.height = pixels; const g = C.getContext('2d'); g.setTransform(d, 0, 0, d, 0, 0); g.clearRect(0, 0, S, S); g.translate(S / 2, S / 2); const disc = (r, f) => { g.fillStyle = f; g.beginPath(); g.arc(0, 0, r, 0, 7); g.fill(); }; disc(131, '#0c1014'); g.save(); g.rotate(pos / TURN * 2 * Math.PI); g.lineWidth = 1; for (let r = 56; r < 128; r += 3.5) { g.strokeStyle = r % 7 < 3.5 ? '#222c36' : '#1a222a'; g.beginPath(); g.arc(0, 0, r, 0, 7); g.stroke(); }
    if (snd) { const N = 90, len = snd.l.length / snd.sr, w = Math.min(len, TURN * .95); for (let i = 0; i < N; i++) { const a = env(i / N * w), t0 = -i / N * w / TURN * 2 * Math.PI - Math.PI / 2; g.strokeStyle = `rgba(242,184,75,${.12 + .8 * a})`; g.lineWidth = 22; g.beginPath(); g.arc(0, 0, 112, t0 - w / N / TURN * 6.4, t0); g.stroke(); } }
    g.fillStyle = '#e9eef2'; g.fillRect(-1.5, -127, 3, 74); disc(46, '#4b8fc4'); g.fillStyle = '#e9eef2'; g.font = '600 12px system-ui'; g.textAlign = 'center'; g.fillText('PFScratch', 0, -16); g.fillText(label(D.sound).slice(0, 15), 0, 28, 72); disc(3, '#28313b'); g.restore(); g.strokeStyle = '#d9705c'; g.lineWidth = 2; g.beginPath(); g.moveTo(0, -132); g.lineTo(0, -122); g.stroke(); }
  const w = V.clientWidth, h = V.clientHeight; if (!w) return; if (V.width !== Math.round(w * d) || V.height !== Math.round(h * d)) { V.width = Math.round(w * d); V.height = Math.round(h * d); shade = null; } const g = V.getContext('2d'), n = D.pos.length, H = h - LANE - 20; g.setTransform(d, 0, 0, d, 0, 0); if (!drag) limits(); const yy = (p) => 6 + (H - 12) * (1 - (p - box.y0) / (box.y1 - box.y0)), xx = (i) => i / n * w; g.fillStyle = '#11161b'; g.fillRect(0, 0, w, h);
  if (snd) { const len = snd.l.length / snd.sr; for (let y = 6; y < H - 6; y += 2) { const p = box.y0 + (1 - (y - 6) / (H - 12)) * (box.y1 - box.y0); if (p < 0 || p > len) continue; g.fillStyle = `rgba(75,143,196,${.05 + .3 * env(p)})`; g.fillRect(0, y, w, 2); } g.setLineDash([5, 5]); g.strokeStyle = '#a3b1be'; g.lineWidth = 1; g.beginPath(); g.moveTo(0, yy(0)); g.lineTo(w, yy(0)); g.stroke(); g.setLineDash([]); }
  for (let b = 0; b <= D.beats * 4; b++) { g.fillStyle = b % 16 === 0 ? '#8595a4' : b % 4 === 0 ? '#465463' : '#232c35'; g.fillRect(Math.min(w - 1, b / 4 / D.beats * w), 0, b % 16 ? 1 : 2, h - 16); if (b % 4 === 0 && b < D.beats * 4) { g.fillStyle = '#a3b1be'; g.font = '11px system-ui'; g.fillText(`${Math.floor(b / 16) + 1}.${b / 4 % 4 + 1}`, b / 4 / D.beats * w + 4, h - 4); } }
  let f = 0, was = -1; const ds = 60 / D.bpm / TPB, pts = []; for (let i = 0; i < n; i++) { const free = D.pos[i] < -1e8; f = free ? f + ds : D.pos[i]; pts.push([f, D.gate[i], free]); } for (const pass of [0, 1]) { g.strokeStyle = pass ? '#f2b84b' : '#7e8b98'; g.lineWidth = pass ? 4 : 1.5; g.lineJoin = g.lineCap = 'round'; g.beginPath(); was = 0; for (let i = 0; i < n; i++) { const [p, o] = pts[i], on = pass ? o : !o || 1, jump = i && Math.abs(p - pts[i - 1][0]) > .1; if (!on || jump) { was = 0; if (!on) continue; } was ? g.lineTo(xx(i), yy(p)) : g.moveTo(xx(i), yy(p)); was = 1; } g.stroke(); }
  const y0 = H + 10, bottom = y0 + LANE - 20;
  g.fillStyle = '#232c35'; g.fillRect(0, H, w, LANE);
  g.fillStyle = '#465463';
  for (let b = 0; b < D.beats; b++) g.fillRect(b / D.beats * w, H, 1, LANE);
  g.beginPath();
  for (let i = 0; i <= n; i++) {
    const y = bottom - D.gate[Math.min(n - 1, i)] * (bottom - y0);
    if (i) g.lineTo(xx(i), y); else g.moveTo(0, y);
  }
  g.strokeStyle = '#f2b84b'; g.lineWidth = 2.5; g.stroke();
  g.lineTo(w, bottom); g.lineTo(0, bottom); g.closePath();
  g.fillStyle = '#f2b84b40'; g.fill();
  if (hover && !drag) { g.strokeStyle = '#4b8fc4'; g.lineWidth = 1.5; g.strokeRect(hover[0] / D.beats * w, 2, (hover[1] - hover[0]) / D.beats * w, H - 4); } if (playing && st.beat >= 0) { const b = (st.beat + dt * D.bpm / 60) % D.beats; g.fillStyle = '#e9eef2'; g.fillRect(b / D.beats * w, 0, 2, h - 16); }
}
let envs = null, envOf = null; function env(p) { if (envOf !== snd) { envOf = snd; const N = 400; envs = new Float32Array(N); let k = 1e-9; for (let i = 0; i < N; i++) { const a = Math.floor(i * snd.l.length / N), b = Math.floor((i + 1) * snd.l.length / N); let s = 0; for (let j = a; j < b; j += 2) s += snd.l[j] ** 2; envs[i] = Math.sqrt(s / Math.max(1, (b - a) / 2)); k = Math.max(k, envs[i]); } for (let i = 0; i < N; i++) envs[i] /= k; } const i = Math.floor(p / (snd.l.length / snd.sr) * 400); return i >= 0 && i < 400 ? envs[i] : 0; }
// ---- the chart under the mouse
let drag = null, hover = null; const len = () => +$('len').value, spot = (e) => { const b = V.getBoundingClientRect(), H = b.height - LANE - 20, y = e.clientY - b.top; return { t: clamp((e.clientX - b.left) / b.width, 0, .99999) * D.beats, p: box.y0 + (1 - (y - 6) / (H - 12)) * (box.y1 - box.y0), lane: y > H, level: clamp((H + LANE - 10 - y) / (LANE - 20), 0, 1) }; }, cellOf = (t) => { const q = tool < 0 || tool === 10 ? Math.min(.5, len()) : len(), a = Math.floor(t / q + 1e-6) * q; return [a, Math.min(D.beats, a + q)]; };
V.addEventListener('pointerdown', (e) => { if (recording) return; V.setPointerCapture(e.pointerId); const s = spot(e); mark(); D.phrase = ''; $('phrase').value = ''; if (s.lane) { const i = Math.floor(s.t * TPB); drag = { k: 'gate', v: s.level, i }; } else if (tool === 0) drag = { k: 'draw', i: Math.floor(s.t * TPB), p: s.p }; else drag = { k: 'stamp', a: cellOf(s.t)[0], b: cellOf(s.t)[1], was: snap() }; moveTo(s); });
function moveTo(s) { const i = Math.floor(s.t * TPB); if (drag.k === 'gate') {
    const distance = Math.abs(i - drag.i), dir = Math.sign(i - drag.i);
    for (let j = 0; j <= distance; j++) {
      const v = distance ? drag.v + (s.level - drag.v) * j / distance : s.level;
      D.gate[drag.i + dir * j] = Math.round(v * 1000) / 1000;
    }
    drag.i = i; drag.v = s.level;
  } else if (drag.k === 'draw') { const n = i - drag.i, m = Math.abs(n), sg = Math.sign(n) || 1; for (let j = 0; j <= m; j++) D.pos[drag.i + j * sg] = drag.p + (s.p - drag.p) * (m ? j / m : 1); drag.i = i; drag.p = s.p; } else { const c = cellOf(s.t), o = JSON.parse(drag.was); D.pos = o.pos; D.gate = o.gate; stamp(tool, Math.min(drag.a, c[0]), Math.max(drag.b, c[1]), len(), D.speed); } push(); }
V.addEventListener('pointermove', (e) => { const s = spot(e); if (drag) moveTo(s); else hover = s.lane || tool === 0 ? null : cellOf(s.t); }); V.addEventListener('pointercancel', () => { drag = null; }); V.addEventListener('pointerup', () => { drag = null; }); V.addEventListener('pointerleave', () => { hover = null; });
// ---- controls
function all() {
  sources();
  $('bpm').value = D.bpm; $('beat').value = D.beatName; $('beats').value = D.beats; $('sound').value = D.sound; $('phrase').value = D.phrase; $('speed').value = D.speed; $('speedo').textContent = D.speed.toFixed(2) + '×';
  $('knobs').replaceChildren(...KN.map(([n, k, lo, hi, def]) => { const l = el('label', undefined, 'par'), r = el('input'), o = el('output'); r.type = 'range'; r.min = lo; r.max = hi; r.step = k === 'tune' ? 1 : .01; r.value = D[k]; o.textContent = k === 'tune' ? D[k] : D[k].toFixed(2); const go = (v) => { mark('k' + k); D[k] = v; o.textContent = k === 'tune' ? v : v.toFixed(2); push(); if (k === 'tune') sound(); }; r.oninput = () => go(+r.value); r.ondblclick = () => { r.value = def; go(def); }; r.title = 'Double-click for the default'; l.append(el('span', n), r, o); return l; }));
}
function wire() {
  picker('sound', 'loadSound', 'audioFile'); picker('beat', 'loadBeat', 'loopFile');
  $('bars').onchange = e => { mark(); D.loopBars = +e.target.value; push(); beat(); e.target.blur(); };
  $('resetCuts').onclick = () => {
    mark(); D.gate.fill(1); D.phrase = ''; $('phrase').value = '';
    push(); hint('Fader open throughout. The record motion is unchanged.');
  };
  for (const n of [...PFVox.SOUNDS, ...Object.keys(PLAYED)]) $('sound').add(new Option(n)); for (const n of [...Object.keys(BEATS), 'None']) $('beat').add(new Option(n)); $('phrase').add(new Option('Choose…', '')); for (const n in PHRASES) $('phrase').add(new Option(n));
  TOOLS.forEach(([n, k, t]) => { const b = el('button', n); b.title = t; b.setAttribute('role', 'radio'); b.setAttribute('aria-checked', k === tool); b.onclick = () => { tool = k; [...$('tools').children].forEach((c) => c.setAttribute('aria-checked', c === b)); hint(t + '.'); }; $('tools').append(b); if (k > 0) { const r = el('tr'); r.append(el('td', n), el('td', t)); $('list').append(r); } });
  $('play').onclick = () => (playing ? stop() : play()); $('rec').onclick = toggleRecord; $('undo').onclick = () => step(undo, redo); $('redo').onclick = () => step(redo, undo); $('helpb').onclick = () => $('help').showModal(); $('cue').onclick = async () => { await audio(); send({ t: 'cue' }); }; $('motor').onclick = async () => { motor = !motor; $('motor').textContent = motor ? 'Motor on' : 'Motor off'; $('motor').setAttribute('aria-pressed', motor); await audio(); send({ t: 'spin', on: motor ? 1 : 0 }); };
  $('bpm').onchange = (e) => { mark(); D.bpm = clamp(Math.round(+e.target.value) || 92, 60, 180); e.target.value = D.bpm; push(); beat(); }; $('beat').onchange = (e) => { mark(); D.beatName = e.target.value; sources(); push(); beat(); e.target.blur(); }; $('sound').onchange = (e) => { mark(); D.sound = e.target.value; sources(); push(); sound(); e.target.blur(); }; $('beats').onchange = (e) => { mark(); const n = +e.target.value * TPB, was = D.pos.length; D.pos = Array.from({ length: n }, (_, i) => D.pos[i % was]); D.gate = Array.from({ length: n }, (_, i) => D.gate[i % was]); D.beats = +e.target.value; push(); e.target.blur(); };
  $('phrase').onchange = (e) => { if (e.target.value) phrase(e.target.value); e.target.blur(); }; $('speed').oninput = (e) => { D.speed = +e.target.value; $('speedo').textContent = D.speed.toFixed(2) + '×'; }; $('speed').onchange = () => { if (D.phrase) phrase(D.phrase); }; $('clear').onclick = () => { mark(); D.pos.fill(0); D.gate.fill(1); D.phrase = ''; $('phrase').value = ''; push(); };
  const down = (data, name, type) => { const a = el('a'); a.href = URL.createObjectURL(new Blob([data], { type })); a.download = name; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 5000); }; $('save').onclick = () => down(snap(), 'scratch.json', 'application/json'); $('open').onclick = () => $('file').click(); $('file').onchange = async (e) => { const f = e.target.files[0]; e.target.value = ''; if (!f) return; try { const o = { ...blank(), ...JSON.parse(await f.text()) }; if (o.v !== 1 || !Array.isArray(o.gate) || !o.gate.every(v => Number.isFinite(v) && v >= 0 && v <= 1) || ![1,2,4,8,16].includes(o.loopBars) || ![4,8,16].includes(o.beats) || !(o.bpm >= 60 && o.bpm <= 180) || !Array.isArray(o.pos) || o.pos.length !== o.beats * TPB || o.gate.length !== o.pos.length) throw Error(); mark(); D = o; all(); push(); sound(); beat(); } catch { hint('That file is not a PFScratch pattern.'); } };
  $('wav').onclick = () => { if ($('missing').textContent) { hint($('missing').textContent); return; } if (!snd || making || pendingBeat) { hint('The sounds are still being made. Try again in a moment.'); return; } const w = new Worker('scratch-render.js?v=1798068338', { type: 'module' }), b = $('wav'); b.disabled = true; w.onmessage = ({ data: m }) => { b.disabled = false; w.terminate(); if (m.error) { hint(m.error); return; } down(m.wav, 'scratch.wav', 'audio/wav'); hint(`Exported ${Math.round(m.sec)} seconds: the pattern four times.`); }; w.onerror = () => { b.disabled = false; hint('The export failed.'); }; w.postMessage({ bytes, s: song(), sound: snd, beat: bt || null, loops: 4 }); };
}
(async () => {
  PFPerf.mount({ el: $('perf'), load: () => (ctx ? cpu : null), about: 'Lighter and Lightest run the record at a lower sample rate and lose only the very highest frequencies', change: () => { const on = playing, r = recording; stop(); if (ctx) ctx.close(); ctx = node = null; finishing = false; if (on) play(r); } });
  bytes = await (await fetch('scratch.wasm?v=1798068338')).arrayBuffer(); X = (await WebAssembly.instantiate(bytes, wasmImports)).instance.exports; X._initialize(); X.sw_init(48000); const u = new Uint8Array(X.memory.buffer, X.sw_params()); PAR = JSON.parse(new TextDecoder().decode(u.slice(0, u.indexOf(0))));
  D = blank(); wire(); let t = null; try { t = JSON.parse(localStorage.getItem('pfscratch')); } catch { /* none */ } if (t && t.v === 1 && t.pos && t.pos.length === t.beats * TPB) D = { ...D, ...t, pos: t.pos.map((p) => (p === null ? FREE : p)) }; else { phrase('Flare groove'); undo = []; } all(); buttons(); sound(); beat(); draw(); hint('Drag on the record to scratch. Draw volume changes in the lower lane.');
})().catch((e) => hint('The studio could not start: ' + e.message));
window.pfscratch = { get D() { return D; }, get st() { return st; }, play, stop, audio, song, get snd() { return snd; }, get bt() { return bt; }, Engine };
