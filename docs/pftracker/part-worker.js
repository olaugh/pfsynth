// Plays the sampler's written parts off the page: the rock editor's engine and the quartet tracker's, fetched when first needed.
import './vox.js?v=1798065083';
import './parts.js?v=1798065083';
let rock, sqt, perf, irs; const R = '../riffs/', Q = '../sqtracker/', wasm = async (u) => { const r = await fetch(u); if (!r.ok) throw Error('Could not load ' + u); return WebAssembly.compile(await r.arrayBuffer()); };
const io = { rock: () => (rock ||= wasm(R + 'rock.wasm?v=1798065083')), sqt: () => (sqt ||= wasm(Q + 'sqt.wasm?v=1798065083')), perform: () => (perf ||= import(R + 'perform.js?v=1798065083')),
  bodies: () => (irs ||= Promise.all(['violin', 'viola', 'cello', 'doublebass'].map(async (n, i) => { const d = new DataView(await (await fetch(Q + `bodies/${n}.wav`)).arrayBuffer()); let p = 12; while (d.getUint32(p) !== 0x64617461) p += 8 + d.getUint32(p + 4, true); const x = new Float32Array(d.getUint32(p + 4, true) / 4); for (let k = 0; k < x.length; k++) x[k] = d.getFloat32(p + 8 + 4 * k, true); return [i, x]; }))) };
let chain = Promise.resolve(); onmessage = ({ data: m }) => { chain = chain.then(async () => { try { const o = await PFParts.render(m.part, io); postMessage({ k: m.k, key: m.key, ...o }, o.r ? [o.l.buffer, o.r.buffer] : [o.l.buffer]); } catch (e) { postMessage({ k: m.k, key: m.key, error: String(e.message || e) }); } }); };
