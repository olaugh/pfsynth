// perf.js - for every demo page: a CPU meter and a Quality menu for weaker computers. The choice is kept, and shared by all the pages.
// Lighter and Lightest run the instruments at a lower sample rate: the same notes, tuning and level, without the very highest frequencies.
'use strict';
window.PFPerf = (() => {
  const KEY = 'pf-quality', RATE = { full: 0, lighter: 32000, lightest: 24000 }, NAMES = { full: 'Full', lighter: 'Lighter', lightest: 'Lightest' }; let q = 'full', native = 48000; try { q = localStorage.getItem(KEY) in RATE ? localStorage.getItem(KEY) : 'full'; } catch (e) { /* no storage */ }
  const rate = (full) => (q === 'full' ? full || 0 : RATE[q]);
  // an AudioContext at the chosen quality; full: the page's own rate, if it has one
  function context(o = {}) { const sampleRate = rate(o.sampleRate), C = window.AudioContext || window.webkitAudioContext, p = { ...o }; if (sampleRate) p.sampleRate = sampleRate; let c; try { c = new C(p); } catch (e) { c = new C(o); } if (q === 'full') native = c.sampleRate; return c; }
  // o: el (where), load() -> share of one processor core or null when silent, tired() -> true if the sound is breaking up, change(quality)
  function mount(o) {
    const m = document.createElement('span'), l = document.createElement('label'), s = document.createElement('select'); m.className = 'pf-cpu'; m.title = o.title || 'How much of one processor core the sound needs. Near 100% it starts to break up'; m.style.cssText = 'font-variant-numeric:tabular-nums;white-space:nowrap;display:inline-block;min-width:' + (o.meter === false ? 0 : '8ch');
    l.style.cssText = 'white-space:nowrap;display:inline-flex;align-items:center;gap:6px'; const about = 'For slower computers: ' + (o.about || 'Lighter and Lightest need about two thirds and half of the CPU, and lose only the very highest frequencies') + '. Exported files always have full quality'; l.title = about; l.append('Quality', s); for (const k in NAMES) s.append(new Option(NAMES[k], k)); s.value = q;
    s.onchange = () => { q = s.value; try { localStorage.setItem(KEY, q); } catch (e) { /* no storage */ } hot = 0; o.change(q); s.blur(); }; o.el.append(...(o.meter === false ? [] : [m]), l); let hot = 0;
    setInterval(() => { const v = o.load ? o.load() : null, on = v !== null && v !== undefined && v >= 0; hot = on && (v > (o.limit || .85) || (o.tired && o.tired())) ? hot + 1 : 0; const warn = hot > 2 && q !== 'lightest'; m.textContent = on ? 'CPU ' + Math.round(100 * v) + '%' : 'CPU –'; m.style.color = hot > 2 ? '#f0883e' : ''; s.style.outline = warn ? '2px solid #f0883e' : ''; l.title = warn ? 'This computer is having trouble keeping up. Choose a lighter quality' : about; }, 500);
  }
  return { mount, context, rate, get quality() { return q; }, get native() { return native; }, gain: (c) => Math.sqrt(q === 'full' ? 1 : native / c.sampleRate), slow: () => q !== 'full' };
})();
