# SQTracker

A tracker for string quartets, in the spirit of ProTracker and FastTracker 2. The screen is 640 × 480. Each player has
one channel, and a channel is polyphonic: up to three note columns, for double and triple stops. Bowing, dynamics and
articulation are written with musical symbols and named commands, not hex. Every voice is the pfsynth bowed-string
model (`pf_violin`'s instrument family): all four strings of each instrument are simulated, so a string the bow leaves
keeps ringing.

```
make sqtracker && ./build/sqtracker [song.sqt]       # native (SDL3 from homebrew); no song: the built-in demo
make sqt-render && ./build/sqtracker-render song.sqt out.wav    # high-quality render from the command line
make sqt-web && python3 -m http.server -b 127.0.0.1 -d build/sqt-web 8777    # the browser version (local)
```

Songs: the built-in demo, *Rosin* (an original piece written to show the techniques); `songs/bach-prelude-bwv1007.sqt` (the cello alone, the Prelude's
first bars); and `songs/quartets/`: 196 movements and six arrangements from the OpenScore String Quartets corpus (CC0;
`tools/sqt_import.py` converts any other MusicXML quartet).
The browser’s **Demo songs** menu groups all 204 scores by composer and collection.
Open (the button, Ctrl+O or `/open`) shows them as a list by folder and title; the web page adds the autosave and your computer.

## The screen

- **Song panel:** play song or pattern, stop, edit mode; New, Open, Save, Render; position, pattern, song length,
  rows, tempo, lines per beat, octave, edit step, room.
- **Order list:** the patterns in playing order, with Ins / Del and Follow.
- **Players:** each player's clef, name and instrument (click to change it), a scope, and its four strings. A
  sounding note shows where it is stopped, from nut to bridge, and the string vibrates with its level. Below that: a
  level meter, volume, pan, and Mute / Solo / Body.
- **Pattern editor:** each player's cell has three note columns, the bow, the dynamic, two articulation marks, and a
  command with its parameter.
- **F1:** the help screen. **F2**, or a click on a player's name: that player's settings, including every
  parameter of the instrument model, saved in the song.

## Writing

A note sounds until the next note or **off** in its column. The model then lifts the bow from that string, which rings
on (an open string for seconds). Notes on the same row of one player are a chord: two strings are a double stop, three
are rolled two at a time as a player does, or played flat if the instrument's *Triple stops* option is on.

| Column | Keys | Shows |
|---|---|---|
| notes | the keyboard is a piano: `Z S X D C V G B H N J M , L . ;` and `Q 2 W 3 E R 5 T 6 Y 7 U I 9 O 0 P` an octave up (the piano strip below the pattern shows them, and can be clicked); `A`, `1` or `` ` `` = off. Shift+# / B / X / D / N respells as sharp, flat, double sharp, double flat or natural | a wide letter, accidental and octave: `Ｅ♭♭4`; off: a red double line |
| string | Alt+1 to Alt+4 put the note (or the selection) on string I-IV, Alt+0 frees it; `/string II` | a Roman numeral under the octave (a pattern with strings set gets taller rows to fit them) |
| bow | `D`/`N` down, `U`/`V` up, `S`/`~`/`-` slurred (same bow); unmarked notes alternate | ⊓ V ⌒ |
| dynamic | type it: `p pp ppp mp mf f ff fff sfz sf rfz fp sfp`, `<` crescendo, `>` diminuendo | bold italic *mf*, hairpins |
| marks | `>` accent, `^` marcato, `_`/`-` tenuto, `.`/`*` staccato, `'`/`v` wedge (martelé); tenuto + staccato = portato | > ^ – • ▾ |
| command | type its first letters; the parameter after it | `pizz`, `tr 002`, `sul IV` |

Dynamics hold until the next mark. A hairpin moves the level to the next level mark, or 16 velocity steps by the end
of its pattern, and swells the held notes through. `sfz`, `sf` and `rfz` are accents that settle back; `fp` and `sfp`
attack loud and drop to piano.

**Commands.** *Mode* commands last until changed (as `pizz.` … `arco` do on paper). *Row* commands apply to that row's
notes. *Song* commands apply to everyone.

| | | |
|---|---|---|
| mode | `arco` `pizz` | bowed / plucked (pizz param: pluck point, % of the string from the bridge) |
| mode | `det` `spic` `ric` `trem` `mart` `legn` `ltra` | détaché, spiccato, ricochet, tremolo (param: strokes per second), martelé, col legno battuto / tratto |
| mode | `pont` `tast` `ord` | sul ponticello, sul tasto, ordinario (also ends `sul`) |
| mode | `sord` `senz` | con / senza sordino |
| mode | `vib` `nvib` `mvib` | vibrato depth (% of normal), senza vibrato, molto vibrato |
| mode | `sul` | play on string I–IV (1 = the highest) |
| row | `bart` `lhpz` `chop` | Bartók snap pizzicato, left-hand pizzicato, the fiddler's chop |
| row | `tr` | trill (param: the interval in semitones, 0 = a whole tone) |
| row | `harm` `ahar` | natural harmonic (write the sounding pitch), artificial harmonic (param: the touched interval) |
| row | `app` `acc` | grace notes on the row's top note, param 50 + the interval in semitones (51 = a step above): `app` an appoggiatura, on the beat, taking about half the note; `acc` an acciaccatura, a quick note just before the beat. Several in a row play in order (a turn is `app 52, app 50, app 48`) |
| mode | `bal` | this part plays under or over the written dynamic until changed: param 50 + the change in velocity (46 = a little under: accompaniment; 50 = as written). Swells and the written level are unaffected |
| row | `fst` | a quick note on the beat before the row's top note, for turns and mordents: param 50 + semitones above it; several play in order |
| row | `rol` | a fourth note for a chord of three: param 50 + its distance from the row's top note (38 = an octave below) |
| row | `glis` `port` | glissando to the column's next note; portamento into it (param: ms) |
| ensemble | `bpm` `rit` `fer` | tempo; ritardando / accelerando to that bpm, up to the next `bpm` in the pattern (an a tempo), else the pattern's end; fermata (extra beats) |
| ensemble | `lvl` | everyone louder or softer than written until changed: 50 = as written, 55 = about 1 dB louder |
| ensemble | `beat` | this row is beat 1, 2.5 and so on: counting only, no added time |
| ensemble | `sub` | subdivision: the next N rows take the time of M usual rows (`3:2` triplets, `5:4` a quintuplet, `8:4` a beat of 32nds); drawn in proportion |
| ensemble | `key` `meter` | key signature (`2#`, `3b`: how notes are written, not how they sound) and time signature (`3/4`, `6/8`: bars and counting) from this row |
| ensemble | `rub` | rubato, 0-100 % from this row (`/rub 40`): the tempo shaped as 600 recordings shape it - an arch inside the bar, slowing into thin texture, a ritardando into and out of a fermata and before a repeat or jump, and a long one into the end of the song. its effect is modest (it explains a few percent of real tempo variation), so use it as a baseline and add `bpm` marks by hand for the big moments |

**More than one command at a row.** A part can have several commands at the same row (`pizz` and `sord`, say): its slot shows the
first, and a small corner mark says there are more. The ensemble's commands (`bpm` `rit` `fer` `key` `meter` `sub`) belong to the
whole quartet, not to a player, so any number of them can share a row: tempo, key and meter can all change on the same row.
They're shown above their row, the way a score writes them (`♩=96`, `key D 2♯`, `3/4`, `rit.→80`, the fermata), except `sub`,
whose ratio replaces the row number where it starts. **Ctrl+Enter** (or `/row`, or a click on the marks or the corner) opens the
row's commands, all of them: the ensemble's and each part's. Arrows select; Enter edits a command or adds one on a `+ add` line
(type `meter 3/4`, `bpm 96`, `sord`); Del removes; Left/Right change the value. Typing an ensemble command's name in a part's
command slot opens it too, with the name already typed. Slash commands do the same: `/tempo 96`, `/rit 80`, `/fer 2`,
`/sub 3:2`, `/key D` (on a pattern's first row: the pattern's own key; below it, a key change), `/meter 6/8` (likewise), `/add sord`.

Each pattern states its key and time signature in its header, so a pattern reads the same however the order list reaches it
(repeats, da capo); the ensemble's `key` and `meter` change them within the pattern.

**Dynamic range.** The bow on its own plays p to f only ~4 dB apart (bow speed goes as velocity^0.6); recordings of quartets run
about 10 dB (74 recordings of 10 movements: 0.2 dB a velocity unit against the written dynamics).
The engine switches the instruments' *dynamic law* on for every player (a player holds the loudness the dynamic asks for, `pf_violin`,
exponent 2: p to f ~10 dB), and a song's `dynrange` (header line, `/dynrange`; dB each velocity unit adds, 0 = off, the default) can widen
that further through the compiler's expression control; with it set the players follow velocity x expression one to one.

**Grid.** Each pattern has its lines per beat (the song's by default) and its time signature (`/meter 6/8`). Each row shows its number and,
beside it, its count (Ctrl+L, `/count` or a click on the row column's header hides or shows it): `1 e & a` in sixteenths,
`1 & a` in triplets and in compound time (`1 & a 2 & a`); a subdivision's rows are amber, its ratio shown in the key line. While playing, the piano strip spans the quartet's range and lights each player's notes in their colour (a unison in
stripes). Slash commands (`/`) do everything else: `/respell`, `/string`, `/key`, `/modulate`, `/transpose`, `/meter`, `/lpb`,
`/instrument`, `/reset` (a player's settings back to factory) ... with completion as you type.

**Keys.**
- **Play:** Space plays the song from this pattern, or stops; Shift+Space plays from the cursor row; Enter loops the
  pattern. F5 to F8: song from the start, from the cursor, pattern, stop.
- **Edit:** Esc switches edit mode (when it's off, the keys only audition). Arrows, Tab, PgUp/PgDn, Home/End move
  the cursor. `[` `]` change the octave, `{` `}` the edit step.
- **Rows and blocks:** Delete clears and steps, Backspace clears. Shift+Enter inserts a row, Shift+Backspace deletes
  one. Shift+arrows select; Ctrl+C / X / V copy, cut, paste. Ctrl+↑/↓ transposes (with Shift, an octave). Ctrl+Z
  undoes. Ctrl+←/→ changes the order position; Ctrl+[ ] the pattern it plays.
- **Files:** Ctrl+S saves, Ctrl+Shift+S saves as, Ctrl+O opens, Ctrl+N twice starts a new song, Ctrl+R renders (not in a browser, where it reloads the page: use the Render button). Cmd
  works for Ctrl on a Mac.
- **In a browser:** Ctrl+N and Ctrl+T belong to the browser, so use the New button and click the title. Save and
  Render download files. Songs autosave in the browser.

## The sound

| | Live | High-quality render |
|---|---|---|
| strings | `pf_violin` / viola / cello / double bass, 4× oversampled | the same |
| body | the fitted response, its first 4096 taps (over 99.9% of its energy) | the full response |
| room | `pf_reverb` (Freeverb-style) | a convolution hall: synthesized early reflections and a decorrelated tail decaying faster in the treble |
| level | a soft clip just under full scale | normalized to −1 dBFS, 24-bit |

The bodies are in `src/sqt/bodies`; their `CREDITS.md` says what each was fitted to.

**The ensemble player** (`ensemble_player` in `sqt_engine.c`):
the instruments' ensemble parameters are switched on for every player - a dynamic law (the loudness a dynamic asks for, 16-24 dB
pp to ff, as recorded quartets run, with the bow held where the tone is clean), bow noise, a brightness that follows the dynamic, an
attack that eases on in proportion to the note, intonation scatter and a slow tuning drift (a different random player in each
seat) - and the mix is made as a recording is: a spaced pair of microphones (each seat's arrival delay decorrelates the highs) and a
hall with air absorption above 9 kHz. A song's own `set` lines override all of it; the audition voice plays in tune.

The per-instrument level makeups (`MAKEUP_DB` in `sqt_engine.c`) put each instrument,
alone at mezzo forte through its body, halfway between equal RMS and equal perceived loudness. They are provisional
until balanced by ear. Each player also has its own volume.

**Real time**, measured on an M5 Max with the demo song (four players with bodies and room):

| | Share of one core |
|---|---|
| Native engine | 6.9% |
| WebAssembly engine (Node, SIMD) | 8.1% |
| Chrome's audio worklet, as the page measures it | ~17% |

An edit while playing (recompile and swap) costs 0.02 ms. The work behind those numbers:
- `pf_violin_swap()` brings in an edited score while playing, and the strings keep sounding.
- Control points are looked up from where the last lookup stopped, instead of scanning from the start every block.
- The plucked-string stiffness design is memoized; it cost 4.6 ms per edit for a cello with pizzicato.
- The decimator's taps are read contiguously.

All four are bit-exact: the approved fiddle's regression and a dense-controls test produce identical samples. The live
engine also skips players whose sound has died away and who have no note coming (and muted players), waking them just
before their next note. The WebAssembly build uses SIMD, checked to give identical samples. What remains is the
string physics itself (about 70% of the time).

## Files

`.sqt` is text (version 4): a header (title, tempo, key, players with their instrument and settings, `set` lines for instrument
parameters, the order), then each pattern (`pattern N rows key K lpb L meter 3/4 name`: its own key and meter, explicit) as a grid
like the editor's, in ASCII. A note is its letter, a two-character accidental and its octave (`C--4`, `C#-4`, `Ebb4`), then each
note's string (`.` or 1-4); empty fields are `.`; bow marks `D U ~`; marks `> ^ _` and `* v`; a part's first command padded with
dots. A row's other commands come on lines just before it:

```
032 + ensemble: sub 2:1, bpm 50, key 2#, meter 3/4
032 + player 1: sord
032 | C--5 .... .... ... . ... .. pizz000 | ...
```

Versions 1 to 3 still load (their tempo, key and subdivision commands, which sat in a player's slot, move to the ensemble); saving
round-trips exactly (comments are not kept).

| File | Role |
|---|---|
| `sqt_song.[ch]` | the song model, command table, file format |
| `sqt_compile.[ch]` | patterns → one `pf_score` per player, and the time of every row |
| `sqt_engine.[ch]` | live playback, bodies (partitioned FFT convolution), room, audition voice, offline render |
| `sqt_ui.[ch]`, `sqt_font.[ch]` | the screen and editor (platform-free); the 6×12 UI font: Spleen (BSD-2-Clause, `sqt_font_spleen.inc`); the pattern editor's 5×11 face: Scientifica, regular and italic (SIL OFL 1.1, `sqt_font_sci.inc`); hand-drawn note letters, accidentals and music symbols |
| `sqt_main.c` | the native host (SDL3) |
| `sqt_wasm.c`, `web/` | the browser host (page, AudioWorklet, render worker) |
| `sqt_cli.c` | the command-line renderer and benchmark |
| `sqt_shot.c` | screenshots without a window |
| `sqt_demo.c` | *Rosin* |

## Not yet

- Quadruple stops in the note columns (there are three per player; the importer writes a chord's fourth note as `rol`).
- Keeping comments in `.sqt` files (saving writes its own header comment; everything else round-trips exactly).
- Per-note velocity offsets.
- Undo for song settings (patterns only).
- MIDI or MusicXML import and export.
- Swing / groove templates.
- The level balance by ear.
- The cello's plucked decays are not fitted: the decay fit didn't improve it, so it keeps the violin's.
