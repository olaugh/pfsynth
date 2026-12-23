// The instruments' settings and their example phrases (original, traditional or public-domain tunes). Used by worker.js.
const PATCHES = { none: {}, selmer: { 'Treble strings': 3, 'String gauge': 11, 'Let strings ring': 0, Pickup: 0, Amp: 0, Cabinet: 0, 'Pluck position': .12, 'Pick attack': 1, 'High-frequency damping': .5, 'Pluck release': 0, 'Air damping': 3.5, Master: .5, 'Restrike fade': 4, Damper: 60, body: 'selmer-cc-g18' },
  fiddle: { body: 'violin-cc' }, viola: { body: 'viola-wood' }, cello: { body: 'cello-wood' }, doublebass: { body: 'doublebass-wood' }, jazzbass: { body: 'doublebass-jazz', 'Pizz release': .15 } };
const pt = {"pick": {"Instrument": 1, "Let strings ring": 0, "Damper": 30, "Pickup": 4, "Amp": 0, "High-frequency damping": 3.354, "Air damping": 2.048, "Tone knob": 0.802, "Pluck softness": 613.343, "Softness tracking": 0.281, "Pluck position": 0.102, "Pick attack": 0.99, "Bass dead touch": 45, "Bass dead damping": 6, "Bass dead attack": 1}, "finger": {"Instrument": 1, "Let strings ring": 0, "Damper": 30, "Pickup": 4, "Amp": 0, "High-frequency damping": 3.354, "Air damping": 2.048, "Tone knob": 0.802, "Pluck softness": 443.834, "Softness tracking": 0.228, "Pluck position": 0.121, "Bass dead touch": 85, "Bass dead damping": 6, "Bass dead attack": 1}, "slap_pop": {"Instrument": 1, "Let strings ring": 0, "Damper": 30, "Pickup": 4, "Amp": 0, "High-frequency damping": 3.354, "Air damping": 2.048, "Tone knob": 0.802, "Pluck softness": 720, "Softness tracking": 0, "Pluck position": 0.21, "Bass fret clearance": 1.6, "Bass dead touch": 45, "Bass dead damping": 6, "Bass dead attack": 0.45}};
const OPEN = [64, 59, 55, 50, 45, 40], BO = [43, 38, 33, 28];
const N = (start, dur, pitch, velocity = 90, o = {}) => ({ start, end: start + dur, pitch, velocity, string: -1, fret: -1, ...o });
const G = (t, d, s, f, v = 100, o = {}) => N(t, d, OPEN[s - 1] + f, v, { string: s, fret: f, ...o });
const B = (t, d, s, f, v = 100, o = {}) => N(t, d, BO[s - 1] + f, v, { string: s, fret: f, ...o });
const strum = (t, d, sh, v = 100, up = 0, o = {}, gap = .006) => (up ? [...sh].reverse() : sh).map(([s, f], j) => G(t + j * gap, d - j * gap, s, f, v * (1 - .02 * j), o));
const part = (instrument, notes, params = {}, patch, extra = {}) => ({ id: extra.id || patch || instrument, instrument, patch, params, notes: notes.flat(9).sort((a, b) => a.start - b.start), mix: { gain_db: extra.db ?? 0, pan: extra.pan ?? 0 }, controls: extra.controls, tuning: extra.tuning });
const out = {}; const add = (id, duration, parts, room) => { out[id] = { duration, parts: [].concat(parts), room }; };
const melody = (t0, q, str) => { let t = t0; const o = []; for (const w of str.trim().split(/\s+/)) { const [p, d, ...f] = w.split(':'); const L = eval(d) * q; if (p !== 'r') o.push([t, L, +p, f.join('')]); t += L; } return o; };

// electric rigs: the settings that won the listening rounds
const EL = { 'Treble strings': 3, 'String gauge': 10, Pickup: 5, 'Let strings ring': 0, 'Palm-mute damping': 30, 'Pluck position': .12, 'Pick attack': .25, 'Strike variation': 1 };
const CLEAN = { ...EL, Amp: 1, 'Pickup output': -16, 'Amp gain': .12, Bass: .5, Middle: .6, Treble: .6, Master: .25, Cabinet: 3, Pickup: 4, 'Pluck softness': 900 };
const CRUNCH = { ...EL, Amp: 2, 'Amp gain': .75, Bass: .55, Middle: .6, Treble: .7, Master: .6, Cabinet: 7, 'Pluck softness': 450 };
const LEAD = { ...EL, Amp: 3, 'Amp gain': .6, Bass: .6, Middle: .6, Treble: .6, Master: .6, Cabinet: 7, 'Pluck softness': 450 };
const HIGH = { ...EL, Amp: 3, 'Amp gain': .6, Bass: .6, Middle: .45, Treble: .7, Master: .6, Cabinet: 7 };
const NOPATCH = 'none';

{ // manouche: la pompe in D minor and a lead line
  const q = 60 / 200, c = [], sh = { Dm: [[5, 5], [4, 7], [3, 7], [2, 6]], A7: [[5, 0], [4, 5], [3, 6], [2, 5]], Gm: [[6, 3], [4, 3], [3, 3], [2, 3]] };
  ['Dm', 'Dm', 'A7', 'A7', 'Dm', 'Gm', 'A7', 'Dm'].forEach((k, b) => { for (let i = 0; i < 4; i++) { const t = .3 + (b * 4 + i) * q; c.push(strum(t, i % 2 ? .07 : .17, sh[k], i % 2 ? 108 : 88, 0, {}, .004)); } });
  const L = melody(.3, q, '74:1/2 77:1/2 81:1/2 86:1/2 85:1/2 86:1/2 81:1 77:1/2 76:1/2 74:1/2 73:1/2 74:1 r:1 69:1/2 73:1/2 76:1/2 79:1/2 82:1/2 81:1/2 79:1/2 76:1/2 73:1/2 76:1/2 70:1/2 69:1/2 r:2 77:1/2 81:1/2 84:1/2 81:1/2 86:1 86:1 82:1/2 79:1/2 74:1/2 70:1/2 67:1 r:1 69:1/2 73:1/2 76:1/2 79:1/2 81:1/2 82:1/2 85:1/2 88:1/2 86:3').map(([t, d, p]) => N(t, d * .95, p, 112));
  add('selmer', 11.2, [part('guitar', c, {}, 'selmer', { id: 'pompe', db: -5, pan: -.3 }), part('guitar', L, {}, 'selmer', { id: 'lead', pan: .25 })]); }
{ // clean electric: E9 sixteenth-note funk with dead strokes, then ringing arpeggio
  const s = 60 / 104 / 4, c = [], E9 = [[5, 7], [4, 6], [3, 7], [2, 7]], A13 = [[4, 5], [3, 6], [2, 7], [1, 7]], X = [[4, 7], [3, 7], [2, 7]];
  const pat = 'C..xx.cC.xCx.xCx'; for (let b = 0; b < 3; b++) [...pat].forEach((k, i) => { const t = .25 + (b * 16 + i) * s, sh = b === 1 ? A13 : E9; if (k === 'C' || k === 'c') c.push(strum(t, s * .8, sh, k === 'C' ? 108 : 84, i % 2)); if (k === 'x') c.push(strum(t, s * .5, X, 74, i % 2, { articulation: 7 }, .004)); });
  c.push(strum(.25 + 48 * s, 2.4, E9, 104, 0, {}, .03)); add('clean', 9.9, part('guitar', c, CLEAN, NOPATCH), .1);
  add('wah', 9.9, part('guitar', c, { ...CLEAN, Wah: 2, 'Wah rate': 104 / 60, 'Wah range': .9 }, NOPATCH), .06); }
{ // crunch: an original boogie riff in A
  const e = 60 / 126 / 2, c = [], A5 = [[5, 0], [4, 2]], A6 = [[5, 0], [4, 4]], A7 = [[5, 0], [4, 5]], D = [[5, 5], [4, 4], [3, 2]], Gc = [[5, 5], [4, 5], [3, 4]], C5 = [[5, 3], [4, 5], [3, 5]], AA = [[5, 0], [4, 2], [3, 2], [2, 2]];
  const bars = [[[A5, 1], [A5, 1], [A6, 1], [A5, 1], [A7, 1], [A6, 1], [C5, 1], [D, 1]], [[AA, 3], [Gc, 1], [D, 2], [AA, 2]]];
  let k = 0; for (let r = 0; r < 2; r++) for (const b of bars) for (const [sh, d] of b) { c.push(strum(.25 + k * e, d * e * .93, sh, d > 1 ? 122 : 108)); k += d; } c.push(strum(.25 + k * e, 2.6, AA, 124)); add('crunch', 10.6, part('guitar', c, CRUNCH, NOPATCH), .07); }
{ // lead: minor pentatonic, bends and vibrato
  const q = 60 / 84, vib = (d, dep = .25, on = .25) => { const o = [[0, 0]]; for (let t = on; t < d; t += .02) o.push([t, dep * Math.min(1, (t - on) / .25) * Math.sin(2 * Math.PI * 5.4 * (t - on))]); return o; };
  const bend = (d, to = 2, on = .13) => { const o = [[0, 0], [.04, 0], [on, to]]; for (let t = on + .25; t < d; t += .02) o.push([t, to + .22 * Math.sin(2 * Math.PI * 5.4 * (t - on - .25))]); return o; };
  const L = [[0, .5, 3, 7, 0], [.5, .5, 2, 5, 0], [1, 2, 3, 7, 'b'], [3, .25, 2, 8, 0], [3.25, .25, 2, 5, 0], [3.5, .25, 3, 7, 0], [3.75, .25, 3, 5, 0], [4, 2, 4, 7, 'v'], [6.5, .5, 2, 5, 0], [7, .5, 2, 8, 0], [7.5, 2, 1, 8, 'b'], [9.5, .25, 1, 5, 0], [9.75, .25, 2, 8, 0], [10, .25, 2, 5, 0], [10.25, .25, 3, 7, 0], [10.5, 2.5, 3, 5, 'v']];
  add('lead', 10.6, part('guitar', L.map(([t, d, s, f, m]) => { const D = d * q * .97; return G(.25 + t * q, D, s, f, 116, m ? { bends: m === 'b' ? bend(D) : vib(D) } : {}); }), LEAD, NOPATCH), .16); }
{ // high gain: the earlier metal rig
  const e = 60 / 150 / 2, c = [], P = (s, f) => [[s, f], [s - 1, f + 2]], pat = 'EEEgEEbaEEEgEf--'; for (let r = 0; r < 3; r++) [...pat].forEach((k, i) => { const t = .25 + (r * 16 + i) * e; if (k === 'E') c.push(strum(t, e * .9, [[6, 0]], 112, 0, { articulation: 5 })); else if (k !== '-') c.push(strum(t, e * (k === 'f' ? 2.9 : .95), P(6, { g: 3, b: 6, a: 5, f: 1 }[k]), 122)); });
  c.push(strum(.25 + 48 * e, 2, [[6, 0], [5, 2], [4, 2]], 124)); add('highgain', 12.4, part('guitar', c, HIGH, NOPATCH), .05); }
{ // a floating bridge
  const n = [strum(.25, 3.2, [[6, 0], [5, 2], [4, 2]], 122), G(3.9, 3.6, 3, 5, 118, { articulation: 4, art_param: 5, pitch: OPEN[2] + 24 })];
  add('whammy', 8, part('guitar', n, { ...LEAD, Tremolo: 2 }, NOPATCH, { controls: [[.9, 0, 3], [1.6, -9, 3], [2.2, -9, 3], [3.0, 0, 3], [3.3, 0, 4], [4.5, 0, 3], [5.1, -5, 3], [5.6, 0, 3], [6.0, 2, 3], [6.6, 0, 3], [6.8, 0, 4]] }), .14); }
{ // electric bass
  const s = 60 / 100 / 4;
  const line = [[0, 2, 4, 0], [3, 1, 4, 0], [4, 2, 3, 2], [6, 2, 2, 0], [8, 1, 4, 3], [10, 2, 3, 0], [12, 2, 3, 2], [14, 2, 2, 2], [16, 2, 3, 0], [19, 1, 3, 0], [20, 2, 2, 2], [22, 2, 1, 0], [24, 1, 2, 2], [26, 2, 2, 0], [28, 2, 3, 2], [30, 2, 3, 0]];
  const L = [0, 32].flatMap(o => line.map(([t, d, st, f]) => B(.25 + (t + o) * s, d * s * .92, st, f, t % 8 ? 92 : 106))).concat([B(.25 + 64 * s, 1.6, 4, 0, 108)]);
  add('bassfinger', 12, part('bass', L, pt.finger, NOPATCH), .03);
  const e = 60 / 144 / 2, P = []; [[4, 0], [4, 3], [3, 0], [4, 5]].forEach(([st, f], b) => { for (let i = 0; i < 8; i++) P.push(B(.25 + (b * 8 + i) * e, e * .93, i === 7 ? 3 : st, i === 7 ? 2 : f, i % 2 ? 98 : 112)); }); P.push(B(.25 + 32 * e, 1.6, 4, 0, 112)); add('basspick', 9.2, part('bass', P, pt.pick, NOPATCH), .03);
  const S = [], sl = [[0, 2, 4, 0, 22], [2, 1, 4, 0, 7], [3, 1, 2, 2, 23], [4, 1, 4, 0, 22], [6, 1, 3, 2, 22], [7, 1, 1, 0, 23], [8, 1, 4, 3, 22], [9, 1, 4, 3, 7], [10, 2, 2, 5, 23], [12, 1, 3, 0, 22], [13, 1, 3, 0, 7], [14, 1, 2, 2, 23], [15, 1, 1, 2, 23]]; for (let b = 0; b < 4; b++) for (const [t, d, st, f, a] of sl) S.push(B(.25 + (b * 16 + t) * s, d * s * .85, st, f, a === 23 ? 112 : a === 7 ? 88 : 108, { articulation: a })); S.push(B(.25 + 64 * s, 1.4, 4, 0, 112, { articulation: 22 }));
  add('bassslap', 11.8, part('bass', S, pt.slap_pop, NOPATCH), .03); }
{ // bowed strings: public-domain tunes
  const slur = (L, vel, o = {}) => L.map(([t, d, p, f]) => N(t, d * (f.includes('s') ? 1 : .97), p, vel * (f.includes('>') ? 1.1 : 1), { ...o, flags: f.includes('s') ? 64 : 0 }));
  const gs = melody(.3, 60 / 66, '55:1 60:2 64:1/2:s 60:1/2:s 64:2:> 62:1 60:2 57:1:s 55:2 55:1 60:2 64:1/2:s 60:1/2:s 64:2:> 62:1:s 67:4');   // Amazing Grace (tune 1829)
  add('viola', 24, part('viola', slur(gs, 88), {}, 'viola'), .16);
  const swan = melody(.3, 60 / 60, '67:1.5 66:1/2:s 71:1/2:s 64:1/2:s 67:1.5 62:1/2:s 57:1/2:s 59:1/2:s 60:2.5:> 62:1/2:s 64:3').map(x => (x[2] -= 12, x));   // Saint-Saens, The Swan (1886)
  add('cello', 13.8, part('cello', slur(swan, 86), {}, 'cello'), .18);
  const eleph = melody(.3, 60 / 100, '47:1/2 46:1/2 47:1 39:1 40:1:s 42:1/2 43:1/2 42:1 34:1 35:2 r:1/2 35:1/2 39:1/2 42:1/2 47:1:> 46:1/2:s 44:1/2:s 42:1 39:1 35:3'); add('bassarco', 13, part('doublebass', slur(eleph, 92), {}, 'doublebass'), .16);
  const q = 60 / 132, sw = .62, w = [36, 40, 43, 45, 41, 45, 48, 47, 46, 43, 40, 38, 43, 41, 38, 35, 36, 43, 40, 37, 38, 41, 45, 44, 43, 41, 38, 35]; const W = w.map((p, i) => N(.3 + i * q, q * .93, p, i % 2 ? 96 : 88, { articulation: 8 })); W.push(N(.3 + w.length * q, 2, 36, 96, { articulation: 8 })); for (const i of [7, 15, 23]) W.push(N(.3 + (i + sw) * q, q * .3, w[i], 70, { articulation: 8 }));
  add('jazzbass', 15.4, part('doublebass', W.sort((a, b) => a.start - b.start), {}, 'jazzbass'), .08);
  const pz = melody(.3, 60 / 120, '55:1/2 62:1/2 67:1/2 71:1/2 74:1/2 71:1/2 67:1/2 62:1/2 57:1/2 64:1/2 69:1/2 72:1/2 76:1/2 72:1/2 69:1/2 64:1/2 50:1/2 57:1/2 62:1/2 66:1/2 69:1/2 72:1/2 66:1/2 62:1/2 67:2').map(([t, d, p]) => N(t, d * .95, p < 55 ? p + 12 : p, 92, { articulation: 8 })); add('pizz', 9, part('violin', pz, {}, 'fiddle'), .14); }
{ // fiddle: Soldier's Joy (traditional), then a tour of the violin's strokes
  const e = 60 / 104 / 2, T = 'dB AFDF AFDF A2 d2 d2 cB AFDF AFDF G2 E2 E2 dB AFDF AFDF A2 d2 d2 fg afdf gfec d2 d2 d4'.replace(/ /g, ''), P = { D: 62, E: 64, F: 66, G: 67, A: 69, B: 71, c: 73, d: 74, e: 76, f: 78, g: 79, a: 81 }, L = []; let t = .3, k = 0;
  for (const m of T.matchAll(/([A-Ga-g])(\d?)/g)) { const d = (+m[2] || 1) * e, on = Math.round((t - .3) / e) % 4 === 2; L.push(N(t, d * .97, P[m[1]], on ? 104 : 90, { flags: !m[2] && k % 4 === 3 ? 64 : 0 })); t += d; k++; } L.push(N(t - 4 * e, 4 * e, 66, 84)); add('fiddle', t + 1.2, part('violin', L, {}, 'fiddle'), .1);
  const S = []; let u = .3; const run = (n, d, f) => { for (let i = 0; i < n; i++) { S.push(N(u, d * .96, [62, 66, 69, 74, 78, 74, 69, 66][i % 8], 92, f(i))); u += d; } u += .35; };
  run(8, .3, () => ({})); run(8, .3, (i) => ({ flags: i % 4 ? 64 : 0 })); run(8, .24, () => ({ articulation: 11 })); run(8, .2, () => ({ articulation: 13 })); run(4, .7, () => ({ articulation: 16 })); run(8, .22, () => ({ articulation: 8 })); S.push(N(u, 2, 74, 84)); add('etude', u + 3, part('violin', S, {}, 'fiddle'), .14); }
export { PATCHES, out as EXAMPLES, CLEAN, CRUNCH, LEAD, HIGH, pt as BASS };
