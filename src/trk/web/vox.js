// vox.js - words and noises to scratch, made from nothing: a pulse train and breath through moving formants (Klatt's cascade, much reduced), and a few
// stock sounds. PFVox.render(word, midi, seconds, sampleRate, seed) -> Float32Array. Used by the sampler's Voice part and the scratching studio.
'use strict';
globalThis.PFVox = (() => {
  // a word: [seconds, F1, F2, F3, voice, breath, hiss, hiss from Hz, hiss to Hz, pitch in semitones]; sounds glide from one line to the next; time is relative
  const A = [730, 1100, 2450], WORDS = {
    Ahh: [[.02, ...A, .0, .5, 0, 0, 0, 1], [.06, ...A, 1, .75, 0, 0, 0, 1.5], [.5, 760, 1150, 2500, 1, .7, 0, 0, 0, 0], [.3, 700, 1080, 2450, .55, .7, 0, 0, 0, -2], [.08, 680, 1050, 2400, 0, .15, 0, 0, 0, -3]],
    Fresh: [[.085, 350, 1100, 2200, 0, .1, .3, 1800, 8500, 0], [.02, 320, 1050, 1500, .7, .2, .08, 1800, 8500, 0], [.055, 340, 1150, 1600, 1, .15, 0, 2000, 7000, 1], [.05, 560, 1700, 2350, 1.1, .2, 0, 2000, 7000, 2], [.11, 580, 1820, 2500, 1, .2, .02, 2000, 7000, 1], [.03, 450, 1850, 2550, .3, .2, .6, 1900, 6800, -1], [.2, 350, 1850, 2600, 0, .05, 1, 1900, 6800, -2], [.06, 350, 1850, 2600, 0, 0, .0, 1900, 6800, -2]],
    Yeah: [[.04, 280, 2250, 3000, .7, .2, 0, 0, 0, 0], [.08, 420, 2050, 2700, 1, .2, 0, 0, 0, 2], [.16, 660, 1700, 2450, 1.1, .25, 0, 0, 0, 2], [.24, 740, 1300, 2450, 1, .35, 0, 0, 0, -1], [.1, 680, 1200, 2400, .1, .4, 0, 0, 0, -4]],
    Hey: [[.07, 520, 1800, 2500, 0, .9, 0, 0, 0, 2], [.05, 540, 1850, 2520, 1, .5, 0, 0, 0, 4], [.16, 480, 2050, 2650, 1.1, .2, 0, 0, 0, 3], [.2, 330, 2300, 3000, .8, .2, 0, 0, 0, -1], [.07, 300, 2300, 3000, 0, .1, 0, 0, 0, -4]],
    Go: [[.012, 250, 1500, 2300, 0, .2, .9, 1100, 3200, 0], [.02, 300, 1300, 2300, .5, .3, .1, 1100, 3200, 1], [.12, 500, 950, 2350, 1.1, .15, 0, 0, 0, 2], [.24, 400, 780, 2300, 1, .15, 0, 0, 0, -1], [.09, 340, 700, 2250, 0, .1, 0, 0, 0, -4]],
    What: [[.05, 300, 650, 2150, .7, .4, 0, 0, 0, 0], [.07, 600, 1000, 2300, 1.1, .2, 0, 0, 0, 3], [.11, 660, 1250, 2450, 1, .2, 0, 0, 0, 1], [.02, 500, 1650, 2600, .05, .1, 0, 3000, 7500, 0], [.05, 500, 1700, 2600, 0, 0, 0, 3000, 7500, 0], [.012, 500, 1700, 2600, 0, 0, .9, 3000, 7500, 0], [.05, 500, 1700, 2600, 0, .05, .12, 3000, 7500, 0]] };
  const SOUNDS = ['Ahh', 'Fresh', 'Yeah', 'Hey', 'Go', 'What', 'Horn stab', 'Siren', 'Noise hit'], TAU = 2 * Math.PI;
  const res = (f, bw, sr) => { const r = Math.exp(-Math.PI * bw / sr), a = 2 * r * Math.cos(TAU * f / sr), b = -r * r; return [1 - a - b, a, b]; };
  function speak(W, midi, sec, sr, rnd) {
    const total = W.reduce((s, w) => s + w[0], 0), n = Math.round(sec * sr), y = new Float32Array(n), k = Math.min(1.5, sec / total), f0 = 440 * 2 ** ((midi - 69) / 12), st = Array.from({ length: 6 }, () => [0, 0]), hz = [0, 0, 0, 0]; let ph = 0, prev = 0, lpv = 0, jit = 0, shim = 1, seg = 0, t0 = 0, co = null, dc = 0, dp = 0;
    for (let i = 0; i < n; i++) {
      const t = i / sr / k; while (seg < W.length - 1 && t > t0 + W[seg][0]) t0 += W[seg++][0]; const a = W[seg], b = W[Math.min(seg + 1, W.length - 1)], u0 = Math.min(1, (t - t0) / a[0]), g = u0 < .35 ? 0 : (u0 - .35) / .65, u = g * g * (3 - 2 * g), at = (j) => a[j] + (b[j] - a[j]) * u, end = t > t0 + a[0] ? 0 : 1;
      if (i % 32 === 0) co = [res(at(1), 75 + 20 * at(5), sr), res(at(2), 95 + 25 * at(5), sr), res(at(3), 150, sr), res(3500, 220, sr), res(4600, 300, sr)];
      ph += f0 * 2 ** ((at(9) + jit) / 12) / sr; if (ph >= 1) { ph -= 1; jit = .16 * rnd(); shim = 1 + .07 * rnd(); }
      const op = .56, gl = ph < op ? (ph / op) ** 2 * (3 - 2 * ph / op) * (ph < op * .72 ? 1 : 1 - ((ph / op - .72) / .28) ** 2) : 0, dg = (gl - prev) * sr / f0 / 14; prev = gl; lpv += .75 * (dg * shim - lpv); const w = rnd(), breath = w * .11 * (ph < op ? 1.25 : .7); let x = (lpv * at(4) * .55 + breath * at(5)) * end;
      for (let j = 0; j < 5 && j < co.length; j++) { if ([3500, 4600][j - 3] > .45 * sr) break; const [c, p, q] = co[j], z = st[j], v = c * x + p * z[0] + q * z[1]; z[1] = z[0]; z[0] = v; x = v; }
      const h = at(6) * end; let s = 0; if (h > .001 || Math.abs(hz[1]) > 1e-6) { const lo = Math.max(100, at(7) || 2000), hi = Math.min(.45 * sr, at(8) || 7000), c1 = 1 - Math.exp(-TAU * hi / sr), c2 = 1 - Math.exp(-TAU * lo / sr); hz[0] += (w - hz[0]) * c1; hz[1] += (hz[0] - hz[1]) * c2; const m = hz[0] - hz[1]; hz[2] += (m - hz[2]) * c2; s = (m - hz[2]) * h * .5; }
      const v = x + s; dc = .995 * (dc + v - dp); dp = v; y[i] = dc;
    } return y;
  }
  function stock(name, midi, sec, sr, rnd) {
    const n = Math.round(sec * sr), y = new Float32Array(n), f = 440 * 2 ** ((midi - 69) / 12); if (name === 'Noise hit') { let a = 0, b = 0; for (let i = 0; i < n; i++) { const t = i / sr; a += (rnd() - a) * .7; b += (a - b) * .05; y[i] = (a - b) * Math.exp(-t / .16) * Math.min(1, t * 900); } return y; }
    if (name === 'Siren') { let p = 0, z = 0; for (let i = 0; i < n; i++) { const t = i / sr; p += f * 2 ** (1.1 * Math.sin(TAU * 1.7 * t)) / sr; p -= Math.floor(p); z += ((p < .5 ? 1 : -1) - z) * .4; y[i] = z * Math.min(1, t * 400) * Math.min(1, (sec - t) * 60); } return y; }
    const C = [0, 3.01, 7, 9.98, 12.02, -12], ph = C.map(() => .5 + .5 * rnd()), z = [0, 0, 0]; for (let i = 0; i < n; i++) { const t = i / sr; let x = 0; C.forEach((c, j) => { ph[j] += f * 2 ** ((c + .12 * Math.exp(-t / .02) * (j % 2 ? 9 : -9)) / 12) / sr; ph[j] -= Math.floor(ph[j]); x += 2 * ph[j] - 1; }); const fc = 500 + 5200 * Math.min(1, t / .018) * Math.exp(-t / .13), c = 1 - Math.exp(-TAU * fc / sr); z[0] += (x - z[0]) * c; z[1] += (z[0] - z[1]) * c; y[i] = Math.tanh(.45 * z[1]) * Math.min(1, t * 250) * Math.exp(-t / .5) * Math.min(1, (sec - t) * 40); } return y;
  }
  function render(name, midi, sec, sr, seed = 1) { let a = seed * 2654435761 >>> 0; const rnd = () => { a = (Math.imul(a, 1664525) + 1013904223) >>> 0; return a / 2147483648 - 1; }; for (let i = 0; i < 8; i++) rnd(); const y = WORDS[name] ? speak(WORDS[name], midi, sec, sr, rnd) : stock(name, midi, sec, sr, rnd); let k = 0; for (const v of y) k = Math.max(k, Math.abs(v)); if (k > 0) for (let i = 0; i < y.length; i++) y[i] *= .89 / k; return y; }
  return { SOUNDS, render };
})();
