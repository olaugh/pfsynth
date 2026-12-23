/* pf_sampler: plays a recording, whole and pitched by the note, or cut into equal slices, one a key from C-3 up. The recordings are the host's:
 * pf_samples[] points at them. Backwards, looped, filtered, driven, and made rough like an early sampler (fewer bits and a lower rate).
 * Stretch changes the length without the pitch, the old ways: cycles (repeat or skip short pieces, with the metallic ring of 1990s samplers), smooth
 * (the same, each piece placed where the waves line up), cloud (scattered overlapping grains), beats (every step at its own speed, gaps filled by
 * running its tail back and forth). */
#ifndef PF_SAMPLER_H
#define PF_SAMPLER_H
#include "pf_synth.h"
#define PF_NSAMPLES 32
typedef struct { const float *l, *r; int n; double sr; int grid; /* steps it was written in, 0 unknown */ float *gl, *gr; /* the same as cut into a record's groove (pf_turntable_cut), or 0 */ } pf_sample;      /* r = l for mono */
extern pf_sample pf_samples[PF_NSAMPLES + 1];                            /* 1.. */
enum { PM_SAMPLE, PM_MODE, PM_SLICES, PM_TUNE, PM_FINE, PM_START, PM_LENGTH, PM_REVERSE, PM_LOOP, PM_LOOPFROM, PM_ATTACK, PM_RELEASE, PM_STRETCH, PM_TIME, PM_CYCLE, PM_FILTER, PM_CUTOFF, PM_RES, PM_DRIVE, PM_CRUSH, PM_VEL, PM_COMMON };
#define PF_SAMPLER_NPARAM (PM_COMMON + PC_N)
extern const pf_param PF_SAMPLER_PARAMS[PF_SAMPLER_NPARAM];
typedef struct { int on, slot, rel, back; double sr, a, b, pos, base, fade; float vel, env, bend, cutmod, res, time /* multiplies Time */, lev; double ga, gb, da, db, sa, sb; int age, hop, seg; unsigned rng; float z[2][2], hold[2]; double hc; } pf_sampler_voice;
void pf_sampler_start(pf_sampler_voice *v, const float *p, double sr, float note, float vel, float from /* 0..1 into the slice */, int back);
void pf_sampler_release(pf_sampler_voice *v);
void pf_sampler_run(pf_sampler_voice *v, const float *p, float *L, float *R, int n);   /* additive */
#endif
