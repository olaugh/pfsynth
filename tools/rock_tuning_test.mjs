// Independent instrument tunings and the six-string bass audio path.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import * as P from '../src/rock/web/perform.js';
const s = { bpm: 120, tuning: 'E', seed: 1, feel: { human: 0, tune: 0, swing: 0, lead: 0 }, mix: P.DEFAULT_MIX(), tunings: { g1: [64,59,55,50,45,38], g2: [64,59,55,50,45,40,33], bass: [48,43,38,33,28,23] }, order: [[0,1]], riffs: [{name:'test',bars:1,beats:4,sub:4,follow:false,g1:P.parsePart('0:6.0'),g2:P.parsePart('0:7.0'),bass:P.parsePart('0:1.0S 4:6.0S 8:6.3S'),drums:{}}] };
assert.deepEqual(['g1','g2','bass'].map(p => P.stringsOf(p,s)), [6,7,6]);
assert.equal(P.opensOf(s,'g1')[5], 38); assert.equal(P.opensOf(s,'g2')[6], 33);
const b = P.perform(s,{mode:'song',once:true,limit:20}).parts.bass[0].notes;
assert.deepEqual(b.map(n => Math.round(n[3])), [48,23,26]); assert(b.flat().every(Number.isFinite));
assert.equal(P.settings(s,'bass',0)[33],23);
const followed=P.followBass(P.parsePart('0:6.0'),s); assert.equal(P.opensOf(s,'bass')[Object.keys(followed[0].n)[0]-1]+Object.values(followed[0].n)[0],26);
assert.deepEqual(P.opensOf({tuning:'7 string'},'bass'), [43,38,33,28,23]);
const path=process.argv[2]; if (path) {
 const env=new Proxy({}, {get:()=>()=>0}); const x=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(path)),{env,wasi_snapshot_preview1:env}).exports; x._initialize(); x.rk_init(1,7); for(const [k,v] of Object.entries(P.settings(s,'bass',0))) x.rk_set(+k,v); x.rk_apply(); const data=b.flat(); new Float64Array(x.memory.buffer,x.rk_notes(data.length),data.length).set(data); x.rk_wah(0); x.rk_load(b.length,2.5);
 let energy=0; for(let i=0;i<25;i++){ const v=new Float32Array(x.memory.buffer,x.rk_dry(4800),4800); for(const n of v) {assert(Number.isFinite(n));energy+=n*n;} } assert(energy>1e-9,'six-string bass must produce audio'); console.log('Six-string WASM bass energy:',energy.toFixed(6));
}
console.log('Independent tunings and legacy presets passed.');
