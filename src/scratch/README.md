# PFScratch

A scratching studio in the browser, on PFTracker's turntable (`src/core/pf_turntable`).

```
sh src/trk/web/build.sh docs/pftracker && sh src/scratch/web/build.sh docs/scratch      # needs wasi-sdk (WASI_SDK=...)
```

The drawing is the scratch: time runs across, and the line is the place on the record under the needle. Rising is a push, falling a pull; it is
thick where the fader lets sound through. Pick a scratch and click or drag to write it, draw freehand, or choose a phrase. Drag the record with the
mouse or scroll on it with two fingers. Draw a fader curve in the gold lane under the pattern. The top is full volume
and the bottom cuts the record and echo. The beat keeps playing. Clear cuts opens the entire lane.
**R** starts recording the platter at the current beat or starts the transport. Press R again to finish.
Recording preserves the drawn levels. Undo restores a take or a curve edit in one step.

Load sound accepts local audio up to 30 seconds. Load loop accepts up to 60 seconds, with the first downbeat at the start of the file.
Check the guessed Loop bars in 4/4. A worker stretches the backing at the selected tempo, independently of the record's pitch.
JSON files and browser autosaves retain the pattern and filenames. Reload the audio files after reopening.
**Export WAV** mixes four pattern repeats. Run `node tools/scratch_test.mjs` after a build to check the audio processor.

A pattern is two rows of 192 values a beat: record position in seconds from the start of the sound (-1e9 = the hand has let go) and fader level
from 0 to 1. `web/scratch-engine.js` turns them into sound for both the worklet and the export. Beats and played sounds come from PFTracker's
`part-worker.js`, expected beside this page in `../pftracker/`; voices from `web/vox.js`.

Hand speeds, reach, turning points and fader timing follow measurements of DJs: Hansen, *The acoustics and performance of DJ scratching* (KTH 2010),
Hansen & Bresin 2003, Hansen, Fabiani & Bresin 2011.
