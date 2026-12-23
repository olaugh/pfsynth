# pfsynth API

pfsynth's instruments share one interface: load a **score** (notes with start and end
times, plus optional strings, frets, techniques and pedal controls), set **parameters**
by name, and **render** stereo audio. The piano, the guitars and electric bass, and the bowed
strings implement it. New here? Start with [LIBRARY.md](LIBRARY.md). Everything is portable C with no allocation inside the library (the host
provides memory), so the same code runs natively, in Python through ctypes, and in the
browser as WebAssembly.

Nothing existing changes: `pfplayer.h` (`pf_player_*`, used by the macOS app and
`pfrender`), the web demo's `pfw_*` exports and the core voices (`pf_partial`,
`pf_attack`, `pf_resonance`, `pf_pluck`) keep working as before. The piano behind
this interface is an adapter over `pf_player` and renders sample-identically to it
(`build/apitest`); the only rule it adds is an order for events at the very same
instant — releases, then pedal changes, then strikes — where MIDI files are inconsistent.

## Files

| File | What |
|---|---|
| `src/host/pf_score.h` | the score format (`pf_note`, `pf_control`, `pf_bend_point`, `pf_score`) |
| `src/host/pf_instrument.h` | the interface (`pf_instrument`, `pf_param_info`, `pf_sounding`), `pf_instrument_find`, `pf_param_find` |
| `src/host/pf_piano_instrument.c` | `pf_instrument_piano` (adapter over `pf_player`) |
| `src/host/pf_guitar.{h,c}` | `pf_instrument_guitar` (six `pf_pluck` strings) |
| `src/host/pf_violin.c` | `pf_instrument_violin` (four `pf_fiddle` bowed strings) and `pf_instrument_doublebass`, `pf_instrument_viola` (the same with a double bass's / viola's profile) |
| `src/host/pf_score_io.{h,c}` | `pf_score_from_midi`: a parsed MIDI file → notes and pedal controls |
| `src/host/pfi.c` | flat functions for language bindings (`pfi_*`) |
| `src/host/pfiwasm.c` | WebAssembly exports (`pfiw_*`), built to `docs/pfi.wasm` by `tools/build_wasm.sh` |

## The score

A performance is a list of notes sorted by start, optional pedal controls and optional
pitch curves. Instruments read what they understand and ignore the rest.

| `pf_note` field | Type | Offset | Meaning |
|---|---|---|---|
| `start`, `end` | double | 0, 8 | seconds; `end` is when the player stops the sound (key up, string damped) |
| `pitch` | float | 16 | MIDI note number; fractions are cents. For a harmonic, the sounding pitch |
| `velocity` | float | 20 | MIDI scale, 1–127 nominal; above 127 where the model has headroom (fitted dynamics) |
| `art_param` | float | 24 | see articulations |
| `slide_to` | float | 28 | > 0: the note slides fret by fret to this pitch over its last 28%, reaching it as the note ends |
| `bend_first`, `bend_count` | int | 32, 36 | this note's points in `pf_score.bends` |
| `string`, `fret`, `finger` | int8 | 40, 41, 42 | −1 = not given: the instrument chooses |
| `articulation` | uint8 | 43 | `PF_ART_*` |
| `flags` | int | 44 | `PF_FLAG_*`, any combination; 0 = none (48 bytes in all) |

| Articulation | Value | `art_param` |
|---|---|---|
| `PF_ART_NORMAL` | 0 | — |
| `PF_ART_HAMMER_ON` | 1 | finger clearance in m (0 = default) |
| `PF_ART_PULL_OFF` | 2 | pull distance in m (0 = default) |
| `PF_ART_SLIDE` | 3 | arrived by sliding: no pluck |
| `PF_ART_HARMONIC` | 4 | touched fret (12, 7, 5, 4) |
| `PF_ART_MUTED` | 5 | palm-muted |
| `PF_ART_TIE` | 6 | continues the previous note on its string |
| `PF_ART_DEAD` | 7 | dead strike (tab "x"): the fretting hand mutes the string. Electric bass has separate dead-note controls. |
| `PF_ART_PIZZ` | 8 | pizzicato (violin): pluck point as a fraction of the stopped length from the bridge (0 = over the fingerboard's end) |
| `PF_ART_SNAP_PIZZ` | 9 | Bartók pizzicato: the string snaps against the fingerboard |
| `PF_ART_LH_PIZZ` | 10 | left-hand pizzicato |
| `PF_ART_MARTELE` | 11 | martelé: bitten, fast, stopped on the string |
| `PF_ART_STACCATO` | 12 | staccato: short, stopped on the string (several in one bow with `PF_FLAG_SAME_BOW`) |
| `PF_ART_SPICCATO` | 13 | spiccato (sautillé when fast): the bow bounces off the string |
| `PF_ART_RICOCHET` | 14 | ricochet (jeté): one thrown bounce per note; the rest of the bow's notes carry `PF_FLAG_SAME_BOW` |
| `PF_ART_PORTATO` | 15 | portato (louré): each note pressed out in the same bow |
| `PF_ART_TREMOLO` | 16 | bowed tremolo: strokes per second (0 = unmeasured) |
| `PF_ART_COL_LEGNO` | 17 | col legno battuto: struck with the stick |
| `PF_ART_COL_LEGNO_TRATTO` | 18 | col legno tratto: drawn with the stick |
| `PF_ART_CHOP` | 19 | the fiddler's chop: the frog dropped hard, a percussive scrape |
| `PF_ART_TRILL` | 20 | trill with the note above: its interval in semitones (0 = a whole tone) |
| `PF_ART_ART_HARMONIC` | 21 | artificial harmonic (`pitch` = sounding): the touched interval above the stopped note (4, 5, 7, 12) |
| `PF_ART_BASS_SLAP` | 22 | electric bass thumb impact |
| `PF_ART_BASS_POP` | 23 | electric bass pulled-string release |

For the violin, `PF_ART_HARMONIC` is a natural harmonic: `art_param` is where the string is touched, in
semitones above its open note (12 = the octave node, 7, 5, 4 ...), and `pitch` is what sounds.

| Flag | Value | Meaning |
|---|---|---|
| `PF_FLAG_ACCENT` | 1 | accented (sforzando): the stroke bites harder |
| `PF_FLAG_SUL_PONT` | 2 | sul ponticello: bowed at the bridge (glassy) |
| `PF_FLAG_SUL_TASTO` | 4 | sul tasto / flautando: over the fingerboard, light and fast |
| `PF_FLAG_SENZA_VIB` | 8 | no vibrato |
| `PF_FLAG_DOWN_BOW` | 16 | down-bow (two in a row: a retake) |
| `PF_FLAG_UP_BOW` | 32 | up-bow |
| `PF_FLAG_SAME_BOW` | 64 | continues the previous note's bow stroke (a slur), with this note's own articulation |
| `PF_FLAG_MOLTO_VIB` | 128 | wide, intense vibrato |
| `PF_FLAG_BASS_DEAD` | 256 | combine a bass slap or pop with a fretting-hand mute |

`pf_control` (16 bytes: `t` double at 0, `value` float at 8, `kind` int at 12) carries
pedals: `PF_CTL_SUSTAIN`, `PF_CTL_SOSTENUTO`, `PF_CTL_SOFT`, value 0–1. A guitar with a
tremolo (parameter "Tremolo" ≥ 1) also reads the bar: `PF_CTL_BAR` (3) puts the hand on it
and moves it to `value`, the 1st string's pitch change in semitones (negative = dive),
consecutive points joined linearly; `PF_CTL_BAR_RELEASE` (4) lets go, and the bridge springs
back and rings. The other strings follow the bridge physically, not by the same interval
(see the Tremolo parameters below). The violin reads `PF_CTL_EXPRESSION` (5: x the written
intensity inside notes, 1 = as written; swells and hairpins), `PF_CTL_MUTE` (6: con sordino, 0–1)
and `PF_CTL_VIBRATO` (7: x the vibrato depth). The guitar reads `PF_CTL_WAH` (8: the pedal, 0 heel to 1 toe; needs the parameter Wah at 1) and
`PF_CTL_KILL` (9: 1 silences the signal until the next 0; needs Kill switch at 1). All but the kill switch are joined linearly between points, and a score's
`tuning` retunes its four strings (scordatura, string 1 = E).
`pf_bend_point` (16 bytes: `t` double, seconds after the note's start; `semitones`
float) draws a pitch curve. The articulation says what made a curve: a bend is
continuous, a slide steps fret by fret. `pf_score.tuning` gives the open strings as MIDI
notes, string 1 first (NULL = standard EADGBE).

Pitch curves are kept in the score rather than in MIDI pitch bend: MIDI bend is per
channel and doesn't say whether a curve is a bend or a slide. One channel per string
plus pitch bend (or MPE) is still the right way to export curves to other synths.

## The instrument interface

```c
typedef struct {
    const char *id;                                     /* "piano", "guitar" */
    unsigned long (*size)(void);                        /* bytes of state */
    void   (*init)(void *self, double sample_rate);     /* parameters at defaults */
    int    (*param_count)(void);
    const pf_param_info *(*param_info)(int i);          /* name, unit, group, min, max, def, integer */
    double (*get)(const void *self, int i);
    void   (*set)(void *self, int i, double v);
    int    (*load)(void *self, const pf_score *score);  /* score must stay valid; 0 = ok */
    void   (*seek)(void *self, double t);
    int    (*render)(void *self, float *left, float *right, int frames); /* overwrites; right may be NULL */
    double (*time)(const void *self);
    int    (*sounding)(const void *self, pf_sounding *out, int max);   /* for displays */
} pf_instrument;
```

`pf_sounding` (16 bytes: `note_index` int, `pitch` float, `level` float 0–1,
`string` and `fret` int8) answers "what is sounding now" for both the piano's lit keys
and the guitar's vibrating strings.

### Example (C)

```c
#include "pf_instrument.h"
#include <stdlib.h>

const pf_instrument *gtr = pf_instrument_find("guitar");
void *g = malloc(gtr->size());
gtr->init(g, 48000);
gtr->set(g, pf_param_find(gtr, "Let strings ring"), 1);

pf_note notes[] = {   /* an E minor arpeggio; strings and frets left to the guitar */
    {.start = 0.0, .end = 0.4, .pitch = 40, .velocity = 90, .string = -1, .fret = -1, .finger = -1},
    {.start = 0.4, .end = 0.8, .pitch = 59, .velocity = 70, .string = -1, .fret = -1, .finger = -1},
    {.start = 0.8, .end = 1.2, .pitch = 64, .velocity = 80, .string = -1, .fret = -1, .finger = -1},
};
pf_score score = {.notes = notes, .n_notes = 3, .duration = 4};
gtr->load(g, &score);
float left[4096], right[4096];
gtr->render(g, left, right, 4096);   /* repeat until gtr->time(g) >= score.duration */
```

A MIDI file for the piano: `pf_midi_load` (midi.h), then `pf_score_from_midi` into
caller-provided note and control arrays, then `pf_instrument_piano.load`.

### The guitar

Six `pf_pluck` strings (modal, energy-stable nonlinear, measured nylon materials) with:
- **plucks** at a chosen position;
- **hammer-ons and pull-offs** that re-shape the vibrating string instead of plucking;
- **natural harmonics** from a finger touching the string over a contact width, fitted to recorded harmonics;
- **palm muting**;
- **bends and slides** from the pitch curves;
- **strings ringing** until a hand would stop them. That happens when the string is played again, when the fretting finger is needed elsewhere or out of reach, or when a clashing note arrives after the written length.

When a score gives no strings, as from plain MIDI, the guitar chooses them with a search over hand positions. The output is the strings' bridge force. Hosts apply the guitar body and room by convolution (the web demo uses the measured bodies), as `tools/stringlab_page.py` and the demo page do. It matches the offline Python renderer sample for sample (`tools/test_instrument_api.py`).

### The double bass

`doublebass` is the violin's instrument (`pf_violin.c`) with a double bass's profile: steel strings at ~290 N on a
1.06 m string (wave impedances G 1.40, D 1.86, A 2.49, E 3.32 kg/s; tuning E1 A1 D2 G2), a body whose modes the bridge
feels (main air resonance ~58 Hz, wood modes ~100-250 Hz), a hand spanning a whole step at the nut (shifts), strings left
after four semitones, the click of a string snapped against the fingerboard (1.5 kHz). Its defaults differ: Bow force
7 N on the D string (clean Helmholtz motion E1-G3 from ~6 to ~9 N), Output gain -52 dB (range to -80), Body loss 3,
Pizz ring .98, Brightness .3, Bridge resonance .5 (the plucked decays fitted to the Iowa MIS bass), Pizz force 8 N,
Pizz point .30 m, String stiffness 1 (plucked notes' partials stretched sharp: B 1e-4 G, 3e-4 D, 4e-4 A and E at the open
string, growing as 1/length^2 up the string - the Iowa bass's; bowed notes are left flexible). Articulations: 0 bowed,
`PF_ART_PIZZ` (8) plucked, `PF_ART_SNAP_PIZZ` (9) a slap's pull (snapped against the fingerboard), `PF_ART_DEAD` (7) the
slapper's palm (the strings driven onto the fingerboard: a click and a muted thump, no pitch, no bow stroke). Hosts apply
a body by convolution: `docs/sounds/bodies/doublebass-wood` (the Iowa notes' tone on a violin's resonances scaled to size) or
`doublebass-jazz` (that, matched to three CC BY jazz recordings' spectra; with Pizz release .15 ms: the arranger's
`jazzbass` patch).
### The viola

`viola` is the same instrument with a viola's profile: C3 G3 D4 A4 on a 0.37 m string (wave impedances A 0.215, D 0.248,
G 0.359, C 0.579 kg/s), body modes ~15% below a violin's, the violin's hand and string rules. Defaults differ: see [PARAMETERS.md](PARAMETERS.md)
(clean Helmholtz motion C3-A5 at 0.4-1.1 N). The bow's contact point grows up the string (beta x (open / stopped length)^0.5: a player's bow stays near one distance
from the bridge), so high notes lose their upper harmonics as a real viola's do. Hosts apply `docs/sounds/bodies/viola-wood`
(the Iowa MIS viola's tone balance on a violin's resonances scaled to size; the `viola` patch).
The arranger takes it in the fiddle roles (the fiddler's slides, double stops and bowing a fifth lower).
**Refitted 2026-10-04** (development notes, not in this branch): new defaults for the viola and the cello (contact point and contact
follow, bow width, friction speed, string damping, brightness, torsion 3.4 / speed 5.4, the velocity laws below, force brightness,
Output gain -17.7 / -31.7 dB) (SQTracker's bodies: `src/sqt/bodies`). New parameters for every bowed instrument (defaults = the old behaviour, so the
violin and double bass are unchanged): **Speed law** / **Force law** (bow speed and force ~ (velocity/90)^this; .6 / .8 as before),
**Contact law** (bow-bridge distance ~ (velocity/90)^-this; 0 = the old gentle rule), **Contact follow** (the profile's `cfollow`, now a
parameter), **Loss law** / **Loss length law** / **Pizz loss law** (per note, the bridge end's low-pass set so the 15th harmonic loses
N dB per period x (open/stopped length)^2: a string's own bending loss, Valette / Mansour et al.; 0 = off), and in the Ensemble group
**Dynamic timbre** (under the dynamic law the bow still follows the velocity laws; viola and cello default 1). The viola now has
a stiffness profile (measured B on violas) scaled by String stiffness (default 0).

The `cello` is the same with a cello's profile: C2 G2 D3 A3 on a 0.69 m string (impedances A 0.527, D 0.666,
G 0.961, C 1.606 kg/s), body modes ~0.38x a violin's, a minor third under the hand at the nut, string stiffness from the
Iowa cello's plucked notes (B 6e-5 .. 3.5e-4, A to C). Defaults: see [PARAMETERS.md](PARAMETERS.md). Hosts apply `docs/sounds/bodies/cello-wood` (the `cello` patch).
`pf_violin_swap(self, score)` (all four bowed instruments) brings in an edited score at the current time, the strings
sounding on (SQTracker's live editing).

**The ensemble player** (2026-10-04): parameters group "Ensemble", all off by default, so the
approved voices are bit-exact; SQTracker's engine switches them on (`ensemble_player` in
`src/sqt/sqt_engine.c`). **Dynamic law** (0/1) + **Dynamic exponent** (2; 1 for a song with a compiler-side `dynrange`) +
**Dynamic level** (dB): the player holds the loudness the dynamic asks for - bowed: the output follows velocity^exponent by a
closed loop on the bridge force (a step at each new dynamic, a trim over ~60 ms) with the bow held where the tone is clean (the
model alone gives ~6 dB from pp to ff, a quartet runs 16-24; the cello's level was not even monotonic); plucked: a step.
**Dynamic brightness** (dB per doubling of the dynamic, a shelf at 1.5 kHz), **Attack law** (a plain stroke swells in over
that fraction of its length, at most 0.45 s: an output envelope, the string starts as before), **Bow noise** (dB re the signal:
the hair's hiss, 400 Hz - 5 kHz, following the level, only while bowed; the bare model is 12-24 dB cleaner between the harmonics
than anechoic viola notes), **Intonation scatter** / **Intonation drift** (cents rms: each note off equal temperament by a fixed
random amount, the tuning wandering over ~20 s) and **Player seed** (which player: the scatter and drift differ). The profile
fields `dynref` / `dynbal` set each instrument's place in the quartet's balance. The cello's contact point follows the stopped
length now (`cfollow` 1.4: above C4 it was in a rough regime, harmonics 3-5 above the fundamental) and the viola's plucked notes
use Pizz release 3 ms / Pizz ring .98 (the first fit, release .1, chased the wrong-rate data: a bright buzzing comb).
Hosts apply the four bodies in `src/sqt/bodies`.

All the bowed instruments have **Body loss** (x the profile's loss into the body per reflection) and **String stiffness**
(x the profile's B; a violin's is 0, so it does nothing there) - the violin's defaults leave it exactly as before.

### piano

| # | Name | Unit | Group | Range | Default |
|---|---|---|---|---|---|
| 0 | Output gain | x | Output | 0 … 16 | 4 |
| 1 | Tone | 0 Salamander-fitted, 1 Pianoteq-fitted | Tone | 0 … 1 | 1 |
| 2 | Onset | 1 = soundboard thump and noise | Onset | 0 … 1 | 1 |
| 3 | Pedal mode | 0 switch, 1 continuous damper | Pedals | 0 … 1 | 1 |
| 4 | Una corda | 1 = soft pedal shifts the hammer | Pedals | 0 … 1 | 1 |
| 5 | Body | dB | Onset | -40 … 12 | -18 |
| 6 | Knock | dB | Onset | -40 … 12 | -22 |
| 7 | Noise | dB | Onset | -40 … 12 | -17 |
| 8 | Treble onset | dB | Onset | -24 … 12 | 0 |
| 9 | Top knock decay | x | Onset | 0.05 … 3 | 0.25 |
| 10 | Top knock level | dB | Onset | -24 … 12 | 0 |
| 11 | Top knock from | x fundamental | Onset | 0.1 … 1 | 0.5 |
| 12 | Limiter | 1 = lookahead peak limiter | Output | 0 … 1 | 1 |
| 13 | Sympathetic resonance | 1 = on | Resonance | 0 … 1 | 1 |
| 14 | Resonance level | dB | Resonance | -24 … 12 | 0 |

### guitar

| # | Name | Unit | Group | Range | Default |
|---|---|---|---|---|---|
| 0 | Output gain | dB | Output | -60 … 60 | 0 |
| 1 | Treble strings | 1 nylon, 2 carbon, 3 steel (electric set) | Strings | 1 … 3 | 1 |
| 2 | Pluck position | fraction of the vibrating length | Right hand | 0.04 … 0.45 | 0.19 |
| 3 | Hand stays put | 1 = pluck point fixed on the string (high notes rounder) | Right hand | 0 … 1 | 0 |
| 4 | Let strings ring | 1 = until a hand would stop them; 0 = at each note's end | Left hand | 0 … 1 | 1 |
| 5 | Velocity headroom | x MIDI 127 | Right hand | 1 … 4 | 4 |
| 6 | Slur contact time | ms | Left hand | 0.1 … 3 | 0.5 |
| 7 | Hammer-on clearance | mm | Left hand | 0 … 3 | 0.7 |
| 8 | Pull-off distance | mm | Left hand | 0 … 3 | 0.6 |
| 9 | Harmonic touch width | mm | Harmonics | 0 … 60 | 29.25 |
| 10 | Harmonic touch damping | 1/s | Harmonics | 0 … 2000 | 424 |
| 11 | Harmonic touch time | ms | Harmonics | 5 … 300 | 60 |
| 12 | Harmonic touch offset | mm from the node | Harmonics | 0 … 8 | 2 |
| 13 | Harmonic pluck position | fraction | Harmonics | 0.04 … 0.45 | 0.12 |
| 14 | Palm-mute damping | 1/s | Right hand | 0 … 200 | 25 |
| 15 | Tremolo | 0 fixed bridge, 1 floating (Strat), 2 locking nut (Floyd Rose) | Tremolo | 0 … 2 | 0 |
| 16 | Bridge resonance | Hz (bridge on its springs and strings) | Tremolo | 10 … 150 | 47 |
| 17 | Bridge damping | fraction of critical | Tremolo | 0.005 … 1 | 0.04 |
| 18 | Spring share | fraction of the bridge's stiffness in its springs | Tremolo | 0.05 … 0.95 | 0.5 |
| 19 | Bar hand stiffness | x the bridge's | Tremolo | 0.5 … 50 | 4 |
| 20 | String gauge | high E, thousandths of an inch (steel set scaled from 10-46) | Strings | 8 … 14 | 10 |
| 21 | Pickup | 0 none (acoustic), 1 neck, 2 middle, 3 bridge single coil, 4 neck, 5 bridge humbucker, 6 bridge active humbucker, 7 neck + bridge (Tele middle); bass: 1 Precision split coil, 2 Jazz neck, 3 Jazz bridge, 4 Jazz both, 5 Music Man humbucker | Electric | 0 … 7 | 0 |
| 22 | Amp | 0 none, 1 clean (Fender), 2 crunch (Marshall), 3 high gain, 4 Mark (Mesa) | Amp | 0 … 4 | 0 |
| 23 | Amp gain | 0..1 | Amp | 0 … 1 | 0.5 |
| 24 | Bass | 0..1 | Amp | 0 … 1 | 0.5 |
| 25 | Middle | 0..1 | Amp | 0 … 1 | 0.5 |
| 26 | Treble | 0..1 | Amp | 0 … 1 | 0.5 |
| 27 | Master | 0..1 | Amp | 0 … 1 | 0.5 |
| 28 | Cabinet | 0 none, 1 1x12 open back, 2 4x12 closed, 3 Twin Reverb 2x12, 4 Deluxe Reverb 1x12, 5 Super Reverb 4x10, 6 AC30 2x12, 7 4x12 fitted to a measured response | Amp | 0 … 7 | 7 |
| 29 | Distortion pedal | 1 = on | Pedal | 0 … 1 | 0 |
| 30 | Pedal drive | 0..1 | Pedal | 0 … 1 | 0.5 |
| 31 | Pedal tone | 0..1 | Pedal | 0 … 1 | 0.5 |
| 32 | Pedal level | 0..1 | Pedal | 0 … 1 | 0.5 |
| 33 | Pick attack | plectrum flick, x the fundamental's velocity (steel strings) | Right hand | 0 … 1 | 0 |
| 34 | EQ 80 Hz | dB | Graphic EQ | -12 … 12 | 0 |
| 35 | EQ 240 Hz | dB | Graphic EQ | -12 … 12 | 0 |
| 36 | EQ 750 Hz | dB | Graphic EQ | -12 … 12 | 0 |
| 37 | EQ 2200 Hz | dB | Graphic EQ | -12 … 12 | 0 |
| 38 | EQ 6600 Hz | dB | Graphic EQ | -12 … 12 | 0 |
| 39 | Sag | 0..1 power-supply sag (tube compression) | Amp | 0 … 1 | 0 |
| 40 | Compressor | 0..1 studio compressor after the cabinet | Output | 0 … 1 | 0 |
| 41 | Air damping | x the steel string's frequency-independent loss (sustain) | Strings | 0.1 … 10 | 1 |
| 42 | High-frequency damping | x the steel string's high-partial loss | Strings | 0.1 … 20 | 1 |
| 43 | Pluck release | ms the pick or finger takes to let go (softens the attack's highs) | Right hand | 0 … 2 | 0 |
| 44 | Restrike fade | ms over which the pick stops a still-ringing string (0 = at once) | Right hand | 0 … 20 | 0 |
| 45 | Pickup output | dB into the amp (a vintage single coil is quieter than the default) | Electric | -40 … 12 | 0 |
| 46 | EQ position | 0 in the amp (before the power stage), 1 after the cabinet (a console EQ) | Graphic EQ | 0 … 1 | 0 |
| 47 | Instrument | 0 guitar, 1 electric bass (4 strings G D A E, 34-inch scale, roundwound 45-105 scaled by String gauge / 10; steel) | Strings | 0 … 1 | 0 |
| 48 | Tone knob | the guitar's tone control, 1 open .. 0 rolled off (the pickup's resonance falls and flattens) | Electric | 0 … 1 | 1 |
| 49 | Damper | 1/s: how fast the hand stops a string at a note's end (65 = a firm mute; lower lets it die away) | Left hand | 5 … 200 | 65 |

Electric guitar: "Treble strings" = 3 strings all six with steel (plain trebles from their
diameter, wound basses from a 10-46 set's tensions, scaled by "String gauge": mass, bending
stiffness and stretch all follow the thickness). "Pickup" outputs the strings' velocity under
a magnetic pickup at its real distance from the bridge (a humbucker's two coils average),
through the loaded coil's resonance. "Amp" and "Distortion pedal" run that through `pf_amp`
(`src/core/pf_amp.h`): a Yeh-style op-amp/diode distortion, a two- or three-stage triode
preamp, the exact Fender/Marshall tone stack, a push-pull power amp and cabinet filters,
4x oversampled. "Cabinet" 3-6 are open-backed combos close-miked on axis (Fender Twin Reverb
2x12, Deluxe Reverb 1x12, Super Reverb 4x10, Vox AC30 2x12): generic shapes from published
speaker and cabinet responses, not measured impulse responses. "Pick attack" adds the plectrum's flick as it slips off (a velocity impulse
at the pick point); on steel strings a palm-muted note gets the palm as a damper 16 mm from
the saddles ("Palm-mute damping" x 100 is its strength), so the thump stays and the ring
goes. Pickup 7 is a Telecaster's middle switch position: the neck (159 mm) and bridge (45 mm)
coils in parallel. On steel strings, "Air damping" and "High-frequency damping" scale the
string's frequency-independent and high-partial losses (`pf_pluck_steel_loss`; 1 = the
defaults, so a slow-ringing Tele is ~0.3 on the latter); "Pluck release" is the time the pick
or finger takes to let go, rolling the excitation off as exp(-(w t)^2/2)
(`pf_pluck_release_time`); "Restrike fade" lets a still-ringing string's old vibration fade
under the new pluck over that many ms instead of vanishing in one sample (a click). "Pickup output" sets the pickup's level into the amp (dB; the default drives even the clean
model into audible distortion, so a clean Fender tone wants about -28), and "EQ position" 1
moves the graphic EQ after the cabinet, where a console EQ sits (0, the default, keeps it
before the power stage, as in a Mesa Mark). All of these default to off, so existing patches
render unchanged. The host should not add an acoustic
body to an electric guitar.

"Instrument" 1 makes it an electric bass (`pf_pluck_bass`): strings 1-4 are G2 D2 A1 E1 on a
34-inch (864 mm) scale, a roundwound 45-105 set from its tensions at pitch (40-47 lb), stiff
in the hex core only (about B = 5e-4 on the low E, rising on fretted notes as the string
shortens). The score's tuning and string numbers work as for the guitar (4 strings). The
pickups become bass pickups (Precision split coil 146 mm from the bridge, Jazz neck 160 mm and
bridge 86 mm, both, a Music Man humbucker), each with its coil's resonance; the string losses,
pluck release, pick flick, amp, cabinet and EQ apply as for steel guitar strings.

The experimental bass articulations work with explicit string and fret numbers.
Set the four tuning pitches to 43, 38, 33 and 28. Rebuild native clients and
query the instance size again after updating. The note layout is unchanged.

| Index | Bass parameter | Range | Default | Effect |
|---|---|---|---|---|
| 67 | Bass dead touch | 0–8000 | 8000 | Fretting-hand contact damping per second |
| 68 | Bass dead damping | 0–160 | 120 | Distributed damping per second during a dead note |
| 69 | Bass fret clearance | 0–4 | 1.6 | Base octave action in mm for slap and pop. Zero disables contact. |
| 70 | Bass sustain fit | 0–1 | 0 | Blends intrinsic losses towards a per-string frequency and fret fit |
| 71 | Bass dead attack | 0–1 | 0 | Boosts a muted strike and adds extra damping that decays over 8 ms |
| 72 | Bass repluck | 0–35 ms | 0 | Contact before a same-string repeat and transfer of the residual vibration |

Set **Bass repluck** before loading the score. Try 15 ms. It applies to two ordinary
bass plucks on the same string, pitch and fret with at most 25 ms between the
effective note end and the next attack, including overlaps. Bends, slides, ties,
mutes and special attacks keep their existing behavior. Contact starts at most
halfway back to the previous onset. It ramps up over 2 ms. This path takes
precedence over Restrike fade for that pair. Zero restores the original behavior.

To precompute samples with the core API, call `pf_pluck_bass_catch(&old, pos)`
on the outgoing state and process it until the scheduled attack. Prepare a
fresh bass pluck with its softness and pick impulse, then call
`pf_pluck_bass_repluck(&fresh, &old)` once before rendering it. Only `fresh`
plays from there. A fixed rhythm can cache the entire pair or the new attack
for that interval. Use the actual pluck spacing, since the carried phase depends on it.

For the December experiments, set dead damping to 6 and dead attack to 1.
Try dead touch 45 for pick and 85 for fingers. Use softer velocities on muted
notes. For slap and pop use pluck position 0.21, softness 720 Hz, softness
tracking 0, dead touch 45 and dead attack 0.45. The slap injects velocity
toward the fingerboard and the pop starts with a displaced string. Both can
make inelastic contact with three representative higher frets on a 24-fret neck.
The sustain fit uses the Fame finger and pick data through fret 12, with the
normalized loss held constant beyond the fitted range. At full blend it replaces
both intrinsic damping controls. Note stops and fretting-hand damping still apply.
Leave the blend at zero while judging the attacks. These are listening candidates.

"Tone knob" is the guitar's tone control: turning it down brings the tone capacitor (22 nF,
through the pot) in across the pickup with the cable's ~500 pF, so the coil's resonance falls
- by up to 6.7x fully down, approximated as a geometric slide with the knob's travel^1.5 - and
flattens (Q to half). 1, the default, leaves the pickup as before.

With a tremolo, one bridge holds all six strings: each string's tension follows the bridge
angle with its own sensitivity (Kemp, PLOS ONE 2017: at full pull-up E4 105, B3 185, G3 300,
D3 222, A2 285, E2 356 cents), so chords detune unevenly under the bar, a bend pulls the
other strings flat (3–15 cents for a semitone), a dive slackens the low E and G first, and
a released bar rings at the bridge resonance (47 Hz on a measured Strat; a real gargle we
measured flutters at 38 Hz). Pitch changes from tension keep the strings' modal state
(`pf_pluck_tension`).

## Bindings

**Flat C (`pfi.c`)**, for ctypes and the like: `n = pfi_size("guitar")`; allocate n
bytes; `pfi_init(mem, "guitar", sr)`; `pfi_param_count / name / unit / group / min /
max / default / integer / find`, `pfi_get / pfi_set`, `pfi_load(mem, &score)`,
`pfi_seek`, `pfi_render(mem, left, right, frames)`, `pfi_time`, `pfi_sounding`.
`tools/test_instrument_api.py` shows the ctypes structures.

**WebAssembly (`docs/pfi.wasm`, `pfiw_*`)**: one instrument at a time in static memory.
`pfiw_init(0 piano | 1 guitar (and electric bass) | 2 violin | 3 viola | 4 cello | 5 doublebass, sampleRate)`; parameters as above (`pfiw_param_name(i)`
returns a pointer to a C string); write notes into `pfiw_notes()` (48-byte records),
controls into `pfiw_controls()`, bends into `pfiw_bends()`, the tuning into
`pfiw_tuning()`, then `pfiw_load(n_notes, n_controls, n_bends, n_strings, duration)`;
`pfiw_render(frames)` fills `pfiw_left()` / `pfiw_right()`; `pfiw_seek`, `pfiw_time`,
`pfiw_sounding()` with `pfiw_sounding_buffer()`. Record sizes are exported
(`pfiw_note_size` etc.) so pages can check the layout. `docs/guitar/guitar-worklet.js` is a
complete AudioWorklet host.

## Score files

`docs/guitar/import.js` reads **MusicXML** and **MIDI** in the browser:
- **From MusicXML:** strings and frets from a tab staff or `<technical>`, repeats unrolled, ties merged, slurs between consecutive notes on one string as hammer-ons and pull-offs, harmonics, dynamics marks as velocity, arpeggio marks as rolls, the tempo map.
- **From MIDI:** strings when a file uses one channel per string.

The demo's performances are stored as **pfsynth score JSON** (`format: "pfsynth score 1"`): the
notes as above plus the ids of their notehead and tab number in the accompanying
MusicXML, the tuning, and the fitted room and body. Guitar Pro files are read by the
offline tools (PyGuitarPro, versions 3–5); newer ones via MusicXML export. TuxGuitar
exports MusicXML and MIDI.

The classical-guitar web JSON also supports optional **rubato maps**, regular tremolo
subdivisions, explicit damping gates, and per-note **right-hand plucking fingers**
with tone/position profiles. These are host-side inputs, separate from the C note
ABI and its left-hand `finger`. See [Guitar performance JSON](docs/guitar/FORMAT.md).

### Fractional natural-harmonic contacts (guitar, opt-in)

Set guitar parameter `Fractional harmonic touch` to 1 to interpret a natural harmonic's
`art_param` as an exact fret coordinate: contact distance from the nut is
`x/L = 1 - 2^(-art_param/12)`. For example, the first node of mode 7 is at
`art_param = -12*log2(6/7)` (about 2.67). The open string remains the vibrating
carrier; the touch damps modes according to their displacement at that position.
It does not force the pitch to the nearest equal-tempered note. `pitch` is still the
notated sounding pitch. Supply the string explicitly for these harmonics.

Touch width, damping, offset and lift time still apply. Zero/negative/nonfinite
coordinates use fret 12; positive values above 36 are capped at 36. The parameter
is appended to the parameter list and defaults to 0, preserving the existing
rounded-fret/node behavior. This change supports per-strike fractional positions;
it does not yet add a continuous moving-touch control lane. Regression:
`tools/test_guitar_fractional.c`.
