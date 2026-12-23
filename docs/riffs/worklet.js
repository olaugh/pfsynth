// worklet.js - the band's shared clock: holds every take's audio and plays it in step. If a player falls behind, all wait.
const LEN = 48000 * 8, FADE = 480;
class Band extends AudioWorkletProcessor {
  constructor() { super(); this.takes = {}; this.on = false; this.head = 0; this.end = 0; this.gen = 0; this.wait = false; this.k = 0; this.g = 0; this.stall = 0; this.port.onmessage = (e) => this.msg(e.data); }
  msg(m) {
    if (m.t === 'take') { const id = m.part + '/' + m.take, q = { part: m.part, side: m.side, l: new Float32Array(LEN), r: m.part >= 3 ? new Float32Array(LEN) : null, till: 0, gen: 0, port: m.port, w: m.w }; this.takes[id] = q; m.port.onmessage = ({ data }) => this.data(q, data); }
    else if (m.t === 'play') { this.head = m.from; this.end = m.end; this.on = true; this.wait = true; this.g = 0; this.stall = 0; for (const id in this.takes) { const q = this.takes[id]; q.use = m.use.includes(id); q.gen = m.gen; q.till = m.from; q.l.fill(0); q.r && q.r.fill(0); } }
    else if (m.t === 'swap') { for (const id of m.use) { const q = this.takes[id]; q.next = m.gen; } if (m.end) this.end = m.end; for (const id of m.off || []) { const q = this.takes[id]; q.use = false; } for (const id of m.use) { const q = this.takes[id]; if (!q.use) { q.use = true; q.till = m.from; q.l.fill(0); q.r && q.r.fill(0); } } }
    else if (m.t === 'stop') this.on = false;
  }
  data(q, d) {
    if (d.gen !== q.gen) { if (d.gen !== q.next) return; q.gen = d.gen; }
    if (!d.a.length) { q.till = Math.max(q.till, d.f + LEN); return; }
    const n = d.a[0].length; [q.l, q.r].forEach((b, c) => { if (!b) return; const s = d.a[c]; for (let i = 0; i < n; i++) { const j = (d.f + i) % LEN; if (d.f + i < this.head) continue; b[j] = d.re && i < FADE && d.f + i < q.till ? b[j] + (s[i] - b[j]) * i / FADE : s[i]; } }); q.till = d.re ? d.f + n : Math.max(q.till, d.f + n);
  }
  process(_, outs) {
    const n = outs[0][0].length, use = Object.values(this.takes).filter((q) => q.use);
    if (++this.k % 8 === 0) { if (this.k % 64 === 0) for (const q of use) q.port.postMessage({ gen: q.next > q.gen ? q.next : q.gen, head: this.head }); this.port.postMessage({ head: this.head, on: this.on, wait: this.wait, stall: this.stall }); }
    if (!this.on && this.g <= 0) return true;
    if (this.on) { const ahead = Math.min(...use.map((q) => q.till - this.head), this.end - this.head + LEN); if (this.wait) { if (ahead >= 14400) this.wait = false; } else if (ahead < n) { this.wait = true; this.stall++; } }
    if (this.wait) { return true; }
    const g1 = this.on ? 1 : 0; let g = this.g;
    for (let i = 0; i < n; i++) { g += Math.max(-.002, Math.min(.004, g1 - g)); const j = (this.head + i) % LEN; for (const q of use) { const o = outs[q.part]; if (q.r) { o[0][i] += g * q.l[j]; o[1][i] += g * q.r[j]; } else { const s = g * q.w * q.l[j]; if (q.side <= 0) o[0][i] += s; if (q.side >= 0) o[1][i] += s; } } }
    this.g = g; this.head += n; if (this.on && this.head >= this.end) { this.on = false; this.port.postMessage({ ended: true }); } return true;
  }
}
registerProcessor('band', Band);
// the mix bus: a slow gentle compressor that glues the band together, then a limiter that looks 3 ms ahead and never lets a peak past -1 dB.
// (Web Audio's own compressor adds make-up gain nobody asked for.)
class Bus extends AudioWorkletProcessor {
  static get parameterDescriptors() { return [{ name: 'glue', defaultValue: .5, automationRate: 'k-rate' }, { name: 'level', defaultValue: 1, automationRate: 'k-rate' }]; }
  constructor() { super(); this.e = 0; this.g = 1; this.N = Math.round(sampleRate * .003); this.d = [new Float32Array(this.N), new Float32Array(this.N)]; this.i = 0; this.l = 1; this.hold = 0; this.lo = 1; }
  process([a], [o], p) {
    const n = o[0].length, amt = p.glue[0], lev = p.level[0], at = 1 - Math.exp(-1 / (.025 * sampleRate)), re = 1 - Math.exp(-1 / (.18 * sampleRate)), th = .006, N = this.N, k = .5 * amt * .6, la = 1 - Math.exp(-5 / N), lr = 1 - Math.exp(-1 / (.09 * sampleRate)), L = a[0], R = a[1] || a[0];
    for (let i = 0; i < n; i++) {
      const x = L ? L[i] : 0, y = R ? R[i] : 0, q = .5 * (x * x + y * y); this.e += (q > this.e ? at : re) * (q - this.e); const g = (this.e > th ? Math.pow(this.e / th, -k) : 1) * lev, u = x * g, v = y * g, m = Math.max(Math.abs(u), Math.abs(v)), w = m > .89 ? .89 / m : 1;
      if (w <= this.lo) { this.lo = w; this.hold = N + 48; } else if (this.hold > 0) this.hold--; else this.lo = Math.min(w, this.lo + (1 - this.lo) * lr); this.l += (this.lo < this.l ? la : lr) * (this.lo - this.l);
      const j = this.i, c = this.d[0][j], d = this.d[1][j]; this.d[0][j] = u; this.d[1][j] = v; this.i = j + 1 === N ? 0 : j + 1; o[0][i] = Math.max(-.93, Math.min(.93, c * this.l)); o[1][i] = Math.max(-.93, Math.min(.93, d * this.l));
    } return true;
  }
}
registerProcessor('bus', Bus);
