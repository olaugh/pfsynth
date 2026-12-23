// harmony.js - chord shapes for any tuning, and transposing a tab. Plain data in and out; the page draws it.
const mod = (a, n) => ((a % n) + n) % n;
// [id, name, what to write after the root, intervals, the ones that may be left out]
export const CHORDS = [['5', 'Power chord (5)', '5', [0, 7], []], ['M', 'Major', '', [0, 4, 7], []], ['m', 'Minor', 'm', [0, 3, 7], []], ['7', 'Seventh (7)', '7', [0, 4, 7, 10], [7]], ['M7', 'Major seventh', 'maj7', [0, 4, 7, 11], [7]], ['m7', 'Minor seventh', 'm7', [0, 3, 7, 10], [7]], ['s2', 'Suspended 2nd', 'sus2', [0, 2, 7], []], ['s4', 'Suspended 4th', 'sus4', [0, 5, 7], []], ['a9', 'Added 9th', 'add9', [0, 2, 4, 7], [7]], ['6', 'Sixth (6)', '6', [0, 4, 7, 9], [7]], ['9', 'Ninth (9)', '9', [0, 2, 4, 7, 10], [7]], ['7#9', 'Seventh, sharp 9', '7♯9', [0, 3, 4, 7, 10], [7]], ['d', 'Diminished', 'dim', [0, 3, 6], []], ['d7', 'Half diminished', 'm7♭5', [0, 3, 6, 10], []], ['+', 'Augmented', 'aug', [0, 4, 8], []]];

// how many fingers a shape needs, or 9 if a hand cannot hold it. f: fret on each string or -1, first string first
export function fingers(f) {
  const on = f.map((v, i) => [v, i]).filter(([v]) => v > 0); if (!on.length) return 0; const lo = Math.min(...on.map(([v]) => v)), hi = Math.max(...on.map(([v]) => v)); if (hi - lo > 3 || (hi - lo > 2 && lo < 3 && on.length > 3)) return 9;
  const at = on.filter(([v]) => v === lo).map(([, i]) => i), a = at[0], b = at[at.length - 1], bar = at.length > 1 && f.slice(a, b + 1).every((v) => v !== 0), n = bar ? on.length - at.length + 1 : on.length; return n > 4 ? 9 : n;
}
// shapes for a chord, best first: [{ f: [fret or -1 a string], fingers, low }]. tun: open strings, first string first
export function shapes(root, ints, optional, tun, max = 12) {
  const T = tun.length, out = [], seen = new Set(), full = new Set(ints), must = ints.filter((i) => !optional.includes(i)), power = ints.length === 2;
  for (let base = 0; base <= 12; base++) {
    const opt = tun.map((o) => { const a = [-1]; if (full.has(mod(o - root, 12))) a.push(0); for (let v = Math.max(1, base); v <= base + 3; v++) if (full.has(mod(o + v - root, 12))) a.push(v); return a; }), f = Array(T).fill(-1);
    const go = (s, started) => {          // from the lowest string up
      if (s < 0) { const on = f.map((v, i) => (v < 0 ? -1 : i)).filter((i) => i >= 0); if (on.length < (power ? 2 : 3) || on.length < Math.min(must.length, 4)) return; const id = f.join(); if (seen.has(id)) return; seen.add(id);
        const top = on[0], low = on[on.length - 1]; for (let i = top; i <= low; i++) if (f[i] < 0) return; const got = new Set(on.map((i) => mod(tun[i] + f[i] - root, 12))); if (!must.every((i) => got.has(i))) return;
        const n = fingers(f); if (n > 4) return; const used = f.filter((v) => v > 0), lo = used.length ? Math.min(...used) : 0, hi = used.length ? Math.max(...used) : 0, open = f.filter((v) => v === 0).length; if (open && lo > 4) return;
        if (power && (on.length > 3 || (used.length && open && lo > 3))) return; const missing = ints.length - got.size;
        out.push({ f: [...f], fingers: n, low: lo, cost: (hi > 3 || !open ? lo * 1.1 + 1.6 : 0) + (hi - lo) * .5 + n * .35 + missing * 1.6 + (power ? Math.abs(on.length - 3) * 1.5 + (T - 1 - low) * .4 : (T - on.length) * .7) + (open && hi > 3 ? 2.5 : 0) + (n > 3 && open ? .8 : 0) }); return; }
      for (const v of opt[s]) { if (v < 0) { f[s] = -1; go(s - 1, started); continue; } if (!started && mod(tun[s] + v - root, 12) !== 0) continue; f[s] = v; go(s - 1, true); } f[s] = -1;
    }; go(T - 1, false);
  }
  out.sort((a, b) => a.cost - b.cost); const pick = [], diff = (a, b) => a.f.reduce((n, v, i) => n + (v !== b.f[i] ? 1 : 0), 0), where = (q) => (q.f.includes(0) ? 'open' : q.low);        // a few at each place on the neck, and no near copies
  for (const q of out) { if (pick.some((p) => diff(p, q) < 2) || pick.filter((p) => where(p) === where(q)).length >= 2) continue; pick.push(q); if (pick.length >= max) break; } return pick;
}

// the chord a shape is on a guitar in standard tuning without a capo: [root, its line of CHORDS], or null if it has no such name
const STD = [64, 59, 55, 50, 45, 40, 35];
export function shapeName(f) {
  const on = f.map((v, i) => (v < 0 ? null : STD[i] + v)).filter((v) => v !== null); if (on.length < 2) return null; const root = mod(Math.min(...on), 12), got = new Set(on.map((v) => mod(v - root, 12)));
  const K = CHORDS.find(([, , , ints]) => ints.length === got.size && ints.every((i) => got.has(i))) || CHORDS.find(([, , , ints, opt]) => [...got].every((i) => ints.includes(i)) && ints.every((i) => got.has(i) || opt.includes(i))); return K ? [root, K] : null;
}
// how far every string is from standard tuning, if they all moved together; null for a drop or open tuning. tun: what fret 0 sounds
export function shift(tun) { const d = tun[0] - STD[0]; return tun.every((v, i) => v - STD[i] === d) ? d : null; }

// Move steps of one tab by d semitones. part is not changed: { part, moved, crossed, harmonics } comes back, or { bad: [step] } if a note has no place in 0-FRETS.
// A note stays on its string if it can; otherwise the whole step is laid out again as close as possible.
export function transpose(part, tun, d, a = 0, b = 1e9, FRETS = 22) {
  const out = {}, bad = []; let moved = 0, crossed = 0, harmonics = 0;
  for (const k in part) {
    const c = part[k], n = {}, S = Object.keys(c.n).map(Number); out[k] = c; if (+k < a || +k > b || !S.length) continue; const same = S.every((s) => c.n[s] + d >= 0 && c.n[s] + d <= FRETS); moved += S.length; if (c.a.includes('n')) harmonics++;
    if (c.a.includes('x') && !same) { for (const s of S) n[s] = Math.max(0, Math.min(FRETS, c.n[s] + d)); }      // a dead note has no pitch to keep
    else if (same) for (const s of S) n[s] = c.n[s] + d;
    else { const want = S.map((s) => tun[s - 1] + c.n[s] + d), mean = S.reduce((q, s) => q + c.n[s], 0) / S.length; let best = null, cost = 1e9; const used = new Set(), at = []; const go = (i, v) => { if (v >= cost) return; if (i === S.length) { const fr = at.map((s, j) => want[j] - tun[s - 1]), p = fr.filter((x) => x > 0), w = v + (p.length ? Math.max(0, Math.max(...p) - Math.min(...p) - 4) * 20 : 0); if (w < cost) { cost = w; best = [...at]; } return; } for (let s = 1; s <= tun.length; s++) { const f = want[i] - tun[s - 1]; if (used.has(s) || f < 0 || f > FRETS) continue; used.add(s); at.push(s); go(i + 1, v + Math.abs(s - S[i]) * 3 + Math.abs(f - mean) * .5); at.pop(); used.delete(s); } }; go(0, 0); if (!best) { bad.push(+k); continue; } best.forEach((s, i) => { n[s] = want[i] - tun[s - 1]; if (s !== S[i]) crossed++; }); }
    out[k] = { ...c, n };
  }
  return bad.length ? { bad } : { part: out, moved, crossed, harmonics };
}

// The same for lines of notes (piano, strings). range: [name, lowest, highest] of each line. bad: steps where a note would leave its line's range
export function transposeNotes(part, range, d, a = 0, b = 1e9) {
  const out = {}, bad = []; let moved = 0; for (const k in part) { const c = part[k], n = { ...c.n }; out[k] = { ...c, n }; if (+k < a || +k > b) continue; if (c.d) out[k].d = Object.fromEntries(Object.entries(c.d).map(([l, N]) => [l, N.map((m) => m + d)])); for (const l in n) if (n[l]) { n[l] += d; const N = [n[l], ...((out[k].d || {})[l] || [])]; moved += N.length; if (N.some((m) => m < range[l - 1][1] || m > range[l - 1][2])) bad.push(+k); } }
  return bad.length ? { bad: [...new Set(bad)] } : { part: out, moved, crossed: 0, harmonics: 0 };
}
// a chord laid out for the lines: [{ name, n: { line: note } }]
export function voicings(part, root, ints, nm) {
  const up = (from, pcs) => { let m = from; return pcs.map((i) => { while (mod(m - root - i, 12)) m++; return m++; }); }, I = ints.length > 4 ? [...ints].sort((a, b) => a - b).filter((i) => i !== 7) : ints, W = ['root position', '1st inversion', '2nd inversion', '3rd inversion'], out = [], low = up(part === 'keys' ? 36 : 28, [0])[0];
  if (part === 'perc') return [];
  if (part === 'timp' || part === 'cello' || part === 'bells') { const from = { timp: 40, cello: 48, bells: 84 }[part], two = part === 'bells'; return [['root', 0], ['fifth', ints.includes(7) ? 7 : ints[2]], ['third', ints[1]]].filter(([, i]) => i !== undefined).map(([name, i]) => { const m = up(from, [i])[0]; return { name, n: two ? { 1: m, 2: m - 24 } : { 1: m } }; }); }
  if (part === 'organ') return voicings('keys', root, ints, nm);
  if (part === 'choir') return voicings('strs', root, ints, nm).map((v) => ({ name: v.name, n: { 1: v.n[1], 2: v.n[2], 3: v.n[3], 4: v.n[4] } }));
  if (part === 'nylon') { const O = [64, 59, 55, 50, 45, 40], b = up(40, [0])[0]; return [0, 3, 5].map((f, k) => { const n = {}; let low = b + (k && b < 45 ? 12 : 0); n[6] = low; for (let s = 4; s >= 0; s--) for (let m = Math.max(O[s] + f, low + 1); m <= O[s] + f + 4; m++) if (ints.some((i) => !mod(m - root - i, 12))) { n[s + 1] = low = m; break; } return { name: ['open strings', 'third fret up', 'fifth fret up'][k], n }; }); }
  if (part === 'keys') { I.forEach((_, v) => { if (v > 3) return; const h = up(57, [...I.slice(v), ...I.slice(0, v)]), n = {}; [...h].reverse().slice(0, 4).forEach((m, i) => (n[i + 1] = m)); n[5] = low + 12 > 52 ? low : low + 12; n[6] = low; if (n[5] === n[6]) delete n[5]; out.push({ name: W[v], n }); }); return out; }
  const third = I.find((i) => i === 3 || i === 4) ?? I.find((i) => i === 2 || i === 5) ?? 7, fifth = I.find((i) => i >= 6 && i <= 8) ?? 7, extra = I.find((i) => i > 8) ?? 0; for (const [name, v1, v2, va, vc] of [['root on top', 0, fifth, third, 0], ['third on top', third, 0, fifth, 0], ['fifth on top', fifth, third, 0, 0], ...(I.length > 3 ? [['full chord', extra, third, fifth, 0]] : [])]) { const c = up(low < 36 ? 36 : low + 12 > 50 ? low : low + 12, [vc])[0], a = up(c + 7 > 53 ? c + 7 : 53, [va])[0], b = up(a + 1, [v2])[0], t = up(Math.max(b + 1, 67), [v1])[0]; out.push({ name, n: { 1: t, 2: b, 3: a, 4: c, 5: low } }); } return out;
}
