/* pf_acid: a TB-303 style bass voice. The signal path (filter, envelopes, accent, slide and their measured constants) is a C port of
 * Robin Schmidt's Open303, https://github.com/RobinSchmidt/Open303, MIT license (c) 2009: see LICENSE-Open303.txt here. The oscillator is
 * our own band-limited one, from constants. One voice, monophonic: a trigger restarts the envelopes, a slide only moves the pitch. */
#ifndef PF_ACID_H
#define PF_ACID_H
#include "pf_synth.h"
enum { PA_WAVE, PA_CUT, PA_RES, PA_ENV, PA_DECAY, PA_ACCENT, PA_SLIDE, PA_GATE, PA_DRIVE, PA_COMMON };
#define PF_ACID_NPARAM (PA_COMMON + PC_N)
extern const pf_param PF_ACID_PARAMS[PF_ACID_NPARAM];
typedef struct { double b0,b1,a1,x1,y1; } pf_1p;
typedef struct { double b0,b1,b2,a1,a2,x1,x2,y1,y2; } pf_bq;
typedef struct {
    double sr; int on, gate, accent; double freq, target, bend, ph, prev, blep, menv, rc2, aenv, y1,y2,y3,y4, aa[12]; pf_1p hp1,hp2,ap,fh; pf_bq dec,notch;
    double cutmod, res, step, age, quiet, gain;
} pf_acid_voice;
void pf_acid_start(pf_acid_voice *v, const float *p, double sr, float note, float vel, double step_sec /* a tracker row; 0: hold until released */);
void pf_acid_legato(pf_acid_voice *v, float note, float vel, double step_sec);
void pf_acid_release(pf_acid_voice *v);
void pf_acid_run(pf_acid_voice *v, const float *p, float *mono, int n);     /* additive */
#endif
