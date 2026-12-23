# Using pfsynth as a library

pfsynth is plain C99 without dependencies: compile the files into your program. The library never allocates memory, opens a file or starts a thread.
[API.md](API.md) is the reference; [PARAMETERS.md](PARAMETERS.md) lists every parameter.

## 1. Hear something

```
git clone https://github.com/olaugh/pfsynth && cd pfsynth
make example
./build/render_notes piano piano.wav
./build/render_notes guitar guitar.wav docs/guitar/bodies/g05.wav
./build/render_notes violin violin.wav src/sqt/bodies/violin.wav
```

[examples/render_notes.c](examples/render_notes.c) is the whole program, with comments. Start from a copy of it.

## 2. Add it to your program

Compile these files, and add `src/host` to the include path:

```
src/host/pf_instrument.c  src/host/pf_piano_instrument.c  src/host/pfplayer.c
src/host/pf_guitar.c      src/host/pf_violin.c
src/core/pf_partial.c     src/core/pf_attack.c            src/core/pf_resonance.c
src/core/pf_pluck.c       src/core/pf_amp.c               src/core/pf_fiddle.c
```

Keep the `experiments/` folder beside `src/`: the piano's fitted numbers are headers in it. To read MIDI files as well, add `src/host/midi.c` and
`src/host/pf_score_io.c`.

Every instrument works the same way:

| Step | Call |
|---|---|
| choose | `pf_instrument_find("guitar")`: `piano`, `guitar`, `violin`, `viola`, `cello`, `doublebass` |
| memory | `calloc(1, in->size())`, yours to keep and free |
| start | `in->init(self, sample_rate)` |
| settings | `in->set(self, pf_param_find(in, "Let strings ring"), 1)`; `param_count` and `param_info` list them all |
| notes | fill a `pf_score`, then `in->load(self, &score)`. The score must stay in memory while it plays |
| sound | `in->render(self, left, right, frames)` until `in->time(self)` passes the end |
| jump | `in->seek(self, seconds)` |

## 3. Things to know

- **Bodies.** Acoustic guitars and bowed strings come out as the strings pull on the bridge: thin and bright. Convolve the output with a body response
  from `docs/guitar/bodies`, `docs/sounds/bodies` or `src/sqt/bodies`. The piano needs none. Check the licence of each in the `CREDITS.md` beside it, or in
  the README for the guitar bodies.
- **Sample rate.** 24 to 48 kHz. The low strings of the cello and double bass go out of tune above that.
- **Level.** The strings have no fixed output level. Scale the result, or follow the example and bring the peak to 0.9.
- **Classical guitar.** The guitar page adds a set of parameters that are off by default: the `NYLON` line in `docs/guitar/guitar.js`. Set the same ones to
  get its sound.
- **Electric guitar and bass** are the instrument `guitar` with other settings: "Treble strings" 3, "Pickup" and "Amp" for an electric guitar,
  "Instrument" 1 for a bass. `docs/sounds/examples.js` holds ready-made sets.
- **Live playing.** `load` takes a whole score. `render` doesn't allocate or lock, so it can run on an audio thread; call `load`, `seek` and `set` from that
  same thread. `docs/guitar/guitar-worklet.js` shows it.
- **The stereo grand** is the piano page's default. Through `pf_instrument_piano` you get the earlier mono piano. For the grand use `pfplayer.h`: compile with
  `-DPF_GRAND -DPF_GRAND_ONE`, add `src/core/pf_grand.c`, set the option `voice = 2`, and give the player a buffer in `side`. `pfw_render_stereo` in
  `src/host/pfwasm.c` is the example.

## 4. Python

Build a shared library and call it with ctypes:

```
cc -O2 -std=c99 -shared -fPIC src/host/pfi.c src/host/pf_instrument.c src/host/pf_piano_instrument.c src/host/pf_guitar.c \
  src/host/pf_violin.c src/host/pf_score_io.c src/host/midi.c src/host/pfplayer.c src/core/pf_partial.c src/core/pf_attack.c \
  src/core/pf_resonance.c src/core/pf_pluck.c src/core/pf_amp.c src/core/pf_fiddle.c -o build/libpfi.so -lm
```

`tools/test_instrument_api.py` has the `Note` and `Score` structures to copy.

## 5. The browser

`docs/pfi.wasm` holds all the instruments, ready to use; `tools/build_wasm.sh` rebuilds it. `docs/sounds/worker.js` is a short example that renders notes
into a buffer, and `docs/guitar/guitar-worklet.js` plays live. The exported functions are listed in [API.md](API.md#bindings).

## Licence

The code is MIT. The scores, performances and body responses in `docs/` have their own terms, listed in the README and the `CREDITS.md` files; some don't
allow commercial use.
