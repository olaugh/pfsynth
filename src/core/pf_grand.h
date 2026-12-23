/* pf_grand.h - stereo modal piano voice (opt-in; experiments/piano-refit).
 * Each partial of a note is a few decaying modes (the unison strings and their two polarizations), and every mode has its
 * own level and phase in the left and in the right channel.  Beating, the two-stage decay and the stereo image all come out
 * of that one sum; there is no envelope except the soundboard's build-up (1 - e^-t/T in four bands).  How the hammer shares
 * its energy between the modes depends on the velocity (soft notes sing on longer), so there are three sets of levels and
 * phases; a law per key and partial gives the hammer's loudness and brightness.  Portable C, no allocation. */
#ifndef PF_GRAND_H
#define PF_GRAND_H
#include "pf_partial.h"
#define PF_GRAND_MODES 512   /* most modes one key may have */
#define PF_GRAND_VEL 8
#define PF_GRAND_KNOTS 12
typedef struct { float hz; unsigned char partial, decay, level[3][2], phase[3][2]; } pf_grand_mode; /* velocities 36, 64, 100.  decay 1/s = .2*2^(code/25); level dB = code/2-120; phase code/256 turn */
typedef struct {
    int first;                                       /* its modes: first .. the next key's first - 1 */
    unsigned char midi, rise[4];                     /* build-up time constant, 0.1 ms, of the modes below 250, 1000, 4000 Hz and above */
    float cents;                                     /* measured stretch of the fundamental */
    signed char law[PF_GRAND_VEL][PF_GRAND_KNOTS];   /* half dB relative to velocity 100 */
} pf_grand_key;
typedef struct { int keys; const pf_grand_key *key; const pf_grand_mode *mode; } pf_grand_patch;   /* keys ascending, one more at the end that only closes `first` */
typedef struct {
    int count, damper; double damp, tail, dfac, drate, dfloor, wait[4], rise[4];   /* wait: what is still missing of each band */
    double seat, target, slew, tfac;
    unsigned char band[PF_GRAND_MODES];
    double re[PF_GRAND_MODES], im[PF_GRAND_MODES], cr[PF_GRAND_MODES], ci[PF_GRAND_MODES], c[PF_GRAND_MODES][4];
} pf_grand;
double pf_grand_law(const pf_grand_patch *p, double midi, double velocity, int partial);   /* linear gain relative to velocity 100/127 */
/* damper: 0 = the pedal model's plain rate and floor; 1 = the felt lands over 60 ms, damps at 130 dB/s, and a residue 21 dB down dies slowly */
void pf_grand_init(pf_grand *v, const pf_grand_patch *p, double sr, double midi, double velocity, const pf_pedal_params *pedal, double soft, int damper);
void pf_grand_damper(pf_grand *v, double engaged);              /* 0 = off the string, 1 = seated */
void pf_grand_process(pf_grand *v, float *l, float *r, int n);  /* additive */
#endif
