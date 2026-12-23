/* pf_guitar.h - the classical guitar as a pf_instrument (six pf_pluck strings).
 *
 * Portable C, no allocation (the host provides sizeof(pf_guitar) bytes). Renders the
 * strings' bridge force; the body and room responses are applied by the host (the web
 * page uses WebAudio convolution with the measured bodies), as in the listening room.
 *
 * Behaviour matches the offline renderer (tools/string_gesture_audition.py,
 * render_guitar: material strings, no bridge loading) sample for sample on the same
 * notes (tools/test_instrument_api.py). Additions for scores that do not come from our
 * tools: strings/frets are chosen when not given (a Viterbi search over hand positions),
 * and "let strings ring" extends notes to when a hand would stop them
 * (tools/guitar_sustain.py).
 *
 * Tremolo bar (opt-in, "Tremolo" = 1 floating or 2 locking nut): one rotating bridge holds
 * all six strings against its springs. A string's tension follows the bridge angle with
 * its own sensitivity (Kemp, PLOS ONE 2017: measured cents per string at full pull-up),
 * so a chord detunes unevenly, bending one string pulls the others flat, a dive slackens
 * the low E and G first, and a released bar flutters at the bridge resonance (Zollner,
 * Physics of the Electric Guitar 7.10.3: 47 Hz on a Strat). Scores drive it with
 * PF_CTL_BAR / PF_CTL_BAR_RELEASE controls.
 *
 * Electric (opt-in): "Treble strings" = 3 strings it with a steel set ("String gauge"),
 * "Pickup" reads the strings' velocity under a magnetic pickup (single coil or humbucker,
 * with its loaded coil resonance) instead of the bridge force, and "Amp" / "Distortion
 * pedal" run the result through pf_amp (pedal, tube amp, tone stack, cabinet). */
#ifndef PF_GUITAR_H
#define PF_GUITAR_H
#include "pf_instrument.h"
#include "../core/pf_pluck.h"
#include "../core/pf_amp.h"

#define PF_GUITAR_MAX_NOTES 16384
#define PF_GUITAR_BLOCK 128          /* control rate: pitch and gestures update per block */

enum {                               /* parameter indices (pf_guitar_params) */
    PF_GUITAR_GAIN_DB, PF_GUITAR_TREBLES, PF_GUITAR_PLUCK, PF_GUITAR_HAND_FIXED, PF_GUITAR_RING,
    PF_GUITAR_HEADROOM, PF_GUITAR_SLUR_CONTACT, PF_GUITAR_HAMMER_MM, PF_GUITAR_PULL_MM,
    PF_GUITAR_HARM_WIDTH, PF_GUITAR_HARM_RHO, PF_GUITAR_HARM_TIME, PF_GUITAR_HARM_OFFSET,
    PF_GUITAR_HARM_PLUCK, PF_GUITAR_MUTE_DAMP,
    PF_GUITAR_TREMOLO, PF_GUITAR_BRIDGE_HZ, PF_GUITAR_BRIDGE_DAMP, PF_GUITAR_SPRING_SHARE, PF_GUITAR_BAR_HAND,
    PF_GUITAR_GAUGE, PF_GUITAR_PICKUP, PF_GUITAR_AMP, PF_GUITAR_AMP_GAIN, PF_GUITAR_BASS, PF_GUITAR_MIDDLE,
    PF_GUITAR_TREBLE, PF_GUITAR_MASTER, PF_GUITAR_CAB, PF_GUITAR_PEDAL, PF_GUITAR_DRIVE, PF_GUITAR_PEDAL_TONE,
    PF_GUITAR_PEDAL_LEVEL, PF_GUITAR_PICK, PF_GUITAR_EQ80, PF_GUITAR_EQ240, PF_GUITAR_EQ750, PF_GUITAR_EQ2200, PF_GUITAR_EQ6600,
    PF_GUITAR_SAG, PF_GUITAR_COMP, PF_GUITAR_AIR_DAMP, PF_GUITAR_HF_DAMP, PF_GUITAR_RELEASE_MS, PF_GUITAR_RESTRIKE_MS, PF_GUITAR_PU_OUT, PF_GUITAR_EQ_POST,
    PF_GUITAR_INSTRUMENT, PF_GUITAR_TONE, PF_GUITAR_DAMPER,
    PF_GUITAR_PALM_MM, PF_GUITAR_PALM_RHO, PF_GUITAR_SOFT_HZ, PF_GUITAR_SOFT_TRACK,
    PF_GUITAR_WAH, PF_GUITAR_WAH_POS, PF_GUITAR_WAH_RATE, PF_GUITAR_WAH_RANGE,
    PF_GUITAR_KILL, PF_GUITAR_KILL_GAP, PF_GUITAR_KILL_RATE,
    PF_GUITAR_STRIKE_VAR, PF_GUITAR_PICK_CONTACT, PF_GUITAR_PICK_CONTACT_MS, PF_GUITAR_RATTLE, PF_GUITAR_RATTLE_FADE,
    PF_GUITAR_HARM_FRACTIONAL,
    PF_GUITAR_DEAD_TOUCH, PF_GUITAR_DEAD_DAMP, PF_GUITAR_FRET_GAP, PF_GUITAR_BASS_SUSTAIN,
    PF_GUITAR_DEAD_ATTACK, PF_GUITAR_BASS_REPLUCK,
    PF_GUITAR_PALM_CORNER, PF_GUITAR_PALM_RESIDUAL, PF_GUITAR_FRETTED_PALM,
    PF_GUITAR_REAL_LOSS, PF_GUITAR_REAL_BRIDGE, PF_GUITAR_REAL_CROSS, PF_GUITAR_REAL_DETUNE, PF_GUITAR_FINGER_HZ, PF_GUITAR_FINGER_DYN, PF_GUITAR_PRELOAD,
    PF_GUITAR_NPARAM
};

typedef struct { long frame; int kind, note; } pf_guitar_event;  /* kind 0 off, 1 on, 2 lift, 3 catch */

/* Optional host-owned sidecar, indexed like score->notes. Zero is the legacy
 * behavior. Right-hand letters are resolved to these controls by the host;
 * pf_note.finger remains the LEFT hand. Loading is a one-based profile index. */
typedef struct { double position, tilt_db_octave; int loading, reserved; } pf_guitar_note_input;

typedef struct {
    double sr, p[PF_GUITAR_NPARAM];
    const pf_score *score; int n;
    signed char tuning[6]; int n_strings;
    signed char string[PF_GUITAR_MAX_NOTES], fret[PF_GUITAR_MAX_NOTES];
    double end[PF_GUITAR_MAX_NOTES];                 /* after "let strings ring" */
    pf_guitar_event ev[3*PF_GUITAR_MAX_NOTES]; int nev, cursor;
    long pos, total;
    pf_pluck str[6]; int owner[6], order[6], n_order;  /* order: strings in first-use order */
    /* tremolo bridge: rotation theta (rad, + = pull-up) and its rate; per-string tension
     * sensitivity (1/rad) and tuned tension (N); the bar controls' cursor and hand */
    double theta, omega, bar_a[6], bar_T[6], bar_sum, ratio[6];
    int bar_prev, bar_hold;
    /* electric: pickup coil + cable resonance (biquad state), the amp rig, and whether
     * its settings changed since the last render */
    double pu_b[3], pu_a[3], pu_z[2], pu_gain, pu_trim; pf_amp amp; int amp_dirty;
    double kill_c; int kill_k;
    int pc_k; unsigned pc_seed; double pc_x1; unsigned rt_seed; double rt_env, rt_x1, rt_x2, rt_pk;   /* pick contact: the next strike's index, noise state */   /* kill switch: how far the signal is cut (0 = playing .. 1 = shorted), the next note's index (mode 3) */
    float mono[PF_GUITAR_BLOCK];
    /* restrike: a sounding string's old vibration, fading out under the new pluck */
    int caught_for[6];   /* next note index per string, or -1 */
    pf_pluck tail[6]; double tail_g[6]; float tail_buf[PF_GUITAR_BLOCK];
    const pf_guitar_note_input *note_inputs;
    const float (*loading)[PF_PLUCK_MODES]; int loading_count;
    double tone_gain[6][PF_PLUCK_MODES]; int tone_active[6];
} pf_guitar;

#endif
