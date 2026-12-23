// staff.js - standard notation for the tab: what to write (key, notate: plain data, no canvas) and how to draw it. Every note stands above its own step
// of the tab, so the two read together. Guitars are written an octave above where they sound (treble clef with an 8), the bass likewise (bass clef, 8).
// One voice: a note is written until the next thing its player does, which is when the band stops it too (a stop, or a step with only a wah mark, ends it as well), unless it is marked "let ring". Those strings
// ring on under the notes that follow; they get an open tie ("lv"), not a second voice. Palm mutes and dead notes are written at full length, bends at the fretted pitch.
const LET = 'FCGDAEB', STEP = { C: 0, D: 1, E: 2, F: 3, G: 4, A: 5, B: 6 }, SIGN = { '-1': '♭', 0: '', 1: '♯' };
const mod = (a, n) => ((a % n) + n) % n;

// the key signature (sharps +, flats -) that leaves the fewest notes of the song outside it. pcs: how often each of the twelve notes is played
export function key(pcs) { let best = 0, b = -1; for (const f of [0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6]) { let v = 0; for (let p = f - 1; p <= f + 5; p++) v += pcs[mod(p * 7, 12)] || 0; if (v > b + 1e-9) { b = v; best = f; } } return best; }
// midi -> letter, accidental, octave in that key
export function spell(m, f) { for (let p = f - 3; p <= f + 8; p++) if (mod(p * 7, 12) === mod(m, 12)) { const letter = LET[mod(p + 1, 7)], alter = Math.floor((p + 1) / 7), oct = Math.floor((m - alter) / 12) - 1; return { letter, alter, oct, d: oct * 7 + STEP[letter], name: letter + (Math.abs(alter) > 1 ? (alter > 0 ? '×' : '♭♭') : SIGN[alter]) }; } }
export const name = (m, f, octave = true) => { const s = spell(m, f); return s.name + (octave ? s.oct : ''); };

// time signature: [top, bottom]. A grid of 6 steps a beat is compound time (6/8, 12/8)
export function meter(r) { const b = r.beats; if (r.sub === 6 && Number.isInteger(b * 3)) return [b * 3, 8]; if (Number.isInteger(b)) return [b, 4]; if (Number.isInteger(b * 2)) return [b * 2, 8]; return [Math.round(b * 4 * 100) / 100, 16]; }
// the written values that fit in n steps, longest first: [steps, base (1 = whole, 2 = half ...), dots]
function values(sub) {
  const q = sub === 6 ? 4 : sub === 3 ? 3 : sub, V = []; for (const base of [1, 2, 4, 8, 16, 32]) for (const dots of [1, 0]) { const s = q * 4 / base * (dots ? 1.5 : 1); if (Number.isInteger(s) && s > 0 && !(sub === 3 && s < 3)) V.push([s, base, dots]); }
  if (sub === 3) V.push([2, 4, 0], [1, 8, 0]); return V.sort((a, b) => b[0] - a[0]);
}
// part: { step: { n: { string: fret }, a: marks } }, tun: open strings. -> { bars: [[event]], n }, event: { s, len, base, dots, notes: [midi] or null (rest), tie (into the next event), a, trip, from: the step it was struck on, lv: [midi] that ring on past the next event }
export function notate(part, r, tun) {
  const { bars, n, bar, put } = page(r), on = Object.keys(part).map(Number).filter((s) => s < n).sort((a, b) => a - b);
  // which strings ring past the next event: the same rule as perform.js (until the string is played again, a stop, a | or a bar on a new lowest note)
  let root = null; const fresh = on.map((s, i) => { const k = Object.keys(part[s].n); if (!k.length) return false; const l = Math.min(...k.map((q) => tun[q - 1] + part[s].n[q])); if (part[s].a.includes('|') || ((!i || Math.floor(on[i - 1] / bar) !== Math.floor(s / bar)) && l !== root)) { root = l; return true; } return false; });
  const rings = (i, q) => { const c = part[on[i]], x = on[i + 1] === undefined ? null : part[on[i + 1]]; if (!c.a.includes('r') || /[pxsh]/.test(c.a)) return false; return !x || !fresh[i + 1] && x.n[q] === undefined && !x.a.includes('.'); };
  if (!on.length || on[0] > 0) put(0, on.length ? on[0] : n, null, '');
  on.forEach((s, i) => { const c = part[s], ks = Object.keys(c.n).map(Number).sort((a, b) => b - a); put(s, i + 1 < on.length ? on[i + 1] : n, ks.length ? ks.map((k) => tun[k - 1] + c.n[k]).sort((a, b) => a - b) : null, c.a, ks.filter((k) => rings(i, k)).map((k) => tun[k - 1] + c.n[k])); });
  return { bars, n, bar };
}
function page(r) {
  const bar = Math.round(r.beats * r.sub), n = bar * r.bars, V = values(r.sub), bars = Array.from({ length: r.bars }, () => []);
  const put = (s, e, notes, a, lv, hold) => {          // cut at bar lines and at beats, so that the beats stay readable
    const from = s; while (s < e) {
      const b = Math.floor(s / bar), end = Math.min(e, (b + 1) * bar), at = (s - b * bar) % r.sub; let room = end - s; if (at) room = Math.min(room, r.sub - at);
      if (!notes && s === b * bar && end === (b + 1) * bar) { bars[b].push({ s, len: bar, base: 1, dots: 0, notes: null, a: '', full: true, from }); s = end; continue; }
      let v = V.find(([k]) => k <= room && (at || k <= r.sub || k % r.sub === 0 || r.sub === 6 || (r.sub !== 3 && (k * 2) % r.sub === 0 && k === room)) && !(at && r.sub !== 6 && r.sub !== 3 && !notes && (at % k))) || V[V.length - 1];
      bars[b].push({ s, len: v[0], base: v[1], dots: v[2], notes, a, tie: !!notes && s + v[0] < e, trip: r.sub === 3 && v[0] < 3, from, lv: lv && s + v[0] >= e ? lv : null, ...(hold && s + v[0] >= e ? { hold } : {}) }); s += v[0];
    }
  }; return { bars, n, bar, put };
}
// Piano and strings: { step: { n: { line: midi, or 0 = ends }, a } }. The given lines as one voice: a chord wherever something changes, what goes on sounding tied over (hold: [midi])
function voice(src, r, L) {
  const { bars, n, bar, put } = page(r), on = Object.keys(src).map(Number).filter((s) => s < n).sort((a, b) => a - b), now = {}, ev = [];
  const all = (c, l) => [c.n[l], ...((c.d || {})[l] || [])], marks = (c, l) => (c.m && c.m[l] !== undefined ? c.m[l] : c.a);
  for (const s of on) { const c = src[s], stop = c.a.includes('.'), was = L.some((l) => now[l]), M = []; let hit = false, off = false; const struck = new Set(), cont = new Set(); if (stop) for (const l of L) { if (now[l]) off = true; now[l] = 0; } for (const l of L) if (c.n[l] !== undefined) { if (c.n[l]) { hit = true; M.push(marks(c, l)); all(c, l).forEach((m) => struck.add(m)); } else if (now[l]) off = true; now[l] = c.n[l] && all(c, l); }
    if (!hit && !(off && was)) continue; const all_ = L.flatMap((l) => now[l] || []); for (const m of all_) if (!struck.has(m)) cont.add(m); const notes = [...new Set(all_)].sort((a, b) => a - b), has = (k) => M.every((a) => a.includes(k)); ev.push({ s, notes: notes.length ? notes : null, cont, a: hit ? (has('!') ? '!' : '') + (has('p') ? 'P' : '') + (has('t') ? 'T' : '') : '' }); }
  if (!ev.length || ev[0].s > 0) put(0, ev.length ? ev[0].s : n, null, ''); ev.forEach((e, i) => { const x = ev[i + 1]; put(e.s, x ? x.s : n, e.notes, e.a, null, x && e.notes ? e.notes.filter((m) => x.cont.has(m)) : null); }); return { bars, n, bar };
}
const goesOn = (e, m) => !!e && !!e.notes && (e.tie || !!(e.hold && e.hold.includes(m)));       // is this note tied into the next event?
// One staff for one or two groups of lines. Where both move together they are written as chords; where they do not, in two voices, stems up and stems down. -> the voices, each like notate()'s
export function staff(src, r, groups, f, kind) {
  const V = groups.map((L) => voice(src, r, L)); let N = V; if (V.length > 1) {
    const all = voice(src, r, groups.flat()), idle = (b) => b.length === 1 && b[0].full, same = V[0].bars.map((b, i) => { const c = V[1].bars[i]; return idle(b) || idle(c) || (b.length === c.length && b.every((e, k) => e.s === c[k].s && !e.notes === !c[k].notes && e.len === c[k].len && e.a === c[k].a)); });
    const over = (i) => [all, ...V].some((q) => { const e = q.bars[i][q.bars[i].length - 1]; return e && e.notes && (e.tie || (e.hold && e.hold.length)); }); for (let go = true; go;) { go = false; for (let i = 0; i + 1 < same.length; i++) if (same[i] !== same[i + 1] && over(i)) { same[i] = same[i + 1] = false; go = true; } }       // a tie must not change voice at the bar line
    N = [{ ...all, bars: all.bars.map((b, i) => (same[i] ? b : V[0].bars[i].map((e) => ({ ...e, stem: 1 })))) }, { ...all, bars: V[1].bars.map((b, i) => (same[i] ? [] : b.map((e) => ({ ...e, stem: -1 })))) }];
    N[1].bars.forEach((b, i) => b.forEach((e) => { const u = N[0].bars[i].find((q) => q.s === e.s); if (!u || !u.notes || !e.notes) return; const D = (q) => q.notes.map((m) => spell(m + OCT[kind], f).d); if (D(u).some((a) => D(e).some((z) => Math.abs(a - z) === 1 || (a === z && (u.base !== e.base || u.dots !== e.dots)) || z > a))) e.dx = 1; }));       // heads that would collide
  }
  // accidentals count for the whole staff, whichever voice wrote them
  const sig = signature(f), last = N.map(() => null); for (let i = 0; i < N[0].bars.length; i++) { const acc = {}, E = N.flatMap((q, v) => q.bars[i].map((e) => [e, v])).sort((a, b) => a[0].s - b[0].s || a[1] - b[1]); for (const [e, v] of E) { e.signs = {}; if (e.notes) for (const m of e.notes) { if (goesOn(last[v], m)) continue; const k = spell(m + OCT[kind], f), id = k.letter + k.oct, was = id in acc ? acc[id] : sig[k.letter] || 0; if (k.alter !== was) { e.signs[m] = k.alter; acc[id] = k.alter; } } last[v] = e; } }
  return N;
}
const signature = (f) => { const sig = {}; for (let i = 0; i < Math.abs(f); i++) sig[f > 0 ? LET[i] : LET[6 - i]] = Math.sign(f); return sig; };
// room above and below the five lines, in line spaces. A little more than most riffs need, so that the page does not jump while writing
export const LOW = { g: 30, bass: 18, tr: 30, alto: 24, bc: 18, db: 18, gl: 30 };      // the bottom line: E4, G2; F3 in the alto clef
const OCT = { g: 12, bass: 12, tr: 0, alto: 0, bc: 0, db: 12, gl: -24 };      // guitar, bass and double bass are written an octave up, the others where they sound
export function reach(N, f, kind) { let hi = LOW[kind] + (kind === 'g' || kind === 'bass' ? 12 : 10), lo = LOW[kind] - (kind === 'g' ? 6 : kind === 'bass' ? 4 : 3); for (const q of [N].flat()) for (const b of q.bars) for (const e of b) if (e.notes) for (const m of e.notes) { const d = spell(m + OCT[kind], f).d; hi = Math.max(hi, d + (e.stem > 0 ? 6 : 0)); lo = Math.min(lo, d - (e.stem < 0 ? 6 : 0)); } return { up: Math.max(2.5, (hi - LOW[kind] - 8) / 2 + 1.5), down: (LOW[kind] - lo) / 2 + 1.5 }; }

// the room a grid step needs, in line spaces, for no note to touch its neighbour: heads, accidentals, dots and rests between one event and the next
export function space(N, f, kind = 'g') {
  let need = 0, before = null, sig = {}; for (let i = 0; i < Math.abs(f); i++) sig[f > 0 ? LET[i] : LET[6 - i]] = Math.sign(f);
  for (const b of N.bars) { const acc = {}; b.forEach((e, i) => {
    if (e.full) { before = null; return; } let left = .65, right = .65 + (e.dots ? .6 : 0) + (e.dx ? 1.3 : 0); if (e.notes) { const q = e.notes.map((m) => ({ ...spell(m + OCT[kind], f), m })); let k = 0, last = 99, col = 0; if (q.some((a, j) => j && a.d - q[j - 1].d === 1)) right += 1.1; if (e.signs) { k = Math.min(3, Object.keys(e.signs).length); if (e.dx && k) k++; } else if (!(before && before.e.tie)) for (const a of [...q].reverse()) { const id = a.letter + a.oct, now = id in acc ? acc[id] : sig[a.letter] || 0; if (a.alter !== now) { acc[id] = a.alter; col = last - a.d < 6 ? (col + 1) % 3 : 0; last = a.d; k = Math.max(k, col + 1); } } if (k) left = 1.75 + .95 * k; }
    if (before) need = Math.max(need, (before.right + left + .35) / (e.s - before.e.s)); if (!i && left > 1) need = Math.max(need, left * 1.35); before = { e, right }; }); }
  return need;
}

// ---------- drawing. sp: line spacing; y0: the bottom line; X: step -> x of its middle
export function lines(c, x0, x1, y0, sp, col) { c.fillStyle = col; for (let i = 0; i < 5; i++) c.fillRect(x0, Math.round(y0 - i * sp), x1 - x0, 1); }
function path(c, x, y, sp, seg, w) { c.lineWidth = w * sp; c.lineCap = 'round'; c.lineJoin = 'round'; c.beginPath(); c.moveTo(x + seg[0][0] * sp, y - seg[0][1] * sp); for (const q of seg.slice(1)) q.length === 2 ? c.lineTo(x + q[0] * sp, y - q[1] * sp) : c.bezierCurveTo(x + q[0] * sp, y - q[1] * sp, x + q[2] * sp, y - q[3] * sp, x + q[4] * sp, y - q[5] * sp); c.stroke(); }
const dot = (c, x, y, r) => { c.beginPath(); c.arc(x, y, r, 0, 7); c.fill(); };
function accidental(c, x, y, sp, k) {        // x: its middle
  c.lineCap = 'butt'; if (k === 1) { for (const d of [-.22, .22]) { c.lineWidth = .11 * sp; c.beginPath(); c.moveTo(x + d * sp, y + 1.35 * sp - d * .5 * sp); c.lineTo(x + d * sp, y - 1.35 * sp - d * .5 * sp); c.stroke(); } c.lineWidth = .3 * sp; for (const d of [-.48, .48]) { c.beginPath(); c.moveTo(x - .5 * sp, y + d * sp + .17 * sp); c.lineTo(x + .5 * sp, y + d * sp - .17 * sp); c.stroke(); } }
  else if (k === -1) { path(c, x - .3 * sp, y, sp, [[0, 1.8], [0, -.65], [.55, -.2, 1.05, .75, .45, .72], [.2, .72, 0, .35, 0, .2]], .15); }
  else if (k === 0) { c.lineWidth = .11 * sp; c.beginPath(); c.moveTo(x - .28 * sp, y - 1.4 * sp); c.lineTo(x - .28 * sp, y + .65 * sp); c.moveTo(x + .28 * sp, y + 1.4 * sp); c.lineTo(x + .28 * sp, y - .65 * sp); c.stroke(); c.lineWidth = .28 * sp; for (const d of [-.5, .5]) { c.beginPath(); c.moveTo(x - .28 * sp, y + d * sp + .1 * sp); c.lineTo(x + .28 * sp, y + d * sp - .1 * sp); c.stroke(); } }
  else { path(c, x - .4 * sp, y, sp, [[0, .4], [.8, -.4]], .2); path(c, x - .4 * sp, y, sp, [[0, -.4], [.8, .4]], .2); }
}
const SHARPS = { g: [38, 35, 39, 36, 33, 37, 34], bass: [24, 21, 25, 22, 19, 23, 20], alto: [31, 28, 32, 29, 26, 30, 27] }, FLATS = { g: [34, 37, 33, 36, 32, 35, 31], bass: [20, 23, 19, 22, 18, 21, 17], alto: [27, 30, 26, 29, 25, 28, 24] };
const CLEF = { g: 'g', tr: 'g', bass: 'bass', bc: 'bass', db: 'bass', alto: 'alto', gl: 'g' };
// clef, key and meter, in the column left of the grid. w: its width
export function head(c, x, w, y0, sp, kind, f, met, col) {
  lines(c, x, x + w, y0, sp, '#5c554d'); c.fillStyle = c.strokeStyle = col; c.textAlign = 'center'; const cx = x + 1.5 * sp;
  const clef = CLEF[kind]; if (clef === 'alto') { c.fillRect(x + .5 * sp, y0 - 4 * sp, .5 * sp, 4 * sp); c.fillRect(x + 1.2 * sp, y0 - 4 * sp, Math.max(1, .14 * sp), 4 * sp); for (const v of [1, -1]) { path(c, x + 1.35 * sp, y0 - 2 * sp, sp, [[0, 0], [.3, v * .15, .35, v * .4, .4, v * .65], [.75, v * .3, 1.35, v * .45, 1.35, v * 1.1], [1.35, v * 1.85, .75, v * 2, .3, v * 1.65]], .24); dot(c, x + 1.75 * sp, y0 - (2 + v * 1.5) * sp, .24 * sp); } }
  else if (clef === 'g') { path(c, cx, y0, sp, [[.12, .62], [-.72, .78, -.6, 1.8, .16, 1.78], [1.2, 1.74, 1.18, .05, .1, .02], [-1.35, 0, -1.55, 1.6, -.55, 2.6], [.2, 3.35, .72, 3.95, .62, 4.95], [.52, 5.65, .2, 5.65, 0, 5.15], [-.25, 4.4, -.02, 3.2, .14, 2.1], [.5, -.9], [.55, -1.75, -.42, -1.85, -.5, -1.25]], .17); path(c, cx, y0, sp, [[-.98, .75], [-1.12, 1.45, -.85, 2.2, -.25, 2.9]], .34); dot(c, cx - .28 * sp, y0 + 1.2 * sp, .27 * sp); }
  else { path(c, cx, y0, sp, [[-.85, 3.05], [-.75, 4.25, .85, 4.3, .82, 2.7], [.78, 1.5, 0, .75, -1, .25]], .2); path(c, cx, y0, sp, [[.62, 3.5], [.9, 2.9, .75, 2.1, .35, 1.5]], .34); dot(c, cx - .6 * sp, y0 - 3 * sp, .3 * sp); dot(c, cx + 1.35 * sp, y0 - 3.5 * sp, .17 * sp); dot(c, cx + 1.35 * sp, y0 - 2.5 * sp, .17 * sp); }
  if (OCT[kind]) c.font = `italic 600 ${1.35 * sp}px Georgia,serif`, kind === 'gl' ? (c.font = `italic 600 ${1.15 * sp}px Georgia,serif`, c.fillText('15', cx - .35 * sp, y0 - 5.6 * sp)) : c.fillText('8', cx + (kind === 'g' ? .3 : -.2) * sp, y0 + (kind === 'g' ? 2.5 : .95) * sp);
  const n = Math.abs(f), a = f > 0 ? SHARPS[clef] : FLATS[clef], room = w - 3.1 * sp - 2.1 * sp, st = n ? Math.min(.95 * sp, room / n) : 0; for (let i = 0; i < n; i++) accidental(c, x + 3.4 * sp + i * st, y0 - (a[i] - LOW[kind]) * sp / 2, sp * .9, Math.sign(f));
  c.font = `700 ${2.35 * sp}px Georgia,serif`; const tx = x + w - 1.25 * sp, mw = 2 * sp; c.fillText(met[0], tx, y0 - 2.9 * sp, mw); c.fillText(met[1], tx, y0 - .9 * sp, mw);
}
function rest(c, x, y0, sp, e) {
  const m = y0 - 2 * sp; if (e.base === 1) c.fillRect(x - .65 * sp, y0 - 3 * sp, 1.3 * sp, .55 * sp); else if (e.base === 2) c.fillRect(x - .65 * sp, m - .5 * sp, 1.3 * sp, .5 * sp);
  else if (e.base === 4) { path(c, x, m, sp, [[-.25, 1.4], [.3, .65]], .16); path(c, x, m, sp, [[.2, .75], [-.15, .25], [.32, -.45]], .36); path(c, x, m, sp, [[.32, -.45], [-.5, -.15, -.45, -1, .1, -1.35]], .16); }
  else { const k = Math.log2(e.base) - 2, top = .45 + (k > 1 ? .5 * (k - 1) : 0), low = top - k * 1 - .75; path(c, x, m, sp, [[.42, top + .1], [-.05, low]], .13); for (let i = 0; i < k; i++) { const y = top - i, xx = .42 - i * .27; dot(c, x + (xx - .72) * sp, m - y * sp, .21 * sp); path(c, x, m, sp, [[xx - .72, y - .15], [xx - .4, y - .4, xx - .12, y - .12, xx, y + .1]], .12); } }
  if (e.dots) dot(c, x + 1 * sp, m - .5 * sp, .16 * sp);
}
// o: { X, y0, sp, kind, f, sub, ink, lit: (e) => colour or undefined }. Returns where each written note is, for the pointer: [{ s, m, x, y }]
export function draw(c, N, o) {
  const { X, y0, sp, kind, f } = o, L0 = LOW[kind], Y = (d) => y0 - (d - L0) * sp / 2, HW = .62 * sp, spots = [], out = [], sig = {}; for (let i = 0; i < Math.abs(f); i++) sig[f > 0 ? LET[i] : LET[6 - i]] = Math.sign(f);
  let held = null; for (const bar of N.bars) {
    const acc = {}, G = []; if (!bar.length) held = null;
    for (const e of bar) {
      const x = (e.full ? X(e.s + (e.len - 1) / 2) : X(e.s)) + (e.dx ? 1.3 * sp : 0), ink = (o.lit && o.lit(e)) || o.ink; c.fillStyle = c.strokeStyle = ink; if (!e.notes) { rest(c, x, y0 - (e.stem || 0) * 2 * sp, sp, e); held = null; G.push(null); continue; }
      const q = e.notes.map((m) => ({ ...spell(m + OCT[kind], f), m })), mid = L0 + 4, hi = q[q.length - 1].d, lo = q[0].d, g = { e, q, x, ink, hi, lo, up: e.stem ? e.stem > 0 : mid - lo > hi - mid, flags: Math.max(0, Math.log2(e.base) - 2) }; G.push(g); out.push(g); g.tied = held; held = e.tie || (e.hold && e.hold.length) ? g : null;
      const cont = g.tied; let col = 0, last = -99; for (const k of [...q].reverse()) { const id = k.letter + k.oct, want = k.alter, now = id in acc ? acc[id] : sig[k.letter] || 0; if (e.signs ? k.m in e.signs : want !== now && !cont) { acc[id] = want; k.acc = want; col = last - k.d < 6 && last > -99 ? (col + 1) % 3 : 0; last = k.d; k.col = col; } }
    }
    // beams: neighbours inside one beat
    let run = []; const flush = () => { if (run.length > 1) { const hi = Math.max(...run.map((g) => g.hi)), lo = Math.min(...run.map((g) => g.lo)), up = run[0].e.stem ? run[0].e.stem > 0 : L0 + 4 - lo > hi - L0 - 4, k = Math.max(...run.map((g) => g.flags)), len = 3.3 + Math.max(0, k - 2) * .7, yb = up ? Math.min(Y(hi) - len * sp, y0 - 2 * sp) : Math.max(Y(lo) + len * sp, y0 - 2 * sp); run.forEach((g) => { g.up = up; g.yb = yb; g.run = run; }); } run = []; };
    for (const g of G) { if (!g || !g.flags || (run.length && Math.floor((g.e.s % N.bar) / o.sub) !== Math.floor((run[0].e.s % N.bar) / o.sub))) flush(); if (g && g.flags) run.push(g); } flush();
    // the 3 of a triplet, once a beat
    const seen = new Set(); bar.forEach((e, i) => { const b = Math.floor((e.s % N.bar) / o.sub); if (!e.trip || seen.has(b)) return; seen.add(b); const all = bar.map((q, j) => [q, G[j]]).filter(([q]) => q.trip && Math.floor((q.s % N.bar) / o.sub) === b), g = all.map(([, z]) => z).filter(Boolean), up = !g.length || g[0].up; c.fillStyle = o.ink; c.font = `italic 600 ${1.4 * sp}px Georgia,serif`; c.textAlign = 'center'; const xs = all.map(([q]) => X(q.s)); c.fillText('3', (Math.min(...xs) + Math.max(...xs)) / 2, up ? Math.min(y0 - 4 * sp, ...g.map((z) => (z.yb ?? Y(z.hi) - 3.4 * sp))) - .9 * sp : Math.max(y0, ...g.map((z) => (z.yb ?? Y(z.lo) + 3.4 * sp))) + 1 * sp); });
  }
  for (const g of out) {
    const { e, q, x, up } = g; c.fillStyle = c.strokeStyle = g.ink; const sx = x + (up ? HW - .06 * sp : -HW + .06 * sp); let prev = null;
    // ledger lines
    c.fillStyle = '#8d837a'; for (let d = L0 - 2; d >= g.lo; d -= 2) c.fillRect(x - 1.05 * sp, Math.round(Y(d)), 2.1 * sp, 1); for (let d = L0 + 10; d <= g.hi; d += 2) c.fillRect(x - 1.05 * sp, Math.round(Y(d)), 2.1 * sp, 1); c.fillStyle = g.ink;
    for (const k of up ? q : [...q].reverse()) {     // a second goes to the other side of the stem
      const y = Y(k.d), side = prev !== null && Math.abs(k.d - prev) === 1 && !g.side; g.side = side; prev = k.d; const hx = x + (side ? (up ? 1 : -1) * 2 * HW : 0); k.x = hx; spots.push({ s: e.from, m: k.m, x: hx, y });
      if (e.a.includes('x')) { c.lineWidth = .2 * sp; c.beginPath(); c.moveTo(hx - .5 * sp, y - .45 * sp); c.lineTo(hx + .5 * sp, y + .45 * sp); c.moveTo(hx + .5 * sp, y - .45 * sp); c.lineTo(hx - .5 * sp, y + .45 * sp); c.stroke(); }
      else if (e.a.includes('n')) { c.lineWidth = .15 * sp; c.beginPath(); c.moveTo(hx, y - .55 * sp); c.lineTo(hx + .6 * sp, y); c.lineTo(hx, y + .55 * sp); c.lineTo(hx - .6 * sp, y); c.closePath(); e.base < 4 ? c.stroke() : c.fill(); }
      else { c.save(); c.translate(hx, y); c.rotate(-.35); c.beginPath(); c.ellipse(0, 0, .64 * sp, .44 * sp, 0, 0, 7); if (e.base < 4) { c.ellipse(0, 0, .5 * sp, .24 * sp, 0, 0, 7); c.fill('evenodd'); } else c.fill(); c.restore(); }
      if (e.dots) dot(c, x + (g.q.length > 1 && up ? 1.25 : 1.05) * sp, y - (mod(k.d - L0, 2) ? 0 : .5 * sp), .16 * sp); if (k.acc !== undefined) accidental(c, x - (1.25 + (k.col || 0) * .95) * sp - HW * .2, y, sp * .82, k.acc);
      if (g.tied) { const a = g.tied, z = goesOn(a.e, k.m) && a.q.find((w) => w.m === k.m), dn = e.stem ? -e.stem : up ? 1 : -1; if (z) { c.lineWidth = .14 * sp; c.beginPath(); c.moveTo(a.x + .75 * sp, y + dn * .45 * sp); c.quadraticCurveTo((a.x + x) / 2, y + dn * 1.1 * sp, x - .75 * sp, y + dn * .45 * sp); c.stroke(); } }
    }
    if (e.lv && e.lv.length) for (const k of q) if (e.lv.includes(k.m)) { const y = Y(k.d), dn = up ? 1 : -1; c.lineWidth = .14 * sp; c.beginPath(); c.moveTo(k.x + .8 * sp, y + dn * .4 * sp); c.quadraticCurveTo(k.x + 1.5 * sp, y + dn * 1.05 * sp, k.x + 2.2 * sp, y + dn * .55 * sp); c.stroke(); }   // rings on
    if (e.a.includes('P')) dot(c, x, up ? Y(g.lo) + 1.05 * sp : Y(g.hi) - 1.05 * sp, .17 * sp); if (e.a.includes('T')) for (let i = 0; i < 3; i++) { const y = (up ? Y(g.hi) - 1.5 * sp : Y(g.lo) + 1.5 * sp) + (i - 1) * .5 * sp, tx = e.base === 1 ? x : sx; path(c, tx, y, sp, [[-.5, -.16], [.5, .16]], .2); }
    if (e.a.includes('!') && (!g.tied || !g.tied.e.tie)) { const y = up ? Y(g.lo) + 1.25 * sp : Y(g.hi) - 1.25 * sp; path(c, x, y, sp, [[-.5, .3], [.5, 0], [-.5, -.3]], .13); }
    if (e.base === 1) continue; const y1 = g.yb ?? (up ? Math.min(Y(g.hi) - 3.4 * sp, y0 - 2 * sp) : Math.max(Y(g.lo) + 3.4 * sp, y0 - 2 * sp)); c.lineWidth = Math.max(1, .13 * sp); c.lineCap = 'butt'; c.beginPath(); c.moveTo(sx, Y(up ? g.lo : g.hi)); c.lineTo(sx, y1); c.stroke();
    const dn = up ? 1 : -1; if (!g.run) for (let i = 0; i < g.flags; i++) path(c, sx, y1 + dn * i * .8 * sp, sp, [[0, 0], [.1, -dn * .7, 1, -dn * .9, .75, -dn * 1.9]], .2);
    else if (g === g.run[0]) for (let k = 1; k <= 3; k++) { const at = (z) => z.x + (up ? HW - .06 * sp : -HW + .06 * sp), y = y1 + dn * (k - 1) * .75 * sp - (up ? 0 : .5 * sp); c.fillStyle = o.ink; g.run.forEach((z, i) => { if (z.flags < k) return; const nx = g.run[i + 1], pv = g.run[i - 1]; if (nx && nx.flags >= k) c.fillRect(at(z), y, at(nx) - at(z), .5 * sp); else if (!pv || pv.flags < k) { const w = Math.min(1.1 * sp, Math.abs(at(nx || pv) - at(z)) * .5); c.fillRect(nx && !(pv && (z.e.s + z.e.len) % (o.sub / 2) === 0) ? at(z) : at(z) - w, y, w, .5 * sp); } }); }
  }
  return spots;
}
