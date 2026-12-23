// perform.js - a written riff becomes a performance: who plays when, how hard and how well in tune. Pure functions, no audio.
//
// Human timing is not independent noise. On a real thrash drum track (2210 hits) the distance from the grid has a standard
// deviation of about 11 ms (measuring error included), a hit's error is correlated .38 with the one before and .16 with the
// one before that, and beats show no trend. So: a slow drift the whole band shares, each player's own wander around it, and a
// little independent scatter. The takes of a double-tracked guitar share most of the player's timing (the same hands know the
// same riff) and differ by a few ms, a few cents and their own pick strokes.
export const TUNINGS = { E: [64, 59, 55, 50, 45, 40], 'Drop D': [64, 59, 55, 50, 45, 38], 'E flat': [63, 58, 54, 49, 44, 39], D: [62, 57, 53, 48, 43, 38], 'Drop C': [62, 57, 53, 48, 43, 36], DADGAD: [62, 57, 55, 50, 45, 38], 'Open D': [62, 57, 54, 50, 45, 38], FACGCE: [64, 60, 55, 48, 45, 41], '7 string': [64, 59, 55, 50, 45, 40, 35], '7 string drop A': [64, 59, 55, 50, 45, 40, 33] };
const STD = [43, 38, 33, 28], OWN = { DADGAD: [43, 38, 33, 26], 'Open D': [43, 38, 33, 26], FACGCE: STD };
export const bassTuning = (t) => OWN[t] || (TUNINGS[t] || TUNINGS.E).slice(2).map((v) => v - 12);        // with a 7-string guitar, a 5-string bass
// The piano and the strings are written as note names, on lines: line -> MIDI note where a guitar has string -> fret, and 0 ends the note on that line.
// The other parts are written the same way. A song has them only if they were added: song.mix.keys, song.mix.strs, song.mix.timp ...
export const EXTRA = ['keys', 'strs', 'timp', 'cello', 'nylon', 'choir', 'organ', 'bells', 'perc'], noted = (p) => EXTRA.includes(p);
export const LINES = { keys: [['Right hand', 36, 108], ['', 36, 108], ['', 36, 108], ['', 36, 108], ['Left hand', 21, 84], ['', 21, 84]], strs: [['Violins 1', 55, 100], ['Violins 2', 55, 93], ['Violas', 48, 84], ['Cellos', 36, 74], ['Basses', 28, 55]], timp: [['Timpani', 36, 57]], cello: [['Solo cello', 36, 81]], nylon: [['Nylon guitar', 40, 83], ['', 40, 83], ['', 40, 83], ['', 40, 83], ['', 40, 83], ['', 40, 83]],
  choir: [['Sopranos', 57, 84], ['Altos', 50, 79], ['Tenors', 45, 74], ['Basses', 36, 67]], organ: [['Manuals', 28, 96], ['', 28, 96], ['', 28, 96], ['', 28, 96], ['Pedals', 24, 72], ['', 24, 72]], bells: [['Glockenspiel', 72, 108], ['Tubular bells', 48, 84]], perc: [['Sleigh bells', 60, 60], ['Bass drum', 60, 60], ['Cymbal roll', 60, 60]] };       // percussion has no pitch: a hit is note 60
export const EXTRA_MIX = { keys: () => ({ pedal: 1, expr: .7, low: .5, high: .5, pedals: {}, level: 0, reverb: .3, mute: 0, solo: 0 }), strs: () => ({ size: 1, low: .5, high: .5, pedals: {}, level: 0, reverb: .45, mute: 0, solo: 0 }), timp: () => plain(.4), cello: () => plain(.5), nylon: () => plain(.35), choir: () => plain(.6), organ: () => plain(.5), bells: () => plain(.4), perc: () => plain(.35) };
function plain(reverb) { return { low: .5, high: .5, pedals: {}, level: 0, reverb, mute: 0, solo: 0 }; }
export const DYN = [[20, 'pp'], [40, 'p'], [60, 'mf'], [80, 'f'], [100, 'ff']], SEATS = [1, 3, 6];
const loud = (k) => { const x = Math.max(0, Math.min(4, k / 20 - 1)), V = [34, 52, 70, 92, 116], i = Math.min(3, x | 0); return V[i] + (V[i + 1] - V[i]) * (x - i); };
export const openTuning = (song, p) => (song.tunings || {})[p] || (p === 'bass' ? bassTuning(song.tuning) : TUNINGS[song.tuning] || TUNINGS.E);
export const stringsOf = (p, song) => (noted(p) ? LINES[p] : openTuning(typeof song === 'string' ? { tuning: song } : song, p)).length;
// a capo: frets are counted from it, so fret 0 is the string stopped by the capo and everything sounds that much higher. song.capo = { g1: 2 }, absent when there is none
export const capoOf = (song, p) => (p === 'bass' ? 0 : (song.capo || {})[p] || 0), maxFret = (song, p) => (noted(p) ? 127 : 22 - capoOf(song, p));
export const opensOf = (song, p) => (noted(p) ? LINES[p].map(() => 0) : openTuning(song, p).map((v) => v + capoOf(song, p)));       // what fret 0 sounds, first string first
export const DRUMS = ['Crash L', 'Crash R', 'Ride', 'Ride bell', 'Open hat', 'Hat', 'Foot hat', 'Tom high', 'Tom mid', 'Tom floor', 'Snare', 'Kick'];
const KIT = [5, 6, 7, 8, 3, 2, 4, 9, 10, 11, 1, 0];
export const PARTS = ['g1', 'g2', 'bass', 'drums', 'keys', 'strs', 'timp', 'cello', 'nylon', 'choir', 'organ', 'bells', 'perc'];       // new ones at the end: the seeds count from here

export function rng(seed) { let a = seed >>> 0; const u = () => { a = (a + 0x6d2b79f5) | 0; let t = Math.imul(a ^ (a >>> 15), 1 | a); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
  u.n = () => Math.sqrt(-2 * Math.log(1 - u())) * Math.cos(2 * Math.PI * u()); return u; }
const hash = (...a) => a.reduce((h, x) => Math.imul(h ^ (x + 0x9e37), 0x01000193) >>> 0, 0x811c9dc5);

// an instrument's body: a WAV file (16-bit or float, mono) at the rate wanted (windowed sinc), with unit energy
export const TAPS = 8192;
export function body(buf, to) {
  const d = new DataView(buf), id = (p) => String.fromCharCode(...new Uint8Array(buf, p, 4)); let p = 12, from = 44100, bits = 16, x = null; while (p + 8 <= buf.byteLength) { const n = d.getUint32(p + 4, true); if (id(p) === 'fmt ') { from = d.getUint32(p + 12, true); bits = d.getUint16(p + 22, true); } if (id(p) === 'data') x = Float32Array.from({ length: Math.min(n, buf.byteLength - p - 8) / (bits / 8) | 0 }, (_, i) => (bits === 32 ? d.getFloat32(p + 8 + 4 * i, true) : d.getInt16(p + 8 + 2 * i, true) / 32768)); p += 8 + n + (n & 1); }
  const n = Math.min(TAPS, Math.floor(x.length * to / from)), y = new Float32Array(n), r = from / to, c = Math.min(1, to / from), W = 24; let e = 0;
  for (let i = 0; i < n; i++) { const t = i * r; let v = 0; for (let k = Math.max(0, Math.ceil(t - W)); k <= Math.min(x.length - 1, t + W); k++) { const u = (k - t) * c; v += x[k] * (.5 + .5 * Math.cos(Math.PI * (k - t) / W)) * (u ? Math.sin(Math.PI * u) / (Math.PI * u) : 1); } y[i] = v; e += v * v; }
  e = Math.sqrt((from / to) / (e || 1)); return y.map((v) => v * e);
}

// a part as text: "0:6.0p 2:6.0p 4:6.0+5.2+4.2 ..." = step:string.fret(+string.fret), then marks:
// p palm mute, x dead, s slide to the next, h hammer / pull to the next, b bend a tone, B bend a semitone, v vibrato, r let ring, n harmonic, ! accent, . stop,
// t tapped by the picking hand, | a new chord: whatever still rings from the last one is stopped,
// d a whammy-bar dive that fades, b~75 / d~700 a bend / dive of so many cents, o wah open (toe down) and c wah closed (heel down) on this step, for a wah that is Played
// a cell: { n: { string: fret } or { line: note, 0 = ends }, a: marks, k: size }. A line of the strings may hold up to three notes (n has the highest, d: { line: [the others] }),
// written 1.76/72, and marks of its own (m: { line: marks }), written 1.76(p): they count instead of the step's for that line
export const LINE_MARKS = /[pxthvn!]/g, notesOf = (c, l) => (c.n[l] ? [c.n[l], ...((c.d || {})[l] || [])] : []), marksOf = (c, l) => (c.m && c.m[l] !== undefined ? c.a.replace(LINE_MARKS, '') + c.m[l] : c.a);
export function setNotes(c, l, L) { L = [...new Set(L)].sort((a, b) => b - a).slice(0, 3); if (L.length) c.n[l] = L[0]; else delete c.n[l]; if (c.d) delete c.d[l]; if (L.length > 1) (c.d ||= {})[l] = L.slice(1); if (c.d && !Object.keys(c.d).length) delete c.d; if (!L.length && c.m) { delete c.m[l]; if (!Object.keys(c.m).length) delete c.m; } }
export function parsePart(t) {
  const o = {}; for (const w of (t || '').trim().split(/\s+/)) {
    const m = /^(\d+):((?:\d\.\d+(?:\/\d+)*(?:\([a-zA-Z!]*\))?\+?)*)([a-zA-Z!.|]*)(?:~(\d+))?$/.exec(w); if (!m) continue; const c = { n: {}, a: m[3] };
    for (const q of m[2].split('+')) if (q) { const [, l, v, a] = /^(\d)\.([\d/]+)(?:\((.*)\))?$/.exec(q), N = v.split('/').map(Number); if (N.length > 1) setNotes(c, +l, N); else c.n[+l] = N[0]; if (a !== undefined) (c.m ||= {})[+l] = a.replace(/[^pxthvn!]/g, ''); }
    o[+m[1]] = c; if (m[4]) c.k = +m[4];
  } return o;
}
export function printPart(o, note) { return Object.keys(o).map(Number).sort((a, b) => a - b).map((s) => { const c = o[s]; return s + ':' + Object.keys(c.n).sort((a, b) => b - a).map((k) => k + '.' + [c.n[k], ...((c.d || {})[k] || [])].join('/') + (c.m && c.m[k] !== undefined ? `(${c.m[k]})` : '')).join('+') + c.a + (c.k && (note || /[bBd]/.test(c.a)) ? '~' + c.k : ''); }).join(' '); }
// can one player of this line bow these notes together? They need neighbouring strings and one hand
const OPEN = [[76, 69, 62, 55], [76, 69, 62, 55], [69, 62, 55, 48], [57, 50, 43, 36], [43, 38, 33, 28]], HAND = [7, 7, 6, 4, 3];
export function bowable(l, N) { const O = OPEN[l - 1]; for (let s = 0; s + N.length <= 4; s++) { const f = N.map((m, i) => m - O[s + i]), h = f.filter((v) => v > 0); if (f.every((v) => v >= 0 && v <= 14) && (!h.length || Math.max(...h) - Math.min(...h) <= HAND[l - 1])) return true; } return false; }
// who plays what: divided, the players share the notes out (the first takes the highest); as double stops everyone plays them all. A chord no hand can hold is always divided
export function share(l, N, marks, players) { const all = () => Array.from({ length: players }, () => N); if (N.length < 2) return all(); if (bowable(l, N) && (marks.includes('n') || players < N.length)) return all(); return Array.from({ length: players }, (_, k) => (players < N.length ? N.filter((_, i) => i % players === k) : [N[k % N.length]])); }
export const steps = (r) => Math.round(r.bars * r.beats * r.sub);
// the bass can shadow guitar 1: the lowest note, one string set down
// Preserve the original mapping for legacy songs. Independent tunings map the lowest played guitar note by pitch.
export function followBass(g, song) {
  if (!song.tunings) return shadow(g, song.tuning, capoOf(song, 'g1'));
  const G = opensOf(song, 'g1'), B = openTuning(song, 'bass'), out = {};
  for (const step in g) {
    const c = g[step], strings = Object.keys(c.n).map(Number);
    if (!strings.length) { if (c.a.includes('.')) out[step] = { n: {}, a: '.' }; continue; }
    const s = strings.reduce((a, b) => G[a - 1] + c.n[a] < G[b - 1] + c.n[b] ? a : b);
    let midi = G[s - 1] + c.n[s] - 12;
    while (midi < Math.min(...B)) midi += 12;
    const choices = B.map((v, i) => ({ i, fret: midi - v })).filter((x) => x.fret >= 0 && x.fret <= 22).sort((a, b) => a.fret - b.fret);
    if (choices.length) out[step] = { n: { [choices[0].i + 1]: choices[0].fret }, a: c.a.replace(/[^xshv!r|]/g, '') };
  }
  return out;
}
export function shadow(g, tuning, capo = 0) { const tun = TUNINGS[tuning] || TUNINGS.E, B = OWN[tuning]; const o = {}; for (const s in g) { const c = g[s], k = Object.keys(c.n).map(Number); if (!k.length) { if (c.a.includes('.')) o[s] = { n: {}, a: '.' }; continue; } const b = Math.max(...k); if (b < 3) { o[s] = { n: {}, a: '.' }; continue; } let to = { [b - 2]: c.n[b] + capo }; if (B) { let m = tun[b - 1] + capo + c.n[b] - 12; while (m < B[3]) m += 12; const i = B.findIndex((v) => v <= m); to = { [i + 1]: m - B[i] }; } o[s] = { n: to, a: c.a.replace(/[^xshv!r|]/g, '') }; } return o; }

// where: {mode: 'riff' | 'song', riff, from (index into the order), limit (s), once}
// tempo: a riff runs at its own share of the song's tempo and may glide to another by its end. Seconds from the riff's start to a beat, and back
export const secs = (e, b) => (e.a === e.z ? b * e.q / e.a : e.q * e.B / (e.z - e.a) * Math.log(1 + (e.z - e.a) / e.a * b / e.B));
export const beatOf = (e, t) => (e.a === e.z ? t * e.a / e.q : e.B * e.a / (e.z - e.a) * (Math.exp(t * (e.z - e.a) / (e.q * e.B)) - 1));
export function timeline(song, where) {
  const out = [], q0 = 60 / song.bpm; let t = 0; const order = where.mode === 'riff' ? [[where.riff, 1]] : song.order.slice(where.from || 0), limit = where.limit || 600;
  const seen = {}; let guard = 0;
  do { for (let oi = 0; oi < order.length; oi++) { const [ri, times] = order[oi], r = song.riffs[ri]; if (!r) continue; for (let k = 0; k < times && t < limit; k++) { const e = { a: (r.tempo || 100) / 100, z: (r.tempo2 || r.tempo || 100) / 100, B: r.bars * r.beats, q: q0 / (r.half ? .5 : 1) }, len = secs(e, e.B); out.push({ ...e, riff: ri, at: where.mode === 'riff' ? -1 : oi + (where.from || 0), t, len, pass: (seen[ri] = (seen[ri] || 0) + 1) - 1 }); t += len; } } } while (!where.once && t < limit && ++guard < 5000);
  return { list: out, dur: t };
}

export function perform(song, where) {
  const TL = timeline(song, where), f = song.feel, hu = f.human, sr = song.seed || 1, btun = openTuning(song, 'bass');
  // the band's shared drift, a value every beat of the whole performance
  const R = rng(hash(sr, 1)), nb = Math.ceil(TL.dur / (60 / song.bpm)) + 8, drift = [0]; for (let i = 1; i < nb; i++) drift.push(.86 * drift[i - 1] + R.n() * 2.4e-3 * hu);
  const D = (t) => { const x = Math.max(0, t / (60 / song.bpm)), i = Math.min(nb - 2, x | 0); return drift[i] + (drift[i + 1] - drift[i]) * (x - i); };
  const sw = (r, s) => { const h = r.sub >= 4 ? r.sub / 2 : r.sub === 2 ? 1 : 0; if (!f.swing || !h) return 0; const u = r.sub >= 4 ? r.sub / 4 : 1, k = Math.floor(s / u); return k % 2 ? f.swing / 3 * u / r.sub : 0; };   // the off 16ths (or 8ths), in quarters
  const at = (e, r, s) => e.t + secs(e, s / r.sub + sw(r, s));
  // "drums lead": the drummer pushes and pulls the time, and the others, who can only react to it, come about half a beat behind
  const lead = (f.lead || 0) * hu, B = rng(hash(sr, 31)), sway = [0]; for (let i = 1, w = 0; i < nb; i++) { w = .75 * w + B.n() * 9e-3 * lead; sway.push(.88 * sway[i - 1] + w); }
  const S = (t) => { if (!lead) return 0; const x = Math.max(0, t / (60 / song.bpm)), i = Math.min(nb - 2, x | 0); return sway[i] + (sway[i + 1] - sway[i]) * (x - i); }, late = .55 * 60 / song.bpm;
  const wander = (seed, phi, sd) => { const g = rng(seed); let v = 0; const k = Math.sqrt(1 - phi * phi); return () => (v = phi * v + k * g.n() * sd); };
  const out = { dur: TL.dur, list: TL.list, parts: {} }, once = where.once;

  const events = (part) => { const ev = []; TL.list.forEach((e, ei) => { const r = song.riffs[e.riff], src = part === 'bass' && r.follow ? followBass(r.g1 || {}, song) : r[part] || {}, n = steps(r); for (const s of Object.keys(src).map(Number).sort((a, b) => a - b)) if (s < n) ev.push({ s, e, r, c: src[s], t0: at(e, r, s), q: s / r.sub, ei }); }); return ev; };

  const strings = (part, take, side) => {
    const ev = events(part), lay = (f[part] || 0) * 1e-3, id = PARTS.indexOf(part), own = wander(hash(sr, 11, id), .4, 4.2e-3 * hu), mine = rng(hash(sr, 12, id, take + 1)), W = wander(hash(sr, 13, id, take + 1), .3, 2.4e-3 * hu), F = wander(hash(sr, 14, id, take + 1), .5, .045 * hu), bass = part === 'bass', tun = opensOf(song, part);
    const style = bass ? 0 : song.mix[part].style, slap = bass && song.mix.bass.pick === 2, fine = (song.cents || {})[part] || [], neat = (style === 2 ? .4 : 1) * (f.tune ?? 1), cents = [0, 1, 2, 3, 4, 5].map(() => mine.n() * .022 * hu * neat); cents.push(rng(hash(sr, 15, id, take + 1)).n() * .022 * hu * neat); cents.push(rng(hash(sr, 19, id, take + 1)).n() * .022 * hu * neat); const notes = [], curves = []; let lastDown = false, lastT = -9; const pend = {};
    const T = ev.map((x) => Math.max(0, x.t0 + D(x.t0) + S(x.t0 - late) + lay + own() + W()));
    const wild = ev.some((x) => x.c.a.includes('t')), loose = rng(hash(sr, 16, id, take + 1)); if (wild) ev.forEach((x, i) => { const p = ev[i - 1]; if (x.c.a.includes('t') || (p && p.c.a.includes('h'))) T[i] += .0045 * hu * loose.n(); });
    for (let i = 1; i < T.length; i++) if (T[i] < T[i - 1] + .03) T[i] = T[i - 1] + .03;
    // where the harmony changes, so that nothing rings on into the next chord: at a |, and where a bar starts on a new lowest note
    const low = (x) => { const k = Object.keys(x.c.n).map(Number); return k.length ? Math.min(...k.map((s) => (bass ? btun : tun)[s - 1] + x.c.n[s])) : null; }; let root = null;
    const fresh = ev.map((x, i) => { const l = low(x), bar = !i || ev[i - 1].ei !== x.ei || Math.floor(ev[i - 1].q / x.r.beats + 1e-6) !== Math.floor(x.q / x.r.beats + 1e-6); if (l === null) return false; if (x.c.a.includes('|') || (bar && l !== root)) { root = l; return true; } return false; });
    // no two strokes alike: the pick wanders along the string and turns in the fingers, most of all when one note repeats, and a repeated note grows or fades on its way
    const touch = rng(hash(sr, 17, id, take + 1)), roam = wander(hash(sr, 18, id, take + 1), .8, .06 * hu), key = (x) => x && Object.entries(x.c.n).join(), reps = ev.map(() => null);
    for (let i = 0; i < ev.length;) { let j = i + 1; while (j < ev.length && key(ev[i]) && key(ev[j]) === key(ev[i]) && ev[j].t0 - ev[j - 1].t0 < .6) j++; if (j - i > 1) { const arc = (touch() < .65 ? 1 : -1) * (.1 + .08 * touch()); for (let k = i; k < j; k++) reps[k] = arc * ((k - i) / (j - i - 1) - .5); } i = j; }
    ev.forEach((x, i) => {
      const { c, r } = x, ks = Object.keys(c.n).map(Number).sort((a, b) => b - a); if (!ks.length) return;
      const nx = ev[i + 1], stop = x.e.t + x.e.len, tn = nx ? (nx.ei !== x.ei && T[i + 1] > stop + .06 ? stop : T[i + 1]) : stop, gap = tn - T[i], t = T[i] + .02, chord = ks.length > 1, a = c.a, pm = a.includes('p'), dead = a.includes('x'), tap = a.includes('t'), next = nx && nx.c;
      // picking: everything down while the hand can, alternating when it can't (sixteenths above about 110 bpm)
      const fast = x.t0 - lastT < .135 || (nx && nx.t0 - x.t0 < .135), down = tap || (fast ? !(lastDown && x.t0 - lastT < .135) : true); if (!tap) { lastT = x.t0; lastDown = down; }
      const beat = x.q % r.beats, met = beat === 0 ? 1.07 : beat % 1 === 0 ? 1.02 : .96, force = met * (down ? 1 : .92) * (a.includes('!') ? 1.22 : 1) * (1 + F());
      const rep = reps[i], more = rep === null ? 0 : 1, press = Math.max(.6, 1 + hu * (more * (rep + (beat % 1 ? -.05 : .03)) + (more ? .08 : .03) * touch.n())), where = Math.max(.7, Math.min(1.35, 1 + roam() + (more ? .17 : .05) * hu * touch.n())), turn = Math.max(.75, Math.min(1.2, 1 + (more ? .14 : .05) * hu * touch.n()));
      const order = down ? ks : [...ks].reverse();
      order.forEach((s, k) => {
        const fret = c.n[s], midi = (bass ? btun : tun)[s - 1] + (fine[s - 1] || 0) / 100 + fret + cents[(bass ? s + 1 : s - 1)] + (fret ? mine.n() * .018 * hu * neat : 0) - (style === 0 && !bass ? .02 : 0);
        const strum = k * (chord ? (style === 2 ? .009 : .0022) * (1 + .3 * mine.n() * hu) : 0), leg = pend[s]; delete pend[s];
        const same = next && next.n[s] !== undefined, ring = a.includes('r');
        let end = tn - .004;
        if (ring) { let j = i + 1; while (j < ev.length && !fresh[j] && ev[j].c.n[s] === undefined && !ev[j].c.a.includes('.')) j++; end = j < ev.length ? T[j] - (fresh[j] ? .02 : .004) : stop + 2.5; if (j < ev.length ? ev[j].ei !== x.ei && T[j] > stop + .06 : x.ei < TL.list.length - 1) end = stop - .02; end = Math.min(end, t + 6); }
        else if (!pm && !dead && chord && nx) end = tn - .022 - .008 * mine() * hu;               // the hand lifts to move
        else if (!pm && nx && !chord) end = same && next.n[s] === fret ? tn + .004 : tn - .003;
        if (dead) end = Math.min(end, t + .07);
        if (pm) end = tn + .02;
        end = Math.max(end, t + .03) + .02 * 0;
        const slide = a.includes('s') && same, ham = a.includes('h') && same; let cv = null; const d = tn - T[i];
        if (slide) { const w = Math.min(.08, d * .5); cv = [[0, 0], [d - w, 0], [d, next.n[s] - fret]]; end = tn; pend[s] = 1; }
        else if (ham) { end = tn; pend[s] = 1; }
        else if (/[bB]/.test(a)) { const to = c.k ? c.k / 100 + mine.n() * .012 * hu : (a.includes('b') ? 2 : 1) + mine.n() * .02 * hu, up = Math.min(.16, d * .45), on = Math.min(.05, d * .15); cv = [[0, 0], [on, 0], [on + up * .6, to * .72], [on + up, to]]; if (a.includes('v') || d > .5) vib(cv, on + up + (a.includes('v') ? .04 : .1), d, a.includes('v') ? .42 : .16, to); else cv.push([d + 1, to]); }
        else if (a.includes('d')) { const deep = (c.k || 1200) / 100, on = Math.min(.25, d * .3); cv = []; for (let u = 0; u <= 1.001; u += .05) cv.push([on + u * (d - on), -deep * u * u * (1.6 - .6 * u)]); cv.unshift([0, 0]); }
        else if (a.includes('v') || (style === 1 && d > .42 && !chord)) { cv = [[0, 0]]; vib(cv, .16 + .05 * mine(), d, .24, 0); }
        function vib(cv, t0, t1, dep, base) { const rate = 5.3 + mine.n() * .3 * hu, dd = dep * (1 + .15 * mine.n() * hu), ph = 0; for (let u = t0; u < t1 + .02; u += .008) cv.push([u, base + dd * Math.min(1, (u - t0) / .2) * (base ? -.5 * Math.sin(2 * Math.PI * rate * (u - t0)) : .5 - .5 * Math.cos(2 * Math.PI * rate * (u - t0) + ph))]); }
        if (bass) { notes.push([t + strum, end, s, midi, Math.min(1, .8 * force * press), 0, 0, 0, 0, (leg || tap) && !dead ? 1 : slap || a.includes('S') ? (s <= 2 ? 23 : 22) + (dead ? 100 : 0) : dead ? 7 : 0, 0, 0, 0]); return; }
        let palm = 0, hold = 0, pos = 0, ang = 0, fo = force * press;
        if (tap) fo *= TAP;
        else if (dead) { palm = 2.5; fo *= .9; }
        else if (pm) { palm = (chord ? .8 : 1) * (1 + .1 * mine.n() * hu); hold = Math.max(0, Math.min(.07, (d - .14) * .5)); pos = .0896 * (1 + .065 * side) * (1 + .03 * mine.n() * hu); ang = 1.28; fo *= chord ? 1.1 : 1; }
        else if (chord) fo *= style === 2 ? .6 : 1.3 * [1, .9, .55, .55, .5, .45, .4][k];
        else if (style === 0) { palm = .081; fo *= 1.2; pos = .0896 * (1 + .065 * side); ang = 1.28; if (s <= 3) { palm = 0; pos = .1; ang = 1.1; } }
        else fo *= style === 1 ? 1.15 : .6;
        if (a.includes('d')) hold = .55;
        if (wild && (leg || tap)) fo *= Math.max(.5, 1 + .16 * hu * loose.n());        // fingers land unevenly at speed
        pos = (pos || -1) * (palm && !dead ? 1 + .8 * Math.abs(where - 1) : where); ang = (ang || -1) * turn; if (!down) { pos *= more ? 1.1 : 1.04; ang *= more ? .87 : .93; } if (more && palm) palm *= Math.max(.7, 1 + .1 * hu * touch.n());
        let c0 = 0, cn = 0; if (cv) { c0 = curves.length / 2; cn = cv.length; for (const [p, v] of cv) curves.push(p, v); }
        notes.push([t + strum, end, s, midi, fo, palm, hold, pos, ang, (leg || tap) && !dead ? 1 : 0, a.includes('n') ? harmonic(fret) : 0, c0, cn]);
        if (a.includes('n')) notes[notes.length - 1][3] = midi - fret + (fret === 12 || fret === 7 || fret === 5 ? 0 : fret);
      });
    });
    const wah = []; ev.forEach((x, i) => { const m = /[oc]/.exec(x.c.a); if (m) wah.push(T[i] + .02, m[0] === 'o' ? .95 : .05); });
    notes.sort((p, q) => p[0] - q[0]); return { notes, curves, wah };
  };
  const TAP = 1.05, harmonic = (fr) => ({ 12: 2, 7: 3, 5: 4, 19: 3, 24: 4 }[fr] || 4);

  for (const p of ['g1', 'g2']) { const m = song.mix[p], used = song.riffs.some((r) => Object.keys(r[p] || {}).length); if (!used) continue; const takes = m.takes === 1 ? [[0, 0]] : m.takes === 4 ? [[0, -1], [1, 1], [2, -1], [3, 1]] : [[0, -1], [1, 1]]; out.parts[p] = takes.map(([k, side]) => ({ side, take: k, ...strings(p, k, side) })); }
  if (song.riffs.some((r) => r.follow || Object.keys(r.bass || {}).length)) out.parts.bass = [{ side: 0, take: 0, ...strings('bass', 0, 0) }];

  // the piano and the strings: every line holds its note until the line's next one, a 0, a stop or the end of the riff
  const written = (part) => {
    const lay = (f[part] || 0) * 1e-3, X = events(part).map((x) => ({ ...x, tb: Math.max(0, x.t0 + D(x.t0) + S(x.t0 - late) + lay) })), out = []; let ei = -1, dyn = 80; const open = {}, close = (l, t) => { if (open[l]) { open[l].end = t; delete open[l]; } }, clock = (t) => Math.max(0, t + D(t) + S(t - late) + lay);
    const K = [];        // the dynamics: [time, loudness, swells to the next]
    X.forEach((x, i) => {
      if (x.ei !== ei) { if (ei >= 0) { const e = TL.list[ei]; for (const l in open) close(l, clock(e.t + e.len)); } ei = x.ei; dyn = 80; K.push([clock(x.e.t), 80, false, true]); }
      if (x.c.k) { K.push([x.tb, x.c.k, x.c.a.includes('w')]); dyn = x.c.k; } else if (x.c.a.includes('w')) K.push([x.tb, dyn, true]);
      if (x.c.a.includes('.')) for (const l in open) close(l, x.tb);
      const beat = x.q % x.r.beats; for (const l of Object.keys(x.c.n).map(Number)) { close(l, x.tb); if (!x.c.n[l]) continue; open[l] = { t: x.tb, l, m: x.c.n[l], ms: notesOf(x.c, l), a: marksOf(x.c, l), i, ei, met: beat === 0 ? 1.04 : beat % 1 === 0 ? 1 : .96 }; out.push(open[l]); }
    });
    if (ei >= 0) { const e = TL.list[ei]; for (const l in open) close(l, clock(e.t + e.len)); }
    const at = (t) => { let i = 0; while (i + 1 < K.length && K[i + 1][0] <= t + 1e-6) i++; if (!K.length) return loud(80); const [a, v, w] = K[i], n = K[i + 1]; return w && n && !n[3] ? loud(v + (n[1] - v) * (t - a) / (n[0] - a)) : loud(v); };        // a swell goes on to the next dynamic in the riff
    out.forEach((n) => { n.v = at(n.t); n.swell = K.some(([a, , w], i) => w && K[i + 1] && !K[i + 1][3] && a < n.end && K[i + 1][0] > n.t); }); return { notes: out, X, at };
  };
  // Reading ahead, as a pianist does. The top notes are the melody; it breathes after a rest, after a note much longer than its neighbours, and every
  // four bars at the latest. Each phrase grows towards its highest point and relaxes at its end; the melody sings over the inner notes and comes a
  // little before them; a repeated note, a run and an off-beat are lighter; a wide chord with time around it is rolled a touch from the bottom.
  const phrasing = (W, X) => {
    const by = {}; for (const n of W) (by[n.i] ||= []).push(n); const G = Object.keys(by).map(Number).sort((a, b) => a - b).map((i) => { const N = by[i].sort((a, b) => b.m - a.m); return { N, x: X[i], t: N[0].t, m: N[0].m, tune: N[0].l <= 4 }; }), M = G.filter((q) => q.tune), P_ = [], beat = 60 / song.bpm;
    M.forEach((q, i) => { const p = M[i - 1], r = P_[P_.length - 1], gap = p ? q.t - p.t : 9, before = i > 1 ? p.t - M[i - 2].t : gap; if (!r || q.t - p.N[0].end > .3 * beat || (gap > .9 * beat && gap > 1.9 * before && r.length > 2) || q.t - r[0].t > 4 * q.x.r.beats * beat * .97) P_.push([q]); else r.push(q); });
    const cl = (v, a) => Math.max(-a, Math.min(a, v));
    for (const r of P_) { const T = Math.max(.01, r[r.length - 1].t - r[0].t), mean = r.reduce((a, q) => a + q.m, 0) / r.length; let k = 0; r.forEach((q, i) => { if (q.m > r[k].m || (q.m === r[k].m && i < r.length * .7)) k = i; }); const top = r.length < 3 ? 0 : Math.max(.35, Math.min(.8, (r[k].t - r[0].t) / T));
      r.forEach((q, i) => { const u = (q.t - r[0].t) / T, arc = r.length < 3 ? 0 : u < top ? -.1 + .2 * Math.sin(Math.PI / 2 * u / top) : .1 - .22 * Math.pow((u - top) / (1 - top || 1), 1.5), p = r[i - 1], io = p ? q.t - p.t : 1; q.g = arc + cl(.012 * (q.m - mean), .09) + (p && p.m === q.m ? -.07 : 0) + (io < .14 ? -.05 : 0); q.late = r.length > 2 && i === r.length - 1 ? .008 : 0; q.next = r[i + 1]; }); }
    let last = null; for (const q of G) { if (q.tune) last = q; else { q.g = last ? .7 * last.g : 0; q.late = 0; } }
    G.forEach((q, i) => { const room = G[i + 1] ? G[i + 1].t - q.t : 1, L = q.N.length; q.N.forEach((n, j) => { const top = j === 0 && q.tune, low = j === L - 1 && L > 1; n.sing = 1 + q.g + (L < 2 ? 0 : top ? .07 : low ? -.03 : -.13); n.move = q.late + (L < 2 ? 0 : top ? -.007 : room > .8 * beat && L > 3 ? -.004 * (j - 1) + .004 : .002); if (top && q.next && q.next.m !== q.m && Math.abs(q.next.t - n.end) < .02) n.join = .025; }); });
  };
  const piano = () => {
    const { notes: W, X } = written('keys'), g = rng(hash(sr, 41)), touch = wander(hash(sr, 42), .5, .05 * hu), own = wander(hash(sr, 43), .4, 4e-3 * hu), step = {}, wah = [], notes = [], ex = (song.mix.keys.expr ?? 0) * Math.min(1, hu); if (ex > 0) phrasing(W, X);
    for (const n of W) { const s = (step[n.i] ||= { d: own(), v: 1 + touch() }), high = !W.some((q) => q.i === n.i && q.m > n.m), short = n.a.includes('p'); let end = n.end - .012; if (short) end = Math.min(end, n.t + Math.max(.07, .4 * (n.end - n.t)));
      const t = Math.max(0, n.t + s.d + g.n() * 1.8e-3 * hu + ex * 1.4 * (n.move || 0)) + .02; if (!short) end += ex * (n.join || 0); notes.push([t, Math.max(t + .04, end + s.d + .02), 0, n.m, Math.max(1, Math.min(127, n.v * s.v * n.met * (high ? 1.05 : .95) * (1 + 1.4 * ex * ((n.sing || 1) - 1)) * (1 + .03 * g.n() * hu) * (n.a.includes('!') ? 1.2 : 1))), 0]); }
    // the foot: up as a new harmony is struck and down again just after it; off for short notes and rests
    if (song.mix.keys.pedal) { let root = null, ei = -1, bar = -1, down = false; X.forEach((x, i) => { const L = Object.values(x.c.n).filter((m) => m), low = L.length ? Math.min(...L) : null, b = Math.floor(x.q / x.r.beats + 1e-6), t = x.tb + ((step[i] || {}).d || 0) + .02; if (x.c.a.includes('.') || x.c.a.includes('p')) { if (down) wah.push(t, 0); down = false; root = null; return; } if (low === null) return; if (!down || x.ei !== ei || x.c.a.includes('|') || (b !== bar && low !== root)) { if (down) wah.push(Math.max(0, t - .005), 0); wah.push(t + .07, 1); down = true; root = low; } ei = x.ei; bar = b; }); if (down) wah.push(TL.dur + .02, 0); }
    notes.sort((p, q) => p[0] - q[0]); return [{ side: 0, take: 0, notes, curves: [], wah }];
  };
  const ART = { x: 8, t: 16, p: 13 };
  const bows = (part = 'strs') => {       // the section, or the solo cello, who is one player of their own
    const solo = part === 'cello', { notes: W, at: lev } = written(part), N = solo ? 1 : SEATS[song.mix.strs.size] || 3, out = [];
    for (let l = 1; l <= LINES[part].length; l++) { const seed = solo ? 6 : l;
      const L = W.filter((n) => n.l === l); if (!L.length) continue; const notes = [], wah = [], who = L.map((n) => share(solo ? 4 : l, n.ms, n.a, N));
      for (let k = 0; k < N; k++) {
        const g = rng(hash(sr, 51, seed, k)), own = wander(hash(sr, 52, seed, k), .6, 7e-3 * hu), late = N > 1 ? g.n() * 5e-3 * hu : 0, D_ = L.map(() => own() + late), T = L.map((n, i) => Math.max(0, n.t + D_[i] - (/[pxt!]/.test(n.a) ? .004 : .018)) + .02);      // a bow speaks slowly: long notes start a little early
        L.forEach((n, i) => { const nx = L[i + 1], joined = nx && nx.t - n.end < .01, d = n.end - n.t, art = 'xtp'.split('').find((c) => n.a.includes(c)), prev = L[i - 1], slur = prev && prev.a.includes('h') && n.t - prev.end < .01; let own1 = who[i][k], end = joined ? T[i + 1] - (own1.some((m) => who[i + 1][k].includes(m)) ? .02 : 0) : n.end + D_[i] + .01; if (art === 'p') end = Math.min(end, T[i] + Math.max(.06, Math.min(.16, .55 * d)));
          const fl = (n.a.includes('!') ? 1 : 0) + (slur && !art ? 64 : 0) + (n.a.includes('v') ? 128 : 0); const vel = Math.max(1, Math.min(127, n.v * n.met * (1 + .05 * g.n() * hu))), stop = bowable(solo ? 4 : l, own1) || own1.length < 2;
          own1.forEach((m, j) => { const late1 = stop ? 0 : .11 * (own1.length - 1 - j), t = T[i] + late1; notes.push([t, Math.max(t + .05, stop || !j ? end : t + .1), k, m, vel, (ART[art] || 0) + 100 * fl]); }); });       // more than one hand can hold, and nobody to share it with: broken, from the bottom
      }
      swells(L, lev, wah);
      notes.sort((p, q) => p[0] - q[0]); out.push({ side: 0, take: solo ? 5 : l - 1, notes, curves: [], wah });
    } return out;
  };
  function swells(L, lev, wah) { if (L.some((n) => n.swell)) for (const n of L) { if (!n.swell) { wah.push(n.t + .02, 1, Math.max(n.t, n.end - .01) + .02, 1); continue; } for (let t = n.t; t < n.end - .01; t += .05) wah.push(t + .02, lev(t) / n.v); } }       // inside a note: how far the swell has come since it began
  // choir, organ, bells and percussion: what pf_orch.c plays. Rows: start, end, its number there, note, loudness, 0. The singers of a line are a player of their own; the
  // seven of them come in and tune by themselves (in the C code), here the line as a whole breathes with the band
  const orch = (part) => {
    const { notes: W, at: lev } = written(part), id = EXTRA.indexOf(part), choir = part === 'choir', out = [], groups = choir ? [1, 2, 3, 4] : [0], ring = part === 'bells';
    for (const l of groups) {
      const L = l ? W.filter((n) => n.l === l) : W; if (!L.length) continue; const g = rng(hash(sr, 71, id, l)), touch = wander(hash(sr, 72, id, l), .5, (part === 'organ' ? 0 : .04) * hu), own = wander(hash(sr, 73, id, l), .5, (part === 'organ' ? 2e-3 : 5e-3) * hu), notes = [], wah = [];
      for (const n of L) { const kind = choir ? (n.a.includes('o') ? 8 : 7) : part === 'organ' ? 6 : ring ? (n.l === 1 ? 1 : 0) : [2, 4, 5][n.l - 1], late = own(), d = n.end - n.t, beat = n.met > 1 ? 1 : n.met === 1 ? .62 : .4;
        const t = Math.max(0, n.t + late - (choir ? .035 : 0) + (part === 'organ' ? 0 : g.n() * 1.5e-3 * hu)) + .02, end = ring || kind === 2 || kind === 4 ? t + .01 : n.a.includes('p') ? t + Math.max(.09, .4 * d) : Math.max(t + .08, n.end + late + .02 - (kind === 5 ? 0 : .03));
        notes.push([t, end, kind, n.m, Math.max(1, Math.min(127, n.v * (kind === 2 ? beat : n.met) * (n.a.includes('!') ? 1.2 : 1) * (1 + touch()))), 0]); }       // sleigh bells: a hand that marks the bar and the beat
      if (choir) swells(L, lev, wah); notes.sort((p, q) => p[0] - q[0]); out.push({ side: 0, take: choir ? l - 1 : 0, notes, curves: [], wah });
    } return out;
  };
  // the classical guitar: fingers, one a note; a chord is spread a little from the bass. The strings and frets are chosen by the instrument (pf_guitar.c)
  const fingers = () => {
    const { notes: W } = written('nylon'), g = rng(hash(sr, 81)), touch = wander(hash(sr, 82), .5, .05 * hu), own = wander(hash(sr, 83), .5, 5e-3 * hu), by = {}, notes = []; for (const n of W) (by[n.i] ||= []).push(n);
    for (const i in by) { const N = by[i].sort((a, b) => a.m - b.m), late = own(), v = 1 + touch(); N.forEach((n, k) => { const t = Math.max(0, n.t + late + k * (N.length > 2 ? .011 : .004) * hu + g.n() * 2e-3 * hu) + .02, d = n.end - n.t, top = k === N.length - 1 && N.length > 1; notes.push([t, Math.max(t + .05, n.a.includes('p') ? t + .45 * d : n.end + late + .02), 0, n.m, Math.max(1, Math.min(127, n.v * v * n.met * (n.l === 1 || top ? 1.05 : .84) * (1 + .04 * g.n() * hu) * (n.a.includes('!') ? 1.2 : 1))), 0]); }); }
    notes.sort((p, q) => p[0] - q[0]); return [{ side: 0, take: 0, notes, curves: [], wah: [] }];
  };
  // the timpani: a stroke a note, which rings until it has died away, or until a hand stops it (a 0, a stop, a short note). A roll is single strokes, left and right,
  // each a little different, and follows the swell it stands under. Rows: start, end, 0, note, loudness, 0 a stroke / 1 a hand on the skins
  const kettles = () => {
    const { notes: W, X, at } = written('timp'), g = rng(hash(sr, 61)), touch = wander(hash(sr, 62), .5, .05 * hu), own = wander(hash(sr, 63), .5, 5e-3 * hu), notes = [], put = (t, m, v, k = 0) => { t = Math.max(0, t) + .02; notes.push([t, t + .01, 0, m, Math.max(1, Math.min(127, v)), k]); };
    for (const n of W) { const d = n.end - n.t, late = own(), a = (n.a.includes('!') ? 1.2 : 1) * n.met, hand = X.some((x) => Math.abs(x.tb - n.end) < 1e-6 && (x.c.a.includes('.') || x.c.n[1] === 0));
      if (n.a.includes('t')) { let t = n.t, k = 0; while (t < n.end - .04) { put(t + late * (k ? 0 : 1) + g.n() * 4e-3 * hu, n.m, at(t) * (k ? .8 : a) * (1 + (k % 2 ? -.04 : .03) * hu + .05 * g.n() * hu)); t += .075 + .006 * Math.max(0, 1 - at(t) / 92); k++; } }
      else put(n.t + late + g.n() * 1.5e-3 * hu, n.m, n.v * a * (1 + touch()));
      if (n.a.includes('p')) put(n.t + late + Math.max(.14, .45 * d), n.m, 100, 1); else if (hand) put(n.end + late, n.m, 100, 1); }
    notes.sort((p, q) => p[0] - q[0]); return [{ side: 0, take: 0, notes, curves: [], wah: [] }];
  };
  for (const [p, play] of [['keys', piano], ['strs', bows], ['timp', kettles], ['cello', () => bows('cello')], ['nylon', fingers], ...['choir', 'organ', 'bells', 'perc'].map((p) => [p, () => orch(p)])]) if (song.mix[p] && song.riffs.some((r) => Object.values(r[p] || {}).some((c) => Object.values(c.n).some((m) => m)))) { const o = play(); if (o.some((t) => t.notes.length)) out.parts[p] = o; }

  // the drummer: two hands and two feet, each with its own small habits
  const hits = [], G = rng(hash(sr, 21)), own = wander(hash(sr, 22), .4, 4.2e-3 * (hu + lead)), loose = rng(hash(sr, 32)), lay = (f.drums || 0) * 1e-3; let feet = 0, lastKick = -9, wob = wander(hash(sr, 23), .7, .05 * hu);
  TL.list.forEach((e) => { const r = song.riffs[e.riff], n = steps(r), d = { ...r.drums }; if (lead) { const o = (d[10] || '').padEnd(n, '.'), busy = [2, 3, 4, 5].map((k) => d[k] || '').join(''); d[10] = [...o].map((c, s) => (c === 'o' && loose() < .22 * lead ? '.' : c === '.' && /x/i.test(busy) && !/[xX]/.test((o[s - 1] || '') + (o[s + 1] || '')) && loose() < .07 * lead ? 'o' : c)).join(''); }      // ghost notes come and go
    for (let s = 0; s < n; s++) {
    const t0 = at(e, r, s); let any = false, base = 0;
    DRUMS.forEach((_, k) => { const ch = (d[k] || '')[s] || '.'; if (ch === '.') return; if (!any) { any = true; base = t0 + D(t0) + S(t0) + lay + own(); }
      const beat = (s % Math.round(r.beats * r.sub)) % r.sub === 0, hand = k >= 2 && k <= 5; let v = ch === 'X' ? 1 : ch === 'x' ? .84 : .4, t = base + G.n() * 1.6e-3 * hu;
      if (hand && ch !== 'o') v *= (beat ? 1 : 1 - .22 * hu) * (1 + wob()); if (k === 11) { const quick = t0 - lastKick < .16; feet = quick ? 1 - feet : 0; lastKick = t0; if (feet) { if ((song.mix.drums || {}).feet) { v *= .74; t += 4e-3 * hu; } else { v *= 1 - .08 * hu; t += 1.8e-3 * hu; } } }
      if (k === 10 && ch !== 'o') t += .8e-3 * hu; v *= 1 + .04 * G.n() * hu; if (lead) v *= 1 + .1 * lead * loose.n(); if (k >= 7 && k <= 9) v *= 1 + .05 * G.n() * hu;
      hits.push([Math.max(0, t) + .02, KIT[k], Math.max(.05, Math.min(1.1, v))]); });
  } });
  hits.sort((p, q) => p[0] - q[0]); if (hits.length) out.parts.drums = [{ side: 0, take: 0, notes: hits, curves: [] }];
  return out;
}
// the board, in signal order. index = pf_pedals.h's; knobs: [name, default, kind]; kind 'beats' = note lengths, 'mode' = the wah's ways
export const BEATS = [[.25, '1/16'], [1 / 3, '1/8 triplet'], [.5, '1/8'], [.75, 'dotted 1/8'], [1, '1/4'], [2, '1/2'], [4, '1 bar'], [8, '2 bars'], [16, '4 bars']];
export const WAHS = ['Parked', 'Rocks in time', 'Each pick opens it', 'Louder opens it', 'Played (o / c in the tab)'];
export const PEDALS = [
  { id: 'gate', i: 0, name: 'Noise gate', c: '#6e7681', k: [['Threshold', .4]] },
  { id: 'comp', i: 1, name: 'Compressor', c: '#a83232', k: [['Sustain', .5], ['Level', .6]] },
  { id: 'wah', i: 2, name: 'Wah', c: '#2b2b2e', k: [['How', 1, 'mode'], ['Travel', .8], ['Sweep', 1, 'beats']] },
  { id: 'octave', i: 3, name: 'Octave', c: '#7a4f2a', k: [['Down', .6], ['Up', 0], ['Dry', .7]] },
  { id: 'fuzz', i: 4, name: 'Fuzz', c: '#3b6ea8', k: [['Fuzz', .7], ['Tone', .5], ['Level', .5]] },
  { id: 'drive', i: 5, name: 'Overdrive', c: '#3f8f4f', k: [['Drive', .4], ['Tone', .5], ['Level', .6]] },
  { id: 'dist', i: 6, name: 'Distortion', c: '#d97a1e', k: [['Drive', .5], ['Tone', .5], ['Level', .5]] },
  { id: 'phaser', i: 7, name: 'Phaser', c: '#c8641b', k: [['Sweep', 4, 'beats'], ['Depth', .7], ['Feedback', .3]] },
  { id: 'vibe', i: 8, name: 'Vibe', c: '#4c4f8f', k: [['Throb', 1, 'beats'], ['Depth', .7]] },
  { id: 'flanger', i: 9, name: 'Flanger', c: '#8b4fa3', k: [['Sweep', 8, 'beats'], ['Depth', .7], ['Feedback', .6]] },
  { id: 'tremolo', i: 10, name: 'Tremolo', c: '#2e8c8c', k: [['Pulse', .5, 'beats'], ['Depth', .7], ['Chop', .2]] },
  { id: 'chorus', i: -1, name: 'Chorus', c: '#3a78c2', k: [['Speed', .35], ['Depth', .5], ['Mix', .5]] },
  { id: 'delay', i: -1, name: 'Delay', c: '#2f7f63', k: [['Time', .75, 'beats'], ['Repeats', .4], ['Mix', .4]] },
];
export const pedalsOf = (part) => (part === 'drums' ? PEDALS.filter((p) => ['delay'].includes(p.id)) : noted(part) ? PEDALS.filter((p) => p.i < 0) : PEDALS);
// a riff may have its own sound for a guitar or the bass: riff.fx[part] holds these, over the song's
export const OWN_FX = ['amp', 'gain', 'bass', 'mid', 'treble', 'grit', 'pick', 'reverb', 'level', 'pedals'];
export const songAt = (song, ri) => { const f = (song.riffs[ri] || {}).fx; if (!f) return song; const mix = { ...song.mix }; for (const p in f) mix[p] = { ...mix[p], ...f[p] }; return { ...song, mix }; };
export function scenes(song, part, side, list) {       // [frame, settings] wherever the sound changes, a moment before the riff's first note
  if (part === 'drums' || noted(part) || !song.riffs.some((r) => r.fx && r.fx[part])) return []; const o = []; let was = '';
  for (const e of list) { const v = settings(songAt(song, e.riff), part, side), k = JSON.stringify(v); if (k !== was) o.push([o.length ? Math.max(1, Math.round((e.t - .02) * 48000)) : 0, v]); was = k; } return o;
}
export function settings(song, part, side) {       // what the engine is told: rock_wasm.c's numbers
  if (noted(part)) return {}; const m = song.mix[part], tun = openTuning(song, part === 'g2' ? 'g2' : 'g1'), o = { 1: m.gain, 2: m.bass, 3: m.mid, 4: m.treble, 14: side, 21: 60 / song.bpm }; tun.forEach((v, i) => (o[i < 6 ? 15 + i : 22] = v)); if (tun.length < 7) o[22] = 0; const bt = openTuning(song, 'bass'); for (let i = 0; i < 5; i++) o[24 + i] = bt[i] || 0; o[33] = bt[5] || 0; if (part === 'drums') return { 23: m.kit || 0, 29: m.hat || 0, 30: m.snare || 0, 31: m.wires ?? 1, 32: m.hiss ?? 1 };
  if (part === 'bass') { o[11] = m.grit; o[12] = m.pick; } else { o[0] = m.amp; o[13] = m.style; }
  for (const p of PEDALS) { if (p.i < 0) continue; const v = m.pedals[p.id]; for (let j = 0; j < 4; j++) o[100 + 4 * p.i + j] = v ? v[j] || 0 : 0; } return o;
}
export const DEFAULT_MIX = () => ({
  g1: { amp: 0, gain: .5, bass: .5, mid: .5, treble: .5, pedals: {}, style: 0, takes: 2, width: 1, level: 0, reverb: .12, mute: 0, solo: 0 },
  g2: { amp: 1, gain: .5, bass: .5, mid: .5, treble: .5, pedals: { delay: [1, .75, .35, .35] }, style: 1, takes: 1, width: 0, level: 0, reverb: .25, mute: 0, solo: 0 },
  bass: { pedals: {}, grit: .5, pick: 0, gain: .5, bass: .5, mid: .5, treble: .5, level: 0, reverb: 0, mute: 0, solo: 0 },
  drums: { kit: 0, hat: 1, snare: 1, wires: .6, hiss: .5, feet: 0, level: 0, pedals: {}, reverb: .3, mute: 0, solo: 0 },
  room: 1.6, glue: .5, level: 0 });
