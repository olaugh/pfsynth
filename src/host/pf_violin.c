/* pf_violin.c - the instrument "violin": a score played on pf_fiddle (four bowed strings).
 *
 * A note's string is the score's (1 = E ... 4 = G) or the lowest position that reaches it,
 * staying on the previous note's string when it can; notes starting together are a double
 * stop, on neighbouring strings. Each note starts a bow stroke, alternating down and up, unless
 * it is slurred (PF_ART_HAMMER_ON, PULL_OFF, SLIDE or TIE: the same bow, only the finger moves)
 * or part of a double stop. Velocity sets the bow's speed and force and moves the contact point
 * toward the bridge; a stroke starts with a short bite (extra force) and ends by lifting the
 * bow, unless the next note follows on the same bow. Held notes take vibrato after a moment;
 * the score's pitch curves (bends) move the finger too (slides, portamento). Output: the
 * bridge force, both channels - the body is the host's (like the guitar's bare strings).
 *
 * Techniques (pf_score.h): pizzicato (right hand, left hand, Bartok snap) are plucks - the
 * finger pushes the string aside at the pluck point until it settles into the plucked shape,
 * then lets go; col legno battuto strikes it with the stick. Martele, staccato, spiccato and
 * sautille, ricochet, portato, tremolo, col legno tratto and the fiddler's chop are shapes of
 * the bow's speed, force and contact through the note; sul ponticello and sul tasto move the
 * contact point; harmonics are a light touch at a node (a soft, lossy end); trills alternate
 * the finger. Down- and up-bow marks set strokes (a repeated direction is a retake); chords of
 * three or four notes are rolled two strings at a time. Controls: expression (swells), the
 * mute, vibrato depth. The score's tuning retunes the open strings (scordatura). */
#include "pf_instrument.h"
#include "../core/pf_fiddle.h"
#include <math.h>
#include <string.h>

enum { V_GAIN, V_SPEED, V_FORCE, V_CONTACT, V_ATTACK, V_RELEASE, V_BITE, V_VIB_RATE, V_VIB_DEPTH, V_VIB_DELAY,
       V_BRIGHT, V_MU_S, V_MU_D, V_V0, V_NOISE, V_IMPEDANCE, V_FSTART, V_SEED, V_TORSION, V_TSPEED, V_TLOSS,
       V_PIZZ_FORCE, V_PIZZ_POINT, V_PIZZ_RELEASE, V_PIZZ_RING, V_SPICC, V_TRILL, V_TREM, V_ROLL, V_LEGNO, V_MUTE_HZ, V_COUPLE, V_RESONANT, V_DAMP, V_ENDS,
       V_GESTURE, V_MAP, V_THERMAL, V_WIDTH, V_ROCK, V_HILL, V_FBRIGHT, V_CROSS, V_VIBSTYLE, V_TRIPLE, V_PURE, V_SHIFT, V_CHORDFIX, V_BOWPOS, V_BODYLOSS, V_STIFF,
       V_DYNLAW, V_DYNEXP, V_DYNREF, V_SCATTER, V_DRIFT, V_PSEED, V_DYNBRIGHT, V_ATTLAW, V_BOWNOISE, V_VIBVAR, V_MUTEFLOOR, V_PONTC, V_PONTF, V_SPEXP, V_FOEXP, V_COEXP, V_DYNTIM, V_CFOLLOW, V_LOSS, V_LOSSLEN, V_PZLOSS, V_PZAB, V_PZDAMP, V_PZFINGER, V_CMAX, V_TILT, V_TILTT, V_CFSTART, V_TILTDYN, V_NOISELAW, V_ACCEASE, V_NPARAM };
static const pf_param_info PARAMS[V_NPARAM] = {
    {"Output gain", "dB", "Output", -40, 40, 0, 0},
    {"Bow speed", "m/s at velocity 90", "Bow", .03, 1, .25, 0},
    {"Bow force", "N at velocity 90 on the A string (the others scaled by their weight)", "Bow", .05, 3, .5, 0},
    {"Contact point", "fraction of the stopped string from the bridge", "Bow", .03, .3, .1, 0},
    {"Attack", "ms the bow takes to reach speed", "Bow", 2, 300, 30, 0},
    {"Release", "ms to lift the bow at a note's end", "Bow", 2, 300, 30, 0},
    {"Bite", "extra force at a stroke's start, x the force", "Bow", 0, 3, 1, 0},
    {"Vibrato rate", "Hz", "Left hand", 2, 9, 5.8, 0},
    {"Vibrato depth", "cents, peak", "Left hand", 0, 80, 18, 0},
    {"Vibrato delay", "s before vibrato on a held note", "Left hand", 0, 2, .22, 0},
    {"Brightness", "0 dark .. 1 bright string ends", "Strings", 0, 1, .85, 0},
    {"Static friction", "mu_s", "Bow", .2, 1.5, .8, 0},
    {"Sliding friction", "mu_d", "Bow", .05, 1, .3, 0},
    {"Friction speed", "m/s (v0 of the friction curve)", "Bow", .005, .5, .1, 0},
    {"Rosin noise", "friction scatter", "Bow", 0, 1, .15, 0},
    {"String impedance", "x a typical set", "Strings", .3, 3, 1, 0},
    {"Starting force", "fraction of the force on the string as the bow starts to move: weight before motion (martele, colle)", "Bow", 0, 1, .8, 0},
    {"Clean start", "periods of ideal Helmholtz motion driven at a stroke's start (a crutch; torsion makes it unnecessary)", "Bow", 0, 20, 0, 0},
    {"Torsion", "the string's torsional impedance at its surface, x the transverse (0 = no twist)", "Strings", 0, 12, 4, 0},
    {"Torsional speed", "x the transverse wave speed", "Strings", 1.5, 12, 6, 0},
    {"Torsional loss", "lost per reflection", "Strings", 0, .9, .45, 0},
    {"Pizz force", "N the finger pulls the string with at velocity 90", "Techniques", .1, 8, 1.6, 0},
    {"Pizz point", "m from the bridge where the finger plucks (over the fingerboard's end)", "Techniques", .02, .2, .07, 0},
    {"Pizz release", "ms the fingertip takes to let go (shorter = brighter)", "Techniques", .05, 3, .45, 0},
    {"Pizz ring", "the stopping finger's reflection: 1 = rings like an open string", "Techniques", .9, .999, .985, 0},
    {"Spiccato contact", "ms the bouncing bow stays on the string", "Techniques", 10, 150, 55, 0},
    {"Trill rate", "notes per second", "Techniques", 6, 20, 13, 0},
    {"Tremolo rate", "strokes per second (unmeasured tremolo)", "Techniques", 4, 30, 15, 0},
    {"Chord roll", "ms the bow takes over the lower strings of a three- or four-note chord", "Techniques", 10, 300, 75, 0},
    {"Col legno force", "N peak of the stick's strike at velocity 90", "Techniques", .02, 5, .3, 0},
    {"Mute", "Hz the mute (con sordino) rolls the bridge off above", "Techniques", 400, 4000, 1300, 0},
    {"Bridge coupling", "the four strings meet at one bridge: x the coupling it implies (sympathetic ringing; 0 = independent strings, 1 = all a passive bridge can pass)", "Strings", 0, 1, 0, 0},
    {"Bridge resonance", "the shared bridge moves with the body's modes (A0, CBR, B1-, B1+, ..., the bridge hill): x their strength; 0 = off (then Bridge coupling applies)", "Strings", 0, 2, 1, 0},
    {"String damping", "each string's own loss of highs: the wound G and D darker, the steel E brightest (x the difference; 0 = all alike)", "Strings", 0, 2, 0, 0},
    {"Nut and finger", "open strings end at the hard nut (bright, ringing), stopped ones at a fleshy fingertip (0 = both alike)", "Strings", 0, 1, 0, 0},
    {"Measured strokes", "the bow's motion from Demoucron's gesture models fitted to a violinist (2008): detache bow changes on the string, the martele's pinch, sautille and spiccato rebounds, tremolo with the bow's own bounce, accents (0 = the hand-made shapes)", "Bow", 0, 1, 0, 0},
    {"Player's bowing", "speed, force and contact point chosen as violinists do (Schoonderwaldt 2009): speed from the bow left for the stroke, the bow nearer the bridge and heavier as the dynamic rises, force kept at a fixed share of the most the string takes (0 = the simple velocity map)", "Bow", 0, 1, 0, 0},
    {"Thermal friction", "friction from the rosin's temperature (Smith & Woodhouse; Woodhouse & Galluzzo 2025): sliding heats and softens it (0 = the friction curve, 1 = thermal)", "Bow", 0, 1, 0, 0},
    {"Bow width", "mm between the two edges of the hair on the string, each a contact with half the force (0 = a point)", "Bow", 0, 15, 0, 0},
    {"Bridge rocking", "each string drives the body through its own lever arm on the rocking bridge: the G most into the bass-bar foot's modes, the outer strings most into the bridge's own rocking (x the geometric difference; 0 = all alike; needs Bridge resonance)", "Strings", 0, 2, 0, 0},
    {"Bridge hill", "x the strength of the bridge's own rocking resonance (~2.5 kHz), which takes the string's upper partials into the body (needs Bridge resonance)", "Strings", 0, 12, 1, 0},
    {"Force brightness", "dB per doubling of the bow force (re the string's usual mezzo-forte force) on the highs above ~1.5 kHz: real violins brighten with force (Schoonderwaldt); our string does not by itself, so this is an empirical stand-in (0 = off)", "Bow", 0, 8, 0, 0},
    {"String crossings", "the bow rolls from one string to the next, touching both for a moment (about a tenth of a note, 12-35 ms), the crossing a little ahead of the bow change (Schoonderwaldt & Altenmuller 2014); 0 = each string's note starts and stops on its own", "Bow", 0, 1, 0, 0},
    {"Vibrato style", "0 = as set above (on every note past its delay); measured on recordings (research/violin/fits/vibrato_fit.py): 1 = slow melody (5.7 Hz, 23 cents as measured, from 0.08 s, built up in 0.15 s, every held note), 2 = swing fiddle (5.0 Hz, 16 cents, starting at a third of the note (0.2-0.7 s), built up in 0.4 s, only on notes of 0.6 s or more); rate and depth still scale with the controls above", "Left hand", 0, 2, 0, 1},
    {"Triple stops", "1 = a three-note chord sounds all at once: the bow pressed flat over the three strings (the middle one, pushed lowest, takes the most weight) a little nearer the fingerboard; a four-note chord breaks two and two, as fast as the note allows; 0 = rolled two strings at a time", "Left hand", 0, 1, 0, 1},
    {"Pure double stops", "0..1 = how far toward pure intervals (1 =) notes sounding together are tuned to pure intervals against the lowest one (thirds, sixths, tenths beatless: a major third 14 cents under equal temperament, a minor third 16 over; fifths 2 over), as violinists tune double stops; an open string stays put and its partner moves; 0 = equal temperament", "Left hand", 0, 1, 0, 1},
    {"Shifts", "1 = the left hand changes position when a stopped note is out of its reach (open strings and notes within a position need none); inside a slur on one string the old finger slides the hand's distance in the last 7-35 ms of the note before, the bow nearly off (fitted: Hahn's shifts are near-silent); at a bow change the shift is silent; 0 = the finger jumps", "Left hand", 0, 1, 0, 1},
    {"Chord strings", "1 = a bowed chord always lies on neighbouring strings, one note each (a score's or our own choice that skips a string, or doubles one, is placed again); 0 = as before", "Left hand", 0, 1, 0, 1},
    {"Bow position", "1 = where on the bow each stroke is played, frog to tip (strokes carry on from where the last one ended; a stroke after a rest starts where it has room): the arm's weight is heavy at the frog and light at the tip (a down-bow fades, an up-bow grows - Schoonderwaldt, Demoucron), the contact point on the string follows (nearer the bridge where the bow is heavy, keeping the same margin from a crushed sound), and a bow change at the frog bites harder than one at the tip (0 = the bow is the same everywhere)", "Bow", 0, 1, 0, 0},
    {"Body loss", "x the share of a string's energy the body takes at each reflection at the bridge (heavier strings, heavier bodies: set per instrument)", "Strings", .1, 10, 1, 0},
    {"String stiffness", "x the instrument's measured stiffness: its partials stretched sharp (a double bass's B ~ 1e-4 .. 1e-3, growing up the string; a violin's ~ 0)", "Strings", 0, 4, 1, 0},
    /* the ensemble player (SQTracker; all off by default, the approved voices are untouched) */
    {"Dynamic law", "a player holds the loudness the dynamic asks for: the output level follows velocity ^ Dynamic exponent (bowed: a closed loop on the bridge force with a step at each new dynamic; plucked: a step), and the bow's speed and force stay where the tone is clean (0 = the bow's own response: ~6 dB from pp to ff)", "Ensemble", 0, 1, 0, 0},
    {"Dynamic exponent", "level ~ velocity ^ this: 2 is ~18 dB from pp to ff (fitted so quartet recordings' loudness range, 16-24 dB, is matched)", "Ensemble", .5, 4, 2, 0},
    {"Dynamic level", "dB re the instrument's level at velocity 90 (the quartet's balance)", "Ensemble", -24, 24, 0, 0},
    {"Intonation scatter", "cents (rms): each note's pitch off equal temperament by a fixed random amount, a player's expressive intonation (real quartets: players' simultaneous intervals scatter 9-17 cents)", "Ensemble", 0, 30, 0, 0},
    {"Intonation drift", "cents (rms) over ~20 s: the player's tuning wanders slowly (stems of a recorded quartet: 4-7 cents)", "Ensemble", 0, 20, 0, 0},
    {"Player seed", "which random player this is (the scatter and drift differ by seed)", "Ensemble", 0, 99, 0, 0},
    {"Dynamic brightness", "dB per doubling of the dynamic (velocity) at the highs, a one-pole shelf at 1.5 kHz: a loud passage brighter, a soft one darker (the bow of the dynamic law is held in the clean regime, so its tone no longer changes with the level; recorded quartets: loud frames' centroid 100-350 Hz above soft ones', the share above 4 kHz 2-3.5 dB)", "Ensemble", 0, 8, 0, 0},
    {"Attack law", "a plain bowed note (a new stroke, not an accent, over 0.1 s long) swells in over this fraction of its length, at most 0.45 s: players ease a note on (recorded quartets' notes rise in 70 ms (Allegro) to 200 ms (Andante), the bare model's in 30). An envelope on the output, so the string itself starts as cleanly as before", "Ensemble", 0, .6, 0, 0},
    {"Bow noise", "dB re the signal: the hiss of hair on string, band-limited (400 Hz - 5 kHz) and following the signal's level, only while the bow is on a string (-60 = none; the model alone is 12-24 dB cleaner between the harmonics than Iowa's anechoic viola notes)", "Ensemble", -60, 0, -60, 0},
    {"Vibrato variety", "players don't vibrate every note the same: this share x 30% of long notes are played straight, the rest with 0.7-1.3 x the depth (recorded quartets' held notes carry vibrato 60-85% of the time, the model 95%)", "Ensemble", 0, 1, 0, 0},
    {"Mute floor", "dB the highs above the mute's corner keep (-120 = the 2-pole roll-off alone: 30+ dB down at 5 kHz; real practice mutes take the highs down ~6-12 dB above 3 kHz: -9)", "Ensemble", -120, 0, -120, 0},
    {"Ponticello contact", "the bow's distance from the bridge in sul ponticello, as a fraction of the string (0 = the old 0.026: ~11 dB more of the 3-12 kHz band than ordinary bowing, recordings of Beethoven Op. 131 and Janacek 1 show about 5-6 dB)", "Ensemble", 0, .12, 0, 0},
    {"Ponticello force", "bow force factor in sul ponticello (0 = the old 0.7)", "Ensemble", 0, 2, 0, 0},
    /* the bow's dynamics: how a player's bow speed, force and distance from the bridge follow the dynamic (velocity / 90) */
    {"Speed law", "bow speed ~ (velocity / 90) ^ this", "Bow", 0, 2, .6, 0},
    {"Force law", "bow force ~ (velocity / 90) ^ this", "Bow", 0, 3, .8, 0},
    {"Contact law", "the bow's distance from the bridge ~ (velocity / 90) ^ -this: louder, nearer the bridge (Schoonderwaldt 2009; 0 = the old "
     "gentle rule, 1 - .2 (velocity / 90 - 1))", "Bow", 0, 1.5, 0, 0},
    {"Dynamic timbre", "under the dynamic law: 1 = the bow still follows the three laws above (the tone darkens soft and brightens loud as "
     "a player's does; the loop then only trims the level), 0 = the bow stays at its mezzo-forte setting", "Ensemble", 0, 1, 0, 0},
    {"Contact follow", "the bow's distance from the bridge as the string is stopped shorter: the contact point x (open length / stopped length) ^ this "
     "(0 = a fixed fraction of the stopped string; 1 = a fixed distance from the bridge)", "Bow", 0, 3, 0, 0},
    {"Loss law", "dB a note's 15th harmonic loses per period in the string itself (0 = off: the ends' fixed low-pass). A real string's high "
     "partials are damped by its bending (Valette; Mansour, Woodhouse & Scavone 2016: a cello string's Q falls ~1/n^2, the same in harmonic "
     "numbers on every string, ~0.4 dB per period at the 15th) - so a low note is no brighter in its harmonics than a high one", "Strings", 0, 4, 0, 0},
    {"Loss length law", "the loss law x (open length / stopped length) ^ this: bending loss grows as the string is stopped shorter (2 = Valette's)", "Strings", 0, 3, 2, 0},
    {"Pizz loss law", "the loss law for plucked notes (0 = as bowed ones, -1 = none): a plucked string's upper partials die in its own damping, a bowed one's are "
     "renewed every period by the bow", "Strings", -1, 4, 0, 0},
    {"Pizz low-pass", "the bridge end's low-pass for plucked notes (0 = brightest, longest-ringing upper partials; -1 = as bowed notes: brightness, "
     "string damping and the loss law)", "Techniques", -1, .9, -1, 0},
    {"Pizz damping", "with a Pizz low-pass: the wound strings' extra low-pass for plucked notes (as String damping)", "Techniques", 0, 2, 0, 0},
    {"Pizz finger", "the stopping finger's low-pass on a plucked note (the pad's damping of the upper partials)", "Techniques", 0, .9, .25, 0},
    {"Contact max", "a soft ceiling on the contact point (fraction of the vibrating string) once Contact follow has moved it up the string: high "
     "positions keep the bow near the bridge (0 = none)", "Bow", 0, .45, 0, 0},
    /* a stroke's start as a gesture that relaxes into the held tone (research/strings/VIOLA_ATTACK_2026-11-10.md) */
    {"Start tilt", "a stroke starts with the bow tilted onto the hair's fingerboard-side edge and comes flat as the note is held: this share of "
     "the bridge-side edge's force is on the other edge at the start (0 = flat hair throughout; 1 = one edge, a point contact; needs a Bow width). "
     "Flat hair starts with longer scratchy transients than tilted hair (Schoonderwaldt, Guettler & Askenfelt 2003)", "Bow", 0, 1, 0, 0},
    {"Start settle", "ms: the start gesture (Start tilt, Start contact follow) holds for half of this from the stroke's start, then relaxes over "
     "this long - a short stroke is played on the start setting, a held note on the usual one", "Bow", 20, 2000, 300, 0},
    {"Start contact follow", "the Contact follow a stroke starts with, relaxing to Contact follow as the note is held (-1 = the same throughout)", "Bow", -1, 3, -1, 0},
    {"Start tilt dynamic", "the dynamic (velocity / 90) from which the Start tilt is whole; below it the tilt fades, to flat hair at half of it "
     "(0 = tilted at every dynamic). In this model a soft stroke on one edge is slow to speak (viola, pp: 26 ms and noisy against 12 ms flat), a "
     "mezzo-forte or loud one quicker and cleaner", "Bow", 0, 2, 0, 0},
    {"Bow noise law", "dB the Bow noise falls against the tone per doubling of the dynamic (0 = the same share at every dynamic). A real violin "
     "is 10-28 dB cleaner between its harmonics at ff than at pp (TU Berlin's anechoic notes, 1.5-6 kHz)", "Ensemble", 0, 20, 0, 0},
    {"Accent ease", "accented starts without the scratch: 1 = the extra bow force of an accent mostly gone (the dynamic law makes it loud), the note opens over "
     "40 ms, and the dynamic law does not turn the string up while it is still catching (0 = as before: that law amplified the scratch by ~6 dB)", "Ensemble", 0, 1, 0, 0},
};
/* the rocking bridge's lever arms, E A D G, normalized to a mean of 1: about the soundpost foot (the body modes) - each
 * string's bowing force along the bridge's arch at its notch (heights 33 mm, slopes +-20 / +-7 degrees, 0.5-34 mm from
 * the treble foot); about the bridge's waist (its own in-plane rocking, the bridge hill) - the outer strings' longer arms */
static const double RK_LOW[4] = {.88, .89, 1.01, 1.22}, RK_HILL[4] = {1.12, .88, .88, 1.12};
static const double DAMP_OFF[4] = {-.03, 0, .45, .75};   /* the bridge end's low-pass offsets (4x rate): wound D and G */
/* the body as the bridge feels it, bowing direction, bass corner: Hz, Q, effective mass (kg) - the signature modes of a
 * typical violin (A0, CBR, B1-, B1+, a few above) and the broad bridge hill; peak admittances 0.015-0.13 s/kg */
static const double BR_HZ[8] = {275, 405, 470, 540, 680, 850, 1050, 2500}, BR_Q[8] = {16, 35, 30, 35, 30, 25, 20, 2.5}, BR_M[8] = {.6, .35, .12, .08, .15, .13, .12, .008};
/* a double bass (3/4, orchestral steel strings at ~290 N, 1.06 m): its body's modes as the bridge feels them - the main air
 * resonance ~58 Hz, the main wood modes ~100-250 Hz, the bridge's rocking ~1 kHz - starting values for the fit to the Iowa
 * notes (research/bass); the masses ~10x a violin's, as its strings are ~10x heavier: the same loss per reflection */
#define SLAP_GAIN 48           /* the double bass's slap click, x a violin's snap (calibrated: research/bass/README.md) */
/* a viola (16", 0.37 m strings): its body's modes ~15% below a violin's (the main air resonance ~235 Hz), masses ~1.3x (its
 * strings are ~1.3-1.7x heavier): starting values for the fit to the Iowa notes (research/viola) */
static const double VA_HZ[8] = {235, 345, 400, 460, 580, 720, 900, 2100}, VA_Q[8] = {16, 35, 30, 35, 30, 25, 20, 2.5}, VA_M[8] = {.78, .45, .16, .1, .2, .17, .16, .01};
/* a cello (0.69 m strings): its body's modes ~0.38x a violin's (the main air resonance ~105 Hz, the wood modes ~150-400 Hz,
 * the bridge's rocking ~1 kHz), masses ~3.5x (its strings ~3-5x heavier): starting values for the fit to the Iowa notes */
static const double VC_HZ[8] = {105, 155, 180, 205, 260, 325, 400, 1000}, VC_Q[8] = {16, 35, 30, 35, 30, 25, 20, 2.5}, VC_M[8] = {2.1, 1.2, .42, .28, .52, .45, .42, .028};
static const double DB_HZ[8] = {58, 98, 128, 150, 196, 245, 320, 1000}, DB_Q[8] = {16, 30, 30, 30, 25, 25, 20, 2.5}, DB_M[8] = {6, 3.5, 1.2, .8, 1.5, 1.3, 1.2, .08};
/* an instrument of the violin family: what pf_fiddle and the player need to know about it */
typedef struct {
    double open[4];                     /* the open strings, MIDI, highest first */
    double z[4];                        /* their wave impedances, kg/s (0: the core's violin set) */
    double zr[4];                       /* the bow force per string, x the reference string's (heavier strings need more) */
    double length, dscale, hair, hand;  /* the vibrating length (m); distances along the string x this (the violin: 1); the bow's hair
                                         * (m); the hand's span, first to fourth finger at the nut (m; 0 = the violin's rule: a position
                                         * reaches 1 below its first finger to 6 above) */
    int stay;                           /* semitones up a string before the next string is taken */
    double bridge_loss;                 /* pf_fiddle's bridge loss per unit of string impedance */
    const double *br_hz, *br_q, *br_m;  /* the bridge's body modes */
    const pf_param_info *params;        /* its parameters (the defaults differ) */
    double bstiff[4];                   /* the open strings' inharmonicity B (f_n = n f0 sqrt(1 + B n^2)); stopped, B grows as 1 / length^2 */
    double snap_hz, snap_ms, snap_gain; /* the click of a string snapped against the fingerboard: its tone, length and level */
    int slap;                           /* a dead strike (PF_ART_DEAD) is the slap bassist's palm: the strings driven onto the fingerboard */
    int click_hp;                       /* the clicks' noise differenced (a hard clack, no thump through the body's low modes) */
    double cfollow;                     /* the contact point up the string: beta x (open length / stopped length)^cfollow - a player's bow stays
                                         * near one distance from the bridge, so beta grows as the string is stopped shorter (0 = a fixed
                                         * fraction of the stopped string, the violin's) */
    double dynref, dynbal;              /* the dynamic law's bridge-force level (RMS) at velocity 90 (0 = no law), and a multiplier on plucked notes' level (1 everywhere: plucked balance not fitted):
                                         * the instrument's place in the quartet (fitted so the sum matches the long-term spectrum of recorded quartets) */
} vprofile;
static pf_param_info DB_PARAMS[V_NPARAM], VA_PARAMS[V_NPARAM], VC_PARAMS[V_NPARAM];
static const vprofile VIOLIN = {{76, 69, 62, 55}, {0, 0, 0, 0}, {.965, 1, 1.197, 1.977}, .328, 1, .65, 0, 7, .04, BR_HZ, BR_Q, BR_M, PARAMS, {0, 0, 0, 0}, 2600, 2.5, 1, 0, 0, 0, .26, 1.3};
/* Z = T / (2 L f) at ~290 N: G 1.40, D 1.86, A 2.49, E 3.32 kg/s; the force re the D string; the hand spans a whole step at
 * the nut (1-2-4 fingering); strings a fourth apart, so a string is left after 4 semitones */
/* Z = T / (2 L f) on a 0.37 m string: A 70 N 0.215, D 54 N 0.248, G 52 N 0.359, C 56 N 0.579 kg/s; the force re the D string;
 * the violin's hand and string rules (fifths); the loss per reflection a violin's */
#ifndef VIOLA_CFOLLOW
#define VIOLA_CFOLLOW .7
#endif
#ifndef DYNBAL_VA
#define DYNBAL_VA 3.53  /* pass 2: 5.6 -> 3.53 (-4 dB: pizz mf 7.6 dB under arco mf; the listener preferred the four-viola Debussy before round 2 raised the viola pizz). plucked balance, round 2 (pizz mf = arco mf - 2 dB, 50 ms K-weighted peak): violin 1.3, viola 6.7 (its pizz was 18 dB under its arco), cello .13 (16 dB over), bass .62;
                        * 2026-10-04: viola 5.6, cello .14 keep that balance with the refitted viola / cello and their new bodies (research/strings/VIOLA_CELLO_FIT.md) */
#endif
static const vprofile VIOLA = {{69, 62, 55, 48}, {.215, .248, .359, .579}, {.867, 1, 1.448, 2.335}, .37, .37 / .328, .65, 0, 7, .031,
                               VA_HZ, VA_Q, VA_M, VA_PARAMS, {8e-5, 1.3e-4, 1.5e-4, 2.7e-4}, 2400, 2.5, 1, 0, 0, VIOLA_CFOLLOW, .447, DYNBAL_VA};   /* B: measured on
                                * violas (research/strings/VIOLA_CELLO_LITERATURE.md 2.1: A 6-10e-5, D 1.3e-4, G 1.4-1.6e-4, C 1.7-3.8e-4); x String stiffness, fitted on the Iowa pizzicato */   /* cfollow .5: the Iowa viola's high notes
                                * lose their harmonics above ~5 (beta ~.2 at C6), ours kept ten at a fixed beta .1 - a reedy plateau to 9 kHz
                                * (research/viola/README.md, 2026-10-03: A-string harmonics 12.1 -> 8.6 dB rms from Iowa's, E5 and up) */
/* Z = T / (2 L f) on a 0.69 m string: A 160 N 0.527, D 135 N 0.666, G 130 N 0.961, C 145 N 1.606 kg/s; the force re the D
 * string; the hand spans a minor third at the nut; a string left after 4 semitones (cellists cross early in the low positions) */
/* the cello's contact point follows the stopped length (cfollow 1.4: swept 0 .4 .7 1 1.3 1.6 2 against the Iowa cello's harmonics 1-12, mf, C3-B5: rms error 13.9 -> 5.4-6.2 dB;
 * above C4 the cello was in a rough regime (YIN aperiodicity .1-.24, harmonics 3-5 stronger than the fundamental: a nasal, reedy tone), now clean (.00-.04)) */
#ifndef CELLO_CFOLLOW
#define CELLO_CFOLLOW 1.4
#endif
static const vprofile CELLO = {{57, 50, 43, 36}, {.527, .666, .961, 1.606}, {.791, 1, 1.443, 2.411}, .69, .69 / .328, .62, .110, 4, .0115,
                               VC_HZ, VC_Q, VC_M, VC_PARAMS, {6e-5, 1.2e-4, 2.3e-4, 3.5e-4}, 1800, 3, 3, 0, 0, CELLO_CFOLLOW, 1.07, .14};   /* B: the Iowa cello's
                                                                                * plucked notes (C, G clear; D, A noisier) */
#ifndef DB_DYNREF
#define DB_DYNREF 3.0   /* the bass had no dynamic law (pp->ff 4.7 dB): the bridge-force level; 3.0 gives pp->ff 12.4 dB (swept 1, 3, 10: 10.1, 12.4, 12.3 dB; SYNTH_FIT.md) */
#endif
static const vprofile DOUBLEBASS = {{43, 38, 33, 28}, {1.40, 1.86, 2.49, 3.32}, {.753, 1, 1.339, 1.785}, 1.06, 1.06 / .328, .6, .116, 4, .0035,
                                    DB_HZ, DB_Q, DB_M, DB_PARAMS, {1e-4, 3e-4, 4e-4, 4e-4}, 1500, 5, SLAP_GAIN, 1, 1, 0, DB_DYNREF, .62};   /* B: the Iowa bass's plucked notes, partials 2-10
                                                                                * (research/bass: the 7th ~1% sharp on the open E) */
/* register balance under the dynamic law (round 2): a note's level (K-weighted, mf, dry) every 3 semitones, flattened: the cello was 17 dB quieter
 * at B4 than at C2 and the bass's E3 sat 10 dB down; each table is the dB to ADD at that sounding pitch (mean-preserving; research/quartets/SYNTH_FIT.md) */
static const float TILT_VC_P[14] = {36, 39, 42, 45, 48, 51, 54, 57, 60, 63, 66, 69, 72, 75}, TILT_VC_DB[14] = {-9.7f, -9.7f, -6.0f, -5.7f, -2.8f, -4.0f, -0.1f, 2.3f, 5.5f, 6.5f, 6.0f, 5.3f, 5.8f, 6.4f};
static const float TILT_VA_P[8] = {48, 54, 60, 66, 72, 78, 84, 90}, TILT_VA_DB[8] = {3.7f, 2.5f, 0.4f, -0.7f, 0.0f, -2.0f, -4.8f, -3.1f};   /* pass 2: the viola's register balance
                                                     * under the dynamic law toward Iowa's (70 % of the measured offsets; the listener: 'high viola still has issues') */
static const float TILT_DB_P[11] = {28, 31, 34, 37, 40, 43, 46, 49, 52, 55, 58}, TILT_DB_DB[11] = {1.2f, 1.5f, 0.0f, 1.0f, -2.2f, -1.4f, -4.6f, -1.2f, -0.4f, 2.7f, 3.0f};
static double reg_tilt_db(const vprofile *pr, double pitch)
{
    const float *P = 0, *D = 0; int n = 0;
    if (pr == &CELLO) { P = TILT_VC_P; D = TILT_VC_DB; n = 14; } else if (pr == &VIOLA) { P = TILT_VA_P; D = TILT_VA_DB; n = 8; } else if (pr == &DOUBLEBASS) { P = TILT_DB_P; D = TILT_DB_DB; n = 11; } else return 0;
    if (pitch <= P[0]) return D[0]; if (pitch >= P[n - 1]) return D[n - 1];
    int i = 0; while (i < n - 2 && pitch > P[i + 1]) i++;
    return D[i] + (D[i + 1] - D[i]) * (pitch - P[i]) / (P[i + 1] - P[i]);
}
#ifndef PZ_DYN
#define PZ_DYN .8      /* a plucked note's level follows velocity^(PZ_DYN x (exponent - 1)) x the pluck's own force^.8: pp->ff 16.6 dB (2.6 gave 35: round 2's first reading of 'pizz ff only 1 dB over mf' was an artefact of the compiler's expression ramp) */
#endif
#define MAXN 16384
#define BLOCK 32
#define OS 4                 /* the strings run at 4x the output rate: a high note's bow-to-bridge stretch is a few samples at 1x (buzz) */
#define TAPS 96              /* the decimator: a windowed sinc, cut at 0.45 of the output rate */
typedef struct { signed char string; int stroke, slur, dir, ends_stroke; double rate; double t0, t1; int bounce, nobow;
                 double s0, s1, bp0, bp1; int chg_in, chg_out;   /* bp0, bp1: the stroke's start and end on the hair (0 = frog, 1 = tip) */
                 double xo, xTo, xi, xTi; int xslur;
                 int triple; double cents, shift_t, shift_T, shift_to; double disp_a, disp_d; } vinfo;   /* triple stop: 1 outer, 2 middle string; pure-interval offset (cents); a shift: the next note's start, the glide's length, its pitch */   /* string crossings: the bow leaves this note's string (centre, duration) / arrives on it; in one stroke */       /* its stroke's span; a bow change on the string joins it to the previous / next stroke */
typedef struct { double amp, decay, hz, ph, tone, prev; unsigned rng; } vclick;    /* a knock: the stick, the fingerboard, the frog landing */
typedef struct {
    double sr, p[V_NPARAM];
    const pf_score *sc; int n; vinfo in[MAXN];
    pf_fiddle fid; long pos, total; int cur[4]; int first; int seeded[4];
    float buf[BLOCK * OS], hist[2 * TAPS]; double h[TAPS]; int hpos;   /* hist: the decimator's input twice over, so its taps read contiguously */
    double open[4]; int ends_set[4], struck[4]; vclick click[4]; int has_ctl[8];
    double mute, mute_target, mz1, mz2, mb[3], ma[2];   /* the mute: amount now and wanted, its low-pass state and coefficients */
    double fb_g, fb_hp, fb_x;                         /* force brightness: the shelf's gain now, its high-pass state and last input */
    const vprofile *pr;                               /* the instrument: violin, double bass */
    int ctl_last[8], ctl_next[8];                     /* ctl_at's place in the controls (time only moves forward between resets) */
    double memo[32][4]; int n_memo;                   /* stiff_coef's results by (f0, B): a design is the same every time it is asked */
    double rate_tab[MAXN]; int rate_n;                /* each note's vibrato rate factor, 1 + .06 sin(12.9898 i): filled once */
    double pmax[MAXN];                                /* the latest end among notes 0..i (assign's crossing search) */
    double lvk[4];                                    /* the dynamic (velocity / 90 x expression) of the note on each string */
    double rmp_now, rmp_prev;
    double rmp_t0[4], rmp_T[4];                      /* attack law: the swell-in of the note on each string (start, length; 0 = none) */
    double acc_t0; double db_g, db_hp, db_x, dyn_lv;               /* dynamic brightness: the shelf's gain now, its high-pass state and last input; the dynamic now */
    double nz_e, nz_g, nz_hp, nz_lp, nz_x, nz_f; unsigned nz_rng;   /* bow noise: the signal's smoothed power, its gate, the two filters' states, the generator */
    double agc_g, agc_e, agc_lv, pz_g, pz_gs; int dyn_mode;   /* the dynamic law: the bowed gain, the bridge force's smoothed power, the last dynamic; the plucked gain (target, smoothed); 1 bowed 2 plucked */
} pf_violin;

static unsigned long vsize(void) { return sizeof(pf_violin); }
static void apply_params(pf_violin *v)
{
    pf_fiddle_friction(&v->fid, v->p[V_MU_S], v->p[V_MU_D], v->p[V_V0], v->p[V_NOISE]);
    if (v->pr->z[0] > 0) pf_fiddle_strings(&v->fid, v->pr->z);
    pf_fiddle_brightness(&v->fid, v->p[V_BRIGHT]); pf_fiddle_impedance(&v->fid, v->p[V_IMPEDANCE]); pf_fiddle_bridge_loss(&v->fid, v->pr->bridge_loss * v->p[V_BODYLOSS]);
    pf_fiddle_torsion(&v->fid, v->p[V_TORSION], v->p[V_TSPEED], v->p[V_TLOSS]);
    pf_fiddle_coupling(&v->fid, v->p[V_COUPLE]);
    for (int k = 0; k < 4; k++) { double ab = v->fid.ab + DAMP_OFF[k] * v->p[V_DAMP]; pf_fiddle_damping(&v->fid, k, v->p[V_DAMP] > 0 ? (ab < 0 ? 0 : ab > .9 ? .9 : ab) : -1); }
    if (v->p[V_RESONANT] > 0) { double m[8]; for (int i = 0; i < 8; i++) m[i] = v->pr->br_m[i] / v->p[V_RESONANT]; if (v->p[V_HILL] != 1) m[7] /= v->p[V_HILL] > .01 ? v->p[V_HILL] : .01; pf_fiddle_bridge(&v->fid, 8, v->pr->br_hz, v->pr->br_q, m); }
    else pf_fiddle_bridge(&v->fid, 0, 0, 0, 0);
    pf_fiddle_thermal(&v->fid, v->p[V_THERMAL]); pf_fiddle_bow_width(&v->fid, v->p[V_WIDTH] * .001);
    if (v->p[V_ROCK] > 0 && v->p[V_RESONANT] > 0) {
        double lo[4], hi[4]; for (int k = 0; k < 4; k++) { lo[k] = 1 + v->p[V_ROCK] * (RK_LOW[k] - 1); hi[k] = 1 + v->p[V_ROCK] * (RK_HILL[k] - 1); }
        pf_fiddle_rocking(&v->fid, 1, lo, hi, lo, hi);
    } else pf_fiddle_rocking(&v->fid, 0, 0, 0, 0, 0);
}
static void decimator(pf_violin *v)
{
    double fc = .45 / OS, sum = 0;
    for (int k = 0; k < TAPS; k++) {
        double x = k - (TAPS - 1) / 2.0, w = .42 - .5 * cos(6.283185307179586 * k / (TAPS - 1)) + .08 * cos(12.566370614359172 * k / (TAPS - 1));
        v->h[k] = (fabs(x) < 1e-9 ? 2 * fc : sin(6.283185307179586 * fc * x) / (3.141592653589793 * x)) * w; sum += v->h[k];
    }
    for (int k = 0; k < TAPS; k++) v->h[k] /= sum;
    memset(v->hist, 0, sizeof v->hist); v->hpos = 0;
}
static void mute_coefs(pf_violin *v)            /* a 2-pole low-pass (RBJ, Q .6) at the mute's corner */
{
    double w = 6.283185307179586 * v->p[V_MUTE_HZ] / v->sr, al = sin(w) / (2 * .6), c = cos(w), a0 = 1 + al;
    v->mb[0] = (1 - c) / 2 / a0; v->mb[1] = (1 - c) / a0; v->mb[2] = v->mb[0]; v->ma[0] = -2 * c / a0; v->ma[1] = (1 - al) / a0;
}
static void init_as(void *self, double sr, const vprofile *pr)
{
    pf_violin *v = self; memset(v, 0, sizeof *v); v->sr = sr; v->pr = pr;
    for (int i = 0; i < V_NPARAM; i++) v->p[i] = pr->params[i].def;
    pf_fiddle_init(&v->fid, sr * OS); apply_params(v); decimator(v); mute_coefs(v);
    for (int k = 0; k < 4; k++) { v->cur[k] = -1; v->open[k] = pr->open[k]; }
}
static void vinit(void *self, double sr) { init_as(self, sr, &VIOLIN); }
static void db_params(void)                     /* the double bass's parameters: the violin's, with a bass's defaults and ranges */
{
    static int done; if (done) return; done = 1;
    for (int i = 0; i < V_NPARAM; i++) DB_PARAMS[i] = PARAMS[i];
    DB_PARAMS[V_FORCE] = (pf_param_info){"Bow force", "N at velocity 90 on the D string (the others scaled by their weight)", "Bow", .1, 20, 7, 0};   /* clean Helmholtz
                                                     * motion E1-G3 from ~6 to ~9 N, pressed by 13 N (~11x a violin: the strings' impedance) */
    DB_PARAMS[V_GAIN].min = -80; DB_PARAMS[V_GAIN].def = -52;   /* its bridge forces are ~10x a violin's, its body (doublebass-iowa) lifts 80-120 Hz
                                                     * ~17 dB, and a slap's click peaks high: a slapped line at velocity 90 peaks ~0.8 */
    /* the decays fitted to the Iowa double bass's plucked notes (research/bass/tools/fit_pizz.py: per string, median decay
     * Iowa / model, dB/s: G -30 / -22, D -38 / -31, A -34 / -35, E -36 / -34) */
    DB_PARAMS[V_BODYLOSS].def = 3; DB_PARAMS[V_PIZZ_RING].def = .98; DB_PARAMS[V_BRIGHT].def = .3; DB_PARAMS[V_RESONANT].def = .5;
    DB_PARAMS[V_PIZZ_FORCE].max = 30; DB_PARAMS[V_PIZZ_FORCE].def = 8;
    DB_PARAMS[V_PIZZ_POINT].min = .05; DB_PARAMS[V_PIZZ_POINT].max = .5; DB_PARAMS[V_PIZZ_POINT].def = .3;
}
static void dbinit(void *self, double sr) { db_params(); init_as(self, sr, &DOUBLEBASS); }
static void va_params(void)                     /* the viola's: the violin's, the bow force on its D string */
{
    static int done; if (done) return; done = 1;
    for (int i = 0; i < V_NPARAM; i++) VA_PARAMS[i] = PARAMS[i];
    VA_PARAMS[V_FORCE] = (pf_param_info){"Bow force", "N at velocity 90 on the D string (the others scaled by their weight)", "Bow", .05, 4, .72, 0};   /* the violin's
                                                     * .5 N on its A string x the impedances' ratio (.248 / .173) */
    VA_PARAMS[V_PIZZ_RELEASE].def = 3; VA_PARAMS[V_PIZZ_POINT].def = .1; VA_PARAMS[V_PIZZ_RING].def = .98;   /* refitted 2026-10-04 on the 96 kHz-corrected Iowa notes (the first fit, release .1, chased the
                                                     * wrong-rate data and left a bright, buzzing comb: harmonics 4-10 15-25 dB too strong below B3): harmonics 2-10 of C3-B4 within 2.8-8.8 dB rms
                                                     * of Iowa's (build/synth-night/an/pizzfit.py); decays -63 / -110 dB/s vs Iowa's -65 / -124 */
    VA_PARAMS[V_CFOLLOW].def = VIOLA_CFOLLOW;
    VA_PARAMS[V_STIFF].def = 0;                    /* (until fitted: the viola had no stiffness) */
    VA_PARAMS[V_GAIN].def = -16.5;                   /* through its fitted body (viola-iowa2) a bowed line at velocity 85 peaks ~ -6 dBFS
                                                     * (-24 through the first body, viola-iowa, whose wrongly fitted lows carried 7.5 dB) */
    /* fitted 2026-10-04 to every measured Iowa MIS viola note (96 kHz-corrected viola runs; the two mics power-averaged), held-out source residual
     * and the pp/mf/ff level and brightness steps; checked on the TU Berlin anechoic viola (32-mic sphere): research/strings/VIOLA_CELLO_FIT.md */
    VA_PARAMS[V_TSPEED].def = 5.4;   /* Torsional speed */
    VA_PARAMS[V_CONTACT].def = 0.0837;   /* Contact point */
    VA_PARAMS[V_CFOLLOW].def = 0.2431;   /* Contact follow */
    VA_PARAMS[V_WIDTH].def = 2.2734;   /* Bow width */
    VA_PARAMS[V_V0].def = 0.0365;   /* Friction speed */
    VA_PARAMS[V_DAMP].def = 0.6444;   /* String damping */
    VA_PARAMS[V_BRIGHT].def = 0.9349;   /* Brightness */
    VA_PARAMS[V_SPEXP].def = 1.3387;   /* Speed law */
    VA_PARAMS[V_FOEXP].def = 1.0894;   /* Force law */
    VA_PARAMS[V_FORCE].def = 0.788;   /* Bow force */
    VA_PARAMS[V_TORSION].def = 3.3987;   /* Torsion */
    VA_PARAMS[V_LOSS].def = 0.196;   /* Loss law */
    VA_PARAMS[V_FBRIGHT].def = 4;   /* Force brightness */
    VA_PARAMS[V_PIZZ_POINT].def = 0.1;   /* Pizz point */
    VA_PARAMS[V_PIZZ_RELEASE].def = 3;   /* Pizz release */
    VA_PARAMS[V_PIZZ_RING].def = 0.99;   /* Pizz ring */
    VA_PARAMS[V_PZAB].def = 0; VA_PARAMS[V_PZDAMP].def = .082; VA_PARAMS[V_PZFINGER].def = .41; VA_PARAMS[V_PIZZ_RING].def = .971; VA_PARAMS[V_PIZZ_RELEASE].def = 3; VA_PARAMS[V_PIZZ_POINT].def = .1005;   /* pass 2: plucked notes' own damping (not the bowed fit's loss law and wound-string damping) */
    VA_PARAMS[V_DYNTIM].def = 1;   /* Dynamic timbre */
    VA_PARAMS[V_GAIN].def = -17.7;   /* a bowed line at velocity 85 peaks ~ -6 dBFS through viola-iowa3 */
    VA_PARAMS[V_DYNREF].def = 1.0;   /* SQTracker's level kept: the K-weighted level of the 8 reference movements' viola parts as before (-33.5 dB) */
}
static void vainit(void *self, double sr) { va_params(); init_as(self, sr, &VIOLA); }
static void vc_params(void)                     /* the cello's: the violin's, with a cello's forces, pluck and range */
{
    static int done; if (done) return; done = 1;
    for (int i = 0; i < V_NPARAM; i++) VC_PARAMS[i] = PARAMS[i];
    VC_PARAMS[V_FORCE] = (pf_param_info){"Bow force", "N at velocity 90 on the D string (the others scaled by their weight)", "Bow", .1, 10, 1.9, 0};   /* the violin's
                                                     * .5 N on its A string x the impedances' ratio (.666 / .173) */
    VC_PARAMS[V_PIZZ_FORCE].max = 12; VC_PARAMS[V_PIZZ_FORCE].def = 2.5;
    VC_PARAMS[V_PIZZ_POINT].max = .4; VC_PARAMS[V_PIZZ_POINT].def = .18;
    /* fitted to the Iowa cello's mezzo-forte arco notes (research/cello/fit_bowing.py): the violin's settings put the low strings (C2 to G3)
     * in a rough bowing regime (up to 56% of the energy outside the harmonic series, now about 10%) */
    VC_PARAMS[V_FORCE].def = .79; VC_PARAMS[V_CONTACT].def = .0416; VC_PARAMS[V_BRIGHT].def = .7; VC_PARAMS[V_TORSION].def = 4.72; VC_PARAMS[V_SPEED].def = .416;
    VC_PARAMS[V_BODYLOSS].def = 1.19; VC_PARAMS[V_RESONANT].def = .354; VC_PARAMS[V_V0].def = .118;   /* fitted over pitches C2-E4 at velocities 50, 74, 100 */
    VC_PARAMS[V_CFOLLOW].def = CELLO_CFOLLOW;
    VC_PARAMS[V_GAIN].min = -60; VC_PARAMS[V_GAIN].def = -31;   /* through its fitted body (cello-iowa) a bowed line at velocity 85 peaks ~ -6 dBFS */
    /* fitted 2026-10-04 to every measured Iowa MIS cello note (the two mics power-averaged), held-out source residual
     * and the pp/mf/ff level and brightness steps; checked on the TU Berlin anechoic cello (32-mic sphere): research/strings/VIOLA_CELLO_FIT.md */
    VC_PARAMS[V_TSPEED].def = 5.4;   /* Torsional speed */
    VC_PARAMS[V_CONTACT].def = 0.0438;   /* Contact point */
    VC_PARAMS[V_CFOLLOW].def = 1.4549;   /* Contact follow */
    VC_PARAMS[V_WIDTH].def = 0.4512;   /* Bow width */
    VC_PARAMS[V_V0].def = 0.1894;   /* Friction speed */
    VC_PARAMS[V_DAMP].def = 0.0864;   /* String damping */
    VC_PARAMS[V_BRIGHT].def = 0.6031;   /* Brightness */
    VC_PARAMS[V_NOISE].def = 0.1332;   /* Rosin noise */
    VC_PARAMS[V_BODYLOSS].def = 1.3056;   /* Body loss */
    VC_PARAMS[V_SPEXP].def = 0.9429;   /* Speed law */
    VC_PARAMS[V_FOEXP].def = 1.0369;   /* Force law */
    VC_PARAMS[V_FORCE].def = 0.9067;   /* Bow force */
    VC_PARAMS[V_TORSION].def = 3.3858;   /* Torsion */
    VC_PARAMS[V_TLOSS].def = 0.2822;   /* Torsional loss */
    VC_PARAMS[V_PIZZ_POINT].def = 0.3824;   /* Pizz point */
    VC_PARAMS[V_PIZZ_RELEASE].def = 0.1599;   /* Pizz release */
    VC_PARAMS[V_PIZZ_RING].def = 0.997;   /* Pizz ring */
    VC_PARAMS[V_PZLOSS].def = 0.1525;   /* Pizz loss law */
    /* pass 2 (2026-10-04, the listener: the old pizz was closer to Iowa, low notes 'not very good', the top note worse): plucked notes get their own
     * damping (fitted on an ear-oriented measure: third octaves in 0-30 / 30-100 / 100-300 / 300-700 ms after the pluck, research/strings/VIOLA_CELLO_FIT.md
     * pass 2), the wide-bow model off (it delayed low notes' Helmholtz start by ~170 ms) and the loss law on (the low notes' 2-3 kHz excess) */
    VC_PARAMS[V_PZAB].def = .03; VC_PARAMS[V_PZDAMP].def = 0; VC_PARAMS[V_PZFINGER].def = .08; VC_PARAMS[V_PIZZ_RING].def = .995; VC_PARAMS[V_PIZZ_RELEASE].def = .05; VC_PARAMS[V_PIZZ_POINT].def = .293;
    VC_PARAMS[V_WIDTH].def = 0; VC_PARAMS[V_LOSS].def = .3;
    VC_PARAMS[V_STIFF].def = 0.15;   /* String stiffness */
    VC_PARAMS[V_FBRIGHT].def = 3;   /* Force brightness */
    VC_PARAMS[V_DYNTIM].def = 1;   /* Dynamic timbre */
    VC_PARAMS[V_GAIN].def = -31.7;   /* a bowed line at velocity 85 peaks ~ -6 dBFS through cello-iowa3 */
    VC_PARAMS[V_DYNREF].def = -2.3;   /* SQTracker's level kept: the cello parts' K-weighted level as before (-48.4 dB) */
}
static void vcinit(void *self, double sr) { vc_params(); init_as(self, sr, &CELLO); }
static int vpcount(void) { return V_NPARAM; }
static const pf_param_info *vpinfo(int i) { return i >= 0 && i < V_NPARAM ? &PARAMS[i] : 0; }
static const pf_param_info *dbpinfo(int i) { db_params(); return i >= 0 && i < V_NPARAM ? &DB_PARAMS[i] : 0; }
static const pf_param_info *vapinfo(int i) { va_params(); return i >= 0 && i < V_NPARAM ? &VA_PARAMS[i] : 0; }
static const pf_param_info *vcpinfo(int i) { vc_params(); return i >= 0 && i < V_NPARAM ? &VC_PARAMS[i] : 0; }
static double vget(const void *self, int i) { const pf_violin *v = self; return i >= 0 && i < V_NPARAM ? v->p[i] : 0; }
static void vset(void *self, int i, double x)
{
    pf_violin *v = self; if (i < 0 || i >= V_NPARAM) return;
    const pf_param_info *pi = &v->pr->params[i]; if (x < pi->min) x = pi->min; if (x > pi->max) x = pi->max;
    v->p[i] = x; apply_params(v); mute_coefs(v);
}
static int slurred(int art) { return art == PF_ART_HAMMER_ON || art == PF_ART_PULL_OFF || art == PF_ART_SLIDE || art == PF_ART_TIE; }
/* a shift's slide, fitted to Hilary Hahn's slurred leaps in Paganini's Caprice 24 (variation 4: energy between the two notes
 * 45 ms before the upper one, research/violin/fits/README.md): quick, the bow nearly off the string through it */
#define BOWPOS_F .6           /* the force from frog to tip at full strength: x1.3 ... x0.7 - the direction from Demoucron 2008 (~1 N at the tip takes
                                 * ~10 N at the index finger) and Schoonderwaldt 2009 (a crescendo is natural on an up-bow); the size fitted (the option's value) */
#define BOWPOS_B .6           /* a stroke's bite: x(1 + .6) at the frog ... x(1 - .6) at the tip (Demoucron 2008, Fig. 6.16: ~1 N peaks at bow changes at the frog) */
#define SHIFT_T0 .007
#define SHIFT_T1 .0015
#define SHIFT_EASE .7
static int plucked(int art) { return art == PF_ART_PIZZ || art == PF_ART_SNAP_PIZZ || art == PF_ART_LH_PIZZ; }
/* a player's expressive intonation (Intonation scatter / drift): each note a fixed random number of cents off, and the whole tuning wandering slowly.
 * Fitted to the stems of a recorded quartet (research/quartets/SYNTH_FIT.md): notes' deviation from equal temperament sd 10-16 cents (p10..p90
 * +-14), the tuning's 20 s drift sd 4-7 cents; the same players' simultaneous intervals sit close to equal temperament (thirds 4-5 cents flat,
 * not the 14 of just intonation), scattered 9-17 cents. Deterministic: the same note and seed give the same cents. */
static double hash01(unsigned a, unsigned b)
{
    unsigned h = a * 2654435761u ^ (b * 40503u + 0x9e3779b9u); h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
    return (h >> 8) / 16777216.0;
}
static double intonation(const pf_violin *v, int i, double t)
{
    unsigned seed = (unsigned)v->p[V_PSEED]; double c = 0;
    if (v->p[V_SCATTER] > 0) {
        double g = (hash01((unsigned)i, seed * 7 + 1) + hash01((unsigned)i, seed * 7 + 2) + hash01((unsigned)i, seed * 7 + 3) - 1.5) * 2;   /* sd 1, within +-3 */
        if (g > 2.2) g = 2.2; if (g < -2.2) g = -2.2;
        c += g * v->p[V_SCATTER];
    }
    if (v->p[V_DRIFT] > 0) {
        static const double HZ[3] = {.021, .037, .061}, AMP[3] = {1, .8, .6};   /* rms 1: sum of amp^2 / 2 */
        double d = 0; for (int k = 0; k < 3; k++) d += AMP[k] * sin(6.283185307179586 * (HZ[k] * t + hash01(seed * 13 + (unsigned)k, 77)));
        c += d * v->p[V_DRIFT];
    }
    return c;
}
static int unbowed(int art) { return plucked(art) || art == PF_ART_COL_LEGNO; }     /* no bow stroke: plucked, or struck with the stick */
static double ctl_at_v(pf_violin *v, int kind, double t, double dflt)   /* ctl_at, resuming its scan where the last call stopped (t never
                                                                       * goes back between resets): the same arithmetic, so the same values */
{
    const pf_control *C = v->sc->controls; int n = v->sc->n_controls, last = v->ctl_last[kind], j = v->ctl_next[kind];
    if (j < 0) j = last + 1;
    for (; j < n; j++) {
        if (C[j].kind != kind) continue;
        if (C[j].t > t) { v->ctl_last[kind] = last; v->ctl_next[kind] = j; if (last < 0) return C[j].value; double a = (t - C[last].t) / (C[j].t - C[last].t + 1e-12); return C[last].value + a * (C[j].value - C[last].value); }
        last = j;
    }
    v->ctl_last[kind] = last; v->ctl_next[kind] = n;
    return last < 0 ? dflt : C[last].value;
}

/* strings, strokes, directions */
static double harmonic_interval(double touch)      /* touched this many semitones above the open (or stopped) note: the harmonic it sounds, in semitones */
{
    if (touch <= 0) touch = 12;
    double x = 1 - pow(2, -touch / 12); int h = (int)lrint(x <= .5 ? 1 / x : 1 / (1 - x)); if (h < 2) h = 2;
    return 12 * log2((double)h);
}
static double sounding_of(const pf_note *n)       /* a harmonic's pitch is what sounds; the string and finger need the stopped one */
{
    if (n->articulation == PF_ART_ART_HARMONIC) return n->pitch - harmonic_interval(n->art_param > 0 ? n->art_param : 5);
    return n->pitch;
}
static double ap_delay(double a, double w)           /* a first-order allpass's phase delay, samples */
{
    double nr = a + cos(w), ni = -sin(w), dr = 1 + a * cos(w), di = -a * sin(w);
    return -(atan2(ni, nr) - atan2(di, dr)) / w;
}
static double stretch7(double a, double f0, double sr, int M)   /* the 7th partial over 7 x the 1st, a loop with M allpasses */
{
    double T0 = sr / f0, N0 = T0 - M * ap_delay(a, 6.283185307179586 / T0), w[2]; int ns[2] = {1, 7};   /* compensated at the fundamental */
    if (N0 < .5 * T0) return 1e9;
    for (int q = 0; q < 2; q++) { double om = 6.283185307179586 * ns[q] / T0; for (int it = 0; it < 40; it++) om = 6.283185307179586 * ns[q] / (N0 + M * ap_delay(a, om)); w[q] = om; }
    return w[1] / (7 * w[0]);
}
static double stiff_coef(double f0, double sr, int M, double B)  /* the coefficient that stretches partial 7 by sqrt(1 + 49 B) */
{
    double target = sqrt(1 + 49 * B), lo = -.9995, hi = -1e-5;
    for (int it = 0; it < 48; it++) { double a = .5 * (lo + hi); if (stretch7(a, f0, sr, M) < target) hi = a; else lo = a; }
    return .5 * (lo + hi);
}
static void assign(pf_violin *v)
{
    const pf_note *N = v->sc->notes; int stroke = -1, prev_string = 1, prev_dir = -1, bounce = 0; double group_t = -1e9;
    for (int k = 0; k < 4; k++) v->open[k] = v->sc->tuning && v->sc->n_strings == 4 ? v->sc->tuning[k] : v->pr->open[k];
    for (int i = 0; i < v->n; i++) {
        int k = -1; double pitch = sounding_of(&N[i]);
        if (N[i].string >= 1 && N[i].string <= 4) k = N[i].string - 1;
        else if (N[i].articulation == PF_ART_HARMONIC) {   /* a natural harmonic: the string whose open pitch plus the touched node's harmonic sounds it */
            double best = 1e9; for (int s2 = 0; s2 < 4; s2++) { double e = fabs(N[i].pitch - v->open[s2] - harmonic_interval(N[i].art_param)); if (e < best) { best = e; k = s2; } }
        }
        else {
            /* the lowest position that reaches it; the previous string if it can (within 7 semitones of its open) */
            double pos_prev = pitch - v->open[prev_string];
            if (pos_prev >= 0 && pos_prev <= v->pr->stay) k = prev_string;
            else { for (int s = 0; s < 4; s++) if (pitch >= v->open[s] - .01) { k = s; break; } if (k < 0) k = 3; }
        }
        int dstop = fabs(N[i].start - group_t) < .006;
        if (dstop) {                        /* a double stop: the next string down from the group's previous note */
            int pk = v->in[i - 1].string - 1; if (k <= pk) k = pk + 1 <= 3 ? pk + 1 : pk;
        }
        if (!dstop) group_t = N[i].start;
        int nobow = unbowed(N[i].articulation) || (v->pr->slap && N[i].articulation == PF_ART_DEAD);
        int same = N[i].flags & PF_FLAG_SAME_BOW, newstroke = !(dstop || (i > 0 && (slurred(N[i].articulation) || same)));
        if (nobow) { v->in[i].stroke = stroke < 0 ? 0 : stroke; v->in[i].dir = prev_dir; v->in[i].slur = 0; }
        else {
            if (newstroke) { stroke++; bounce = 0; } else if (!dstop) bounce++;
            v->in[i].stroke = stroke < 0 ? 0 : stroke; v->in[i].slur = !newstroke && !dstop;
            if (newstroke) prev_dir = N[i].flags & PF_FLAG_DOWN_BOW ? 1 : N[i].flags & PF_FLAG_UP_BOW ? -1 : -prev_dir;   /* marks, else alternate */
            v->in[i].dir = prev_dir;
        }
        v->in[i].string = (signed char)(k + 1); v->in[i].nobow = nobow; v->in[i].bounce = bounce;
        if (i >= v->rate_n) { for (int r = v->rate_n; r <= i; r++) v->rate_tab[r] = 1 + .06 * sin(r * 12.9898); v->rate_n = i + 1; }
        v->in[i].rate = v->rate_tab[i];
        v->in[i].t0 = N[i].start; v->in[i].t1 = N[i].end;
        prev_string = k;
    }
    for (int i = 0; v->p[V_CHORDFIX] > 0 && i < v->n;) {   /* a bowed chord must lie on neighbouring strings, one note each (a bow can't skip one):
                                           * if its strings don't (given so in the score, or its notes listed low to high), place it
                                           * again - highest note on the string that keeps every note lowest on the fingerboard */
        int j = i; while (j + 1 < v->n && fabs(N[j + 1].start - N[i].start) < .006) j++;
        int g[4], m = 0; for (int q = i; q <= j && m < 4; q++) if (!v->in[q].nobow) g[m++] = q;
        if (m >= 2) {
            for (int a = 0; a < m; a++) for (int b2 = a + 1; b2 < m; b2++) if (sounding_of(&N[g[b2]]) > sounding_of(&N[g[a]])) { int x = g[a]; g[a] = g[b2]; g[b2] = x; }   /* highest first */
            int ok = 1, top = v->in[g[0]].string - 1;
            for (int a = 0; a < m; a++) { int s = v->in[g[a]].string - 1; if (s != top + a || sounding_of(&N[g[a]]) < v->open[s] - .01) ok = 0; }
            if (!ok) {
                int best = -1; double bc = 1e9;
                for (int s0 = 0; s0 + m - 1 <= 3; s0++) {
                    double c = 0; int fit = 1;
                    for (int a = 0; a < m; a++) { double d = sounding_of(&N[g[a]]) - v->open[s0 + a]; if (d < -.01 || d > 14) fit = 0; c += d; }
                    if (fit && c < bc) { bc = c; best = s0; }
                }
                if (best >= 0) for (int a = 0; a < m; a++) v->in[g[a]].string = (signed char)(best + a + 1);
            }
        }
        i = j + 1;
    }
    for (int i = 0; i < v->n; i++) { v->in[i].triple = 0; v->in[i].cents = 0; v->in[i].shift_T = 0; v->in[i].disp_a = 0; }
    for (int i = 0; i < v->n; i++) {                /* stiffness: each note's allpass coefficient, its B grown as the stopped length shrinks */
        int k = v->in[i].string - 1; double B = v->pr->bstiff[k] * v->p[V_STIFF];
        if (B <= 0 || !plucked(N[i].articulation)) continue;   /* plucked notes only: bowed, the stiff loop drove the low strings sharp and
                                                                   * rough (E1 +28 c) - a player's ear and the bow's flattening are not modelled */
        double st = sounding_of(&N[i]) - v->open[k]; B *= pow(2, 2 * (st > 0 ? st : 0) / 12);
        double f0 = 440 * pow(2, (sounding_of(&N[i]) - 69) / 12);
        int hit = -1; for (int c = 0; c < v->n_memo && c < 32; c++) if (v->memo[c][0] == f0 && v->memo[c][1] == B) { hit = c; break; }
        if (hit >= 0) { v->in[i].disp_a = v->memo[hit][2]; v->in[i].disp_d = v->memo[hit][3]; continue; }
        v->in[i].disp_a = stiff_coef(f0, v->sr * OS, 4, B); v->in[i].disp_d = 4 * ap_delay(v->in[i].disp_a, 6.283185307179586 * f0 / (v->sr * OS));
        double *m = v->memo[v->n_memo++ % 32]; m[0] = f0; m[1] = B; m[2] = v->in[i].disp_a; m[3] = v->in[i].disp_d;
    }
    if (v->p[V_PURE] > 0) for (int i = 0; i < v->n;) {   /* pure double stops: each note against the group's lowest (5-limit just intervals) */
        static const double JUST[12] = {0, 0, 0, 15.64, -13.69, -1.96, 0, 1.96, 13.69, -15.64, 0, 0};
        int j = i; while (j + 1 < v->n && fabs(N[j + 1].start - N[i].start) < .006) j++;
        if (j > i) {
            int lo = i; for (int q = i; q <= j; q++) if (sounding_of(&N[q]) < sounding_of(&N[lo])) lo = q;
            int lo_open = fabs(sounding_of(&N[lo]) - v->open[v->in[lo].string - 1]) < .25;
            for (int q = i; q <= j; q++) if (q != lo) {
                double c = JUST[((int)lrint(sounding_of(&N[q]) - sounding_of(&N[lo])) % 12 + 12) % 12]; c *= v->p[V_PURE];   /* a blend: 1 = just, 0 = equal */
                int open = fabs(sounding_of(&N[q]) - v->open[v->in[q].string - 1]) < .25;
                if (!open) v->in[q].cents = c; else if (!lo_open) v->in[lo].cents = -c;   /* an open string can't move: its partner does */
            }
        }
        i = j + 1;
    }
    if (v->p[V_SHIFT] > 0) {   /* shifts: the left hand moves to a new position when a stopped note is out of its reach (first finger P
                                * semitones above the nut on every string; it reaches P - 1 ... P + 6, the fourth finger's extension).
                                * The old finger slides the hand's distance on its string: heard only when the new note follows in the
                                * same bow on the same string - at a bow change the bow hides it; an open string needs no hand */
        double P = 2; int last = -1;
        for (int j = 0; j < v->n; j++) {
            if (plucked(N[j].articulation) && N[j].articulation != PF_ART_LH_PIZZ) { last = -1; continue; }
            if (N[j].articulation == PF_ART_HARMONIC) continue;
            double s = sounding_of(&N[j]) - v->open[v->in[j].string - 1];
            if (s < .25) continue;
            double top = P + 6;                         /* the highest note the hand reaches: the violin's rule, or a span in metres */
            if (v->pr->hand > 0) { double r = pow(2, -P / 12) - v->pr->hand / v->pr->length; top = r > .05 ? -12 * log2(r) : 99; }
            if (s >= P - 1.01 && s <= top + .01) { last = j; continue; }
            double P2 = s - (v->pr->hand > 0 ? 1 : 2), dP; if (P2 < 1) P2 = 1; dP = P2 - P; P = P2;
            if (last >= 0 && v->in[j].slur && v->in[j].string == v->in[last].string && N[j].start > N[last].start + .006
                && N[j].start < N[last].end + .08 && N[j].start > N[last].end - .03) {
                double T = SHIFT_T0 + SHIFT_T1 * fabs(dP); if (T > .035) T = .035; if (T > .5 * (N[last].end - N[last].start)) T = .5 * (N[last].end - N[last].start);
                v->in[last].shift_t = N[j].start; v->in[last].shift_T = T; v->in[last].shift_to = sounding_of(&N[last]) + dP;
            }
            last = j;
        }
    }
    for (int i = 0; i < v->n;) {          /* chords of three or four: the bow takes two strings at a time, low to high */
        int j = i; while (j + 1 < v->n && fabs(N[j + 1].start - N[i].start) < .006) j++;
        int m = j - i + 1;
        if (m >= 3 && !unbowed(N[i].articulation)) {
            int idx[4], c = 0; for (int q = i; q <= j && c < 4; q++) idx[c++] = q;
            for (int a = 0; a < c; a++) for (int b2 = a + 1; b2 < c; b2++) if (v->in[idx[b2]].string > v->in[idx[a]].string) { int t = idx[a]; idx[a] = idx[b2]; idx[b2] = t; }   /* lowest string first */
            double roll = v->p[V_ROLL] * .001;
            if (v->p[V_TRIPLE] > 0 && c == 3) { v->in[idx[0]].triple = v->in[idx[2]].triple = 1; v->in[idx[1]].triple = 2; i = j + 1; continue; }   /* all three at once */
            if (v->p[V_TRIPLE] > 0) { double d = N[i].end - N[i].start; if (roll > .25 * d) roll = .25 * d; }   /* a quick break */
            v->in[idx[0]].t1 = N[i].start + roll; if (c == 4) v->in[idx[1]].t1 = N[i].start + roll;
            for (int q = c == 4 ? 2 : 2; q < c; q++) v->in[idx[q]].t0 = N[i].start + .6 * roll;
        }
        i = j + 1;
    }
    for (int i = 0; i < v->n; i++) {      /* does the bow lift at this note's end? not if a slurred note follows at once */
        int lift = 1;
        for (int j = i + 1; j < v->n && v->sc->notes[j].start < N[i].end + .05; j++) if (v->in[j].stroke == v->in[i].stroke && !v->in[j].nobow) { lift = 0; break; }
        v->in[i].ends_stroke = lift;
    }
    for (int i = 0; i < v->n; i++) { v->in[i].s0 = v->in[i].t0; v->in[i].s1 = v->in[i].t1; v->in[i].chg_in = v->in[i].chg_out = 0; }
    for (int g = 0, i = 1; i <= v->n; i++) {    /* each stroke's span: its first bowed note's start to its last one's end */
        if (i < v->n && v->in[i].stroke == v->in[g].stroke) continue;
        double s0 = 1e9, s1 = -1e9;
        for (int j = g; j < i; j++) if (!v->in[j].nobow) { if (v->in[j].t0 < s0) s0 = v->in[j].t0; if (v->in[j].t1 > s1) s1 = v->in[j].t1; }
        for (int j = g; j < i; j++) if (!v->in[j].nobow) { v->in[j].s0 = s0; v->in[j].s1 = s1; }
        g = i;
    }
    for (int i = 0; i < v->n; i++) v->in[i].bp0 = v->in[i].bp1 = .5;
    if (v->p[V_BOWPOS] > 0) {                  /* where on the bow: each stroke carries on from where the last ended, travelling
                                                * speed x duration of hair (down-bow toward the tip); after a rest the player may
                                                * set the bow down where the stroke has room; it never runs off either end */
        double pos = .1, last_end = -1e9; int last_stroke = -1;
        for (int i = 0; i < v->n; i++) {
            if (v->in[i].nobow || v->in[i].stroke == last_stroke) continue;
            int st = v->in[i].stroke, dir = v->in[i].dir; double sd = v->in[i].s1 - v->in[i].s0, lv = (N[i].velocity > 1 ? N[i].velocity : 1) / 90;
            double L = v->p[V_SPEED] * pow(lv, .6) * sd / v->pr->hair; if (L > .9) L = .9;
            if (v->in[i].s0 - last_end > .3) pos = dir > 0 ? (pos < .5 ? pos : .1) : (pos > .5 ? pos : .9);   /* a lift: down-bows from the lower half, up-bows from the upper */
            if (dir > 0 && pos + L > .97) pos = .97 - L; if (dir < 0 && pos - L < .03) pos = .03 + L;
            double end = pos + dir * L;
            for (int j = i; j < v->n && N[j].start < v->in[i].s1 + .01; j++) if (v->in[j].stroke == st) { v->in[j].bp0 = pos; v->in[j].bp1 = end; }
            pos = end; last_end = v->in[i].s1; last_stroke = st;
        }
    }
    for (int i = 0; i < v->n; i++) { v->in[i].xo = v->in[i].xTo = v->in[i].xi = v->in[i].xTi = 0; v->in[i].xslur = 0; }
    for (int i = 0; i < v->n; i++) v->pmax[i] = i && v->pmax[i - 1] > N[i].end ? v->pmax[i - 1] : N[i].end;
    for (int i = 0; i < v->n; i++) {            /* string crossings: the next bowed note, on another string, as this one ends */
        if (v->in[i].nobow) continue;
        int j = i + 1; while (j < v->n && (v->in[j].nobow || N[j].start < N[i].start + .006)) j++;
        if (j >= v->n || N[j].start > N[i].end + .06 || N[j].start < N[i].end - .03 || v->in[j].string == v->in[i].string) continue;
        int busy_to = 0, busy_from = 0;             /* the arriving string is already bowed (a double stop going on), or the leaving one goes on */
        int lo = 0, hi = v->n;                      /* skip the notes that can be neither: ended by then and not starting with it */
        while (lo < hi) { int m = (lo + hi) / 2; if (v->pmax[m] <= N[j].start - .06) lo = m + 1; else hi = m; }
        int qa = lo; lo = 0; hi = v->n;
        while (lo < hi) { int m = (lo + hi) / 2; if (N[m].start < N[j].start - .03) lo = m + 1; else hi = m; }
        int q0 = qa < lo ? qa : lo;                 /* (the flags only collect: the same result as a scan from 0) */
        for (int q = q0; q < v->n && N[q].start < N[j].start + .07; q++) {
            if (q == i || q == j || v->in[q].nobow) continue;
            if (v->in[q].string == v->in[j].string && N[q].end > N[j].start - .06 && N[q].start < N[j].start - .006) busy_to = 1;
            if (v->in[q].string == v->in[i].string && fabs(N[q].start - N[j].start) < .03) busy_from = 1;
        }
        double d = N[i].end - N[i].start < N[j].end - N[j].start ? N[i].end - N[i].start : N[j].end - N[j].start;
        double T = .12 * d; if (T < .012) T = .012; if (T > .035) T = .035;   /* the bow on both strings: the short middle of the
                                                                              * inclination's roll (Schoonderwaldt: the whole roll ~ a third of a note) */
        double c = N[j].start; int sl = v->in[j].slur;   /* in one bow the weight passes across the boundary; at a bow change the new note
                                                         * starts as any stroke does (fading its weight in spoilt the attack: "a skill issue"),
                                                         * only the old string's weight leaves across it */
        if (!busy_from) { v->in[i].xo = c; v->in[i].xTo = T; v->in[i].xslur = sl; }
        if (!busy_to && sl) { v->in[j].xi = c; v->in[j].xTi = T; }
    }
    for (int i = 0; i < v->n; i++) {            /* a bow change: the next stroke starts on this string as this one ends (detache) */
        if (v->in[i].nobow || !v->in[i].ends_stroke) continue;
        for (int j = i + 1; j < v->n && N[j].start < v->in[i].s1 + .06; j++)
            if (!v->in[j].nobow && v->in[j].string == v->in[i].string && v->in[j].stroke != v->in[i].stroke && !v->in[j].slur && N[j].start > v->in[i].s1 - .03) { v->in[i].chg_out = v->in[j].chg_in = 1; break; }
    }
}
static void reset_state(pf_violin *v)
{
    pf_fiddle_init(&v->fid, v->sr * OS); apply_params(v); decimator(v); for (int k = 0; k < 4; k++) { v->cur[k] = -1; v->seeded[k] = -1; v->ends_set[k] = 0; v->struck[k] = 0; v->click[k].amp = 0; } v->first = 0;
    v->mute = v->mute_target = 0; v->mz1 = v->mz2 = 0; mute_coefs(v); v->fb_g = 1; v->fb_hp = v->fb_x = 0;
    for (int k = 0; k < 8; k++) v->ctl_last[k] = v->ctl_next[k] = -1;
}
static int vload(void *self, const pf_score *sc)
{
    pf_violin *v = self; if (sc->n_notes > MAXN) return 1;
    v->sc = sc; v->n = sc->n_notes; assign(v);
    v->total = lrint(sc->duration * v->sr); v->pos = 0;
    memset(v->has_ctl, 0, sizeof v->has_ctl); for (int j = 0; j < sc->n_controls; j++) if (sc->controls[j].kind >= 0 && sc->controls[j].kind < 8) v->has_ctl[sc->controls[j].kind] = 1;
    reset_state(v);
    return 0;
}
int pf_violin_swap(void *self, const pf_score *sc)  /* an edited score in place of the loaded one, at the current time: the strings
                                                    * keep their motion, and a note sounding in both scores (same start, pitch and
                                                    * technique, on the same string) carries on; the rest is planned afresh */
{
    pf_violin *v = self; if (sc->n_notes > MAXN) return 1;
    const pf_score *old = v->sc; int map[4];
    for (int k = 0; k < 4; k++) {
        map[k] = -1; if (!old || v->cur[k] < 0) continue;
        const pf_note *o = &old->notes[v->cur[k]];
        for (int i = 0; i < sc->n_notes && sc->notes[i].start < o->start + 1e-6; i++)
            if (fabs(sc->notes[i].start - o->start) < 1e-6 && sc->notes[i].pitch == o->pitch && sc->notes[i].articulation == o->articulation) { map[k] = i; break; }
    }
    v->sc = sc; v->n = sc->n_notes; assign(v); v->total = lrint(sc->duration * v->sr);
    memset(v->has_ctl, 0, sizeof v->has_ctl); for (int j = 0; j < sc->n_controls; j++) if (sc->controls[j].kind >= 0 && sc->controls[j].kind < 8) v->has_ctl[sc->controls[j].kind] = 1;
    for (int k = 0; k < 8; k++) v->ctl_last[k] = v->ctl_next[k] = -1;
    for (int k = 0; k < 4; k++) {
        if (map[k] >= 0 && v->in[map[k]].string != k + 1) map[k] = -1;
        v->seeded[k] = v->seeded[k] >= 0 && v->seeded[k] == v->cur[k] ? map[k] : -1;
        if (map[k] < 0) v->struck[k] = 0;
        v->cur[k] = map[k];
    }
    v->first = 0; return 0;
}
static void vseek(void *self, double t)
{
    pf_violin *v = self; v->pos = lrint(t * v->sr); if (v->pos < 0) v->pos = 0;
    reset_state(v);
}
static double bend_at(const pf_score *sc, const pf_note *N, double t)
{
    if (N->bend_count <= 0 || !sc->bends) return 0;
    const pf_bend_point *B = sc->bends + N->bend_first; int m = N->bend_count; double x = t - N->start;
    if (x <= B[0].t) return B[0].semitones;
    for (int j = 1; j < m; j++) if (x < B[j].t) { double a = (x - B[j - 1].t) / (B[j].t - B[j - 1].t + 1e-12); return B[j - 1].semitones + a * (B[j].semitones - B[j - 1].semitones); }
    return B[m - 1].semitones;
}
static double smooth01(double x) { return x <= 0 ? 0 : x >= 1 ? 1 : x * x * (3 - 2 * x); }

/* Thermal friction's hot rosin slides on far less than the friction curve's (mu ~ .14 at a Helmholtz slip's 2.5 m/s, against
 * .32), so its static-minus-sliding difference is larger (~.9 against ~.5) and the most force a string takes is lower
 * (Schelleng: ~ 1 / (mu_s - mu_d)): the bow is lightened to keep the same place in the playable range. */
#define THERMAL_DMU .9
#define THERMAL_FORCE .5

/* The player's bowing (Schoonderwaldt 2009, KTH: three violinists, pp / mf / f in whole, half and sixteenth notes; with
 * Demoucron 2008's whole notes). The bow's speed is what the bow allows over the stroke (~15 cm/s in whole notes, 30 in
 * half notes) up to a speed that rises with the dynamic and in shorter notes (to ~1-2 m/s in loud sixteenths). The
 * bow-bridge distance falls with the dynamic - widely in long notes, where it is the main control, narrowly in short
 * ones - and is held in millimetres (a little farther out on the G), so a high position is bowed at a larger fraction
 * of its short string. The force rises with the dynamic as a fixed share of the most this string takes at that speed
 * and contact (Schelleng's maximum, 2 Z v / (beta (mu_s - mu_d))): players stay well inside the playable region, and
 * the force is what sets a tone's brightness there (Schoonderwaldt's spectral centroid ~ bow force). */
static void bowing_map(const pf_violin *v, int k, double lv, double sdur, double len, double *speed, double *force, double *contact)
{
    double ks = v->p[V_SPEED] / .25, kf = v->p[V_FORCE] / .5, kc = v->p[V_CONTACT] / .1, sd = sdur > .1 ? sdur : .1;
    double bow = .6 * (.45 + .55 * (lv < 1 ? lv : 1)), vdyn = .3 * lv * lv * pow(.5 / sd, .35), vb = bow / sd < vdyn ? bow / sd : vdyn;
    if (vb < .04) vb = .04;
    double wl = smooth01((sdur - .25) / .6), d = .032 * pow(lv, -(.6 + .7 * wl)) * (k == 3 ? 1.1 : 1) * v->pr->dscale, beta = d / len * kc;
    if (beta < .04) beta = .04; if (beta > .3) beta = .3;
    double dmu = v->p[V_MU_S] - v->p[V_MU_D]; if (dmu < .1) dmu = .1;
    dmu += v->p[V_THERMAL] * (THERMAL_DMU - dmu);         /* thermal friction: hot rosin slides on far less (Woodhouse: mu ~ .14 at 2.5 m/s) */
    double fmax = 2 * v->fid.s[k].Z * vb / (beta * dmu), rel = .34 + .06 * (lv < 1.4 ? lv : 1.4);
    *speed = vb * ks; *force = rel * fmax * kf; *contact = beta;
}

/* Measured strokes (Demoucron 2008, On the control of virtual violins, ch. 5-6: bow speed and force measured on a
 * violinist and fitted with simple models). cos-cos: a bell of two cosine arcs with offsets, 0 at x = 0 and x = T, 1
 * at x = A T - his model for the martele's bow speed and the rebound's force. */
static double coscos(double x, double T, double A, double O1, double O2)
{
    if (x <= 0 || x >= T) return 0;
    double t1 = A * T, t2 = (1 - A) * T;
    return x < t1 ? (cos(acos(-O1) * (x - t1) / t1) + O1) / (1 + O1) : (cos(acos(-O2) * (x - t1) / t2) + O2) / (1 + O2);
}
static void gesture(pf_violin *v, int k, int i, double t, double speed, double force, double contact, double lv, double lift, double len)
{
    const pf_note *N = v->sc->notes, *n = &N[i]; const vinfo *in = &v->in[i]; int art = n->articulation;
    double x = t - in->t0, dur = in->t1 - in->t0, ks = v->p[V_SPEED] / .25, V, F, pi = 3.141592653589793;
    switch (art) {
    case PF_ART_MARTELE: case PF_ART_STACCATO: {    /* fast martele (5.3): the bow pinches the string, then a cos-cos stroke (peak at
                                                     * .42 of it, 0.5-1.2 m/s p-f, ~300 ms) while the force falls from the pinch (1.5 N
                                                     * to 0.3 in 0.2 s; the stick's 13 Hz ripple); solid staccato: shorter, gentler */
        int m = art == PF_ART_MARTELE; double T = m ? .3 : .15; if (T > .85 * dur) T = .85 * dur;
        double Vm = (m ? .85 : .6) * pow(lv, 1.2) * ks, Fp = (m ? 3 : 2) * force, Fmin = (m ? .6 : 1.2) * force, xp = x - .01;
        V = Vm * coscos(xp, T, .42, .2, .2);
        F = xp <= 0 ? Fp : xp < .2 ? Fmin + (Fp - Fmin) * .5 * (1 + cos(pi * xp / .2)) : Fmin;
        if (xp > 0) F += .08 * Fp * (cos(2 * pi * 13 * xp) - 1) * exp(-xp / .06);
        int next = 0; for (int j = i + 1; j < v->n && N[j].start < n->end + .35; j++) if (v->in[j].string == in->string && !v->in[j].nobow) { next = 1; break; }
        if (!next && t > n->end) F *= lift > 0 ? (lift < 1 ? lift : 1) : 0;   /* the bow rests on the string between strokes, lifts after the last */
        break; }
    case PF_ART_SPICCATO: case PF_ART_RICOCHET: {   /* bouncing strokes (5.2): a half sine of bow speed per stroke (39 cm/s mf); the force a
                                                     * double-cosine rebound, ~75 ms on the string, peaking 53 degrees into the stroke
                                                     * (Guettler's optimum), 0.74 N mf at 90 bpm sixteenths, more when faster (1.4 N at 150) */
        double Tbs = dur > .06 ? dur : .06, T = .075, Fm = 1.48 * force * pow(lv, .7) * pow(.167 / Tbs, 1.25), Tmax = .294 * Tbs;
        if (Fm > 7 * force) Fm = 7 * force;
        if (art == PF_ART_RICOCHET) {               /* thrown: one stroke, the bounces in it, each lower */
            double sd = in->s1 - in->s0, xs = t - in->s0; V = .3 * lv * ks * (xs > 0 && xs < sd ? sin(pi * xs / sd) : 0) + .05 * ks;
            Fm *= pow(.8, in->bounce); T = .04; Tmax = .3 * Tbs;
        } else V = .39 * lv * lv * ks * (x > 0 && x < Tbs ? sin(pi * x / Tbs) : 0);
        if (T > .8 * Tbs) T = .8 * Tbs;
        F = Fm * coscos(x - (Tmax - .47 * T), T, .47, .6, .6);
        contact = .04 * v->pr->dscale * pow(lv, -.6) / len; if (contact < .04) contact = .04; if (contact > .3) contact = .3;   /* 58 / 40 / 29 mm p / mf / f */
        break; }
    case PF_ART_TREMOLO: {                          /* tremolo (5.4): a sine of bow speed; the force a mean the hand sets, kicked at each
                                                     * bow change and ringing down at the bow's bounce (~15 Hz) */
        double r = n->art_param > 0 ? n->art_param : v->p[V_TREM], xc = fmod(x > 0 ? x : 0, 1 / r);
        V = .35 * lv * ks * sin(pi * r * x); F = force * (1 + .35 * cos(2 * pi * 15 * xc) * exp(-xc / .03));
        break; }
    default: {                                      /* detache and legato (6.1-6.2): the bow stays on the string through a change - it
                                                     * slows to a stop and starts back, the force kept (a peak at an up-to-down change,
                                                     * at the frog) - and speeds up a little through a stroke */
        double sd = in->s1 - in->s0, xs = t - in->s0, ps = sd > 0 ? xs / sd : 1, a, e = 1, to_end = in->s1 - t;
        if (xs < 0) a = 0;
        else if (in->chg_in) a = sin(pi / 2 * (xs < .035 ? xs / .035 : 1));
        else a = xs < .008 ? 0 : sin(pi / 2 * (xs - .008 < .04 ? (xs - .008) / .04 : 1));   /* placed, then drawn */
        if (in->chg_out) e = to_end <= 0 ? 0 : sin(pi / 2 * (to_end < .03 ? to_end / .03 : 1));
        V = speed * (.93 + .14 * (ps < 1 ? ps : 1)) * a * e;
        F = force * (in->chg_in ? 1 : smooth01(xs / .01));
        if (in->chg_in && xs >= 0) F *= 1 + (in->dir > 0 ? .3 : .1) * exp(-(xs / .02) * (xs / .02));
        if (!in->slur && xs >= 0) F *= 1 + .06 * cos(2 * pi * 13 * xs) * exp(-xs / .08);   /* the stick's bounce after the change */
        if (n->flags & PF_FLAG_ACCENT) {
            if (dur <= .3) { V *= 1.8; F += 1.1 * force * (x > 0 && x < dur ? sin(pi * x / dur) : 0); }   /* fast detache: a sine of extra force over the note */
            else { V *= .8 + 1.4 * exp(-(x > 0 ? x : 0) / .15); F *= 1 + 2 * exp(-(x > 0 ? x : 0) / .1); }   /* accented detache: a hard start that eases */
        }
        if (!in->chg_out) { V *= lift; F *= lift > 0 ? (lift < 1 ? lift : 1) : 0; }
        break; }
    }
    pf_fiddle_bow(&v->fid, k, in->dir * V, F, contact);
}

/* one control step: each string's note, finger and bow at time t */
#define PUSH_S .014                                  /* a pizzicato's finger takes the string aside this long before it lets go */
static void knock(pf_violin *v, int k, double amp, double ms, double hz, double tone)
{
    vclick *c = &v->click[k]; c->amp = amp; c->decay = exp(-1 / (ms * .001 * v->sr)); c->hz = hz; c->tone = tone; c->ph = 0; if (!c->rng) c->rng = 0x9e3779b9u + k;
}
static void control(pf_violin *v, double t)
{
    const pf_note *N = v->sc->notes;
    while (v->first < v->n && N[v->first].end + v->p[V_RELEASE] * .001 + .05 < t) v->first++;
    int now[4] = {-1, -1, -1, -1}, cross = v->p[V_CROSS] > 0; double look = cross ? .07 : 0;
    for (int i = v->first; i < v->n && N[i].start - PUSH_S - look <= t; i++) {
        const vinfo *in = &v->in[i]; int k = in->string - 1, pl = plucked(N[i].articulation);
        double early = cross && in->xi > 0 ? in->t0 - (in->xi - in->xTi / 2) : 0, late = cross && in->xo > 0 ? in->xo + in->xTo / 2 - in->t1 : 0;
        if (in->t0 - (pl ? PUSH_S : 0) - (early > 0 ? early : 0) > t) continue;
        if (t < in->t1 + (late > v->p[V_RELEASE] * .001 ? late : v->p[V_RELEASE] * .001) + .002 || (pl && t < in->t1 + .002)) now[k] = i;
    }
    double expr = v->has_ctl[PF_CTL_EXPRESSION] ? ctl_at_v(v, PF_CTL_EXPRESSION, t, 1) : 1;
    double vibx = v->has_ctl[PF_CTL_VIBRATO] ? ctl_at_v(v, PF_CTL_VIBRATO, t, 1) : 1;
    if (v->has_ctl[PF_CTL_MUTE]) v->mute_target = ctl_at_v(v, PF_CTL_MUTE, t, 0);
    for (int k = 0; k < 4; k++) {
        int i = now[k];
        if (i < 0) {                                    /* the bow is off this string; the finger stays (a pizzicato's finger damps it) */
            pf_fiddle_bow(&v->fid, k, 0, 0, v->p[V_CONTACT]);
            if ((v->p[V_COUPLE] > 0 || v->p[V_RESONANT] > 0) && (v->cur[k] < 0 || t > N[v->cur[k]].end + 1.0)) pf_fiddle_finger(&v->fid, k, v->open[k]);   /* coupled: once its own sound has died, the finger lifts and the open string can ring in sympathy */
            if (v->ends_set[k] && v->cur[k] >= 0 && plucked(N[v->cur[k]].articulation)) pf_fiddle_end(&v->fid, k, .55, .6);
            continue;
        }
        if (v->cur[k] != i) {                           /* a new note on this string: the techniques' overrides go */
            if (v->ends_set[k]) { pf_fiddle_end(&v->fid, k, 0, -1); v->ends_set[k] = 0; }
            double lossdb = plucked(N[i].articulation) && v->p[V_PZLOSS] != 0 ? v->p[V_PZLOSS] : v->p[V_LOSS];
            if (plucked(N[i].articulation) && v->p[V_PZAB] >= 0) {   /* plucked: its own bridge-end low-pass (pass 2: Iowa's plucks ring brighter than the bowed fit's damping lets them) */
                double a = v->p[V_PZAB] + DAMP_OFF[k] * v->p[V_PZDAMP]; pf_fiddle_damping(&v->fid, k, a < 0 ? 0 : a > .9 ? .9 : a);
            } else if (lossdb > 0) {                           /* the loss law: the bridge end's low-pass set so the 15th harmonic loses Loss law dB per period */
                double f0 = 440 * pow(2, (sounding_of(&N[i]) - 69) / 12), fo = 440 * pow(2, (v->open[k] - 69) / 12), r = f0 > fo ? f0 / fo : 1;
                double T = lossdb * pow(r, v->p[V_LOSSLEN]), w = 6.283185307179586 * 15 * f0 / (v->sr * OS), lo = 0, hi = .95;
                if (w > 3) w = 3;
                for (int it = 0; it < 40; it++) { double a = .5 * (lo + hi), L = 10 * log10((1 - 2 * a * cos(w) + a * a) / ((1 - a) * (1 - a))); if (L < T) lo = a; else hi = a; }
                double a = .5 * (lo + hi); if (a < v->fid.ab) a = v->fid.ab;
                pf_fiddle_damping(&v->fid, k, a);
            } else if (v->p[V_PZLOSS] != 0 || v->p[V_LOSS] > 0 || v->p[V_PZAB] >= 0) {   /* the law off for this note (a bowed note after a plucked one): the string's own damping back */
                double ab = v->fid.ab + DAMP_OFF[k] * v->p[V_DAMP]; pf_fiddle_damping(&v->fid, k, v->p[V_DAMP] > 0 ? (ab < 0 ? 0 : ab > .9 ? .9 : ab) : -1);
            }
            if (v->fid.s[k].mu_k > 0) pf_fiddle_grip(&v->fid, k, 1);
            if (v->fid.s[k].ra > 0) pf_fiddle_width(&v->fid, k, 0);
            v->struck[k] = 0;
        }
        if (v->cur[k] != i) {                           /* attack law: this plain stroke swells in */
            const pf_note *nn = &N[i]; const vinfo *ii = &v->in[i]; double dd = ii->t1 - ii->t0;
            v->rmp_T[k] = v->p[V_ATTLAW] > 0 && !ii->slur && dd >= .1 && nn->articulation <= PF_ART_DEAD && nn->articulation != PF_ART_HARMONIC && !(nn->flags & PF_FLAG_ACCENT) ? fmin(.45, v->p[V_ATTLAW] * dd) : 0;
            v->rmp_t0[k] = ii->t0;
            if (v->p[V_ACCEASE] > 0 && !ii->slur && (nn->flags & PF_FLAG_ACCENT) && nn->articulation <= PF_ART_DEAD && nn->articulation != PF_ART_HARMONIC) { v->rmp_T[k] = .04 * v->p[V_ACCEASE]; v->acc_t0 = ii->t0; }
        }
        v->cur[k] = i; const pf_note *n = &N[i]; const vinfo *in = &v->in[i]; int art = n->articulation, fl = n->flags;
        double vel = n->velocity > 1 ? n->velocity : 1, lv = vel / 90;
        if (v->p[V_DYNLAW] > 0) { if (plucked(art)) { v->dyn_mode = 2; v->pz_g = pow(lv * expr, PZ_DYN * (v->p[V_DYNEXP] - 1)); v->dyn_lv = lv * expr; } else { v->dyn_mode = 1; } v->lvk[k] = lv * expr; }
        double x = t - in->t0, dur = in->t1 - in->t0;
        /* the finger: the note, its pitch curve, vibrato on a held note */
        double vib = 0;
        if (v->p[V_VIBSTYLE] >= .5) {                   /* measured vibrato: the rate, depth and timing of recorded players' held notes */
            int sw = v->p[V_VIBSTYLE] >= 1.5; double rate = (sw ? 5.0 : 6.0) * v->p[V_VIB_RATE] / 5.8, depth = (sw ? 16 : 25) * v->p[V_VIB_DEPTH] / 18;   /* set so the same analysis reads back what it measured on the recordings */
            double delay = sw ? (dur / 3 < .2 ? .2 : dur / 3 > .7 ? .7 : dur / 3) : .08, build = sw ? .4 : .15, d = x - delay;
            if (dur >= (sw ? .6 : .3) && d > 0) vib = depth / 100 * smooth01(d / build) * sin(6.283185307179586 * rate * in->rate * d);
        } else
        if (dur > .3) { double d = x - v->p[V_VIB_DELAY]; if (d > 0) vib = v->p[V_VIB_DEPTH] / 100 * smooth01(d / .25) * sin(6.283185307179586 * v->p[V_VIB_RATE] * in->rate * d); }
        if (fl & (PF_FLAG_SENZA_VIB | PF_FLAG_MOLTO_VIB) || art == PF_ART_TRILL || art == PF_ART_HARMONIC || art == PF_ART_ART_HARMONIC || vibx != 1) {
            if (fl & PF_FLAG_MOLTO_VIB && dur > .3) { double d = x - .6 * v->p[V_VIB_DELAY]; vib = d > 0 ? 2.3 * v->p[V_VIB_DEPTH] / 100 * smooth01(d / .2) * sin(6.283185307179586 * 1.1 * v->p[V_VIB_RATE] * in->rate * d) : 0; }
            if (art == PF_ART_HARMONIC || art == PF_ART_ART_HARMONIC) vib *= .3;
            if (fl & PF_FLAG_SENZA_VIB || art == PF_ART_TRILL) vib = 0;
            vib *= vibx;
        }
        if (v->p[V_VIBVAR] > 0) { double u = hash01((unsigned)i, (unsigned)v->p[V_PSEED] * 7 + 4), w = hash01((unsigned)i, (unsigned)v->p[V_PSEED] * 7 + 5); vib *= u < .3 * v->p[V_VIBVAR] ? .08 : .7 + .6 * w; }
        double pitch = n->pitch;
        if (art == PF_ART_TRILL) {                      /* the upper finger hammers on and lifts off; the trill ends on the note */
            double rate = v->p[V_TRILL], u = fmod(x * rate, 2.0), w = .004 * rate;   /* the finger moves in ~4 ms */
            double on = u < 1 ? 0 : smooth01((u - 1) / w) * (1 - smooth01((u - (2 - w)) / w));
            if (x > dur - .09 || x < 0) on = 0;
            pitch += (n->art_param > 0 ? n->art_param : 2) * on;
        }
        double shiftF = 1;
        if (in->cents != 0) pitch += in->cents / 100;
        if (v->p[V_SCATTER] > 0 || v->p[V_DRIFT] > 0) pitch += intonation(v, i, t) / 100;
        if (in->shift_T > 0 && t > in->shift_t - in->shift_T) {   /* the hand on its way: the finger slides, the bow eases off */
            double ph = (t - (in->shift_t - in->shift_T)) / in->shift_T; if (ph > 1) ph = 1;
            pitch += (in->shift_to - sounding_of(n)) * smooth01(ph); shiftF = 1 - SHIFT_EASE * sin(3.141592653589793 * ph);
        }
        pf_fiddle_finger(&v->fid, k, pitch + bend_at(v->sc, n, t) + vib);
        if (v->pr->bstiff[k] > 0) pf_fiddle_stiffness(&v->fid, k, in->disp_a, in->disp_a < 0 ? 4 : 0, in->disp_d);
        double stopped = sounding_of(n) - v->open[k], len = v->pr->length * pow(2, -(stopped > 0 ? stopped : 0) / 12);   /* the vibrating length */
        if (v->pr->slap && art == PF_ART_DEAD) {        /* the slap: the palm drives the strings onto the fingerboard - a click and a muted
                                                         * thump, no pitch (the hand stays on the strings) */
            double Fs = v->p[V_PIZZ_FORCE] * pow(lv * expr, .8);
            pf_fiddle_bow(&v->fid, k, 0, 0, .3);
            if (!v->ends_set[k]) { pf_fiddle_end(&v->fid, k, .45, .7); v->ends_set[k] = 1; }
            if (x >= 0 && x < .003) pf_fiddle_push(&v->fid, k, -.6 * Fs, .0008); else pf_fiddle_push(&v->fid, k, 0, .0008);
            if (x >= 0 && !v->struck[k]) { knock(v, k, .7 * Fs * v->pr->snap_gain, 7, v->pr->snap_hz * 1.3, .1); v->struck[k] = 1; }
            continue;
        }
        if (plucked(art)) {                             /* pizzicato: push the string aside, settle, let go */
            double pt = art == PF_ART_LH_PIZZ ? .8 : n->art_param > 0 ? n->art_param : v->p[V_PIZZ_POINT] / len; if (pt > .45 && art != PF_ART_LH_PIZZ) pt = .45;
            double Fp = v->p[V_PIZZ_FORCE] * pow(lv * expr, .8) * (art == PF_ART_SNAP_PIZZ ? 1.8 : art == PF_ART_LH_PIZZ ? .55 : 1);
            pf_fiddle_bow(&v->fid, k, 0, 0, pt > .45 ? .45 : pt);
            if (!v->ends_set[k]) { int isopen = stopped < .25 && art != PF_ART_LH_PIZZ; pf_fiddle_end(&v->fid, k, isopen ? .997 : v->p[V_PIZZ_RING], isopen ? -1 : v->p[V_PZFINGER]); v->ends_set[k] = 1; }
            double xp = in->t0 < PUSH_S ? t - PUSH_S : x;   /* a pluck at the very start of the piece had no time to take the string aside (it never sounded): its release waits for the push */
            if (xp < 0) pf_fiddle_push(&v->fid, k, Fp, PUSH_S / 4);
            else {
                pf_fiddle_push(&v->fid, k, 0, v->p[V_PIZZ_RELEASE] * .001 * (art == PF_ART_SNAP_PIZZ ? .3 : 1));
                if (art == PF_ART_SNAP_PIZZ && !v->struck[k]) { knock(v, k, .5 * Fp * v->pr->snap_gain, v->pr->snap_ms, v->pr->snap_hz, .3); v->struck[k] = 1; }   /* the string slaps the fingerboard */
            }
            if (t > in->t1) pf_fiddle_end(&v->fid, k, .55, .6);   /* the player stops it */
            continue;
        }
        if (art == PF_ART_COL_LEGNO) {                  /* battuto: the stick strikes the string and leaves */
            double Fs = v->p[V_LEGNO] * pow(lv * expr, .8);
            pf_fiddle_bow(&v->fid, k, 0, 0, .12);
            if (x >= 0 && x < .0007) pf_fiddle_push(&v->fid, k, in->dir * Fs, .00012); else pf_fiddle_push(&v->fid, k, 0, .00012);
            if (!v->struck[k] && x >= 0) { knock(v, k, .1 * Fs, 7, 1450, .6); v->struck[k] = 1; }   /* the stick's own knock */
            if (t > in->t1) pf_fiddle_end(&v->fid, k, .55, .6);
            continue;
        }
        /* the bow: speed and force from velocity, the stroke's attack and bite, the lift at its end */
        double w1 = sin(6.283185307179586 * (.7 + .3 * in->rate) * x + i), w2 = sin(6.283185307179586 * (1.9 + .5 * in->rate) * x + 2.1 * i), w3 = sin(6.283185307179586 * 3.3 * x + 4.7 * i);
        double wander_v = 1 + .06 * (.6 * w1 + .4 * w3), wander_f = 1 + .10 * (.5 * w2 + .5 * w1 * w3);   /* the bow's natural unsteadiness */
        double speed = v->p[V_SPEED] * pow(lv, v->p[V_SPEXP]) * wander_v, force = v->p[V_FORCE] * pow(lv, v->p[V_FOEXP]) * pow(v->pr->zr[k], 1.2) * wander_f;
        double contact = (v->p[V_COEXP] > 0 ? v->p[V_CONTACT] * pow(lv, -v->p[V_COEXP]) : v->p[V_CONTACT] * (1 - .2 * (lv - 1))) + .005 * w2; if (contact < .03) contact = .03;
        if (v->p[V_DYNLAW] > 0 && v->pr->dynref > 0 && v->p[V_DYNTIM] <= 0) {  /* the law holds the loudness: the bow stays where the tone is clean (the same speed and force at every dynamic) */
            speed = v->p[V_SPEED] * wander_v; force = v->p[V_FORCE] * pow(v->pr->zr[k], 1.2) * wander_f; contact = v->p[V_CONTACT] + .005 * w2; if (contact < .03) contact = .03;
        }
        double cfol = v->p[V_CFOLLOW];
        if (v->p[V_TILT] > 0 || v->p[V_CFSTART] >= 0) {   /* the start gesture: held for half the settle time from the stroke's start, then relaxed over it */
            double Ts = v->p[V_TILTT] * .001, g = 1 - smooth01((t - in->s0 - .5 * Ts) / Ts);
            if (v->p[V_TILT] > 0) pf_fiddle_tilt(&v->fid, k, v->p[V_TILT] * g * (v->p[V_TILTDYN] > 0 ? smooth01(2 * lv * expr / v->p[V_TILTDYN] - 1) : 1));
            if (v->p[V_CFSTART] >= 0) cfol += (v->p[V_CFSTART] - cfol) * g;
        }
        if (cfol > 0) contact *= pow(v->pr->length / len, cfol);   /* up the string, the bow stays near the bridge's distance */
        if (v->p[V_CMAX] > 0) contact /= pow(1 + pow(contact / v->p[V_CMAX], 4), .25);   /* ... but no farther than this fraction (soft: unchanged well below it) */
        if (v->p[V_THERMAL] > 0 && v->p[V_MAP] <= 0) force *= 1 + v->p[V_THERMAL] * (THERMAL_FORCE - 1);
        if (in->triple) { force *= in->triple == 2 ? 1.5 : 1.1; contact *= 1.25; }   /* the bow pressed flat over three strings */
        if (shiftF != 1) force *= shiftF;   /* the same place in the playable range */
        if (v->p[V_MAP] > 0) { bowing_map(v, k, lv, in->s1 - in->s0, len, &speed, &force, &contact); speed *= wander_v; force *= wander_f; contact += .005 * w2; }
        double bowp = .5;
        if (v->p[V_BOWPOS] > 0) {                       /* the part of the bow: heavy at the frog, light at the tip; the part of the string
                                                         * follows: nearer the bridge where the bow is heavy (Schoonderwaldt: force up, bow-bridge distance down) */
            double sd = in->s1 - in->s0, ph = sd > 0 ? (t - in->s0) / sd : 0; ph = ph < 0 ? 0 : ph > 1 ? 1 : ph;
            bowp = in->bp0 + (in->bp1 - in->bp0) * ph;
            double gw = 1 + v->p[V_BOWPOS] * BOWPOS_F * (.5 - bowp); force *= gw; contact /= gw;   /* F x beta constant: as far from
                                                         * crushing as before (Fmax ~ 1/beta), the string's swing ~ v/beta grows with the weight */
        }
        int gest = v->p[V_GESTURE] > 0 && ((art <= PF_ART_DEAD && art != PF_ART_HARMONIC) || art == PF_ART_MARTELE || art == PF_ART_STACCATO || art == PF_ART_SPICCATO || art == PF_ART_RICOCHET || art == PF_ART_TREMOLO);
        int start_of_stroke = !in->slur;
        double att_s = v->p[V_ATTACK] * .001;           /* a very short note starting a bow (a grace note, a fast run) can't take the usual
                                                         * attack: the bow gets going within a third of the note (8 ms at least) */
        if (dur < .1) { double q = .3 * dur > .008 ? .3 * dur : .008; if (q < att_s) att_s = q; }
        double att = start_of_stroke ? smooth01(x / att_s) : 1;
        /* the force rises with the speed (a stopped bow under full force can only creak: the
         * maximum force of Helmholtz motion grows with bow speed); the bite comes as speed arrives */
        double fatt = start_of_stroke ? v->p[V_FSTART] + (1 - v->p[V_FSTART]) * att : 1;
        double bite = start_of_stroke ? 1 + v->p[V_BITE] * att * exp(-x / .05) : 1;
        if (v->p[V_BOWPOS] > 0 && start_of_stroke) bite = 1 + (bite - 1) * (1 + v->p[V_BOWPOS] * BOWPOS_B * 2 * (.5 - in->bp0));   /* a change at the frog bites harder */
        double lift = in->ends_stroke ? 1 - smooth01((t - n->end) / (v->p[V_RELEASE] * .001)) : 1;
        if (t < n->end) lift = 1;
        double xf = 1;                                  /* a string crossing: the bow's weight passes between the strings */
        if (cross) {
            if (in->xo > 0) {                           /* the old string: in one bow it lets go after the boundary (the new one has the weight
                                                         * by then); at a bow change its weight leaves across the new note's start */
                if (in->xslur) { xf *= 1 - smooth01((t - in->xo) / (in->xTo / 2)); lift = 1; }
                else xf *= 1 - smooth01((t - (in->xo - in->xTo / 2)) / in->xTo);
            }
            if (in->xi > 0) xf *= smooth01((t - (in->xi - in->xTi / 2)) / (in->xTi / 2));   /* the new string takes the weight by the boundary */
        }
        if (!gest && art <= PF_ART_DEAD && art != PF_ART_HARMONIC && !fl && expr == 1 && in->t1 == n->end) {   /* plain bowing: exactly as before */
            pf_fiddle_bow(&v->fid, k, in->dir * speed * att * lift, force * fatt * bite * (lift > 0 ? 1 : 0) * (lift < 1 ? lift : 1) * xf, contact);
            if (start_of_stroke && v->seeded[k] != i && x > .004 && v->p[V_SEED] > 0) { pf_fiddle_seed(&v->fid, k, v->p[V_SEED]); v->seeded[k] = i; }   /* a skilled start */
            continue;
        }
        if (in->t1 < n->end) lift = t < in->t1 ? 1 : 1 - smooth01((t - in->t1) / (v->p[V_RELEASE] * .001));   /* a rolled chord's lower notes leave early */
        speed *= pow(expr, .6); force *= pow(expr, .8);
        if ((fl & PF_FLAG_ACCENT) && !gest) { double ez = v->p[V_ACCEASE]; bite = start_of_stroke ? 1 + (2.2 - 1.9 * ez) * v->p[V_BITE] * att * exp(-x / .07) : 1 + .8 * (1 - .6 * ez) * exp(-x / .07); force *= 1 + .3 * (1 - ez) * exp(-x / .12); if (ez > 0 && start_of_stroke) fatt = fatt + ez * (att - fatt); }
        if (fl & PF_FLAG_SUL_PONT) { contact = (v->p[V_PONTC] > 0 ? v->p[V_PONTC] : .026) + .003 * w2; force *= v->p[V_PONTF] > 0 ? v->p[V_PONTF] : .7; speed *= 1.1; }
        if (fl & PF_FLAG_SUL_TASTO) { contact = .24 + .01 * w2; force *= .3; speed *= 1.8; if (v->fid.s[k].ra == 0) pf_fiddle_width(&v->fid, k, .8); }
        if (gest) { gesture(v, k, i, t, speed, force * xf, contact, lv, lift, len); continue; }
        double S = 1, Fm = 1;                            /* the technique's shape of speed and force through the note */
        switch (art) {
        case PF_ART_MARTELE: {                          /* weight before motion, a fast bitten start, stopped on the string */
            att = smooth01(x / .008); fatt = 1; bite = 1 + 2.5 * v->p[V_BITE] * exp(-x / .04);
            double stop = .6 * dur < .18 ? .6 * dur : .18; S = 1.7 * exp(-x / (.6 * stop)) * (1 - smooth01((x - stop) / .03)); Fm = x < stop ? 1 : .45; lift = 1; break; }
        case PF_ART_STACCATO: {
            att = smooth01(x / .01); fatt = 1; bite = 1 + 1.4 * v->p[V_BITE] * exp(-x / .03);
            double stop = .5 * dur < .11 ? .5 * dur : .11; S = 1.3 * (1 - smooth01((x - stop) / .02)); Fm = x < stop ? 1 : .5; lift = 1; break; }
        case PF_ART_SPICCATO: case PF_ART_RICOCHET: {   /* the bow drops, bounces off: a half-sine of contact, then the string rings free */
            double Tc = v->p[V_SPICC] * .001; if (Tc > .45 * dur) Tc = .45 * dur; if (Tc < .012) Tc = .012;
            att = 1; fatt = 1; bite = 1; lift = 1; S = 1.25; contact = contact * 1.15;
            double drop = art == PF_ART_RICOCHET ? pow(.8, in->bounce) : 1;
            Fm = (x >= 0 && x < Tc ? 1.7 * sin(3.141592653589793 * x / Tc) : 0) * drop; break; }
        case PF_ART_PORTATO: {                          /* pressed out, each note in the same bow */
            double sw = sin(3.141592653589793 * (x / dur < 1 ? x / dur : 1)); S = .55 + .45 * pow(sw, .7); Fm = .8 + .35 * sw; break; }
        case PF_ART_TREMOLO: {                          /* the hand shakes the bow at the tip: reversing every stroke */
            double r = n->art_param > 0 ? n->art_param : v->p[V_TREM]; att = 1; fatt = 1; bite = 1;
            S = 1.2 * sin(3.141592653589793 * r * x); Fm = .7; contact *= 1.1; break; }
        case PF_ART_COL_LEGNO_TRATTO: {                 /* the wood drawn across: little grip, airy */
            pf_fiddle_grip(&v->fid, k, .38); Fm = .3; S = 1.2; break; }
        case PF_ART_CHOP: {                             /* the frog dropped hard: a crushed scrape */
            double T = dur < .09 ? dur : .09; att = smooth01(x / .004); fatt = 1; bite = 1; S = .3; Fm = 4.2 * (1 - smooth01((x - T) / .02)); contact = .05; lift = 1;
            if (!v->struck[k] && x >= 0) { knock(v, k, 1.2 * force, 6, 400, .15); v->struck[k] = 1; } break; }
        case PF_ART_HARMONIC: case PF_ART_ART_HARMONIC: { /* a light touch at the node: fast, light bow; a soft, lossy end */
            if (!v->ends_set[k]) { pf_fiddle_end(&v->fid, k, art == PF_ART_HARMONIC ? .965 : .95, .6); v->ends_set[k] = 1; }
            Fm = art == PF_ART_HARMONIC ? .8 : .7; S = .6; contact *= .85; break; }   /* light and slow, but with weight enough to hold the mode */
        default: break;
        }
        pf_fiddle_bow(&v->fid, k, in->dir * speed * S * att * lift, force * Fm * fatt * bite * (lift > 0 ? 1 : 0) * (lift < 1 ? lift : 1) * xf, contact);
        if (start_of_stroke && v->seeded[k] != i && x > .004 && v->p[V_SEED] > 0) { pf_fiddle_seed(&v->fid, k, v->p[V_SEED]); v->seeded[k] = i; }
    }
    if (v->p[V_ENDS] > 0) for (int k = 0; k < 4; k++) {   /* every string, played or idle: its end */
        double fo = 440 * pow(2, (v->open[k] - 69) / 12), r = v->fid.s[k].thz / fo;
        if (v->p[V_ENDS] > 0 && !v->ends_set[k]) {
            double e = v->p[V_ENDS]; int isopen = fabs(12 * log2(r)) < .25;
            if (isopen) pf_fiddle_end(&v->fid, k, .99 + e * (.997 - .99), v->fid.an + e * (v->fid.ab - v->fid.an));   /* the hard nut: little loss, as bright as the bridge */
            else pf_fiddle_end(&v->fid, k, .99 + e * (.982 - .99), v->fid.an + e * .15);                               /* a fleshy fingertip */
        }
    }
}
static int vrender(void *self, float *left, float *right, int frames)
{
    pf_violin *v = self; int done = 0;
    float g = (float)pow(10, v->p[V_GAIN] / 20);
    while (done < frames) {
        int len = frames - done; if (len > BLOCK) len = BLOCK;
        control(v, v->pos / v->sr);
        memset(v->buf, 0, sizeof v->buf); pf_fiddle_process(&v->fid, v->buf, len * OS);
        double dyn0 = 1, dyn1 = 1;
        double nzamp = 0;                                  /* bow noise: this block's amplitude (the signal's rms x the ratio), gated by the bow */
        if (v->p[V_BOWNOISE] > -59.9) {
            double pw = 0; for (int j = 0; j < len * OS; j++) pw += (double)v->buf[j] * v->buf[j];
            pw /= len * OS; v->nz_e += (pw - v->nz_e) * (1 - exp(-(double)len / (.05 * v->sr)));
            int on = 0; double fp = 0;
            for (int k = 0; k < 4; k++) if (v->fid.s[k].F > 1e-4 && fabs(v->fid.s[k].v) > 1e-4 && v->cur[k] >= 0) { on = 1; if (fp == 0) fp = 440 * pow(2, (v->sc->notes[v->cur[k]].pitch - 69) / 12); }
            if (fp > 0) v->nz_f = fp;
            v->nz_g += ((on ? 1.0 : 0.0) - v->nz_g) * (1 - exp(-(double)len / ((on ? .008 : .04) * v->sr)));
            double pf = pow(220 / (v->nz_f > 0 ? v->nz_f : 220), .65); if (pf < .3) pf = .3; if (pf > 1) pf = 1;   /* the hiss grows less with a high note than its harmonics do */
            if (v->p[V_NOISELAW] > 0 && v->dyn_lv > 0) pf *= pow(v->dyn_lv, -v->p[V_NOISELAW] / 6.0206);
            nzamp = sqrt(v->nz_e) * pow(10, v->p[V_BOWNOISE] / 20) * pf * v->nz_g * 2.2;   /* x2.2: the filters keep ~1/5 of white noise's power */
        }
        if (v->p[V_DYNLAW] > 0 && v->pr->dynref > 0) {    /* the dynamic law: a player listens and holds the loudness the dynamic asks for */
            double q = v->p[V_DYNEXP], pw = 0; for (int j = 0; j < len * OS; j++) pw += (double)v->buf[j] * v->buf[j];
            pw /= len * OS; v->agc_e += (pw - v->agc_e) * (1 - exp(-(double)len / (.03 * v->sr)));
            double lva = 0, lpitch = 0; int bowed = 0;
            for (int k = 0; k < 4; k++) if (v->fid.s[k].F > 1e-4 && fabs(v->fid.s[k].v) > 1e-4) { bowed = 1; if (v->lvk[k] > lva) { lva = v->lvk[k]; if (v->cur[k] >= 0) lpitch = v->sc->notes[v->cur[k]].pitch; } }
            if (v->agc_g <= 0) v->agc_g = 1;
            if (v->dyn_mode == 1) {
                dyn0 = v->agc_g;
                if (bowed) {
                    if (v->agc_lv > 0 && lva > 0 && fabs(lva / v->agc_lv - 1) > 1e-3) v->agc_g *= pow(lva / v->agc_lv, q);   /* a new dynamic: the step the law asks for, at once */
                    v->agc_lv = lva; v->dyn_lv = lva;
                    if (v->agc_e > 1e-14) {
                        double gd = v->pr->dynref * pow(10, (v->p[V_DYNREF] + (lpitch > 0 ? reg_tilt_db(v->pr, lpitch) : 0)) / 20) * pow(lva, q) / sqrt(v->agc_e);   /* the loudness wanted over the loudness there is */
                        if (gd > 12) gd = 12; if (gd < 1 / 12.0) gd = 1 / 12.0;
                        double since = v->pos / v->sr - v->acc_t0;
                        if (!(v->p[V_ACCEASE] > 0 && v->acc_t0 > 0 && since >= 0 && since < .07 * v->p[V_ACCEASE] && gd > v->agc_g))   /* an accent: wait for the string to catch */
                        v->agc_g += (gd - v->agc_g) * (1 - exp(-(double)len / ((gd < v->agc_g ? .05 : .06) * v->sr)));
                    }
                }
                dyn1 = v->agc_g;
            } else if (v->dyn_mode == 2) {                /* plucked: a step to the note's dynamic, smoothed over 5 ms */
                dyn0 = v->pz_gs; v->pz_gs += (v->pz_g * v->pr->dynbal * pow(10, v->p[V_DYNREF] / 20) - v->pz_gs) * (1 - exp(-(double)len / (.005 * v->sr))); dyn1 = v->pz_gs;
            }
        }
        double dbg = 1, rmp0 = 1, rmp1 = 1;
        if (v->p[V_ATTLAW] > 0) {                           /* attack law: the bowed strings' swells, weighted by their bow force */
            double t = v->pos / v->sr, num = 0, den = 0;
            for (int k = 0; k < 4; k++) if (v->fid.s[k].F > 1e-4) { double r = 1; if (v->rmp_T[k] > 0 && t >= v->rmp_t0[k]) { double u = (t - v->rmp_t0[k]) / v->rmp_T[k]; r = u >= 1 ? 1 : .05 + .95 * smooth01(u); } num += v->fid.s[k].F * r; den += v->fid.s[k].F; }
            v->rmp_now = den > 0 ? num / den : 1; rmp1 = v->rmp_now; rmp0 = v->rmp_prev > 0 ? v->rmp_prev : rmp1; v->rmp_prev = rmp1;
        }
        if (v->p[V_DYNBRIGHT] > 0 && v->dyn_lv > 0) { double tgt = pow(10, v->p[V_DYNBRIGHT] * log2(v->dyn_lv) / 20); if (v->db_g <= 0) v->db_g = tgt; v->db_g += (tgt - v->db_g) * .02; dbg = v->db_g; }
        double fbg = 1;
        if (v->p[V_FBRIGHT] > 0) {                           /* force brightness: each bowed string's force against its usual mezzo-forte force
                                                              * (Bow force x its weight), weighted by force, sets a high shelf: +k dB per doubling
                                                              * (Schoonderwaldt: the spectral centroid follows the bow force itself) */
            double num = 0, den = 0;
            for (int k = 0; k < 4; k++) { const pf_fiddle_string *s = &v->fid.s[k]; if (s->F < 1e-4 || fabs(s->v) < 1e-4) continue;
                double fref = v->p[V_FORCE] * pow(s->Z / v->fid.s[1].Z, 1.2); num += s->F * log2(s->F / fref); den += s->F; }
            double db = den > 0 ? v->p[V_FBRIGHT] * num / den : 0; if (db > 9) db = 9; if (db < -9) db = -9;
            v->fb_g += (pow(10, db / 20) - v->fb_g) * .15; fbg = v->fb_g;
        }
        for (int q = 0; q < len; q++) {                      /* decimate: low-pass, keep every OS-th sample */
            double y = 0;
            for (int j = 0; j < OS; j++) { v->hist[v->hpos] = v->hist[v->hpos + TAPS] = v->buf[q * OS + j]; v->hpos = (v->hpos + 1) % TAPS; }
            const float *hs = v->hist + v->hpos;             /* = hist[(hpos + k) % TAPS]: the same taps in the same order */
            for (int k = 0; k < TAPS; k++) y += v->h[k] * hs[k];
            if (v->p[V_FBRIGHT] > 0) {                       /* the shelf: y + (g - 1) x high-pass(y), one pole at 1.5 kHz */
                double c = exp(-6.283185307179586 * 1500 / v->sr); v->fb_hp = c * (v->fb_hp + y - v->fb_x); v->fb_x = y; y += (fbg - 1) * v->fb_hp;
            }
            if (nzamp > 0) {                                 /* hair on string: white noise through a high-pass (400 Hz) and a low-pass (5 kHz) */
                v->nz_rng = v->nz_rng * 1664525u + 1013904223u; double w = ((v->nz_rng >> 8) & 0xffff) / 32768.0 - 1;
                double a = exp(-6.283185307179586 * 400 / v->sr), b = exp(-6.283185307179586 * 5000 / v->sr);
                v->nz_hp = a * (v->nz_hp + w - v->nz_x); v->nz_x = w; v->nz_lp = b * v->nz_lp + (1 - b) * v->nz_hp; y += nzamp * v->nz_lp * 1.7320508;   /* uniform noise: rms .577 */
            }
            if (dbg != 1) {                                  /* dynamic brightness: a one-pole shelf at 1.5 kHz, +BR dB per doubling of the dynamic */
                double c = exp(-6.283185307179586 * 1500 / v->sr); v->db_hp = c * (v->db_hp + y - v->db_x); v->db_x = y; y += (dbg - 1) * v->db_hp;
            }
            for (int k = 0; k < 4; k++) {                    /* knocks: the stick, the fingerboard, the frog landing */
                vclick *c = &v->click[k]; if (c->amp < 1e-7) continue;
                c->rng = c->rng * 1664525u + 1013904223u; double nz = ((c->rng >> 8) & 0xffff) / 32768.0 - 1;
                if (v->pr->click_hp) { double d = nz - c->prev; c->prev = nz; nz = d; }
                c->ph += 6.283185307179586 * c->hz / v->sr; y += c->amp * ((1 - c->tone) * nz + c->tone * sin(c->ph)); c->amp *= c->decay;
            }
            if (v->has_ctl[PF_CTL_MUTE]) {                   /* con sordino: the mute's mass on the bridge rolls off the highs */
                v->mute += (v->mute_target - v->mute) * .002;
                double lp = v->mb[0] * y + v->mz1; v->mz1 = v->mb[1] * y - v->ma[0] * lp + v->mz2; v->mz2 = v->mb[2] * y - v->ma[1] * lp;
                double mf = v->p[V_MUTEFLOOR] > -100 ? pow(10, v->p[V_MUTEFLOOR] / 20) : 0;   /* the highs a real mute leaves */
                y = (1 - v->mute) * y + v->mute * (.8 * lp + (mf > 0 ? mf * (y - lp) : 0));
            }
            if (dyn0 != 1 || dyn1 != 1) y *= dyn0 + (dyn1 - dyn0) * (q + 1) / len;
            if (rmp0 != 1 || rmp1 != 1) y *= rmp0 + (rmp1 - rmp0) * (q + 1) / len;
            left[done + q] = (float)(y * g); if (right) right[done + q] = (float)(y * g);
        }
        done += len; v->pos += len;
    }
    int act = 0; for (int k = 0; k < 4; k++) if (v->fid.s[k].F > 1e-4) act++;
    return act;
}
static double vtime(const void *self) { const pf_violin *v = self; return v->pos / v->sr; }
static int vsounding(const void *self, pf_sounding *out, int max)
{
    const pf_violin *v = self; int m = 0;
    double t = v->pos / v->sr;
    for (int k = 0; k < 4 && m < max; k++) if (v->cur[k] >= 0) {
        const pf_note *n = &v->sc->notes[v->cur[k]];
        float offset = v->fid.s[k].hz > 0 ? (float)(69 + 12 * log2(v->fid.s[k].hz / 440) - n->pitch) : 0;
        if (v->fid.s[k].F > 1e-4)                         /* bowed: the bow's force on it */
            out[m++] = (pf_sounding){v->cur[k], n->pitch, (float)(v->fid.s[k].F / (v->p[V_FORCE] * 2)), (signed char)(k + 1), -1, offset};
        else if (plucked(n->articulation) && t >= n->start && t < n->end)   /* plucked: until its end, fading as a plucked string does */
            out[m++] = (pf_sounding){v->cur[k], n->pitch, (float)(.6 * exp(-3 * (t - n->start))), (signed char)(k + 1), -1, offset};
    }
    return m;
}
const pf_instrument pf_instrument_violin = {"violin", vsize, vinit, vpcount, vpinfo, vget, vset, vload, vseek, vrender, vtime, vsounding};
const pf_instrument pf_instrument_doublebass = {"doublebass", vsize, dbinit, vpcount, dbpinfo, vget, vset, vload, vseek, vrender, vtime, vsounding};
const pf_instrument pf_instrument_viola = {"viola", vsize, vainit, vpcount, vapinfo, vget, vset, vload, vseek, vrender, vtime, vsounding};
const pf_instrument pf_instrument_cello = {"cello", vsize, vcinit, vpcount, vcpinfo, vget, vset, vload, vseek, vrender, vtime, vsounding};
