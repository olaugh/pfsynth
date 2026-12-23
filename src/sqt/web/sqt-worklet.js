// SQTracker's engine on the audio thread: the same sqt.wasm (sqtw_eng_* exports), the song as .sqt text bytes from
// the page, the engine's status back as raw bytes every 8 blocks, with the audio thread's load.
class SqtProcessor extends AudioWorkletProcessor {
  constructor() {
    super(); this.ex = null; this.blocks = 0; this.busy = 0; this.frames = 0;
    this.port.onmessage = (e) => this.onMessage(e.data).catch((err) => { this.port.postMessage({ type: this.ex ? 'error' : 'failed', text: String(err.message || err) }); });
  }
  bytesIn(u8) { const p = this.ex.sqtw_alloc(u8.length + 1), m = new Uint8Array(this.ex.memory.buffer, p, u8.length + 1); m.set(u8); m[u8.length] = 0; return p; }
  async onMessage(m) {
    if (m.type === 'init') {
      let mem = null; const stub = new Proxy({}, { get: (t, k) => k === 'proc_exit' ? (c) => { throw new Error('wasm exit ' + c); } : () => 0 });
      const { instance } = await WebAssembly.instantiate(m.bytes, { env: new Proxy({}, { get: () => () => 0 }), wasi_snapshot_preview1: stub });
      this.ex = instance.exports; mem = this.ex.memory; this.ex._initialize(); this.ex.sqtw_eng_init(sampleRate);
      for (const [inst, ir] of m.bodies) { const p = this.ex.sqtw_alloc(ir.length * 4); new Float32Array(this.ex.memory.buffer, p, ir.length).set(ir); this.ex.sqtw_eng_body(inst, p, ir.length); this.ex.sqtw_free(p); }
      this.port.postMessage({ type: 'ready' });
      return;
    }
    if (!this.ex) return;
    if (m.type === 'song') { const p = this.bytesIn(m.text); if (this.ex.sqtw_eng_song(p)) this.port.postMessage({ type: 'error', text: 'the engine could not read the song' }); this.ex.sqtw_free(p); }
    else if (m.type === 'play') this.ex.sqtw_eng_play(m.mode, m.pat, m.ord, m.row);
    else if (m.type === 'stop') this.ex.sqtw_eng_stop();
    else if (m.type === 'audition') this.ex.sqtw_eng_audition(m.player, m.note, m.vel);
    else if (m.type === 'arow') this.ex.sqtw_eng_audition_row(m.ord, m.row, m.player);
  }
  process(inputs, outputs) {
    if (!this.ex) return true;
    const t0 = Date.now(), out = outputs[0], n = out[0].length;
    const p = this.ex.sqtw_eng_render(n), buf = new Float32Array(this.ex.memory.buffer, p, 2 * n);
    for (let i = 0; i < n; i++) { out[0][i] = buf[2 * i]; out[1][i] = buf[2 * i + 1]; }
    this.busy += Date.now() - t0; this.frames += n;
    if (++this.blocks % 8 === 0) {
      const sp = this.ex.sqtw_eng_status(), bytes = this.ex.memory.buffer.slice(sp, sp + this.ex.sqtw_status_size()); let cpu;
      if (this.frames >= sampleRate) { cpu = this.busy / (this.frames / sampleRate * 1000); this.busy = 0; this.frames = 0; }
      this.port.postMessage({ type: 'status', bytes, cpu }, [bytes]);
    }
    return true;
  }
}
registerProcessor('sqt', SqtProcessor);
