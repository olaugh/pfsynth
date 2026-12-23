// PFTracker's engine on the audio thread.
class Trk extends AudioWorkletProcessor {
  constructor() { super(); this.x = null; this.n = 0; this.busy = 0; this.q = []; this.port.onmessage = (e) => this.on(e.data); }
  async on(m) {
    if (m.t === 'init') {
      const stub = new Proxy({}, { get: () => () => 0 }), { instance } = await WebAssembly.instantiate(m.bytes, { env: stub, wasi_snapshot_preview1: stub }), x = instance.exports;
      x._initialize(); x.trkw_init(sampleRate); this.x = x; this.q.forEach((q) => this.on(q)); this.q = []; this.port.postMessage({ t: 'ready' }); return;
    }
    const x = this.x; if (!x) { this.q.push(m); return; }
    if (m.t === 'song') { const p = x.trkw_alloc(m.bytes.length + 1), u = new Uint8Array(x.memory.buffer, p, m.bytes.length + 1); u.set(m.bytes); u[m.bytes.length] = 0; if (x.trkw_song(p)) this.port.postMessage({ t: 'error' }); x.trkw_free(p); }
    else if (m.t === 'sample') { const p = x.trkw_sample(m.k, m.n, m.sr || 0, m.grid || 0); if (p) { new Float32Array(x.memory.buffer, p, m.n).set(m.l); new Float32Array(x.memory.buffer, p + 4 * m.n, m.n).set(m.r || m.l); x.trkw_cut(m.k); } }
    else if (m.t === 'play') x.trkw_play(m.mode, m.ord, m.pat, m.row, 0);
    else if (m.t === 'stop') x.trkw_stop();
    else if (m.t === 'key') x.trkw_key(m.inst, m.note, m.vel);
    else if (m.t === 'hand') x.trkw_hand(m.inst, m.held, m.v);
    else if (m.t === 'row') x.trkw_row(m.pat, m.row);
    else if (m.t === 'mute') x.trkw_mute(m.mask);
    else if (m.t === 'param') x.trkw_param(m.inst, m.i, m.v);
  }
  process(_, [out]) {
    const x = this.x; if (!x) return true; const n = out[0].length, t = Date.now(), b = new Float32Array(x.memory.buffer, x.trkw_render(n), 2 * n);
    for (let i = 0; i < n; i++) { out[0][i] = b[2 * i]; (out[1] || out[0])[i] = b[2 * i + 1]; }
    this.busy += Date.now() - t; this.n++;
    if (this.n % 6 === 0) { const a = new Float32Array(x.memory.buffer, x.trkw_status(), 9 + 16 * 3 + 16 * 128).slice(); const cpu = this.n >= 700 ? this.busy / (this.n * n / sampleRate * 1000) : -1; if (cpu >= 0) { this.n = 0; this.busy = 0; } this.port.postMessage({ t: 'st', a, cpu }, [a.buffer]); }
    return true;
  }
}
registerProcessor('trk', Trk);
