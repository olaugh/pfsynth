// Stretch a local loop off the audio thread. Grains play at their original
// rate. Match the overlap on both channels with one shared shift (WSOLA).
export function stretch({ l, r, sr }, beats, bpm) {
  const size = Math.round(sr * beats * 60 / bpm);
  if (size === l.length) return { l, r, sr, beats };
  const left = new Float32Array(size), right = r && new Float32Array(size);
  const hop = Math.round(sr * .020), overlap = Math.floor(hop / 2);
  const N = l.length, radius = Math.floor(sr * .006);
  for (let out = 0; out < size; out += hop) {
    const ideal = Math.round(out * N / size);
    let best = ideal, score = -Infinity;
    if (out && out + overlap <= size) {
      const test = start => {
        let xy = 0, norm = 1e-10;
        for (let i = 0; i < overlap; i += 6) {
          const j = (N + start + i) % N, a = l[j], b = left[out + i];
          xy += a * b; norm += a*a + b*b;
          if (r) {
            const c = r[j], d = right[out + i];
            xy += c * d; norm += c*c + d*d;
          }
        }
        const v = 2 * xy / norm - .03 * Math.abs(start - ideal) / radius;
        if (v > score) { score = v; best = start; }
      };
      for (let i = -radius; i <= radius; i += 6) test(ideal + i);
      const coarse = best;
      for (let i = -5; i <= 5; i++) test(coarse + i);
    }
    for (let i = 0; i < hop + overlap && out + i < size; i++) {
      const f = out && i < overlap ? .5 - .5 * Math.cos(Math.PI * i / overlap) : 1;
      const j = (N + best + i) % N, k = out + i;
      left[k] += f * (l[j] - left[k]);
      if (r) right[k] += f * (r[j] - right[k]);
    }
  }
  return { l: left, r: right, sr, beats };
}
if (typeof WorkerGlobalScope !== 'undefined' && self instanceof WorkerGlobalScope) {
  self.onmessage = ({ data: { audio, beats, bpm } }) => {
    const b = stretch(audio, beats, bpm);
    self.postMessage(b, b.r ? [b.l.buffer, b.r.buffer] : [b.l.buffer]);
  };
}
