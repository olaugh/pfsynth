// parts.js - a sampler's written parts: a few bars for one player (drums, guitar, bass, or a bowed string), kept in the song as text and
// played by the rock editor's band or the quartet tracker's strings into a recording that the sampler can chop. Used by the page, its worker and node.
'use strict';
globalThis.PFParts = (() => {
  const N = ['C-', 'C#', 'D-', 'D#', 'E-', 'F-', 'F#', 'G-', 'G#', 'A-', 'A#', 'B-'], name = (m) => N[m % 12] + (Math.floor(m / 12) - 1), midi = (t) => { const k = N.indexOf(t.slice(0, 2)); return k < 0 ? -1 : k + 12 * (+t[2] + 1); };
  const PADS = ['kick', 'snare', 'hat', 'foot', 'open', 'ride', 'bell', 'crash', 'crash2', 'tom1', 'tom2', 'tom3'], TRACK = [11, 10, 5, 6, 4, 2, 3, 0, 1, 7, 8, 9];       // TRACK: the rock editor's drum rows
  const LABELS = ['Kick', 'Snare', 'Hat', 'Foot hat', 'Open hat', 'Ride', 'Bell', 'Crash L', 'Crash R', 'Tom hi', 'Tom mid', 'Tom low'];
  const STR = { violin: [55, 100], viola: [48, 91], cello: [36, 84], doublebass: [28, 72] }, PLAYERS = { drums: 'Drums', guitar: 'Guitar', bass: 'Bass guitar', violin: 'Violin', viola: 'Viola', cello: 'Cello', doublebass: 'Double bass', voice: 'Voice and stabs' };
  const OPTS = { drums: [['kit', 'Kit', ['Rock', 'Electronic'], 0], ['snare', 'Snare', ['First', 'Maple', 'Steel', 'Fat', 'Piccolo'], 1], ['hat', 'Hi-hat', ['First', 'Crisp', 'Loose'], 1]], guitar: [['amp', 'Amp', ['Thrash', 'Lead', 'Mark', 'Crunch', 'Clean'], 4], ['hand', 'Playing', ['Rhythm', 'Lead', 'Clean'], 2]], bass: [['hand', 'Played with', ['Fingers', 'Pick', 'Slap and pop'], 0]], voice: [['word', 'Sound', PFVox.SOUNDS, 0]] };
  const BOWED = [['room', 'Room', ['Dry', 'Small', 'Hall'], 1], ['mute', 'Mute', ['Off', 'On'], 0], ['timing', 'Timing', ['Exact', 'Human'], 0]], opts = (p) => OPTS[p] || BOWED;
  const PLUCK = [['p', 'Palm mute'], ['x', 'Dead'], ['h', 'Hammer to next'], ['s', 'Slide to next'], ['b', 'Bend'], ['v', 'Vibrato'], ['r', 'Let ring'], ['!', 'Accent']], BOW = [['~', 'Slur from last'], ['*', 'Short'], ['!', 'Accent'], ['q', 'Quiet'], ['t', 'Tremolo'], ['z', 'Pizzicato'], ['g', 'Glide into'], ['v', 'Wide vibrato']], marks = (p) => (p === 'drums' || p === 'voice' ? [] : STR[p] ? BOW : PLUCK);
  const blank = (player) => ({ player, name: PLAYERS[player], bpm: 120, beat: 4, steps: 32, take: 1, set: Object.fromEntries(opts(player).map((o) => [o[0], o[3]])), d: {}, n: {} });
  const lim = (v, a, b, d) => (Number.isFinite(+v) ? Math.min(b, Math.max(a, +v)) : d);
  function head(a) { const m = /^(\d+) (\S+) ?(.*)$/.exec(a); if (!m || !PLAYERS[m[2]] || +m[1] < 1 || +m[1] > 32) throw Error('A part is: part number player name'); const p = blank(m[2]); p.name = (m[3] || PLAYERS[m[2]]).slice(0, 30); return [+m[1], p]; }
  function line(p, l) {      // one indented line of a part
    const [k, a, ...r] = l.trim().split(/\s+/); if (k === 'bpm') p.bpm = lim(a, 40, 260, 120); else if (k === 'beat') p.beat = [2, 3, 4, 6, 8].includes(+a) ? +a : 4; else if (k === 'steps') p.steps = lim(a, 1, 128, 32) | 0; else if (k === 'take') p.take = lim(a, 1, 999, 1) | 0;
    else if (k === 'set') { const o = opts(p.player).find((q) => q[0] === a); if (o) p.set[a] = lim(r[0], 0, o[2].length - 1, o[3]) | 0; } else if (k === 'play') { const i = PADS.indexOf(a); if (i >= 0) p.d[i] = (r[0] || '').replace(/[^xXo]/g, '.').slice(0, 128); }
    else if (k === 'notes') for (const w of [a, ...r]) { const m = /^(\d+):(===|(?:[A-G][-#]\d\+?)*)([a-zA-Z!~*]*)$/.exec(w || ''); if (m && +m[1] < 128) p.n[+m[1]] = { n: m[2] === '===' ? [] : m[2].split('+').filter(Boolean).map(midi).slice(0, 3), m: m[3] }; }
  }
  function write(k, p) {
    const o = [`part ${k} ${p.player} ${p.name}`, ` bpm ${p.bpm}`, ` beat ${p.beat}`, ` steps ${p.steps}`, ` take ${p.take}`]; for (const q of opts(p.player)) o.push(` set ${q[0]} ${p.set[q[0]]}`);
    if (p.player === 'drums') PADS.forEach((q, i) => { const s = (p.d[i] || '').slice(0, p.steps); if (/[xXo]/.test(s)) o.push(` play ${q} ${s.padEnd(p.steps, '.')}`); });
    else { const w = Object.keys(p.n).map(Number).sort((a, b) => a - b).filter((s) => s < p.steps).map((s) => s + ':' + (p.n[s].n.length ? p.n[s].n.map(name).join('+') : '===') + p.n[s].m); for (let i = 0; i < w.length; i += 12) o.push(' notes ' + w.slice(i, i + 12).join(' ')); } return o;
  }
  const secs = (p) => p.steps / p.beat * 60 / p.bpm;

  // ---- playing one into a recording. io: rock() and sqt() -> compiled modules, perform -> perform.js, bodies() -> [[number, Float32Array], ...]
  const stub = new Proxy({}, { get: () => () => 0 }), inst = async (m) => { const i = await WebAssembly.instantiate(m, { env: stub, wasi_snapshot_preview1: stub }), x = (i.instance || i).exports; x._initialize(); return x; };
  function tab(p, T, high) {      // notes on strings: a chord from the bottom up, each note at the lowest fret still free, near the hand
    const o = {}; let hand = 3; for (const s of Object.keys(p.n).map(Number).sort((a, b) => a - b)) {
      const c = p.n[s], n = {}; if (!c.n.length) { o[s] = { n, a: '.' }; continue; } const used = new Set();
      for (let m of [...c.n].sort((a, b) => a - b)) { while (m < T[T.length - 1]) m += 12; while (m > T[0] + high) m -= 12; let best = null; T.forEach((q, i) => { const f = m - q; if (f < 0 || f > high || used.has(i)) return; const cost = f === 0 ? 1.5 : Math.abs(f - hand) + .15 * f; if (!best || cost < best[0]) best = [cost, i, f]; }); if (best) { used.add(best[1]); n[best[1] + 1] = best[2]; if (best[2]) hand = .6 * hand + .4 * best[2]; } }
      o[s] = { n, a: c.m }; } return o;
  }
  async function rock(p, io) {
    const P = await io.perform(), x = await inst(await io.rock()), part = { drums: 'drums', guitar: 'g2', bass: 'bass' }[p.player], role = { drums: 2, guitar: 0, bass: 1 }[p.player], whole = p.steps % (4 * p.beat) === 0, mix = P.DEFAULT_MIX(), r = { name: 'x', bars: whole ? p.steps / (4 * p.beat) : 1, beats: whole ? 4 : p.steps / p.beat, sub: p.beat, follow: false, g1: {}, g2: {}, bass: {}, drums: {} };
    if (part === 'drums') { for (const i in p.d) r.drums[TRACK[i]] = p.d[i].slice(0, p.steps).padEnd(p.steps, '.'); Object.assign(mix.drums, { kit: p.set.kit, snare: p.set.snare, hat: p.set.hat }); }
    if (part === 'g2') { r.g2 = tab({ n: cut(p) }, P.TUNINGS.E, 20); Object.assign(mix.g2, { amp: p.set.amp, style: p.set.hand, takes: 1, pedals: { comp: [p.set.amp === 4 ? 1 : 0, .4, .6] } }); } if (part === 'bass') { r.bass = tab({ n: cut(p) }, P.bassTuning('E'), 20); Object.assign(mix.bass, { pick: p.set.hand, grit: .35, gain: .3 }); }
    // twice round, and the second is the recording: what rings at the end is ringing at the start, so it loops
    const song = { bpm: p.bpm, tuning: 'E', cents: { g1: [], g2: [], bass: [] }, seed: p.take, feel: { human: 1, tune: .6, swing: 0, lead: 0, g1: 0, g2: 0, bass: 0, drums: 0 }, riffs: [r], order: [[0, 2]], mix }, pf = P.perform(song, { mode: 'song', once: true, limit: 600 }), t = (pf.parts[part] || [])[0], SR = 48000, CH = 4800, len = Math.round(secs(p) * SR), from = Math.round((secs(p) + .016) * SR); if (!t || !t.notes.length) return { l: new Float32Array(len), r: null, sr: SR };
    x.rk_init(role, 11 + p.take); const set = P.settings(song, part, 0); for (const k in set) x.rk_set(+k, set[k]); x.rk_apply(); const f = t.notes.flat(), a = x.rk_notes(f.length); new Float64Array(x.memory.buffer, a, f.length).set(f); if (t.curves.length) { const c = x.rk_curves(t.curves.length); new Float64Array(x.memory.buffer, c, t.curves.length).set(t.curves); } x.rk_wah(0); x.rk_load(t.notes.length, 2 * secs(p) + 1);
    const total = Math.ceil((from + len) / CH) * CH, L = new Float32Array(total), R = role === 2 ? new Float32Array(total) : null, get = (q) => new Float32Array(x.memory.buffer, q, CH);
    for (let i = 0; i < total; i += CH) { if (R) { x.rk_drums(CH); L.set(get(x.rk_l()), i); R.set(get(x.rk_r()), i); } else { x.rk_dry(CH); x.rk_at(i); L.set(get(x.rk_amp(CH)), i); } }
    return { l: L.slice(from, from + len), r: R && R.slice(from, from + len), sr: SR };
  }
  const cut = (p) => Object.fromEntries(Object.entries(p.n).filter(([s]) => +s < p.steps));
  function score(p) {       // the quartet tracker's song: one player, everyone else resting
    const cell = (n) => (n === undefined ? '....' : n < 0 ? '====' : N[n % 12][0] + (N[n % 12][1] === '#' ? '#-' : '--') + (Math.floor(n / 12) - 1)), REST = '.... .... .... ... . ... .. .......', [lo, hi] = STR[p.player];
    const o = ['SQTracker 4', 'title part', `bpm ${p.bpm}`, `lpb ${p.beat}`, `reverb ${[0, .22, .7][p.set.room]}`, `player 1 ${p.player} vol 0 pan 0 hum ${p.set.timing ? .5 : 0} show 3 body 1 mute 0 solo 0 name Part`]; for (let i = 2; i < 5; i++) o.push(`player ${i} violin vol 0 pan 0 hum 0.5 show 1 body 1 mute 0 solo 0 name Rest`); o.push('order 0', `pattern 0 ${p.steps} key 0 Part`);
    let mode = 'arco', vib = false, dyn = '', held = 0; for (let s = 0; s < p.steps; s++) {
      const c = p.n[s], id = String(s).padStart(3, '0'); if (!c) { o.push(`${id} | ${[REST, REST, REST, REST].join(' | ')}`); continue; } const has = (m) => c.m.includes(m), n = c.n.map((m) => { while (m < lo) m += 12; while (m > hi) m -= 12; return m; }), cmd = []; if (s === 0 || !held) { if (p.set.mute && !dyn) cmd.push('sord'); }
      if (n.length) { const w = has('z') ? 'pizz' : has('t') ? 'trem' : 'arco'; if (w !== mode) { if (mode === 'trem') cmd.push('det'); if (w !== 'arco') cmd.push(w); else if (mode === 'pizz') cmd.push('arco'); mode = w; } if (has('v') !== vib) { vib = has('v'); cmd.push(vib ? 'mvib' : 'vib 100'); } if (has('g') && held) cmd.push('port 140'); }
      const want = has('!') ? 'f..' : has('q') ? 'p..' : 'mf.', d = n.length && want !== dyn ? (dyn = want) : '...'; const keys = n.length ? n : Array(held || 1).fill(-1), cols = [0, 1, 2].map((i) => cell(keys[i] ?? (i < held ? -1 : undefined))); held = n.length; if (cmd.length) o.push(`${id} + player 1: ${cmd.join(', ')}`);
      o.push(`${id} | ${cols.join(' ')} ... ${has('~') && n.length ? '~' : '.'} ${d} ${has('!') ? '>' : '.'}${has('*') ? '*' : '.'} ....... | ${[REST, REST, REST].join(' | ')}`);
    } return o.join('\n') + '\n';
  }
  async function bowed(p, io) {
    const x = await inst(await io.sqt()), put = (u) => { const a = x.sqtw_alloc(u.byteLength); new Uint8Array(x.memory.buffer, a, u.byteLength).set(new Uint8Array(u.buffer, u.byteOffset, u.byteLength)); return a; }, SR = 44100, len = Math.round(secs(p) * SR); if (!Object.values(cut(p)).some((c) => c.n.length)) return { l: new Float32Array(len), r: null, sr: SR };
    x.sqtw_eng_init(SR); for (const [i, ir] of await io.bodies()) { const a = put(ir); x.sqtw_eng_body(i, a, ir.length); x.sqtw_free(a); } if (x.sqtw_ren_begin(put(new TextEncoder().encode(score(p) + '\0')))) { const u = new Uint8Array(x.memory.buffer, x.sqtw_error(), 200); throw Error('The strings could not read the part: ' + new TextDecoder().decode(u.subarray(0, u.indexOf(0)))); }
    while (x.sqtw_ren_step() < 2); const n = Math.min(len, x.sqtw_ren_frames()), b = new Float32Array(x.memory.buffer, x.sqtw_ren_buffer(), 2 * n), l = new Float32Array(len), r = new Float32Array(len); for (let i = 0; i < n; i++) { l[i] = b[2 * i]; r[i] = b[2 * i + 1]; } return { l, r, sr: SR };
  }
  function voice(p) {      // each note says the word, until the next one
    const SR = 48000, len = Math.round(secs(p) * SR), l = new Float32Array(len), S = Object.keys(cut(p)).map(Number).sort((a, b) => a - b); S.forEach((s, i) => { const c = p.n[s], a = Math.round(s / p.steps * len), b = i + 1 < S.length ? Math.round(S[i + 1] / p.steps * len) : len; for (const m of c.n) { const y = PFVox.render(PFVox.SOUNDS[p.set.word], m, (b - a) / SR, SR, p.take); for (let j = 0; j < y.length && a + j < len; j++) l[a + j] += y[j] * (c.m.includes('!') ? 1.3 : 1); } }); return { l, r: null, sr: SR };
  }
  async function render(p, io) { const o = await (p.player === 'voice' ? voice(p) : STR[p.player] ? bowed(p, io) : rock(p, io)); let k = 0; for (const c of [o.l, o.r]) if (c) for (const v of c) k = Math.max(k, Math.abs(v)); if (k > 1e-6) for (const c of [o.l, o.r]) if (c) for (let i = 0; i < c.length; i++) c[i] *= .89 / k; return o; }
  return { PLAYERS, PADS, LABELS, opts, marks, blank, head, line, write, render, score, secs, name, midi, range: (p) => STR[p] || (p === 'voice' && [33, 81]) || (p === 'bass' ? [28, 63] : [40, 84]), key: (p) => write(0, p).slice(1).join() + p.player };
})();
