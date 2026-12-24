/* pf_pedals.c - see pf_pedals.h. */
#include "pf_pedals.h"
#include <math.h>
#include <string.h>
#define OS 4
#define PI 3.141592653589793
#define DI .014                      /* pf_amp's guitar level against ours */
#define ON(q) (p->k[q][0] > .5)
void pf_pedals_reset(pf_pedals *p)
{
    pf_amp_reset(&p->w); pf_amp_reset(&p->d); p->ge = p->ce = p->olp1 = p->olp2 = p->oenv = p->osub = p->olast = p->odc = p->dcu = p->f1 = p->f2 = p->fb = p->fdc = p->ft = p->h1 = p->h2 = p->t1 = p->t2 = p->dt = p->pfb = p->ffb = 0; p->osign = 1; p->gg = p->cg = 1; p->iw = 0;
    memset(&p->up, 0, sizeof p->up); memset(&p->dn, 0, sizeof p->dn); memset(p->ap, 0, sizeof p->ap); memset(p->fl, 0, sizeof p->fl); p->fi = 0;
}
void pf_pedals_update(pf_pedals *p)
{
    int m = (int)p->k[PF_PED_WAH][1]; p->w.model = p->d.model = 0; p->w.cab = p->d.cab = 0; p->w.pedal = 0; p->w.wah = m == 2 ? 3 : m == 3 ? 4 : 1; p->w.wah_range = p->k[PF_PED_WAH][2]; if (m == 2 || m == 3) p->w.wah_pos = .1; pf_amp_update(&p->w);
    p->d.wah = 0; p->d.pedal = 1; p->d.drive = p->k[PF_PED_DIST][1]; p->d.tone = p->k[PF_PED_DIST][2]; p->d.level = .5; pf_amp_update(&p->d);
    /* Match the pedal to bypass before the amp. As the diodes saturate, raising
     * Drive adds less gain. Level at noon is nominal, zero mutes the pedal. */
    static const double trim_db[] = {4.5, 18, 28, 31.5, 33};
    double pos = 4 * fmax(0, fmin(1, p->d.drive));
    int i = pos < 4 ? (int)pos : 3;
    double db = trim_db[i] + (pos - i) * (trim_db[i + 1] - trim_db[i]);
    p->dist_out = 2 * p->k[PF_PED_DIST][3] * pow(10, -db / 20) / DI;
}
void pf_pedals_init(pf_pedals *p, double sr)
{
    memset(p, 0, sizeof *p); p->sr = sr; p->beat = .5; pf_amp_init(&p->w, sr); pf_amp_init(&p->d, sr);
    for (int i = 0; i < PF_PED_TAPS; i++) { double x = (i - PF_PED_TAPS / 2 + .5) / OS, u = (i + .5) / PF_PED_TAPS; p->fir[i] = sin(PI * x * .85) / (PI * x) * (.42 - .5 * cos(2 * PI * u) + .08 * cos(4 * PI * u)); }
    pf_pedals_reset(p); pf_pedals_update(p);
}
static double phase(const pf_pedals *p, long f, double beats) { double x = f / (p->sr * p->beat * (beats > .01 ? beats : .01)); return x - floor(x); }
static void put(pf_ped_line *l, double v) { l->i = l->i ? l->i - 1 : PF_PED_TAPS - 1; l->z[l->i] = l->z[l->i + PF_PED_TAPS] = v; }
/* the clipping pedals, at 4x: octave up and down, fuzz, overdrive */
static double dirt(pf_pedals *p, double x)
{
    const double fs = p->sr * OS;
    if (ON(PF_PED_OCTAVE)) {
        const double *k = p->k[PF_PED_OCTAVE], a = 1 - exp(-2 * PI * 190 / fs); p->olp1 += a * (x - p->olp1); p->olp2 += a * (p->olp1 - p->olp2); double s = p->olp2, e = fabs(s);
        p->oenv += (e > p->oenv ? .004 : 1 - exp(-1 / (.05 * fs))) * (e - p->oenv); if (s > .25 * p->oenv && p->olast < 0) { p->osign = -p->osign; p->olast = 1; } else if (s < -.25 * p->oenv) p->olast = -1;   /* a flip-flop halves the frequency */
        p->osub += (1 - exp(-2 * PI * 260 / fs)) * (p->osign * p->oenv * 1.6 - p->osub); double u = fabs(x) * 1.6; p->dcu += (1 - exp(-2 * PI * 60 / fs)) * (u - p->dcu); x = x * k[3] + 2.4 * k[1] * p->osub + 1.4 * k[2] * (u - p->dcu);
    }
    if (ON(PF_PED_FUZZ)) {       /* two transistors: starved bias, so the tail gates and splutters; the first loads up as it is hit */
        const double *k = p->k[PF_PED_FUZZ], g = 4 * pow(60, k[1]); p->f1 += (1 - exp(-2 * PI * 70 / fs)) * (x - p->f1); double v = (x - p->f1) * g; p->fb += (1 - exp(-1 / (.03 * fs))) * (fabs(v) - p->fb);
        double b = .12 + .10 * tanh(.02 * p->fb), y = tanh(v * .8 - b) + tanh(b); y = y > 0 ? tanh(3 * y) : .8 * tanh(2.2 * y); if (fabs(v) < .5) y *= fabs(v) * 2; p->fdc += (1 - exp(-2 * PI * 30 / fs)) * (y - p->fdc); y -= p->fdc;
        double fc = 500 * pow(14, k[2]); p->ft += (1 - exp(-2 * PI * fc / fs)) * (y - p->ft); p->f2 += (1 - exp(-2 * PI * 700 / fs)) * (y - p->f2); x = (p->ft - .35 * p->f2 * (1 - k[2])) * 2.6 * k[3];
    }
    if (ON(PF_PED_DRIVE)) {      /* the green one: only what is above 720 Hz is driven hard, the clean signal goes along */
        const double *k = p->k[PF_PED_DRIVE]; p->h1 += (1 - exp(-2 * PI * 720 / fs)) * (x - p->h1); double v = (x - p->h1) * (5 + 90 * k[1] * k[1]), y = x + .75 * v / sqrt(1 + v * v * .8);
        double fc = 720 * pow(7, k[2]); p->t1 += (1 - exp(-2 * PI * fc / fs)) * (y - p->t1); p->t2 += (1 - exp(-2 * PI * 5200 / fs)) * (p->t1 - p->t2); x = p->t2 * 2.2 * k[3];
    }
    return x;
}
static double sweep(double f0, double span, double lfo) { return f0 * exp2(span * lfo); }
void pf_pedals_front(pf_pedals *p, float *x, int n)
{
    const double sr = p->sr;
    if (ON(PF_PED_GATE)) { double th = .012 * pow(20, p->k[PF_PED_GATE][1]), ra = 1 - exp(-1 / (.012 * sr)); for (int i = 0; i < n; i++) { double e = fabs(x[i]); p->ge += (e > p->ge ? .05 : ra) * (e - p->ge); double g = p->ge > th ? 1 : pow(p->ge / th, 3); p->gg += (g > p->gg ? 1 - exp(-1 / (.0008 * sr)) : 1 - exp(-1 / (.02 * sr))) * (g - p->gg); x[i] *= (float)p->gg; } }
    if (ON(PF_PED_COMP)) { double s = p->k[PF_PED_COMP][1], th = .5 * pow(.06, s), lv = 5.6 * p->k[PF_PED_COMP][2] * pow(1 / th, .42); for (int i = 0; i < n; i++) { double e = fabs(x[i]); p->ce += (1 - exp(-1 / ((e > p->ce ? .003 : .14) * sr))) * (e - p->ce); double g = p->ce > th ? pow(p->ce / th, -.8) : 1; p->cg += (1 - exp(-1 / (.004 * sr))) * (g - p->cg); x[i] = (float)(x[i] * p->cg * lv); } }
    if (ON(PF_PED_WAH)) {
        const double *k = p->k[PF_PED_WAH]; int m = (int)k[1]; for (int i = 0; i < n; i++) x[i] *= DI;
        for (int a = 0; a < n; a += 32) {
            int c = n - a < 32 ? n - a : 32; long f = p->frame + a;
            if (m == 0) p->w.wah_pos = k[2]; else if (m == 1) p->w.wah_pos = .5 - .5 * k[2] * cos(2 * PI * phase(p, f, k[3]));
            else if (m == 4) { double t = f / sr; if (p->nwah) { while (p->iw < p->nwah - 1 && p->wah[2 * p->iw + 2] <= t) p->iw++; while (p->iw && p->wah[2 * p->iw] > t) p->iw--; const double *q = p->wah + 2 * p->iw; double v = q[1]; if (p->iw < p->nwah - 1 && t > q[0]) { double u = (t - q[0]) / (q[2] - q[0] + 1e-9); v += (q[3] - v) * u * u * (3 - 2 * u); } p->w.wah_pos = .5 + (v - .5) * k[2]; } else p->w.wah_pos = .5; }
            pf_amp_process(&p->w, x + a, c);
        }
        for (int i = 0; i < n; i++) x[i] *= (float)(1 / DI);
    }
    if (ON(PF_PED_OCTAVE) || ON(PF_PED_FUZZ) || ON(PF_PED_DRIVE)) for (int i = 0; i < n; i++) {
        put(&p->up, x[i]); const double *z = p->up.z + p->up.i;
        for (int o = 0; o < OS; o++) { double s = 0; for (int j = 0; j < PF_PED_TAPS / OS; j++) s += z[j] * p->fir[j * OS + o]; put(&p->dn, dirt(p, s)); }
        double y = 0; z = p->dn.z + p->dn.i; for (int j = 0; j < PF_PED_TAPS; j++) y += z[j] * p->fir[j]; x[i] = (float)(y / OS);
    }
    if (ON(PF_PED_DIST)) { for (int i = 0; i < n; i++) x[i] *= DI; pf_amp_process(&p->d, x, n); for (int i = 0; i < n; i++) x[i] *= (float)p->dist_out; }
    if (ON(PF_PED_PHASER)) {     /* four all-pass stages, mixed half and half: two notches that travel */
        const double *k = p->k[PF_PED_PHASER]; double c = 0; for (int i = 0; i < n; i++) { if (!(i & 15)) { double l = sin(2 * PI * phase(p, p->frame + i, k[1])), f = sweep(620, 1.7 * k[2], l), t = tan(PI * f / sr); c = (t - 1) / (t + 1); }
            double v = x[i] + .75 * k[3] * p->pfb; for (int s = 0; s < 4; s++) { double *q = p->ap[0][s], y = c * v + q[0] - c * q[1]; q[0] = v; q[1] = y; v = y; } p->pfb = tanh(v); x[i] = (float)(.62 * (x[i] + v)); } }
    if (ON(PF_PED_VIBE)) {       /* a lamp and four light cells, each stage tuned differently; the lamp warms faster than it cools */
        static const double F[4] = {190, 620, 1500, 3300}; const double *k = p->k[PF_PED_VIBE]; double c[4] = {0}; for (int i = 0; i < n; i++) { if (!(i & 15)) { double l = .5 - .5 * cos(2 * PI * pow(phase(p, p->frame + i, k[1]), 1.35)); for (int s = 0; s < 4; s++) { double t = tan(PI * fmin(.4 * sr, sweep(F[s], 2.6 * k[2], l - .4)) / sr); c[s] = (t - 1) / (t + 1); } }
            double v = x[i]; for (int s = 0; s < 4; s++) { double *q = p->ap[1][s], y = c[s] * v + q[0] - c[s] * q[1]; q[0] = v; q[1] = y; v = tanh(.35 * y) / .35; } x[i] = (float)(.6 * (x[i] + v)); } }
}
void pf_pedals_back(pf_pedals *p, float *x, int n)
{
    const double sr = p->sr;
    if (ON(PF_PED_FLANGER)) { const double *k = p->k[PF_PED_FLANGER]; for (int i = 0; i < n; i++) { double l = .5 - .5 * cos(2 * PI * phase(p, p->frame + i, k[1])), d = sr * (.0006 + .0062 * k[2] * l * l), y; int a = (int)d; double r = d - a; p->fi = (p->fi + 1) & 2047; p->fl[p->fi] = x[i] + .85 * k[3] * p->ffb;
        y = p->fl[(p->fi - a) & 2047] * (1 - r) + p->fl[(p->fi - a - 1) & 2047] * r; p->ffb = y; x[i] = (float)(.68 * (x[i] + y)); } }
    if (ON(PF_PED_TREMOLO)) { const double *k = p->k[PF_PED_TREMOLO]; for (int i = 0; i < n; i++) { double l = cos(2 * PI * phase(p, p->frame + i, k[1])), s = 1 + 14 * k[3] * k[3], g = .5 + .5 * tanh(s * l) / tanh(s); x[i] = (float)(x[i] * (1 - k[2] * (1 - g)) * (1 + .3 * k[2])); } }
    p->frame += n;
}
