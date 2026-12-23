/* pf_hand.h - a steel-string electric guitar with two hands on it: a pick that grips and slips, a palm, fretting fingers
 * and frets, all touching strings that keep their state from note to note (experiments/electric-hand/README.md).
 * Modal strings, two polarisations, contact forces per sample; a nonlinear magnetic pickup. Runs at 2x the output rate
 * (use 48 kHz out: at 48 kHz inside, the contacts are unstable). Streaming, no allocation; the host owns notes and curves. */
#ifndef PF_HAND_H
#define PF_HAND_H
#define PF_HAND_MODES 112
#define PF_HAND_FRETS 9
#define PF_HAND_TAPS 64
enum { PF_HAND_RHO, PF_HAND_WIDTH, PF_HAND_CORNER, PF_HAND_RESID, PF_HAND_LIFTRHO, PF_HAND_POS, PF_HAND_PKW, PF_HAND_PKK, PF_HAND_PKR, PF_HAND_SPEED, PF_HAND_SLIP, PF_HAND_TREL, PF_HAND_ANGLE, PF_HAND_SCRAPE, PF_HAND_ACTION, PF_HAND_FRK, PF_HAND_FRR, PF_HAND_KC, PF_HAND_AIR, PF_HAND_HF, PF_HAND_STOP, PF_HAND_PUX, PF_HAND_PUD, PF_HAND_PUNL, PF_HAND_PUXP, PF_HAND_RATTLE, PF_HAND_RTAU, PF_HAND_CLAMP, PF_HAND_CTIME, PF_HAND_CRAMP, PF_HAND_LIFTNOISE, PF_HAND_NPAR };
typedef struct {
    double t, end;              /* seconds: the string leaves the pick; the hand stops it */
    int string;                 /* 1 = highest .. 6, 7 = a low B */
    double midi, force;         /* pitch with its cents; pick force, 1 = normal */
    double palm, hold;          /* palm weight, 1 = a chug, under .1 = a fretted note; seconds the hand waits before it closes; with no palm: a whammy dive's extra loss, 1/s per semitone down */
    double pos, ang;            /* where (m from the bridge) and at what angle (rad) this stroke is picked, 0 = the patch's */
    int legato, harm, c0, cn;   /* legato: no pick; harm: keep only this partial's multiples; c0, cn: pitch curve */
} pf_hand_note;
typedef struct {
    int n, nf, harm, cp, phase, tick; double b, L, mu, T, EI, EA, kc, midi, damp, palm, pd, rel, F0, env, press, lpv;
    double w0[PF_HAND_MODES], g2[PF_HAND_FRETS], qx[PF_HAND_MODES], qy[PF_HAND_MODES], vx[PF_HAND_MODES], vy[PF_HAND_MODES];
    double k[PF_HAND_MODES], w[PF_HAND_MODES], c[PF_HAND_MODES], s1[PF_HAND_MODES], s2[PF_HAND_MODES], loss[PF_HAND_MODES];
    double gp[PF_HAND_MODES], gu[PF_HAND_MODES], gf[PF_HAND_FRETS][PF_HAND_MODES], gap[PF_HAND_FRETS];
} pf_hand_string;
typedef struct {
    double p[PF_HAND_NPAR];     /* the patch: pf_hand_defaults fills it */
    double open[7];             /* tuning, MIDI, highest string first; far below standard, the strings get thicker */
    double sr; unsigned rng; long i; double nz, nz2;
    const pf_hand_note *notes; int nn, next[7], has[7]; const double *curve;   /* curve: pairs {s from the strike, semitones} */
    pf_hand_note cur[7]; pf_hand_string s[7];
    double fir[PF_HAND_TAPS], z[2 * PF_HAND_TAPS]; int zi;
} pf_hand;
void pf_hand_defaults(double p[PF_HAND_NPAR]);
void pf_hand_init(pf_hand *h, double sr_out, unsigned seed);            /* the default patch, standard tuning */
void pf_hand_load(pf_hand *h, const pf_hand_note *notes, int n, const double *curve);   /* sorted by t; starts at time 0 */
void pf_hand_render(pf_hand *h, float *out, int n);                     /* overwrites; output about 1 rms on a loud riff */
#endif
