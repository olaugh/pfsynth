// WAV export: the whole song once, offline, 24-bit 44.1 kHz.
onmessage = async ({ data: { module, bytes, samples = [] } }) => {
  const stub = new Proxy({}, { get: () => () => 0 }), x = (await WebAssembly.instantiate(module, { env: stub, wasi_snapshot_preview1: stub })).exports, sr = 44100, N = 4096; x._initialize(); x.trkw_init(sr);
  const p = x.trkw_alloc(bytes.length + 1), u = new Uint8Array(x.memory.buffer, p, bytes.length + 1); u.set(bytes); u[bytes.length] = 0; if (x.trkw_song(p)) { postMessage({ error: 'the song could not be read' }); return; }
  for (const s of samples) { const q = x.trkw_sample(s.k, s.l.length, s.sr, s.grid); if (!q) { postMessage({ error: 'The samples need more memory than there is.' }); return; } new Float32Array(x.memory.buffer, q, s.l.length).set(s.l); new Float32Array(x.memory.buffer, q + 4 * s.l.length, s.l.length).set(s.r || s.l); x.trkw_cut(s.k); }
  x.trkw_play(1, 0, 0, 0, 1); const parts = []; let tail = -1, frames = 0;
  while (frames < sr * 1200) {
    const b = new Float32Array(x.memory.buffer, x.trkw_render(N), 2 * N).slice(), playing = x.trkw_status() && new Float32Array(x.memory.buffer, x.trkw_status(), 1)[0]; parts.push(b); frames += N;
    if (!playing && tail < 0) tail = frames + 4 * sr; if (tail >= 0 && frames >= tail) break; if (parts.length % 40 === 0) postMessage({ sec: frames / sr });
  }
  const out = new Uint8Array(44 + frames * 6), d = new DataView(out.buffer), s = (o, t) => [...t].forEach((c, i) => (out[o + i] = c.charCodeAt(0)));
  s(0, 'RIFF'); d.setUint32(4, 36 + frames * 6, true); s(8, 'WAVEfmt '); d.setUint32(16, 16, true); d.setUint16(20, 1, true); d.setUint16(22, 2, true); d.setUint32(24, sr, true); d.setUint32(28, sr * 6, true); d.setUint16(32, 6, true); d.setUint16(34, 24, true); s(36, 'data'); d.setUint32(40, frames * 6, true);
  let o = 44; for (const b of parts) for (const v of b) { const i = Math.round(v * 8388607); out[o++] = i & 255; out[o++] = (i >> 8) & 255; out[o++] = (i >> 16) & 255; }
  postMessage({ wav: out, sec: frames / sr }, [out.buffer]);
};
