// Compare the same performance through the pedal and bypass, before bus limiting.
// node tools/rock_levels_test.mjs [path to rock.wasm]
import fs from 'node:fs';
import assert from 'node:assert/strict';
import * as P from '../src/rock/web/perform.js';
const module = new WebAssembly.Module(fs.readFileSync(process.argv[2] || 'docs/riffs/rock.wasm'));
const env = new Proxy({}, { get: () => () => 0 });
const block = 4800, frames = 30 * block;
function player(song, part) {
  const x = new WebAssembly.Instance(module, { env, wasi_snapshot_preview1: env }).exports;
  x._initialize();
  x.rk_init(part === 'bass' ? 1 : 0, 11 + 17 * P.PARTS.indexOf(part));
  for (const [id, value] of Object.entries(P.settings(song, part, 0))) x.rk_set(+id, value);
  x.rk_apply();
  return x;
}
function dryTake(song, part) {
  const take = P.perform(song, { mode: 'song', once: true, limit: 60 }).parts[part][0];
  const x = player(song, part), notes = take.notes.flat();
  const ptr = x.rk_notes(notes.length);
  new Float64Array(x.memory.buffer, ptr, notes.length).set(notes);
  if (take.curves.length) {
    const q = x.rk_curves(take.curves.length);
    new Float64Array(x.memory.buffer, q, take.curves.length).set(take.curves);
  }
  x.rk_wah(0);
  x.rk_load(take.notes.length, frames / 48000);
  const dry = new Float32Array(frames);
  for (let i = 0; i < frames; i += block) {
    const q = x.rk_dry(block);
    dry.set(new Float32Array(x.memory.buffer, q, block), i);
  }
  return dry;
}
function render(song, part, dry) {
  const x = player(song, part), out = new Float32Array(frames);
  for (let i = 0; i < frames; i += block) {
    new Float32Array(x.memory.buffer, x.rk_buf(), block).set(dry.subarray(i, i + block));
    x.rk_at(i);
    const q = x.rk_amp(block);
    out.set(new Float32Array(x.memory.buffer, q, block), i);
  }
  return out;
}
// K-weighted energy, fixed 48 kHz. No gate on these short clips.
function level(samples) {
  function filter(b0, b1, b2, a1, a2) {
    let z1 = 0, z2 = 0;
    return x => { const y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; };
  }
  const shelf = filter(1.53512486, -2.69169619, 1.19839281, -1.69065929, .73248077);
  const hp = filter(1, -2, 1, -1.99004745, .99007225);
  let sum = 0;
  for (const v of samples) sum += hp(shelf(v)) ** 2;
  return 10 * Math.log10(sum / samples.length);
}
for (const [name, part] of [['bent-compass','bass'], ['glass-harbor','g2']]) {
  const song = JSON.parse(fs.readFileSync('src/rock/songs/' + name + '.rock'));
  song.order = [[0, 1]];
  for (const r of song.riffs) for (const p of ['g1', 'g2', 'bass']) r[p] = P.parsePart(r[p]);
  const m = song.mix[part];
  m.pedals = {};
  const dry = dryTake(song, part), bypass = level(render(song, part, dry));
  assert(Number.isFinite(bypass));
  for (const drive of [0, .25, .5, .75, 1]) {
    m.pedals = { dist: [1, drive, .5, .5] };
    const delta = level(render(song, part, dry)) - bypass;
    console.log(name, 'Drive', drive, delta.toFixed(1), 'dB vs bypass');
    assert(Math.abs(delta) < 5, 'Distortion level jump');
  }
  m.pedals.dist[3] = 0;
  assert(render(song, part, dry).every(v => v === 0), 'Level zero must mute');
  if (part === 'bass') {
    m.pedals = {};
    m.grit = 0;
    const clean = render(song, part, dry);
    const half = render(song, part, dry.map(v => v / 2));
    assert(Number.isFinite(level(clean)) && half.every((v, i) => Math.abs(2 * v - clean[i]) < 1e-6), 'Grit zero must be linear');
  }
}
