#include "pf_grand.h"
#include <math.h>
#include <string.h>
static const double vels[PF_GRAND_VEL] = { 12, 24, 36, 48, 64, 80, 100, 120 }, knots[PF_GRAND_KNOTS] = { 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64 };
static int seek(const double *t, int n, double x, double *f)       /* the last segment continues past the end */
{
    int i = 0; while (i < n - 2 && x > t[i + 1]) i++;
    *f = (x - t[i]) / (t[i + 1] - t[i]); if (*f < 0) *f = 0; return i;
}
static int below(const pf_grand_patch *p, double midi, double *f)   /* the fitted key at or under this one */
{
    int k = 0; while (k < p->keys - 2 && midi >= p->key[k + 1].midi) k++;
    *f = (midi - p->key[k].midi) / (p->key[k + 1].midi - p->key[k].midi); if (*f < 0) *f = 0; if (*f > 1) *f = 1; return k;
}
double pf_grand_law(const pf_grand_patch *p, double midi, double velocity, int partial)
{
    double fa, fv, fk; int k0 = below(p, midi, &fa);
    double v = velocity * 127; int i = seek(vels, PF_GRAND_VEL, v, &fv), j = seek(knots, PF_GRAND_KNOTS, partial > 64 ? 64 : partial, &fk); double db = 0;
    for (int q = 0; q < 8; q++) db += (q & 1 ? fa : 1 - fa) * (q & 2 ? fv : 1 - fv) * (q & 4 ? fk : 1 - fk) * .5 * p->key[k0 + (q & 1)].law[i + (q >> 1 & 1)][j + (q >> 2)];
    if (v < 12) db += 30 * log10((v < 1 ? 1 : v) / 12);
    return pow(10, db / 20);
}
void pf_grand_init(pf_grand *v, const pf_grand_patch *p, double sr, double midi, double velocity, const pf_pedal_params *pp, double soft, int damper)
{
    memset(v, 0, sizeof *v);
    double t, tau = 6.283185307179586, vel = velocity * 127; int k0 = below(p, midi, &t), k = k0 + (t >= .5);
    const pf_grand_key *a = &p->key[k0], *b = a + 1, *q = &p->key[k];
    double ratio = pow(2, (midi - q->midi + (a->cents * (1 - t) + b->cents * t - q->cents) / 100) / 12), age = pow(ratio, .6);
    double s = pow(soft < 0 ? 0 : soft > 1 ? 1 : soft, pp->soft_curve), tilt = pp->soft_tilt_db + pp->soft_tilt_vel * (vel - 80) / 30, gain = 0; int last = -1;
    double slow = pow(100 / (vel < 12 ? 12 : vel), .25);   /* a soft hammer stays on the string longer */
    int y = vel >= 64; double z = y ? (vel - 64) / 36 : (vel - 36) / 28; if (z < 0) z = 0; if (z > 1) z = 1;
    for (int i = 0; i < 4; i++) { v->wait[i] = 1; v->rise[i] = exp(-1e4 / (sr * slow * exp(log(a->rise[i]) * (1 - t) + log(b->rise[i]) * t))); }
    v->damper = damper; v->damp = 1; v->dfac = 1; v->tail = damper ? .09 : 0; v->damp -= v->tail; v->tfac = 1; v->slew = 1 / (.06 * sr);
    v->dfloor = damper ? 0 : pow(10, -pp->damp_floor_db / 20); v->drate = midi >= 90 ? 0 : (damper ? 130 : pp->damp_rate_lo) / 8.685889638 / sr;
    for (int m = q->first; m < q[1].first && v->count < PF_GRAND_MODES; m++) {
        const pf_grand_mode *o = &p->mode[m]; double f = o->hz * ratio, d = .2 * pow(2, o->decay / 25.) * age, r; if (f > .45 * sr) continue;
        if (o->partial != last) { last = o->partial; gain = pf_grand_law(p, midi, velocity, last); double cut = s * (pp->soft_db + tilt * log(last) / log(2.0)); if (cut > 0) gain *= pow(10, -cut / 20); }
        int i = v->count++; v->band[i] = (unsigned char)((f >= 250) + (f >= 1000) + (f >= 4000)); r = exp(-d / sr); v->re[i] = 1; v->cr[i] = r * cos(tau * f / sr); v->ci[i] = r * sin(tau * f / sr);
        for (int c = 0; c < 2; c++) for (int u = 0; u < 2; u++) {
            double g = gain * (u ? z : 1 - z) * pow(10, (o->level[y + u][c] * .5 - 120) / 20), h = o->phase[y + u][c] * tau / 256; v->c[i][2 * c] += g * cos(h); v->c[i][2 * c + 1] -= g * sin(h);
        }
    }
}
void pf_grand_damper(pf_grand *v, double e) { v->target = e; if (!v->damper) v->dfac = exp(-e * v->drate); }
void pf_grand_process(pf_grand *v, float *l, float *r, int n)
{
    for (int m = 0; m < v->count; m++) {     /* modes that have died away are dropped */
        double e = v->re[m] * v->re[m] + v->im[m] * v->im[m], c = 0; for (int q = 0; q < 4; q++) c += v->c[m][q] * v->c[m][q];
        if (e * c * (v->damp + v->tail) * (v->damp + v->tail) > 1e-13) continue;
        int z = --v->count; v->re[m] = v->re[z]; v->im[m] = v->im[z]; v->cr[m] = v->cr[z]; v->ci[m] = v->ci[z]; v->band[m] = v->band[z]; memcpy(v->c[m], v->c[z], sizeof v->c[m]); m--;
    }
#ifdef PF_FAST
    /* the same sum a mode at a time, four samples at once: single precision inside a block, restarted from the double state at every block */
    typedef float v4 __attribute__((vector_size(16)));
    for (int at = 0; at < n; at += 256) {
    int len = n - at < 256 ? n - at : 256, q4 = (len + 3) / 4; static v4 A[4][64], C[4][64]; unsigned used = 0; memset(A, 0, sizeof A); memset(C, 0, sizeof C);
    for (int m = 0; m < v->count; m++) {
        double re = v->re[m], im = v->im[m], cr = v->cr[m], ci = v->ci[m]; float x[4], y[4]; int q = v->band[m]; used |= 1u << q;
        double pr = re, pi = im; for (int k = 0; k < 4; k++) { x[k] = (float)pr; y[k] = (float)pi; double t = pr * cr - pi * ci; pi = pr * ci + pi * cr; pr = t; }
        double sr = cr, si = ci, er = 1, ei = 0; float fr = 1, fi = 0;       /* r^len by squaring, r^4 on the way */
        for (int b = 0, w = len; w || b < 3; b++, w >>= 1) { if (b == 2) { fr = (float)sr; fi = (float)si; } if (w & 1) { double t = er * sr - ei * si; ei = er * si + ei * sr; er = t; } double t = sr * sr - si * si; si = 2 * sr * si; sr = t; }
        v->re[m] = re * er - im * ei; v->im[m] = re * ei + im * er;
        v4 X = {x[0], x[1], x[2], x[3]}, Y = {y[0], y[1], y[2], y[3]}, *a = A[q], *c = C[q]; const float c0 = (float)v->c[m][0], c1 = (float)v->c[m][1], c2 = (float)v->c[m][2], c3 = (float)v->c[m][3];
        for (int k = 0; k < q4; k++) { a[k] += c0 * X + c1 * Y; c[k] += c2 * X + c3 * Y; v4 t = X * fr - Y * fi; Y = X * fi + Y * fr; X = t; }
    }
    for (int i = at; i < at + len; i++) {
        if (v->damper) {
            if (i % 32 == 0 && (v->seat != v->target || v->target > 0)) { double d = v->target - v->seat, h = 32 * v->slew; v->seat += d > h ? h : d < -h ? -h : d; v->dfac = exp(-v->seat * v->drate); v->tfac = exp(-.15 * v->seat * v->drate); }
            v->tail *= v->tfac;
        }
        double x = 0, y = 0, d = v->damp + v->tail; int k = i - at;
        for (int q = 0; q < 4; q++) { if (used >> q & 1) { double g = 1 - v->wait[q]; x += ((float *)A[q])[k] * g; y += ((float *)C[q])[k] * g; } v->wait[q] *= v->rise[q]; }
        l[i] += (float)(x * d); r[i] += (float)(y * d); if (v->damp > v->dfloor) v->damp *= v->dfac;
    } }
    return;
#endif
    for (int i = 0; i < n; i++) {
        if (v->damper) {
            if (i % 32 == 0 && (v->seat != v->target || v->target > 0)) {   /* the felt settles; what it leaves behind (other polarization) is damped 7 times more slowly */
                double d = v->target - v->seat, h = 32 * v->slew; v->seat += d > h ? h : d < -h ? -h : d; v->dfac = exp(-v->seat * v->drate); v->tfac = exp(-.15 * v->seat * v->drate);
            }
            v->tail *= v->tfac;
        }
        double a[4] = { 0 }, b[4] = { 0 }, x = 0, y = 0;
        for (int m = 0; m < v->count; m++) {
            double re = v->re[m], im = v->im[m]; int q = v->band[m]; a[q] += v->c[m][0] * re + v->c[m][1] * im; b[q] += v->c[m][2] * re + v->c[m][3] * im;
            v->re[m] = re * v->cr[m] - im * v->ci[m]; v->im[m] = re * v->ci[m] + im * v->cr[m];
        }
        for (int q = 0; q < 4; q++) { double g = 1 - v->wait[q]; x += a[q] * g; y += b[q] * g; v->wait[q] *= v->rise[q]; }
        { double g = v->damp + v->tail; l[i] += (float)(x * g); r[i] += (float)(y * g); }
        if (v->damp > v->dfloor) v->damp *= v->dfac;
    }
}
