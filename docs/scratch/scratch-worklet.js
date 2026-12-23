import { Engine, wasmImports } from './scratch-engine.js?v=1798068338';
class Deck extends AudioWorkletProcessor {
  constructor() { super(); this.e = null; this.q = []; this.n = 0; this.busy = 0; this.port.onmessage = ({ data }) => this.on(data); }
  async on(m) {
    if (m.t === 'init') { const { instance } = await WebAssembly.instantiate(m.bytes, wasmImports); this.e = new Engine(instance.exports, sampleRate); this.q.forEach((q) => this.on(q)); this.q = []; return; } const e = this.e; if (!e) { this.q.push(m); return; }
    if (m.t === 'song') e.song(m.s); else if (m.t === 'mix') e.song({ ...m.s, pos: e.s.pos, gate: e.s.gate }); else if (m.t === 'sound') e.sound(m.l, m.r, m.sr); else if (m.t === 'beat') e.beat = m.b; else if (m.t === 'play') { e.moved = false; e.play(true, m.rec); } else if (m.t === 'record') { if (m.on) e.record(true); else this.done(); }
    else if (m.t === 'stop') { this.done(); e.hold = e.x.sw_pos(); e.vel = e.spin ? 1 : 0; e.play(false); }
    else if (m.t === 'grab') { if (m.on) e.moved = !!e.rec; e.grab(m.on); } else if (m.t === 'move') { if (e.live !== null) e.live = m.d; } else if (m.t === 'spin') { e.hold = e.x.sw_pos(); e.vel = Math.max(0, e.x.sw_speed()); e.spin = m.on; e.paused = false; } else if (m.t === 'cue') { e.paused = false; e.x.sw_place(0); e.hold = 0; e.vel = 0; }
  }
  publish() {
    const { rec, s } = this.e;
    if (rec && rec.dirty) {
      this.port.postMessage({ t: 'rec', pos: s.pos });
      rec.dirty = false;
    }
  }
  done() {
    if (!this.e.rec) return;
    this.publish(); this.e.record(false);
    this.port.postMessage({ t: 'done' });
  }
  process(_, [out]) {
    const e = this.e; if (!e || !e.s) return true; const n = out[0].length, t0 = Date.now(), [l, r] = e.run(n); out[0].set(l); if (out[1]) out[1].set(r); this.busy += Date.now() - t0;
    if (this.n % 12 === 0) this.publish();
    if (++this.n % 6 === 0) { const cpu = this.n >= 600 ? this.busy / (this.n * n / sampleRate * 1000) : -1; if (cpu >= 0) { this.n = 0; this.busy = 0; } this.port.postMessage({ t: 'st', pos: e.x.sw_pos(), speed: e.x.sw_speed(), beat: e.on ? e.t : -1, cpu }); } return true;
  }
}
registerProcessor('scratch-deck', Deck);
