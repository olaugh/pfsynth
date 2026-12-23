/* pf_kit.c - see pf_kit.h. */
#include "pf_kit.h"
#include <math.h>
#include <string.h>
#define NB PF_CYM_BANDS
#define NM PF_CYM_MODES
#define PI 3.141592653589793
static const double E[NB + 1] = {280, 420, 650, 1000, 1550, 2080, 2480, 2950, 3300, 3900, 5100, 6700, 8800, 12400};   /* band edges, Hz */
static const double V[NB] = {2105, 2360, 2558, 2730, 3054, 3385, 3628, 4331, 5203, 5760, 6400, 7507, 7755};           /* the tones a cymbal keeps from hit to hit */
/* per band: tick, level, bloom s, fast s, slow s, slow share, left-right likeness */
static const float CRASH[NB * 7]={
 0.00676,0.0113,0.00182,0.165,1.01,0.0658,0.15,
 0.00327,0.00546,0.00181,0.357,1.62,0.115,0.15,
 0.00331,0.00551,0.0186,0.268,1.05,0.257,0.06,
 0.00501,0.00835,0.0641,0.17,1.03,0.127,0.08,
 0.00324,0.0054,0.0332,0.122,0.99,0.352,0.2,
 0.00221,0.00369,0.0169,0.08,0.846,0.451,0.3,
 0.0387,0.0245,0.0221,0.104,0.699,0.339,0.35,
 0.0283,0.00663,0.00152,0.149,0.746,0.522,0.3,
 0.0423,0.0671,0.0844,0.149,0.637,0.184,0.3,
 0.0628,0.0221,0.00495,0.314,0.831,0.278,0.3,
 0.0546,0.0335,0.0193,0.443,1.64,0.0292,0.45,
 0.0518,0.0279,0.0231,0.165,0.485,0.713,0.7,
 0.0325,0.0214,0.0282,0.333,1.16,0.02,0.65,
};
static const float HAT[NB * 7]={
 0.0998,0.0857,0.047,0.0168,0.0202,0.1,0.75,
 0.00186,0.0022,0.0491,0.0154,0.0185,0.1,0.75,
 0.043,0.0446,0.00793,0.015,0.018,0.1,0.75,
 0.0079,0.011,0.05,0.3,0.36,0.1,0.75,
 1.76e-07,0.00991,0.05,0.3,0.36,0.1,0.75,
 0.0774,7.96e-07,0.0283,0.112,0.135,0.1,0.75,
 0.0778,5.98e-06,0.0483,0.0151,0.0181,0.1,0.75,
 8.03e-08,0.00825,0.05,0.3,0.36,0.1,0.75,
 0.00839,0.0145,0.05,0.3,0.36,0.1,0.75,
 0.0086,0.0158,0.0223,0.3,0.36,0.1,0.75,
 0.00743,0.0149,0.0141,0.3,0.36,0.1,0.75,
 2.83e-07,0.0128,0.0149,0.3,0.36,0.1,0.75,
 1.2e-07,0.032,0.0312,0.132,0.158,0.1,0.75,
};
static const float WIRES[NB * 7]={
 0.0899,0.0218,0.00706,0.0903,0.108,0.1,0.75,
 0.276,0.0181,0.00146,0.0904,0.109,0.1,0.75,
 0.113,0.00785,0.00152,0.25,0.3,0.1,0.75,
 0.0608,0.0294,0.00139,0.0868,0.104,0.1,0.75,
 0.0687,0.0364,0.012,0.0581,0.0698,0.1,0.75,
 0.103,0.0366,0.0224,0.0539,0.0647,0.1,0.75,
 0.107,0.0976,0.05,0.0445,0.0534,0.1,0.75,
 0.0401,0.0422,0.0197,0.0486,0.0584,0.1,0.75,
 0.0962,0.142,0.05,0.0428,0.0513,0.1,0.75,
 0.191,0.228,0.05,0.0447,0.0536,0.1,0.75,
 0.188,0.234,0.05,0.0468,0.0562,0.1,0.75,
 0.056,0.0968,0.05,0.0498,0.0598,0.1,0.75,
 0.0517,0.0886,0.05,0.053,0.0636,0.1,0.75,
};
/* the ride is voiced by hand: a firm stick, a thin wash that rings for seconds */
static const float RIDE[NB * 7] = {
 .003, .0010, .010, .30, 1.6, .5, .3, .005, .0013, .010, .30, 1.8, .5, .3, .008, .0016, .012, .30, 2.0, .5, .3, .011, .0020, .012, .28, 2.2, .5, .3, .014, .0026, .014, .26, 2.3, .5, .3,
 .018, .0032, .014, .25, 2.4, .5, .35, .022, .0036, .016, .24, 2.4, .5, .35, .026, .0036, .016, .22, 2.3, .5, .35, .034, .0040, .018, .20, 2.1, .5, .4, .040, .0044, .02, .18, 1.9, .45, .4,
 .040, .0044, .02, .16, 1.5, .4, .45, .032, .0036, .02, .14, 1.2, .35, .5, .020, .0024, .02, .12, .9, .3, .5};
/* two more hats, voiced by hand: the stick's click in every band, sizzle that dies at once when the cymbals are pressed together */
static const float CRISP[NB * 7] = {
 .003, .0008, .0012, .016, .075, .16, .8,
 .004, .0012, .0012, .0171, .079, .16, .8,
 .007, .002, .0012, .0182, .083, .16, .8,
 .012, .004, .0012, .0193, .087, .16, .8,
 .02, .007, .0012, .0204, .091, .16, .8,
 .03, .012, .0012, .0215, .095, .16, .8,
 .045, .02, .0012, .0226, .099, .16, .8,
 .055, .027, .0012, .0237, .103, .16, .8,
 .07, .038, .0012, .0248, .107, .16, .8,
 .085, .052, .0012, .0259, .111, .16, .8,
 .095, .064, .0012, .027, .115, .16, .8,
 .095, .066, .0012, .0281, .119, .16, .8,
 .085, .058, .0012, .0292, .123, .16, .8,
};
static const float LOOSE[NB * 7] = {
 .006, .002, .002, .03, .14, .3, .7,
 .009, .003, .002, .0308, .143, .3, .7,
 .016, .006, .002, .0316, .146, .3, .7,
 .026, .011, .002, .0324, .149, .3, .7,
 .034, .017, .002, .0332, .152, .3, .7,
 .045, .025, .002, .034, .155, .3, .7,
 .055, .034, .002, .0348, .158, .3, .7,
 .06, .04, .002, .0356, .161, .3, .7,
 .065, .048, .002, .0364, .164, .3, .7,
 .066, .054, .002, .0372, .167, .3, .7,
 .062, .056, .002, .038, .17, .3, .7,
 .052, .05, .002, .0388, .173, .3, .7,
 .038, .038, .002, .0396, .176, .3, .7,
};
static double u(unsigned *r) { *r = *r * 1664525u + 1013904223u; return (*r >> 8) / 16777216.; }
static double g(unsigned *r) { return (u(r) + u(r) + u(r) + u(r) - 2) * 1.732; }
static double run(pf_kit_bp *f, double x) { double y = f->b0 * (x - f->x2) - f->a1 * f->y1 - f->a2 * f->y2; f->x2 = f->x1; f->x1 = x; f->y2 = f->y1; f->y1 = y; return y; }
static pf_kit_bp band(double f0, double al, double sr) { double a0 = 1 + al; return (pf_kit_bp){al / a0, -2 * cos(2 * PI * f0 / sr) / a0, (1 - al) / a0, 0, 0, 0, 0}; }

static void cym_decay(pf_kit_cym *c, double k) { for (int b = 0; b < NB; b++) { c->d1[b] = exp(-1 / (c->par[b][3] * k * c->sr)); c->d2[b] = exp(-1 / (c->par[b][4] * k * c->sr)); } }
static void cym_init(pf_kit_cym *c, const float *par, double keep, double modes, double tune, double sr, unsigned seed)
{
    memset(c, 0, sizeof *c); c->sr = sr; c->keep = keep; c->modes = modes; c->hiss = 1; c->rng = seed * 977u + 5; c->ch = 1; c->cg = -1; for (int i = 0; i < NB * 7; i++) c->par[i / 7][i % 7] = par[i];
    for (int b = 0; b < NB; b++) {
        double lo = E[b] * tune, hi = E[b + 1] * tune, f0 = sqrt(lo * hi), w = 2 * PI * f0 / sr, al = sin(w) * sinh(.65 * log(hi / lo) * w / sin(w)); int m = 0;
        for (int j = 0; j < 3; j++) for (int s = 0; s < 3; s++) c->f[b][j][s] = band(f0, al, sr);
        c->nm[b] = 1 / sqrt((hi - lo) * 2 / sr);
        for (int j = 0; j < NM; j++) { double h = lo * pow(hi / lo, (j + u(&c->rng)) / NM), p = 2 * PI * u(&c->rng); c->w[b][j][0] = cos(2 * PI * h / sr); c->w[b][j][1] = sin(2 * PI * h / sr); c->q[b][j][0] = cos(p); c->q[b][j][1] = sin(p); c->pan[b][j] = u(&c->rng); c->c[b][j] = .35 * exp(.5 * g(&c->rng)); }
        for (int j = 0; j < NB; j++) if (V[j] >= E[b] && V[j] < E[b + 1] && m < NM) { c->w[b][m][0] = cos(2 * PI * V[j] * tune / sr); c->w[b][m][1] = sin(2 * PI * V[j] * tune / sr); c->c[b][m++] = 1.5; }
    }
    cym_decay(c, 1);
}
static void cym_hit(pf_kit_cym *c, double v, double tick)
{
    if (c->ch < .99) for (int b = 0; b < NB; b++) c->a1[b] *= c->ch, c->a2[b] *= c->ch;
    c->ch = 1; c->cg = -1; c->lev = 1;
    for (int b = 0; b < NB; b++) {
        const double *p = c->par[b]; double e = v * exp(.1 * g(&c->rng)) * pow(v, .025 * b), now = (c->a1[b] + c->a2[b]) * (1 - c->up[b]) * c->keep;   /* harder = brighter */
        c->tick[b] = e * p[0] * tick; c->a1[b] = e * p[1] * (1 - p[5]) + c->keep * c->a1[b]; c->a2[b] = e * p[1] * p[5] + c->keep * c->a2[b]; c->up[b] = 1 - fmin(1, now / (c->a1[b] + c->a2[b] + 1e-12));
    }
}
static void cym_run(pf_kit_cym *c, float *L, float *R, int n, double gl, double gr)      /* adds */
{
    if (c->lev < 1e-6) return;
    const double sr = c->sr, dt = exp(-1 / (.004 * sr)), dc = exp(-1 / (.12 * sr)), less = 1 - c->hiss, tone = c->modes * (1 + 1.6 * less); double du[NB], top[NB]; for (int b = 0; b < NB; b++) { du[b] = exp(-1 / (c->par[b][2] * sr)); top[b] = less > 0 && b > 7 ? exp(-.28 * less * (b - 7)) : 1; }
    for (int t = 0; t < n; t++) {
        double l = 0, r = 0; if (c->cg > 0) { c->cg -= 1 / sr; if (c->cg <= 0) c->cg = -2; } else if (c->cg == -2) c->ch *= dc;   /* the hand closes: about 70 dB a second */
        for (int b = 0; b < NB; b++) {
            const double e = (c->a1[b] + c->a2[b]) * (1 - c->up[b]) + c->tick[b], ns = c->nm[b] * c->hiss, lk = c->par[b][6], A = sqrt(lk), B = sqrt(1 - lk); double x[3], ml = 0, mr = 0;
            for (int j = 0; j < 3; j++) x[j] = run(&c->f[b][j][2], run(&c->f[b][j][1], run(&c->f[b][j][0], g(&c->rng))));
            if (c->modes > 0) for (int m = 0; m < NM; m++) { double *q = c->q[b][m], *w = c->w[b][m], a = q[0], d = q[1]; q[0] = a * w[0] - d * w[1]; q[1] = a * w[1] + d * w[0]; ml += c->c[b][m] * c->pan[b][m] * a; mr += c->c[b][m] * (1 - c->pan[b][m]) * d; }
            l += top[b] * e * ((A * x[0] + B * x[1]) * ns + tone * ml); r += top[b] * e * ((A * x[0] + B * x[2]) * ns + tone * mr);
            c->tick[b] *= dt; c->a1[b] *= c->d1[b]; c->a2[b] *= c->d2[b]; c->up[b] *= du[b];
        }
        L[t] += (float)(l * c->ch * gl); R[t] += (float)(r * c->ch * gr);
    }
    double s = 0; for (int b = 0; b < NB; b++) s += (c->a1[b] + c->a2[b]) * c->ch + c->tick[b]; c->lev = s;
}
static void head(pf_kit *k, double f, double a, double tau, double ph, double drop, double v, double tune, double pan)
{
    pf_kit_ring *q = k->ring; for (int i = 0; i < 48; i++) { if (!k->ring[i].on) { q = &k->ring[i]; break; } if (k->ring[i].x / k->ring[i].tau > q->x / q->tau) q = &k->ring[i]; }
    *q = (pf_kit_ring){0, f * tune, v * a * exp(.08 * g(&k->rng)), tau, ph, drop * v, cos((pan + 1) * PI / 4) * sqrt(2), sin((pan + 1) * PI / 4) * sqrt(2), 1};
}
void pf_kit_init(pf_kit *k, double sr, unsigned seed)
{
    memset(k, 0, sizeof *k); k->sr = sr; k->rng = seed * 31u + 9; k->rattle = k->sizzle = 1; for (int i = 0; i < PF_KIT_NUM; i++) k->gain[i] = 1;
    pf_rock_init(&k->kick, sr); k->kick.rng += 7919u * seed; k->kick.kick_hz = 52.98; k->kick.kick_t = .056; for (int j = 0; j < 2; j++) k->kz[j] = band(260, sin(2 * PI * 260 / sr) * .62, sr);
    cym_init(&k->crash, CRASH, .4, .35, 1, sr, seed + 1); cym_init(&k->crash2, CRASH, .4, .35, 1.12, sr, seed + 2); for (int b = 0; b < NB; b++) for (int i = 0; i < 2; i++) { k->crash.par[b][i] *= 1.35; k->crash2.par[b][i] *= 1.35; }
    k->crash.hiss = k->crash2.hiss = .6;      /* less noise, more tone, as loud */
    cym_init(&k->ride, RIDE, .75, .45, 1.03, sr, seed + 3);
    cym_init(&k->hat, HAT, .3, .15, 1, sr, seed + 4); cym_init(&k->wires, WIRES, .3, 0, 1, sr, seed + 5); cym_init(&k->twires, WIRES, .3, 0, 1, sr, seed + 6);
    for (int b = 0; b < NB; b++) { k->twires.par[b][0] *= .42; k->twires.par[b][1] *= .42; } cym_decay(&k->twires, .5);
}
void pf_kit_hats(pf_kit *k, int kind)
{
    if (kind == k->hats) return; unsigned s = k->rng; k->hats = kind; cym_init(&k->hat, kind == 1 ? CRISP : kind == 2 ? LOOSE : HAT, .3, kind ? .5 : .15, kind == 1 ? 1.22 : kind == 2 ? 1.08 : 1, k->sr, s >> 7);
}
/* pitch, body decay s, stick contact s, glide, stick crack, wire level, wires' return rad/s, bounce, preload, the four bands 1.4 3.2 5.8 9.8 kHz, shell ring, its decay, brightness of the modes, level */
static const float SNARE[4][17] = {
 {186, .028, .0013, .050, .42, .27, 125, .54, .004, .66, .78, .56, .09, .05, .045, 1.15, .72},      /* maple */
 {204, .026, .0010, .045, .55, .31, 135, .57, .004, .55, .90, .72, .15, .22, .085, 1.35, .64},     /* steel */
 {152, .040, .0018, .070, .34, .33, 98, .54, .003, .90, .70, .40, .05, .03, .040, 1.05, .70},      /* fat */
 {262, .018, .0009, .035, .60, .30, 165, .48, .006, .50, .90, .74, .16, .10, .040, 1.3, .74}};    /* piccolo */
/* the two heads' coupled modes and the shell's: ratio to the lowest, level struck off centre, decay relative to the lowest */
static const float SMODE[PF_SN_MODES][3] = {{1, 1, 1}, {1.71, .75, .8}, {1.59, .45, .75}, {2.14, .45, .7}, {2.30, .50, .6}, {2.65, .40, .65}, {2.92, .42, .6}, {3.16, .36, .6}, {3.50, .36, .55}, {3.9, .30, .5}, {3.45, 1, 0}, {5.05, .8, 0}, {8.1, .5, 0}};
void pf_kit_snares(pf_kit *k, int kind)
{
    static const double BF[4] = {1400, 3200, 5800, 9800}; pf_kit_snare *s = &k->sn; const float *p; if (kind == k->snares || kind < 0 || kind > 4) return; k->snares = kind; if (!kind) return; p = SNARE[kind - 1]; memset(s, 0, sizeof *s); s->t = 1;
    for (int i = 0; i < PF_SN_MODES; i++) { int sh = i >= 10; double tau = sh ? p[14] * (13 - i) / 3 : p[1] * SMODE[i][2]; s->f[i] = p[0] * SMODE[i][0] * (1 + .01 * g(&k->rng)); if (sh) s->f[i] *= 186 / p[0]; s->r[i] = exp(-1 / (tau * k->sr)); }
    for (int i = 0; i < PF_SN_WIRES; i++) { s->om[i] = p[6] * exp(.38 * g(&k->rng)); s->e[i] = p[7] * (.85 + .3 * u(&k->rng)); }
    for (int i = 0; i < 4; i++) for (int j = 0; j < 3; j++) s->bp[i][j] = band(BF[i], .75 * sin(2 * PI * BF[i] / k->sr), k->sr);
}
static void snare_hit(pf_kit *k, double v)      /* no two hits land on the same spot: the mix of modes moves with it */
{
    pf_kit_snare *s = &k->sn; const float *p = SNARE[k->snares - 1]; double hard = pow(v, .35), rim = v > .9 ? (v - .9) * 6 : 0, tune = exp(.003 * g(&k->rng));
    s->t = 0; s->tc = p[2] / (.45 + .65 * hard) * exp(.16 * g(&k->rng)); s->amp = v * exp(.04 * g(&k->rng)); s->crack = p[4] * pow(v, 1.7) * exp(.28 * g(&k->rng)) * (1 + .5 * rim); s->glide = p[3] * v; s->lev = 1;
    for (int i = 0; i < PF_SN_MODES; i++) { double a = SMODE[i][1] * (i >= 10 ? p[13] * (.6 * v + rim) : i ? pow(p[15], .5 * SMODE[i][0]) * exp(.45 * g(&k->rng)) : 1); s->a[i] = a; s->g[i] = tune; s->y1[i] *= .6; s->y2[i] *= .6; }
}
static void snare_run(pf_kit *k, float *L, float *R, int n)      /* adds */
{
    pf_kit_snare *s = &k->sn; const float *p; if (!k->snares || s->lev < 1e-6) return; p = SNARE[k->snares - 1];
    const double sr = k->sr, q0 = k->rattle, w3 = pow(q0, .35), w4 = pow(q0, .7), dt = 1 / sr, dg = exp(-1 / (.012 * sr)), db = exp(-1 / (.007 * (.5 + .5 * q0) * sr)), dc = exp(-1 / (.0016 * sr)); double c1[PF_SN_MODES], c2[PF_SN_MODES], gn[PF_SN_MODES], lev = 0;
    for (int t = 0; t < n; t++, s->n++) {
        if (!(t & 15)) for (int i = 0; i < PF_SN_MODES; i++) { double w = 2 * PI * s->f[i] * (s->g[i] > 0 ? s->g[i] : 1) * (1 + s->glide * (i < 10)) / sr; c1[i] = 2 * s->r[i] * cos(w); c2[i] = -s->r[i] * s->r[i]; gn[i] = s->a[i] * sin(w) * 2 / (fmax(s->tc, 1e-4) * sr); }
        double F = 0, y = 0, h, hv; if (s->t < s->tc) { double q = sin(PI * s->t / s->tc); F = s->amp * q * q; } s->t += dt; s->glide *= dg;
        for (int i = 0; i < PF_SN_MODES; i++) { double z = c1[i] * s->y1[i] + c2[i] * s->y2[i] + gn[i] * F; s->y2[i] = s->y1[i]; s->y1[i] = z; y += z; }
        h = s->y1[0] + .5 * s->y1[1]; hv = (h - s->h) * sr; s->h = h;
        for (int i = 0; i < PF_SN_WIRES; i++) { s->u[i] -= s->om[i] * s->om[i] * (s->x[i] + p[8]) * dt; s->x[i] += s->u[i] * dt; if (s->x[i] < h) { double d = hv - s->u[i]; s->x[i] = h; if (d > 0) { s->u[i] = hv + s->e[i] * d; if (s->air[i] > .0015) s->buzz += d * 1.3e-4; } s->air[i] = 0; } else s->air[i] += dt; }
        double a = g(&k->rng), b = g(&k->rng), c = g(&k->rng), e = q0 * p[5] * s->buzz / (1 + .5 * s->buzz), o[3] = {0}, x[3]; x[0] = a * (e + (.35 + .65 * q0) * s->crack); x[1] = b * e; x[2] = c * e; s->buzz *= db; s->crack *= dc;
        for (int j = 0; j < 3; j++) for (int i = 0; i < 4; i++) o[j] += p[9 + i] * (i == 2 ? w3 : i == 3 ? w4 : 1) * run(&s->bp[i][j], x[j]);
        y = p[16] * .5 * y; L[t] += (float)(y + .8 * o[0] + .35 * o[1]); R[t] += (float)(y + .8 * o[0] + .35 * o[2]);
    }
    for (int i = 0; i < PF_SN_MODES; i++) lev += fabs(s->y1[i]) + fabs(s->y2[i]); s->lev = lev + s->buzz + s->crack + (s->t < .3);
}
void pf_kit_hit(pf_kit *k, int d, double v)
{
    static const double TOM[3][3] = {{151, .2, .13}, {122, .22, .15}, {88, .34, .17}};
    if (d < 0 || d >= PF_KIT_NUM) return;
    if (d == PF_KIT_CHOKE) { k->crash.cg = k->crash2.cg = k->ride.cg = 1e-4; return; }
    v *= k->gain[d]; if (v <= 0) return;
    if (d == PF_KIT_KICK) {      /* a bigger drum with less noise than pf_perc's (voted 2026-12-23): lower, rings longer */
        pf_rock *r = &k->kick; pf_rock_kick(r, v); k->km = .42 * v; k->kph = 5.2; k->kn = .0585 * v; k->kr = .0099 * v;
        r->khz *= .92; r->kz[0][0] += .3 * v; r->kenv[0] *= 1.1; for (int i = 1; i < 4; i++) r->kenv[i] *= .45;
    }
    else if (d == PF_KIT_SNARE && k->snares) snare_hit(k, v);
    else if (d == PF_KIT_SNARE) {
        double tune = exp(.004 * g(&k->rng)); cym_hit(&k->wires, v, 1);
        head(k, 171.3, .48, .07, .4, .12, v, tune, 0); head(k, 262, .05, .035, .7, .12, v, tune, 0); head(k, 320, .07, .035, 1, .12, v, tune, 0); head(k, 407, .04, .025, 2, .12, v, tune, 0);
    }
    else if (d <= PF_KIT_HAT_FOOT && k->hats) {      /* a harder stroke pushes the cymbals apart a little; the foot closes them with a soft clap, no stick */
        double loose = d == PF_KIT_HAT ? .75 + .5 * v : d == PF_KIT_HAT_OPEN ? 6.5 : .9; k->hat.hiss = k->sizzle; cym_decay(&k->hat, loose * (.65 + .35 * k->sizzle) * exp(.12 * g(&k->rng))); k->hat.keep = d == PF_KIT_HAT_OPEN ? .35 : .06; cym_hit(&k->hat, d == PF_KIT_HAT_FOOT ? .45 * v : d == PF_KIT_HAT_OPEN ? .52 * v : .64 * v, d == PF_KIT_HAT_FOOT ? .25 : exp(.1 * g(&k->rng)));
    }
    else if (d <= PF_KIT_HAT_FOOT) { cym_decay(&k->hat, d == PF_KIT_HAT_OPEN ? 4 : d == PF_KIT_HAT ? 1 : .5); if (d != PF_KIT_HAT_OPEN) k->hat.keep = .1; else k->hat.keep = .3; cym_hit(&k->hat, d == PF_KIT_HAT_FOOT ? .5 * v : v, 1); }
    else if (d <= PF_KIT_CRASH2) cym_hit(d == PF_KIT_CRASH ? &k->crash : &k->crash2, v, 1);
    else if (d == PF_KIT_RIDE) cym_hit(&k->ride, v, 1);
    else if (d == PF_KIT_BELL) { cym_hit(&k->ride, .6 * v, 1.2); static const double B[4][3] = {{812, .05, .5}, {1330, .045, .42}, {2140, .035, .33}, {3480, .02, .22}}; for (int i = 0; i < 4; i++) head(k, B[i][0], B[i][1], B[i][2], i, 0, v, 1, .35); }
    else {
        const double *t = TOM[d - PF_KIT_TOM1], pan = (d - PF_KIT_TOM1) * .4 - .35, tune = exp(.004 * g(&k->rng)); cym_hit(&k->twires, v, 1);
        head(k, t[0], t[1], t[2], .4, .1, v, tune, pan); head(k, t[0] * 1.52, t[1] * .32, t[2] * .55, 1, .1, v, tune, pan); head(k, t[0] * 2.1, t[1] * .14, t[2] * .35, 2, .1, v, tune, pan);
    }
}
void pf_kit_render(pf_kit *k, float *L, float *R, int n)
{
    const double sr = k->sr, nm = 1 / sqrt(300 * 2 / sr), e1 = exp(-1 / (.032 * sr)), e2 = exp(-1 / (.014 * sr)), e3 = exp(-1 / (.12 * sr)), dw = 2 * PI * 96 / sr, dd = exp(-1 / (.012 * sr));
    for (int a = 0; a < n; a += 128) {
        int m = n - a < 128 ? n - a : 128; float b[128] = {0}, *l = L + a, *r = R + a; pf_rock_process(&k->kick, b, m);
        for (int t = 0; t < m; t++) {
            double y = b[t]; if (k->km + k->kr > 1e-7) { y += k->km * sin(k->kph) + (k->kn + k->kr) * nm * run(&k->kz[1], run(&k->kz[0], g(&k->rng))); k->kph += dw; k->km *= e1; k->kn *= e2; k->kr *= e3; }
            l[t] = r[t] = (float)(.69 * y);
        }
        for (int i = 0; i < 48; i++) { pf_kit_ring *q = &k->ring[i]; if (!q->on) continue;
            double dr = q->drop * exp(-q->x / .012); for (int t = 0; t < m; t++) { double e = q->x / q->tau, y = q->amp * exp(-e * e) * fmin(1, q->x / .0008) * sin(q->ph); q->ph += 2 * PI * q->f * (1 + dr) / sr; dr *= dd; q->x += 1 / sr; l[t] += (float)(y * q->gl); r[t] += (float)(y * q->gr); }
            if (q->x > 4 * q->tau) q->on = 0; }
        cym_run(&k->crash, l, r, m, 1.15, .75); cym_run(&k->crash2, l, r, m, .7, 1.15); cym_run(&k->ride, l, r, m, .75, 1.15); cym_run(&k->hat, l, r, m, 1.12, .85); cym_run(&k->wires, l, r, m, 1, 1); snare_run(k, l, r, m); cym_run(&k->twires, l, r, m, 1, 1);
    }
}
