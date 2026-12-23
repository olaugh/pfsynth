/* pf_orch.h - orchestral colours for precalc rendering: chimes, glockenspiel, sleigh bells, timpani, bass drum, cymbal swell, pipe organ, choir.
 * Portable C, no allocation, no tables of recorded data. Each call ADDS one note to a stereo buffer. */
#ifndef PF_ORCH_H
#define PF_ORCH_H
enum { PF_CHIME, PF_GLOCK, PF_SLEIGH, PF_TIMPANI, PF_BASSDRUM, PF_SWELL, PF_ORGAN, PF_CHOIR_AH, PF_CHOIR_OO, PF_ORCH_KINDS };
/* midi: sounding pitch (chimes: the strike note). vel 0..1. hold: seconds until release (organ, choir), or to the peak (swell).
 * at: start in samples; n: buffer length. seed: any number; a different one is a different player or stroke. */
void pf_orch_note(int kind, double midi, double vel, double hold, unsigned seed, float *L, float *R, long at, long n, double sr);
#endif
