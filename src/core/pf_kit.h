/* pf_kit.h - a rock drum kit, all code (no samples): pf_perc's kick with a shell and a knock, a snare (gated head modes and
 * banded wires), three toms, hi-hat, two crashes and a ride. A cymbal is thirteen bands of noise and weak modes: a stick
 * tick, a shimmer that blooms, a two-stage decay; a new stroke keeps part of the old ring. Stereo, streaming, no allocation.
 * Background: experiments/electric-hand/README.md (kit.c). */
#ifndef PF_KIT_H
#define PF_KIT_H
#include "pf_perc.h"
#define PF_CYM_BANDS 13
#define PF_CYM_MODES 5
enum { PF_KIT_KICK, PF_KIT_SNARE, PF_KIT_HAT, PF_KIT_HAT_OPEN, PF_KIT_HAT_FOOT, PF_KIT_CRASH, PF_KIT_CRASH2, PF_KIT_RIDE, PF_KIT_BELL,
       PF_KIT_TOM1, PF_KIT_TOM2, PF_KIT_TOM3, PF_KIT_CHOKE, PF_KIT_NUM };
typedef struct { double b0, a1, a2, x1, x2, y1, y2; } pf_kit_bp;
typedef struct {
    double sr, keep, modes, hiss, ch, cg, lev; unsigned rng; pf_kit_bp f[PF_CYM_BANDS][3][3];
    double c[PF_CYM_BANDS][PF_CYM_MODES], q[PF_CYM_BANDS][PF_CYM_MODES][2], w[PF_CYM_BANDS][PF_CYM_MODES][2], pan[PF_CYM_BANDS][PF_CYM_MODES];
    double par[PF_CYM_BANDS][7], tick[PF_CYM_BANDS], a1[PF_CYM_BANDS], a2[PF_CYM_BANDS], up[PF_CYM_BANDS], d1[PF_CYM_BANDS], d2[PF_CYM_BANDS], nm[PF_CYM_BANDS];
} pf_kit_cym;
typedef struct { double x, f, amp, tau, ph, drop, gl, gr; int on; } pf_kit_ring;
#define PF_SN_MODES 13
#define PF_SN_WIRES 20
/* a snare drum: a stick pulse drives the heads' modes and the shell; twenty wires lie on the lower head, are thrown off by it, fall back and rattle */
typedef struct {
    double f[PF_SN_MODES], g[PF_SN_MODES], r[PF_SN_MODES], a[PF_SN_MODES], y1[PF_SN_MODES], y2[PF_SN_MODES], push, glide, t, tc, amp, crack, h, x[PF_SN_WIRES], u[PF_SN_WIRES], om[PF_SN_WIRES], e[PF_SN_WIRES], air[PF_SN_WIRES], buzz, lev; int n; pf_kit_bp bp[4][3];
} pf_kit_snare;
typedef struct {
    double sr; unsigned rng; double gain[PF_KIT_NUM];      /* per drum, 1 = the kit's own balance */
    pf_rock kick; pf_kit_bp kz[2]; double km, kn, kr, kph;
    int hats;             /* 0 the first hat (a poor fit: it swells), 1 crisp, 2 loose and darker */
    int snares; pf_kit_snare sn;      /* 0 the first snare, 1 maple, 2 steel, 3 fat, 4 piccolo */
    double rattle, sizzle;            /* 1 = as made; less: the snare's wires quieter, duller and shorter; the hat's noise gives way to its metal tones */
    pf_kit_cym crash, crash2, ride, hat, wires, twires; pf_kit_ring ring[48];
} pf_kit;
void pf_kit_init(pf_kit *k, double sr, unsigned seed);
void pf_kit_hats(pf_kit *k, int kind);
void pf_kit_snares(pf_kit *k, int kind);
void pf_kit_hit(pf_kit *k, int drum, double vel);          /* vel 0..1 (1 = as hard as it goes) */
void pf_kit_render(pf_kit *k, float *l, float *r, int n);  /* overwrites */
#endif
