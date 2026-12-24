// Check that every demo appears exactly once and opens using the shipped UI parser.
import fs from 'node:fs';
import assert from 'node:assert/strict';
const base = new URL('../docs/sqtracker/', import.meta.url);
const read = f => fs.readFileSync(new URL(f, base));
const stub = new Proxy({}, {get: () => () => 0});
const {instance} = await WebAssembly.instantiate(read('sqt.wasm'), {env:stub, wasi_snapshot_preview1:stub});
const x = instance.exports;
x._initialize(); x.sqtw_ui_init();
function list(d) { return d.songs.concat(...Object.values(d.dirs).map(list)); }
const songs = list(JSON.parse(read('songs/index.json')));
const files = fs.readdirSync(new URL('songs/', base),{recursive:true}).filter(f=>f.endsWith('.sqt'));
assert.deepEqual(songs.map(s=>s.file).sort(),files.sort());
for (const {file,title} of songs) {
  assert(title, file);
  const data = read('songs/'+file), p = x.sqtw_alloc(data.length+1);
  const u = new Uint8Array(x.memory.buffer,p,data.length+1);
  u.set(data); u[data.length]=0;
  assert.equal(x.sqtw_ui_load(p),0,file);
  x.sqtw_free(p);
}
console.log(songs.length,'demos opened');
