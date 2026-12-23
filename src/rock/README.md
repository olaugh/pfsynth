# PFRock

A riff editor with a band in it: two guitars (double-tracked if you like), bass and drums, amps and a pedalboard, and if a song wants them a piano and a string section. Everything is
calculated in the browser; there are no samples.

    sh src/rock/web/build.sh            # needs wasi-sdk in build/wasi/wasi-sdk -> build/rock-web
    python3 -m http.server -b 127.0.0.1 -d build/rock-web 8779

## Quick start
1. Open a demo song and press **Play song**. Space plays the riff you are looking at, over and over.
2. **New**, choose a **Beat**, click the low string of Guitar 1 and type frets. "Typing adds: power chord" fills in the chord.
3. Marks go on the selected step: `p` palm mute, `s` slide, `h` hammer, `b` bend, `v` vibrato, `d` whammy dive, `r` let ring, `t` tap with the picking hand, `S` slap or pop (bass), `!` accent, `.` stop.
   Ringing notes stop when the harmony changes: at a bar that starts on a new lowest note, or at a `|`.
4. The bass follows guitar 1 until you untick it.
5. **Add riff to song**, set how many times each is played, **Export WAV**.

## Editing helpers

- Click the selected cell again (or Enter) for the fret picker; every fret shows its note and octave. Hover a fret in the tab for the same.
- **Capo**: one per guitar, for the whole song. Frets count from it (0 = the string at the capo), so the tab stays and the sound goes up. Saved as `capo: { g1: 2 }`, absent when there is none.
- **Chords…** (Shift C): shapes for the tuning and capo. Outside plain standard tuning each has two names: what sounds, and the standard-tuning shape.
- **Select** (Shift S) and **Transpose…** (Shift T): all the notes move or none, one Undo.
- **Staff** (Shift N): simplified notation. One voice; a note is written until the player's next step, which is when playback stops it; "let ring" gets an open tie.
- **Size** and **Width** (Auto / Fit / by hand). The selected step keeps its place on screen.

## Piano, strings, choir and the rest
Select a part under **Effects** and use **Remove from the song** to remove it from every riff. **Undo** restores the notes.
**Add part…** brings back an empty part. Keep at least one player. The optional `removed` list names absent core parts
(`g1`, `g2`, `bass`, `drums`). For example, Bent Compass has `"removed": ["g1", "g2"]`.

**Add part…** gives the song a piano, strings, timpani, a solo cello, a classical guitar, a choir, an organ, bells or percussion, under the bass. They stand on the same steps as the tab and go through the same performance (tempo changes, drift, "drums lead"), so they stay with the band.
- **Notes**: `a`-`g` (nearest to the line's last note, following the key signature), `1`-`8` octave, `+` `-` semitone, Enter for a list, Chords… for voicings. Copy steps of a guitar and paste them here to double it: each note goes to a line that can play it.
- A note lasts until the next one on **its line**; `0` ends it, `.` ends all lines, and the end of the riff ends everything.
- **Piano**: four lines right hand, two left. The pedal changes with the harmony (a bar on a new lowest note, or `|`) and lifts for short notes (`p`) and stops; it can be switched off.
- **Expression** (piano): it reads ahead, finds the phrases of the top line and shapes them - towards the highest note, relaxing at the end; the melody louder and a few ms early, inner notes, repeats and runs lighter, wide chords rolled a touch. 0 = only the band's small human scatter. Scaled by Human.
- **Strings**: violins 1, violins 2, violas, cellos, basses, with one, three or six players a line, each with a tuning, vibrato and timing of their own. `p` short, `x` pizzicato, `t` tremolo, `h` slur to the next note, `v` more vibrato.
- **Timpani**: one line, C2 to A3. `t` rolls (with `w`, the roll swells to the next loudness), `!` accent, `p` short, `.` or `0` a hand on the skins; otherwise a stroke rings until it has died away.
- **Solo cello**: one line, one player, apart from the section's cellos; the strings' marks.
- **Nylon guitar**: a classical guitar, six lines of notes for whatever rings together; the instrument finds the strings. The top line or note is brought out.
- **Choir**: sopranos, altos, tenors, basses, seven singers on each. They sing *ah*; the mark `o` makes a step *ooh*. `w` swells inside a held note.
- **Organ**: four lines for the manuals, two for the pedals. At ff it draws the reeds.
- **Bells**: glockenspiel (its staff is written two octaves down) and tubular bells. Every stroke rings until it has died away.
- **Percussion**: sleigh bells (the player marks the bar and the beat), a bass drum, and a cymbal roll that grows until the line's next `0` or the end of the riff. No pitch: Enter puts a hit or takes it away.
- **Dynamics**: `[` `]` set pp to ff from a step on; `w` swells or fades to the next one. A riff starts at f.
- **On the staff** (Staff on): the piano on two staves; the strings on two (a reduction), on five (every section, violas in the alto clef), or as names only: the menu beside Staff. Lines that move together become chords, others two voices.
- **Chords on one string line:** up to three notes (Shift and a letter). The section divides them among its players (divisi); the mark `n` makes every player bow them all (double stops) when one hand can hold them. In the file `1.76/69`. Marks belong to a line, `1.76/69(n)+4.48()`, or, written after the notes, to the whole step.
- The per-riff sounds are for guitars and bass only.

In the file: `mix.keys` / `strs` / `timp` / `cello` / `nylon` / `choir` / `organ` / `bells` / `perc` say that a song has the part, the same names in a riff are text like the tabs, `step:line.midi+line.midi`, marks, `~20` to `~100` for the dynamic, and `line.0` where a note ends. Songs without these parts are written as before.

## Tunings, meters, basses
**Instruments…** sets the number of strings and open pitches separately for Guitar 1, Guitar 2 and Bass: 4–7 strings on guitar, 4–6 on bass, with presets and a note selector for each string. Changing tuning keeps the written fret numbers; removing strings with notes is blocked until those notes are moved. The **All presets** menu sets all three instruments together. Old files retain their original linked tuning; independent settings are saved as `tunings` arrays of MIDI open pitches, highest string first. **Fine tuning…** offsets each string by cents,
sets how far a bend goes, and how much strings drift.
**Time** sets a riff's time signature, 2/4 to 12/8; "other…" takes any number of beats (in the file: `beats`, with `sub` 6 for 6/8, 9/8, 12/8, where the tempo counts dotted quarters). **Key** sets the key signature for the song (`key`: sharps +, flats -) or only for one riff (`riff.key`); without it, the key that fits most notes is used. It changes names and notation, never the sound. The bass is played with fingers, a pick, or slapped: thumb on the low
strings, pops on the top two, `x` for muted slaps. The drums have a rock kit (five snares and three hi-hats to choose from; **Snare wires** and **Hat hiss** below 100 make them less noisy) and an electronic one. **Only in this riff** (beside Solo) gives a guitar or the bass its own amp settings and pedals in one riff. **Speed** sets a riff's tempo at its start and end in percent, and **Drums lead** lets the drummer move the time while the others follow. The **Show** buttons hide panels; `z` leaves only the score. Drag the edge of the side panel to resize it, or double-click it to fit the longest name.

## Pedals
**Distortion** compensates for the extra gain as Drive increases. Start with Level at 50 for roughly the bypass volume. Level at zero silences the pedal.
**Bass Grit** at zero leaves only the clean, equalized signal from the pedalboard. It blends in the driven amp up to 50, then boosts its level.

In front of the amp: noise gate, compressor, wah, octave, fuzz, overdrive, distortion, phaser, vibe. After it: flanger, tremolo,
chorus, delay. Sweeps and delay times are note lengths, so they stay in tempo. The wah can be parked, rock in time, open on each pick,
follow how loud you play, or be **played**: put `o` (open) and `c` (closed) on steps and the foot moves between them.

## How the playing is made human (`web/perform.js`)
Timing errors of real players wander; they are not independent noise. On 2210 hits of a real thrash drum track the distance from the grid had
a standard deviation of 11 ms (measuring error included), correlated .38 with the hit before. Here: a slow drift the band shares, each
player's own wander, a little scatter; about 6.5 ms in all at Human 100%. The two takes of a doubled guitar share most of their timing and differ by 3.4 ms, a few
cents, their pick position and palm. Picks go down while the hand can keep up and alternate when it can't; beats are a little stronger; the drummer's
hands and feet differ. Every pass of a loop is a new performance; the same seed always gives the same one ("New take" changes it).

## Files
`src/core/pf_hand` strings, pick, palm, frets, pickup · `pf_grind` high-gain amp and 4x12 · `pf_pedals` · `pf_kit` drums · `rock_wasm.c` one player
per worker · `web/worker.js` renders ahead · `web/worklet.js` clock and mix bus · `web/mixer.js` desk, chorus, delay, room (live and export) · `tools/rock_songs.mjs` demo songs.

`node tools/rock_songs.mjs` writes the demo songs.

`src/rock/rock_orch.c` piano (`pf_grand`, stereo) and strings (`pf_violin` through measured bodies) in a second file, `orch.wasm`, that is fetched only by songs that have them. `node tools/rock_parts_test.mjs` checks the performance, `node tools/rock_orch_test.mjs` the sound engine's level and cost. `node tools/rock_cost.mjs song.rock` lists what every player of a song costs. `PF_FAST` (this build only) picks the quicker, equal-sounding loops in `pf_grand`, `pf_attack` and `pf_fiddle`.

Song files (`.rock`) are JSON: tab as `step:string.fret+string.fret` with marks after it, drums as `x`, `X` (accent), `o` (soft).
