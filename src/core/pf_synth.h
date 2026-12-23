/* pf_synth: a playable analogue-style synthesizer voice and a small drum machine, from constants (no samples, no tables).
 *
 * The voice: two oscillators (saw, pulse with modulated width, triangle, sine; hard sync, cross modulation), sub and noise, up to six
 * detuned free-running copies spread over the stereo field, a drive, a high-pass, a 4-pole ladder (or 2-pole low / band / high) filter
 * per side, two ADSR envelopes, one LFO, glide and slow drift. Parameters are a plain float array described by a table, so a host can
 * list them, and may change while a voice sounds. Nothing here is measured from a recording. No allocation. */
#ifndef PF_SYNTH_H
#define PF_SYNTH_H

typedef struct { const char *name, *group; float lo, hi, def; const char *choices; /* "a|b|c" or 0 */ int curve; /* 1: exponential slider */ } pf_param;

enum { PS_W1, PS_PW1, PS_W2, PS_PW2, PS_LEV2, PS_SEMI2, PS_FINE2, PS_SYNC, PS_XMOD, PS_SUB, PS_NOISE, PS_UNISON, PS_DETUNE, PS_SPREAD,
       PS_FTYPE, PS_CUT, PS_RES, PS_FENV, PS_KEY, PS_FVEL, PS_HP, PS_DRIVE, PS_FA, PS_FD, PS_FS, PS_FR, PS_AA, PS_AD, PS_AS, PS_AR, PS_AVEL,
       PS_LRATE, PS_LSHAPE, PS_LPITCH, PS_LCUT, PS_LPW, PS_LDELAY, PS_GLIDE, PS_DRIFT, PS_COMMON };
enum { PD_TYPE, PD_TUNE, PD_DECAY, PD_TONE, PD_SNAP, PD_DRIVE, PD_COMMON };
/* the mixer settings every instrument has, after its own */
enum { PC_LEVEL, PC_PAN, PC_CHORUS, PC_DELAY, PC_REVERB, PC_DUCK, PC_N };
#define PF_SYNTH_NPARAM (PS_COMMON + PC_N)
#define PF_DRUM_NPARAM (PD_COMMON + PC_N)
#define PF_SYNTH_MAXPARAM PF_SYNTH_NPARAM
extern const pf_param PF_SYNTH_PARAMS[PF_SYNTH_NPARAM], PF_DRUM_PARAMS[PF_DRUM_NPARAM];
#define PF_UNI 6

typedef struct { double ph, prev; float blep; } pf_osc;
typedef struct { float v; int stage; } pf_env;
typedef struct {
    double sr; unsigned rng; int on, gate;
    pf_osc a[PF_UNI], b[PF_UNI]; double sub; float drift[PF_UNI], dtgt[PF_UNI];
    float vel, pitch, target, bend;         /* semitones (MIDI); bend is added at once */
    float cutmod, res;                      /* octaves added to the cutoff; resonance override, < 0 = the patch's */
    pf_env fe, ae; double lfo; float lhold, age, cutz, gz;
    float s[2][4], hp[2][2], dec[2][2][3];
} pf_synth_voice;
void pf_synth_start(pf_synth_voice *v, const float *p, double sr, float note, float vel, unsigned seed, float from /* glide start, or < 0 */);
void pf_synth_legato(pf_synth_voice *v, float note);   /* new pitch, envelopes run on */
void pf_synth_release(pf_synth_voice *v);
void pf_synth_run(pf_synth_voice *v, const float *p, float *L, float *R, int n);   /* additive; v->on = 0 once silent */

typedef struct { double sr; unsigned rng; int on; float vel, note, t, choke; double ph[6]; float f[8]; } pf_drum_voice;
void pf_drum_start(pf_drum_voice *v, double sr, float note, float vel, unsigned seed);
void pf_drum_run(pf_drum_voice *v, const float *p, float *mono, int n);            /* additive */
#endif
