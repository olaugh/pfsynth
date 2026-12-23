// node tools/scratch_test.mjs — drive the actual processor with 128-frame quanta.
import fs from 'node:fs';
import assert from 'node:assert/strict';
import { TPB, FREE } from '../src/scratch/web/scratch-engine.js';
import { stretch } from '../src/scratch/web/scratch-loop.js';
import '../src/trk/web/vox.js';
const bytes = fs.readFileSync('docs/scratch/scratch.wasm'), sr = 48000;
let Processor;
const messages = [];
globalThis.sampleRate = sr;
globalThis.AudioWorkletProcessor = class { port = { postMessage: m => messages.push(structuredClone(m)) }; };
globalThis.registerProcessor = (_, ctor) => { Processor = ctor; };
await import('../src/scratch/web/scratch-worklet.js');
const d = new Processor();
const send = (t, args) => d.on({t, ...args});
const block = () => {
  const out = [new Float32Array(128), new Float32Array(128)];
  d.process([], [out]); return out[0];
};
const db = x => 10 * Math.log10(x.reduce((a,v) => a + v*v, 0) / x.length);
const run = n => { let o; for (let i=0;i<n;i++) o=block(); return db(o); };
const song = { bpm:120, beats:4, knobs:[], pos:new Float32Array(4*TPB).fill(FREE),
  gate:new Float32Array(4*TPB).fill(1), deck:1, beat:1, human:0, echo:.6 };
await send('init', {bytes});
song.gate.fill(0, 160, 210);
song.gate.fill(.5, 210, 288);
await send('song', {s:structuredClone(song)});
await send('sound', { l: PFVox.render('Ahh',50,1,sr), sr });
await send('play');
const on = run(150), t = d.e.clock;
await send('record', {on:true});
assert.equal(t,d.e.clock);
const cut = run(20);
assert(on > -45 && cut < -90);
const half = run(50);
assert(half > -50);
assert.equal(d.e.s.gate[220],.5);
await send('grab',{on:true});
await send('move',{d:-.2});
run(40);
await send('grab',{on:false});
await send('record',{on:false});
const take = messages.filter(m=>m.t==='rec').at(-1);
assert(take.pos.some(v => v !== FREE));
assert.deepEqual(d.e.s.gate,song.gate);
console.log('Ahh RMS dBFS (open, cut, half)',[on,cut,half].map(x=>x.toFixed(1)));
await send('play');
assert(run(170) < -90);
await send("play");
const ramp = Float32Array.from({length:8000},(_,i)=>i/16000);
await send('beat',{ b:{l:ramp,beats:8} });
await send('song',{s:{...song,deck:0}});
for(const bpm of [120,75,167]) {
  await send('song',{s:{...song,bpm,deck:0}});
  for(let i=0;i<1200;i++) {
    const expected = d.e.clock % 8 / 16;
    const y=block()[0];
    if(expected<.4999) assert(Math.abs(y-expected)<1e-6);
  }
}
const l = Float32Array.from({length:sr*2},(_,i)=>Math.sin(i*2*Math.PI*440/sr));
for(const bpm of [92,145]){
  const a=stretch({l,r:l.map(v=>-v),sr},4,bpm);
  assert.equal(a.l.length,Math.round(sr*240/bpm));
  assert(a.l.every((x,i)=>x===-a.r[i]));
  const freq=a.l.reduce((c,x,i)=>c+(x>0&&a.l[i-1]<=0),0)*sr/a.l.length;
  assert(Math.abs(freq-440)<2);
  console.log(bpm,'BPM, stretched tone',freq.toFixed(2),'Hz');
}
console.log('Drawn cuts, platter recording, playback, beat phase and stereo stretch passed.');
