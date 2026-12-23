// The sound page: example phrases and a small keyboard; worker.js renders both.
const LINKS = [['../', 'Piano', 'Real performances with a score that follows. Opens your MIDI files.'], ['../guitar/', 'Classical guitar', 'Performances with score, tab and fretboard.'],
  ['../sqtracker/', 'SQTracker', 'String-quartet tracker with 16 songs to open.']];
const GROUPS = [['Guitars', [['selmer', 'Jazz manouche guitar', 'Rhythm and lead.', 0, 50], ['clean', 'Clean funk', 'Electric guitar, clean amp.', 1, 45], ['crunch', 'Crunch', 'A boogie riff.', 1, 45], ['lead', 'Lead', 'Bends and vibrato.', 1, 57], ['highgain', 'High gain', 'Palm mutes and power chords.', 1, 40], ['wah', 'Wah pedal', 'The funk part, with the pedal rocking in time.', 1, 45], ['whammy', 'Whammy bar', 'Dives and returns on a floating bridge.', 1, 45]]],
  ['Electric bass', [['bassfinger', 'Fingers', '', 0, 28], ['basspick', 'Pick', '', 0, 28], ['bassslap', 'Slap and pop', '', 0, 28]]],
  ['Bowed strings', [['fiddle', 'Fiddle', 'Soldier’s Joy (traditional).', 0, 60], ['etude', 'Violin techniques', 'Détaché, slurs, martelé, spiccato, tremolo, pizzicato.', 0, 60], ['pizz', 'Violin pizzicato', '', 0, 60], ['viola', 'Viola', 'Amazing Grace.', 0, 53], ['cello', 'Cello', 'Saint-Saëns, The Swan.', 0, 40], ['bassarco', 'Double bass, bowed', 'Saint-Saëns, The Elephant.', 1, 33], ['jazzbass', 'Double bass, jazz pizzicato', 'A walking line.', 1, 33]]]];
const $ = (s) => document.querySelector(s), el = (t, p = {}, ...c) => { const e = Object.assign(document.createElement(t), p); e.append(...c); return e; };
const worker = new Worker('worker.js?v=20261223b', { type: 'module' }), wait = new Map(), cache = new Map(); let ctx = null, seq = 0, playing = null, cur = null, low = 48, shown = 0;
let cpu = null; PFPerf.mount({ el: $('#perf'), load: () => cpu, change: () => { cache.clear(); cpu = null; } });
const say = (t) => ($('#msg').textContent = t);
worker.onmessage = ({ data: m }) => { const w = wait.get(m.n); wait.delete(m.n); m.error ? w[1](new Error(m.error)) : w[0](m); };
worker.onerror = (e) => say('The sound engine did not start: ' + (e.message || 'unknown error'));
function sound(id, pitch) {
  ctx ??= new AudioContext(); ctx.resume(); const k = id + ':' + (pitch || ''); if (cache.has(k)) return cache.get(k);
  const p = new Promise((a, b) => { const n = ++seq; wait.set(n, [a, b]); const sr = Math.min(48000, PFPerf.rate(ctx.sampleRate)); worker.postMessage({ n, id, pitch, sr }); }).then((m) => { cpu = m.ms * m.sr / 1000 / m.L.length; const b = ctx.createBuffer(2, m.L.length, m.sr); b.copyToChannel(m.L, 0); b.copyToChannel(m.R, 1); return b; });
  p.catch(() => cache.delete(k)); cache.set(k, p); return p;
}
function start(buf) { const s = ctx.createBufferSource(), g = ctx.createGain(); s.buffer = buf; s.connect(g).connect(ctx.destination); s.start(); s.out = g; return s; }
const halt = (s, t = .06) => { s.out.gain.setTargetAtTime(0, ctx.currentTime, t / 3); s.stop(ctx.currentTime + t * 2); };
async function example(id, b) {
  const mine = ++shown, was = playing; if (was) { playing = null; halt(was.s); was.b.textContent = 'Play'; if (was.b === b) return; }
  b.textContent = 'Working…'; try { const buf = await sound(id); if (mine !== shown) { b.textContent = 'Play'; return; } const s = start(buf); playing = { s, b }; b.textContent = 'Stop'; s.onended = () => { if (playing?.s === s) { playing = null; b.textContent = 'Play'; } }; } catch (e) { b.textContent = 'Play'; say(e.message); }
}
const held = {}; async function press(p) { if (!cur || held[p]) return; const h = (held[p] = {}); mark(p, 1); try { const s = start(await sound(cur, p)); if (held[p] === h) h.s = s; else halt(s, .25); } catch (e) { say(e.message); } }
function release(p) { const h = held[p]; if (!h) return; delete held[p]; mark(p, 0); if (h.s) halt(h.s, .2); }
const mark = (p, on) => document.querySelector(`#keys [data-p="${p}"]`)?.classList.toggle('d', !!on);
const CODES = 'KeyZ KeyS KeyX KeyD KeyC KeyV KeyG KeyB KeyH KeyN KeyJ KeyM KeyQ Digit2 KeyW Digit3 KeyE KeyR Digit5 KeyT Digit6 KeyY Digit7 KeyU KeyI'.split(' ');
function keys() { const k = $('#keys'); k.replaceChildren(); CODES.forEach((c, i) => { const p = low + i, s = [1, 3, 6, 8, 10].includes(p % 12), e = el('i', { className: s ? 's' : '', textContent: c.replace(/Key|Digit/, '') }); e.dataset.p = p; e.onpointerdown = () => { press(p); const up = () => { release(p); removeEventListener('pointerup', up); }; addEventListener('pointerup', up); }; k.append(e); }); }
addEventListener('keydown', (e) => { if (e.repeat || e.metaKey || e.ctrlKey || e.altKey) return; const i = CODES.indexOf(e.code); if (i >= 0) press(low + i); });
addEventListener('keyup', (e) => { const i = CODES.indexOf(e.code); if (i >= 0) release(low + i); }); addEventListener('blur', () => Object.keys(held).forEach((p) => release(+p)));
for (const [href, name, text, beta] of LINKS) $('#links').append(el('div', { className: 'c' }, el('b', {}, name, beta ? el('i', { className: 'beta', textContent: 'beta' }) : ''), el('span', { textContent: text }), el('a', { href, textContent: 'Open' })));
for (const [g, items] of GROUPS) { const grid = el('div', { className: 'grid' }); $('#list').append(el('h2', { textContent: g }), grid);
  for (const [id, name, text, beta, from] of items) { const play = el('button', { textContent: 'Play' }), use = el('button', { textContent: 'Use keyboard' }), card = el('div', { className: 'c', id }, el('b', {}, name, beta ? el('i', { className: 'beta', textContent: 'beta' }) : ''), el('span', { textContent: text }), play, use);
    play.onclick = () => example(id, play); use.onclick = () => { Object.keys(held).forEach((p) => release(+p)); document.querySelector('.c.on')?.classList.remove('on'); card.classList.add('on'); cur = id; low = from - from % 12; if (low < from - 6) low += 12; keys(); say(`${name}: play with Z to M and Q to I.`); use.blur(); }; grid.append(card); } }
keys();
