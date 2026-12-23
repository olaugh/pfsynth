/* pf_pedals.h - a guitarist's pedalboard, all code. In front of the amp: noise gate, compressor, wah (pf_amp's), octaver,
 * fuzz, overdrive, distortion (pf_amp's), phaser, vibe. After it: flanger, tremolo. Mono, streaming, no allocation.
 * Everything that sweeps follows song time (pf_pedals.frame), so it stays in tempo and comes back the same after a seek. */
#ifndef PF_PEDALS_H
#define PF_PEDALS_H
#include "pf_amp.h"
enum { PF_PED_GATE, PF_PED_COMP, PF_PED_WAH, PF_PED_OCTAVE, PF_PED_FUZZ, PF_PED_DRIVE, PF_PED_DIST, PF_PED_PHASER, PF_PED_VIBE, PF_PED_FLANGER, PF_PED_TREMOLO, PF_PED_NUM };
/* k[pedal][0] = on; then its knobs, 0..1 unless said:
 * gate threshold | comp sustain, level | wah mode (0 parked, 1 in time, 2 each pick, 3 by level, 4 played: wah points), position / depth, beats a sweep
 * octave down, up, dry | fuzz fuzz, tone, level | drive drive, tone, level | dist drive, tone, level | phaser beats a sweep, depth, feedback
 * vibe beats a throb, depth | flanger beats a sweep, depth, feedback | tremolo beats a pulse, depth, shape (0 round .. 1 chopped) */
#define PF_PED_TAPS 48
typedef struct { double z[2 * PF_PED_TAPS]; int i; } pf_ped_line;
typedef struct {
    double k[PF_PED_NUM][4], beat;     /* seconds a beat */
    const double *wah; int nwah, iw;   /* played wah: pairs {seconds, position 0 heel .. 1 toe} */
    double sr, dist_out; long frame; pf_amp w, d; double fir[PF_PED_TAPS];
    double ge, gg, ce, cg, olp1, olp2, oenv, osub, osign, olast, odc, dcu, f1, f2, fb, fdc, ft, h1, h2, t1, t2, dt; pf_ped_line up, dn;
    double ap[2][8][2], pfb, fl[2048], ffb, wp; int fi;
} pf_pedals;
void pf_pedals_init(pf_pedals *p, double sr);
void pf_pedals_update(pf_pedals *p);                       /* after changing k */
void pf_pedals_reset(pf_pedals *p);
void pf_pedals_front(pf_pedals *p, float *x, int n);       /* in place, input about 1 rms on a loud riff */
void pf_pedals_back(pf_pedals *p, float *x, int n);        /* after the amp; then advances frame by n */
#endif
