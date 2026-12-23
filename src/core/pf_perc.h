/* pf_perc.h - percussion for a western swing rhythm section, all code and a few constants (no samples):
 *
 * Brushes on a snare drum (with the bass drum and the hi-hat's foot chick, the kit a brush player uses):
 *  - the batter head: a bank of circular-membrane modes (Bessel-zero ratios), short-lived (air and snares damp it);
 *  - the snares: wires against the resonant head, rattling when the membrane moves more than they can follow -
 *    noise gated by the membrane's motion;
 *  - a brush tap: dozens of wire bristles landing over a few milliseconds (a Poisson burst of small impacts; a softer,
 *    slower stroke spreads them wider), each knocking the head and chattering itself;
 *  - a brush sweep: bristles sliding on the coated head - friction noise whose level follows speed and pressure and whose
 *    brightness rises with speed, grainy where bristles snag; the head and snares respond a little;
 *  - the bass drum (feathered, a felt beater on a large low head) and the hi-hat's foot chick (two cymbals clapped:
 *    inharmonic metallic partials, a short decay).
 *
 * The washboard: a corrugated steel sheet in a wooden frame, held against the chest, played with thimbles. A scrape crosses
 * the ridges - one impact per ridge, so a buzz whose rate is speed / ridge spacing (several thimbles interleaved); a tap
 * strikes it with all of them at once (a tight flam). Impacts ring the sheet's plate modes (damped by the body) and the
 * frame's few wooden ones, plus the thimble's own click.
 *
 * Gestures are started by the host (pf_perc_*), sweeps and scrapes run for a duration with a speed profile. No
 * allocation; the host owns the structs. Output ADDS into a mono buffer. */
#ifndef PF_PERC_H
#define PF_PERC_H
#define PF_PERC_MODES 24
typedef struct { int n; double a1[PF_PERC_MODES], a2[PF_PERC_MODES], g[PF_PERC_MODES], y1[PF_PERC_MODES], y2[PF_PERC_MODES]; } pf_modes;
typedef struct {                /* a burst of small impacts: rate per second for a time, its envelope a half sine */
    double rate, amp, t, len, grain;  /* grain: an impact's own high click, 0..1 */
} pf_burst;
typedef struct {                /* a sliding contact: speed profile (m/s) over a time, pressure */
    double t, len, v, press, rev; int kind;   /* kind 0: circular sweep (speed swings twice a revolution), 1: one stroke (accelerate, stop) */
} pf_slide;

typedef struct {
    double sr; unsigned rng;
    pf_modes head, kick;                       /* batter head; bass drum */
    pf_burst tap; pf_slide sweep;
    double snare_env, snare_hp, snare_x, snare_lp, snare_lp2, click, click_hp, click_x, click_lp, click_lp2, sw_lp, sw_bp1, sw_bp2, grain_env;
    double kick_env, kick_beat;                /* the beater's push (raised cosine) */
    double hh_env, hh_ph[6], hh_hp, hh_x;      /* hi-hat chick */
    double tone, snares, sweep_gain, kick_gain, hh_gain;   /* params: head tuning (Hz), snare wire level, sweep level, kick level, chick level */
} pf_brushes;

typedef struct {
    double sr; unsigned rng;
    pf_modes plate, frame;
    double ridge;                              /* ridge spacing, m */
    double sv, st, slen, sph[4], spress; int sdir;   /* a scrape: speed peak, time, length, each thimble's phase (ridges), pressure */
    double flam[4]; double flam_amp;           /* a tap's thimbles, each a few ms apart: time left to each, amplitude */
    double click, click_hp, click_x;
    double brightness, damping;                /* params */
} pf_washboard;

/* A rock kick and snare (2026-11-12), fitted to the clean hits of a 1986 thrash record's drum stem (band x time table to
 * 220 ms: kick 3.7 dB, snare 4.1 dB rms in the prototype, build/drums-2026-11-12):
 *  - kick: the head's low mode, its pitch falling from the beater's push (97 -> 53 Hz in ~13 ms), and a second one, the beater's click (a short band of noise around 2.4 kHz),
 *    a low knock and a faint room;
 *  - snare: five batter-head modes at the record's measured frequencies, and the wires: noise in five bands whose level
 *    follows each hit (fast and slow decays); a softer hit has duller wires.
 *  - crash: forty inharmonic plate modes and six bands of noise, coloured and timed to the same record's crashes (a hard stick
 *    attack, then a slow ring; it can be grabbed); hi-hat and toms: generic, not fitted to anything yet.
 * Every hit differs a little (`variation`): mode balance, pitch, click and wire levels - and the noise is never the same.
 * vel is the hit's amplitude, 0..1. */
#define PF_ROCK_CYM 40
typedef struct {
    double sr; unsigned rng;
    double variation, kick_gain, snare_gain, wires, kick_t, kick_hz, snare_hz;   /* params: 1, 1, 1, 1, 0.0379 s, 49.07, 172.02 */
    double kz[2][2], kr[2][2], sz[5][2], srot[5][2];   /* modes as rotating phasors: state, rotation (decay included) */
    double kc[3][5], ks[3][2], kenv[4], kdec[4];       /* kick noises (click, knock, room): filters, envelopes */
    double wc[5][5], ws[5][2], wenv[5][4], wdec[4];    /* snare wires: five bands, each four exponentials */
    double sp[5][2]; int sp_n;                         /* the stick's push on the head modes, spread over 1 ms */
    double kgl, kgdec, khz;                            /* kick: the head's pitch falling as it relaxes */
    /* crash cymbal: PF_ROCK_CYM inharmonic modes + six bands of noise (a stick attack and a ring each); a grab chokes it */
    double cz[PF_ROCK_CYM][2], crot[PF_ROCK_CYM][2], cc[6][5], cs[6][2], cenv[6][2], cdec[6][2], cchoke, cym_gain;
    int cgrab; double cgrab_t;
    /* hi-hat: eight metallic modes + two bands of noise; closed, open (rings until the next closed hit) or foot */
    double hz_[8][2], hrot[8][2], hc[2][5], hs[2][2], henv[2], hdec, hopen, hat_gain;
    /* toms: three drums (floor, low, high), each two head modes with a pitch fall, and a shared stick knock */
    double tz[3][2][2], trot[3][2][2], tgl[3], thz[3], tc_[5], ts[2], tenv, tom_gain;
} pf_rock;
void pf_rock_init(pf_rock *r, double sr);
void pf_rock_kick(pf_rock *r, double vel);
void pf_rock_snare(pf_rock *r, double vel);
void pf_rock_crash(pf_rock *r, double vel, int grab);            /* grab: the hand stops it a quarter of a second later */
void pf_rock_hat(pf_rock *r, double vel, int kind);              /* kind 0 closed, 1 open, 2 foot */
void pf_rock_tom(pf_rock *r, double vel, int which);             /* which 0 floor, 1 low, 2 high */
void pf_rock_process(pf_rock *r, float *out, int n);              /* ADDITIVE, mono */

void pf_brushes_init(pf_brushes *b, double sr);
void pf_brushes_tune(pf_brushes *b, double head_hz);
void pf_brushes_tap(pf_brushes *b, double vel);                     /* vel 0..1 */
void pf_brushes_sweep(pf_brushes *b, double secs, double vel, double rev_per_s, int stroke);  /* stroke 0: circles, 1: one swish */
void pf_brushes_kick(pf_brushes *b, double vel);
void pf_brushes_chick(pf_brushes *b, double vel);
void pf_brushes_process(pf_brushes *b, float *out, int n);        /* ADDITIVE, mono */

void pf_washboard_init(pf_washboard *w, double sr);
void pf_washboard_tap(pf_washboard *w, double vel, int thimbles);   /* thimbles 1..4 */
void pf_washboard_scrape(pf_washboard *w, double secs, double vel, int up);
void pf_washboard_process(pf_washboard *w, float *out, int n);     /* ADDITIVE, mono */
#endif
