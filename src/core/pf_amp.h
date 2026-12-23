/* pf_amp.h - a basic guitar rig: distortion pedal, tube amp, speaker cabinet.
 *
 * Grey-box, after the literature in research/electric/LITERATURE.md: the pedal is a
 * frequency-shaped op-amp gain stage, a diode clipper and a tone low-pass (Yeh, Abel &
 * Smith, DAFx-07); the preamp is two or three asymmetric triode-like stages with coupling
 * and Miller filters; the tone stack is the passive Fender/Marshall network, exact in its
 * three knobs (Yeh & Smith, DAFx-06); the power amp a push-pull soft clipper with
 * presence; the cabinet a few resonant filters. Everything nonlinear runs 4x oversampled.
 * Portable C, no allocation; mono, processed in place. */
#ifndef PF_AMP_H
#define PF_AMP_H
#define PF_AMP_OS 4
#define PF_AMP_TAPS 128

typedef struct { double b0,b1,b2,a1,a2,z1,z2; } pf_amp_biquad;
typedef struct { double b[4],a[4],z[3]; } pf_amp_cubic;

typedef struct {
    double sr;
    /* settings (call pf_amp_update after changing them) */
    int model;                 /* 0 bypass, 1 clean (Fender-like), 2 crunch (Marshall-like), 3 high gain,
                                  4 Mark (Mesa/Boogie-like: three hot stages, Fender stack, graphic EQ) */
    double gain,bass,mid,treble,master;     /* knobs 0..1 */
    int pedal;                 /* 1 = distortion pedal in front of the amp */
    double drive,tone,level;   /* pedal knobs 0..1 */
    int cab;                   /* 0 none (line out), 1 1x12 open back, 2 4x12 closed, 3 Twin 2x12, 4 Deluxe 1x12, 5 Super Reverb 4x10, 6 AC30 2x12, 7 4x12 fitted to a measured response */
    double eq[5];              /* graphic EQ after the tone stack, dB at 80, 240, 750, 2200, 6600 Hz */
    double sag;                /* 0..1 power-supply sag: hard playing pulls the power amp's gain down */
    double comp;               /* 0..1 studio compressor after the cabinet (0 = off) */
    int eq_post;               /* 1 = the graphic EQ after the cabinet (a console EQ) instead of before the power amp */
    int wah;                   /* wah pedal in front of everything: 0 off, 1 the pedal at wah_pos (set it over time for a played pedal),
                                  2 swept by itself at wah_rate, 3 opened by each pick (touch wah), 4 opened by the playing level (auto-wah) */
    double wah_pos,wah_rate,wah_range;  /* position 0 heel .. 1 toe; sweeps per second (mode 2); how far modes 2 and 3 move it, 0..1 */
    /* derived coefficients and state */
    double fir[PF_AMP_TAPS],up[PF_AMP_TAPS/PF_AMP_OS],dn[PF_AMP_TAPS];int upos,dpos;
    pf_amp_biquad ped[4],pre[8],pwr[3],cabf[6],geq[5];
    pf_amp_cubic stack;
    double pg,g1,g2,g3,b1,b2,b3,pp,out;int stages,ncab;
    double sag_env,sag_a,sag_r,comp_env,comp_a,comp_r,comp_rms,comp_k;
    double wah_p,wah_ph,wah_env,wah_slow,wah_q,wah_xp,wah_z1,wah_z2;   /* the wah: smoothed position, sweep phase, level follower, resonator state */
} pf_amp;

void pf_amp_init(pf_amp *a,double sr);      /* defaults: crunch, knobs at noon, no pedal, 4x12 */
void pf_amp_update(pf_amp *a);               /* recompute filters after a settings change */
void pf_amp_reset(pf_amp *a);                /* clear the state */
void pf_amp_process(pf_amp *a,float *x,int n);
#endif
