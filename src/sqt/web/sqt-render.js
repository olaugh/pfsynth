// SQTracker's high-quality render in a worker: the same sqt.wasm (sqtw_ren_*), a second at a time with progress,
// then a 24-bit stereo WAV back to the page.
'use strict';
onmessage = async (e) => {
  const m = e.data; if (m.type !== 'render') return;
  try {
    const stub = new Proxy({}, { get: (t, k) => k === 'proc_exit' ? (c) => { throw new Error('wasm exit ' + c); } : () => 0 });
    const { instance } = await WebAssembly.instantiate(m.bytes, { env: new Proxy({}, { get: () => () => 0 }), wasi_snapshot_preview1: stub });
    const ex = instance.exports; ex._initialize(); ex.sqtw_eng_init(44100);
    for (const [inst, ir] of m.bodies) { const p = ex.sqtw_alloc(ir.length * 4); new Float32Array(ex.memory.buffer, p, ir.length).set(ir); ex.sqtw_eng_body(inst, p, ir.length); ex.sqtw_free(p); }
    const t = m.text, p = ex.sqtw_alloc(t.length + 1); const u = new Uint8Array(ex.memory.buffer, p, t.length + 1); u.set(t); u[t.length] = 0;
    if (ex.sqtw_ren_begin(p)) { postMessage({ type: 'error', text: 'could not read the song' }); return; }
    for (;;) { const r = ex.sqtw_ren_step(); if (r >= 2) break; postMessage({ type: 'progress', p: r }); }
    const n = ex.sqtw_ren_frames(), x = new Float32Array(ex.memory.buffer, ex.sqtw_ren_buffer(), 2 * n);
    const wav = new ArrayBuffer(44 + 6 * n), dv = new DataView(wav), w = (o, s) => { for (let i = 0; i < 4; i++) dv.setUint8(o + i, s.charCodeAt(i)); };
    w(0, 'RIFF'); dv.setUint32(4, 36 + 6 * n, true); w(8, 'WAVE'); w(12, 'fmt '); dv.setUint32(16, 16, true); dv.setUint16(20, 1, true); dv.setUint16(22, 2, true);
    dv.setUint32(24, 44100, true); dv.setUint32(28, 44100 * 6, true); dv.setUint16(32, 6, true); dv.setUint16(34, 24, true); w(36, 'data'); dv.setUint32(40, 6 * n, true);
    for (let i = 0, o = 44; i < 2 * n; i++, o += 3) { let v = Math.round(Math.max(-1, Math.min(1, x[i])) * 8388607); dv.setUint8(o, v & 255); dv.setUint8(o + 1, (v >> 8) & 255); dv.setUint8(o + 2, (v >> 16) & 255); }
    postMessage({ type: 'done', wav, seconds: n / 44100, peak: ex.sqtw_ren_peak() }, [wav]);
  } catch (err) { postMessage({ type: 'error', text: String(err) }); }
};
