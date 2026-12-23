// mixer.js - the desk and the effects, in ordinary Web Audio nodes: the same graph plays live and renders the export.
const db = (v) => Math.pow(10, v / 20), AC = { g1: 0, g2: 1, bass: 2, drums: 3, keys: 4, strs: 5, timp: 6, cello: 7, nylon: 8, choir: 9, organ: 10, bells: 11, perc: 12 }, NONE = { pedals: {}, level: 0, reverb: 0, mute: 1 }, TRIM = { keys: -9, strs: -7, timp: -10, cello: -2, nylon: 2, choir: -8, organ: -10, bells: -7, perc: -10 };       // TRIM: dB, so that 0 on the desk sits with the guitars
function space(ctx, secs, pre, dark) {       // a room: early reflections, then a dense tail that loses its highs first
  const sr = ctx.sampleRate, n = Math.ceil(sr * (secs * 1.2 + pre)), b = ctx.createBuffer(2, n, sr); let a = 1234567; const u = () => ((a = (Math.imul(a, 1664525) + 1013904223) >>> 0) / 2147483648 - 1);
  for (let c = 0; c < 2; c++) { const d = b.getChannelData(c); let lp = 0, hp = 0; const p = Math.round(pre * sr); for (let i = p; i < n; i++) { const t = (i - p) / sr, k = Math.exp(-dark * t / secs) * .75 + .05; lp += k * (u() - lp); hp += .012 * (lp - hp); d[i] = (lp - hp) * Math.pow(10, -3 * t / secs) * Math.min(1, t / .012); } for (let k = 0; k < 9; k++) { const i = p + Math.round(sr * (.004 + .045 * (u() * .5 + .5))); d[i] += (.5 - .04 * k) * (u() > 0 ? 1 : -1); } let e = 0; for (const v of d) e += v * v; e = 1 / Math.sqrt(e); for (let i = 0; i < n; i++) d[i] *= e; }
  return b;
}
export function buildDesk(ctx, src, song, dest) {       // src: [node, output] for each part, stereo; worklet.js must be loaded into ctx
  const N = (k, o) => { const x = ctx['create' + k](); for (const q in o) { if (x[q] instanceof AudioParam) x[q].value = o[q]; else x[q] = o[q]; } return x; }, desk = { parts: {} };
  const sum = N('Gain'), low = N('BiquadFilter', { type: 'highpass', frequency: 32 }), bus = new AudioWorkletNode(ctx, 'bus', { outputChannelCount: [2], channelCount: 2, channelCountMode: 'explicit' }), P_ = (k) => bus.parameters.get(k);
  sum.connect(low).connect(bus).connect(dest);
  const rv = N('Convolver', { normalize: false }), rvIn = N('Gain'), rvHp = N('BiquadFilter', { type: 'highpass', frequency: 220 }), rvOut = N('Gain', { gain: .8 }); rvIn.connect(rvHp).connect(rv).connect(rvOut).connect(sum);
  for (const p in AC) {
    const [node, o] = src(p), sp = ctx.createChannelSplitter(2), L = N('StereoPanner'), Rr = N('StereoPanner'), g = N('Gain'), sends = {}; node.connect(sp, o); sp.connect(L, 0); sp.connect(Rr, 1); const eq = p in TRIM ? [N('BiquadFilter', { type: 'lowshelf', frequency: 220 }), N('BiquadFilter', { type: 'highshelf', frequency: 2600 })] : null; if (eq) { L.connect(eq[0]); Rr.connect(eq[0]); eq[0].connect(eq[1]).connect(g); } else { L.connect(g); Rr.connect(g); } g.connect(sum);
    sends.reverb = N('Gain', { gain: 0 }); g.connect(sends.reverb).connect(rvIn);
    // the chorus and delay pedals: each instrument has its own
    const cg = N('Gain', { gain: 0 }), lf = [], dep = []; [[-1, .011, 0], [1, .015, .27]].forEach(([pan, t]) => { const d = ctx.createDelay(.1), os = N('Oscillator', { frequency: .5 }), ga = N('Gain', { gain: .002 }), pn = N('StereoPanner', { pan }); d.delayTime.value = t; os.connect(ga).connect(d.delayTime); lf.push(os); dep.push(ga); d.connect(pn).connect(cg); cg.lines = [...(cg.lines || []), d]; });
    const dg = N('Gain', { gain: 0 }), din = N('Gain'), a = ctx.createDelay(4), b = ctx.createDelay(4), fb = N('Gain', { gain: 0 }), lo = N('BiquadFilter', { type: 'lowpass', frequency: 3200 }), hi = N('BiquadFilter', { type: 'highpass', frequency: 250 }), pa = N('StereoPanner', { pan: -.6 }), pb = N('StereoPanner', { pan: .6 }), wet = N('Gain', { gain: .25 });
    din.channelCount = 1; din.channelCountMode = 'explicit'; din.connect(dg).connect(hi).connect(lo).connect(a); a.connect(pa); a.connect(b); b.connect(pb); b.connect(fb).connect(a); a.connect(wet);
    // an effect joins the graph the first time it is switched on: until then it costs nothing
    const chorus = () => { lf.forEach((o) => o.start()); cg.lines.forEach((d) => g.connect(d)); cg.connect(sum); cg.connect(din); }, delay = () => { g.connect(din); pa.connect(sum); pb.connect(sum); wet.connect(rvIn); };
    desk.parts[p] = { L, R: Rr, g, sends, eq, wire: { chorus, delay }, cg, lf, dep, dg, a, b, fb };
  }
  let roomNow = 0;
  desk.set = (s, now, when) => {
    const m = s.mix, solo = Object.keys(AC).some((p) => m[p] && m[p].solo), v = (prm, x) => (now ? (prm.value = x) : prm.setTargetAtTime(x, when ?? ctx.currentTime, .02));
    for (const p in AC) { const q = m[p] || NONE, d = desk.parts[p], w = p === 'drums' || d.eq ? 1 : p === 'bass' ? 0 : (q.takes === 1 ? 0 : q.width) * .8, mono = p === 'g2' && q.takes === 1 ? .15 : 0; v(d.L.pan, -w + mono); v(d.R.pan, w + mono); v(d.g.gain, (solo ? q.solo : !q.mute) ? db(q.level + (TRIM[p] || 0)) : 0); if (d.eq && m[p]) { v(d.eq[0].gain, 24 * (q.low - .5)); v(d.eq[1].gain, 24 * (q.high - .5)); } v(d.sends.reverb.gain, Math.pow(q.reverb || 0, 1.5) * .9);
      const c = q.pedals.chorus || [0, .3, .5, 0], e = q.pedals.delay || [0, .75, .3, 0]; v(d.cg.gain, c[0] ? c[3] * 1.1 : 0); d.lf.forEach((o, i) => v(o.frequency, (.12 + 3 * c[1] * c[1]) * (i ? 1.19 : 1))); d.dep.forEach((o) => v(o.gain, .0006 + .0042 * c[2]));
      for (const [k, x] of [['chorus', c], ['delay', e]]) if (x[0] && d.wire[k]) { d.wire[k](); d.wire[k] = null; }
      const t = Math.min(3.9, e[1] * 60 / s.bpm); v(d.a.delayTime, t); v(d.b.delayTime, t); v(d.fb.gain, Math.min(.9, e[2])); v(d.dg.gain, e[0] ? e[3] : 0); }
    if (Math.abs(m.room - roomNow) > .01) { rv.buffer = space(ctx, m.room, .012, 2.2); roomNow = m.room; }
    v(P_('glue'), m.glue); v(P_('level'), db(12 + m.level));
  };
  desk.set(song, true); return desk;
}
