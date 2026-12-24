// The studio's sound, the same for listening and for exporting: a deck following a written or a live hand, a beat, an echo.
export const TPB = 192, FREE = -1e9;       // ticks a beat; a hand that has let go
export class Engine {
  constructor(x, sr) { Object.assign(this, { x, sr, on: false, t: 0, live: null, spin: 1, paused: false, rec: null, beat: null, s: null, moved: false, idle: 0, wet: 1, clock: 0 }); x._initialize(); x.sw_init(sr); this.seed = 1; this.w = [0, 0, 0]; this.dl = [new Float32Array(1 << 17), new Float32Array(1 << 17)]; this.dp = 0; this.hold = 0; this.vel = 0; this.had = false; }
  song(s) { this.s = s; s.knobs.forEach(([i, v]) => this.x.sw_set(i, v)); this.t = this.clock % s.beats; }
  sound(l, r, sr) { const p = this.x.sw_sample(l.length, sr); if (!p) return; const m = this.x.memory.buffer; new Float32Array(m, p, l.length).set(l); new Float32Array(m, p + 4 * l.length, l.length).set(r || l); this.x.sw_cut(); this.x.sw_place(0); this.hold = 0; this.vel = 0; }
  play(on, rec) { this.on = on; this.t = 0; this.paused = !on; this.clock = 0; this.record(on && rec);
    if (on) {
      const p = this.s.pos[0]; this.x.sw_place(p > -1e8 ? p : 0);
      this.dl[0].fill(0); this.dl[1].fill(0);
    }
    this.had = false;
  }
  record(on) {
    this.rec = on ? { dirty: false, last: -1 } : null;
    this.moved = false;
  }
  rnd() { this.seed = (Math.imul(this.seed, 1664525) + 1013904223) >>> 0; return this.seed / 2147483648 - 1; }
  grab(on) { if (on) { this.paused = false; this.base = this.x.sw_pos(); this.live = 0; this.f1 = this.f2 = this.base; } else { this.live = null; this.hold = this.x.sw_pos(); this.vel = this.x.sw_speed(); } }
  run(n) {       // n <= 512
    const { x, s, sr } = this, beatN = 60 / s.bpm * sr; if (this.live !== null) this.idle = beatN; else if (this.moved && (this.idle -= n) <= 0) this.moved = false;       // a beat after the last touch the written scratch takes over again
    const hand = this.live !== null || (this.rec && this.moved);
    const m = x.memory.buffer, path = new Float32Array(m, x.sw_path(), n), gate = new Float32Array(m, x.sw_gate(), n), dt = s.bpm / 60 / sr, T = s.pos.length, k = 1 - Math.exp(-1 / (sr * .005)), hu = s.human; let teleport = null;
    // a player's time and reach wander a little, never the same way twice
    this.w[0] += (this.rnd() - this.w[0]) * n / sr * 2.2; this.w[1] += (this.rnd() - this.w[1]) * n / sr * 1.5; const late = hu * .02 * this.w[0] * s.bpm / 60, size = 1 + hu * .16 * this.w[1]; if (hu === 0) this.w[0] = this.w[1] = 0;
    for (let i = 0; i < n; i++) {
      let q = FREE, g = this.paused ? 0 : 1, a = 0, b = 0, t = 0; if (this.on) { t = this.t + i * dt; if (t >= s.beats) t -= s.beats; let u = (t + late) * TPB; if (u < 0) u += T; a = Math.floor(u) % T; b = (a + 1) % T; const p0 = s.pos[a], p1 = s.pos[b]; q = p0 < -1e8 ? FREE : p1 < -1e8 ? p0 * size : (p0 + (p1 - p0) * (u - Math.floor(u)) * (Math.abs(p1 - p0) < .1 ? 1 : 0)) * size; // Keep drawn cuts on the beat even when the hand timing wanders.
        const tick = t * TPB, j = Math.floor(tick) % T;
        g = s.gate[j] + (s.gate[(j + 1) % T] - s.gate[j]) * (tick - Math.floor(tick));
      }
      if (this.live !== null) { this.f1 += (this.base + this.live - this.f1) * k; this.f2 += (this.f1 - this.f2) * k; q = this.f2; }
      else if (!this.on || (this.rec && this.moved)) { if (this.spin || this.vel > .001) { if (!this.spin) { this.vel = Math.max(0, this.vel - 1.6 / sr); this.hold += this.vel / sr; q = this.hold; } else q = FREE; } else q = this.hold; if (this.on && !this.spin) q = this.hold; }
      // Overdub the platter alone. Leave the fader curve untouched.
      if (this.rec && hand) {
        const j = Math.floor(t * TPB) % T;
        if (this.rec.last !== j) {
          s.pos[j] = this.live !== null ? q : this.spin ? FREE : this.hold;
          this.rec.last = j; this.rec.dirty = true;
        }
      }
      if (this.on && q > -1e8 && !this.had && g < .5 && teleport === null) teleport = q; this.had = q > -1e8; path[i] = q; gate[i] = g;
    }
    if (teleport !== null && Math.abs(teleport - x.sw_pos()) > .1) x.sw_place(teleport); x.sw_run(n); const L = new Float32Array(m, x.sw_left(), n), R = new Float32Array(m, x.sw_right(), n), l = new Float32Array(n), r = new Float32Array(n), B = this.beat, dly = Math.min((1 << 17) - 2, Math.round(.75 * 60 / s.bpm * sr)), M = (1 << 17) - 1;
    const slew = 1 / (.001 * sr);
    for (let i = 0; i < n; i++) {
      let u = L[i] * s.deck, v = R[i] * s.deck; const e0 = this.dl[0][(this.dp - dly) & M], e1 = this.dl[1][(this.dp - dly) & M]; this.dl[0][this.dp] = u * s.echo + e1 * .42; this.dl[1][this.dp] = v * s.echo * .6 + e0 * .42; this.dp = (this.dp + 1) & M; // The dry signal is de-clicked by the turntable. Cut the echo return too.
      this.wet += Math.max(-slew, Math.min(slew, gate[i] - this.wet));
      u += e0 * .8 * this.wet; v += e1 * .8 * this.wet;
      if (this.on && B) { const q = ((this.clock + i * dt) % B.beats) / B.beats * B.l.length, j = Math.floor(q), f = q - j, w = (j + 1) % B.l.length; u += (B.l[j] * (1 - f) + B.l[w] * f) * s.beat; v += ((B.r || B.l)[j] * (1 - f) + (B.r || B.l)[w] * f) * s.beat; }
      l[i] = Math.abs(u) < .7 ? u : Math.sign(u) * (.7 + .29 * Math.tanh((Math.abs(u) - .7) / .29)); r[i] = Math.abs(v) < .7 ? v : Math.sign(v) * (.7 + .29 * Math.tanh((Math.abs(v) - .7) / .29));
    }
    if (this.on) { this.clock += n * dt; this.t = this.clock % s.beats;  } return [l, r];
  }
}
const stub = new Proxy({}, { get: () => () => 0 }); export const wasmImports = { env: stub, wasi_snapshot_preview1: stub };
