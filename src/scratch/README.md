# PFScratch

A scratching studio in the browser, on PFTracker's turntable (`src/core/pf_turntable`).

```
sh src/trk/web/build.sh docs/pftracker && sh src/scratch/web/build.sh docs/scratch      # needs wasi-sdk (WASI_SDK=...)
```

The drawing is the scratch: time runs across, and the line is the place on the record under the needle. Rising is a push, falling a pull; it is
thick where the fader lets sound through. Pick a scratch and click or drag to write it, draw freehand, or choose a phrase. Drag the record with the
mouse or scroll on it with two fingers; hold `Z X C V` to cut the sound. **Record** plays the loop and writes down your hands: the part you touch,
and a beat after it, replaces what was written. Files are JSON; **Export WAV** plays the pattern four times.

A pattern is two rows of 192 values a beat: record position in seconds from the start of the sound (-1e9 = the hand has let go) and fader open or
shut. `web/scratch-engine.js` turns them into sound for both the worklet and the export. Beats and played sounds come from PFTracker's
`part-worker.js`, expected beside this page in `../pftracker/`; voices from `web/vox.js`.

Hand speeds, reach, turning points and fader timing follow measurements of DJs: Hansen, *The acoustics and performance of DJ scratching* (KTH 2010),
Hansen & Bresin 2003, Hansen, Fabiani & Bresin 2011.
