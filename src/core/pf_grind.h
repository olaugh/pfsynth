/* pf_grind.h - a high-gain amplifier: tight pre-EQ, an asymmetric first stage whose grid stores charge when it clips (the
 * stage chokes for tens of ms: experiments/electric-hand/README.md), a second stage, a softly driven low path, and a close-
 * miked 4x12. 4x oversampled. Streaming, no allocation. */
#ifndef PF_GRIND_H
#define PF_GRIND_H
#define PF_GRIND_TP 24
#define PF_GRIND_N (2 * PF_GRIND_TP * 4)
typedef struct { double b0, b1, b2, a1, a2, z1, z2; } pf_grind_bq;
typedef struct {
    /* settings; call pf_grind_update after a change */
    double hp, mid, midf, top, hp2, g1, bias, duck, dtau, ihp, ilp, g2, low, lowf, lowg;   /* the voicing (dB, Hz, s) */
    double gain, bass, middle, treble, out;     /* knobs, dB, 0 = the approved tone; gain also before the clipping, the tones after the speaker */
    int cab;
    double sr, k[PF_GRIND_N], up[2 * PF_GRIND_TP], ld[2 * PF_GRIND_TP], dn[2 * PF_GRIND_N]; int di;
    pf_grind_bq pre[3], spk[8], eq[3]; double h2, e, ih, il, l1, l2, c[6];
} pf_grind;
void pf_grind_init(pf_grind *g, double sr);
void pf_grind_update(pf_grind *g);
void pf_grind_reset(pf_grind *g);
void pf_grind_process(pf_grind *g, float *x, int n);   /* mono, in place; input about 1 rms */
#endif
