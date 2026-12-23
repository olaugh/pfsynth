/* pf_turntable: a record on a direct-drive deck. The records are pf_samples[] (pf_sampler.h). A motor turns the platter; the record slips on it, so a
 * hand can hold, push and pull it; a crossfader cuts the sound. Scratch runs hand and fader through the classic strokes. The groove has dust in fixed
 * places, so crackle moves with the record. The pickup answers to the groove's speed, through the record's own (RIAA) equalization, so a slow stroke is
 * thin and quiet and a fast one bright and loud. Strokes after measurements of DJs: Hansen, "The basics of scratching" (2002), and Hansen, Fabiani &
 * Bresin, "Analysis of the acoustics and playing strategies of turntable scratching" (2011). */
#ifndef PF_TURNTABLE_H
#define PF_TURNTABLE_H
#include "pf_sampler.h"
enum { PT_SAMPLE, PT_MODE, PT_SLICES, PT_TUNE, PT_FINE, PT_START, PT_END, PT_MOTOR, PT_BRAKE, PT_OFF, PT_SCRATCH, PT_STROKE, PT_REACH, PT_THEN, PT_LOOSE, PT_WOW, PT_CRACKLE, PT_DUST, PT_RUMBLE, PT_WEAR, PT_VEL, PT_COMMON };
#define PF_TURNTABLE_NPARAM (PT_COMMON + PC_N)
extern const pf_param PF_TURNTABLE_PARAMS[PF_TURNTABLE_NPARAM];
typedef struct {
    int on, slot, off, stroke, scratch /* another gesture than the knob's, or -1 */; double sr, cue, pos, base, plat, w, ph, wow, len, reach; float vel, env, fade, bend, cutmod, res; float hand; int held /* a hand from outside, at this speed */; unsigned rng, seed; int bucket; double tgt, prev; float tr, tz, cut; /* a crossfader from outside: 0 shut, 1 open */ const float *path, *gate; /* or a performance, one value a sample: the hand's place on the record in seconds (below -1e8: let go), and the fader */ float de[2][3], ck[2][2], hp[2][2], lp[2][2], rum[2], fl; double t;
} pf_turntable_voice;
void pf_turntable_cut(pf_sample *s);          /* fills s->gl and s->gr, which the host provides */
double pf_scratch_hand(int technique, double phase, double t, int *open);   /* the hand's speed, in reaches a stroke, and the fader */
extern const int PF_SCRATCH_N;
void pf_turntable_start(pf_turntable_voice *v, const float *p, double sr, float note, float vel, double row /* seconds */, unsigned seed);
void pf_turntable_release(pf_turntable_voice *v, const float *p);
void pf_turntable_run(pf_turntable_voice *v, const float *p, float *L, float *R, int n);   /* additive */
#endif
