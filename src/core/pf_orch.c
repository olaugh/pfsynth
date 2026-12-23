/* pf_orch.c - see pf_orch.h. Struck things are sums of decaying modes at the frequencies physics gives them; organ pipes and
 * singers are sums of harmonics with their own small unsteadiness. */
#include "pf_orch.h"
#include <math.h>
#define TAU 6.283185307179586

static double rnd(unsigned *s) { *s = *s * 1664525u + 1013904223u; return (*s >> 8) / 16777216.; }
static double rs(unsigned *s) { return 2 * rnd(s) - 1; }
static double mn(double a, double b) { return a < b ? a : b; }
/* what a mallet in contact for tc seconds (a half-sine push) leaves of a mode at f */
static double mallet(double f, double tc) { double x = 2 * f * tc, d = 1 - x * x; return fabs(d) < 1e-3 ? .785 : fabs(cos(TAU / 2 * f * tc) / d); }

/* one decaying mode; the force builds up over tc, so it starts without a click. bend: extra pitch at the start, dying with rate br */
static void mode(double f, double a, double t60, double tc, double ph, double pan, double bend, double br, float *L, float *R, long at, long n, double sr)
{
    if (f > .45 * sr || a < 1e-7) return;
    double r = exp(-6.908 / (t60 * sr)), c = cos(TAU * f / sr) * r, s = sin(TAU * f / sr) * r, x = cos(ph), y = sin(ph), gl = a * sqrt(.5 * (1 - pan)), gr = a * sqrt(.5 * (1 + pan));
    long m = (long)(1.15 * t60 * sr), k, u = (long)(tc * sr) + 1; if (at + m > n) m = n - at;
    double b = bend, bd = exp(-br * 64 / sr);
    for (k = 0; k < m; k++) {
        if (bend != 0 && k % 64 == 0) { double w = TAU * f * (1 + b) / sr; c = cos(w) * r; s = sin(w) * r; b *= bd; }
        double z = x * c - y * s, e = k < u ? .5 - .5 * cos(TAU / 2 * k / u) : 1; y = x * s + y * c; x = z;
        if (at + k >= 0) { L[at + k] += (float)(gl * e * y); R[at + k] += (float)(gr * e * y); }
    }
}
/* band of noise that dies away: the knock of a mallet */
static void knock(double f, double q, double a, double t60, unsigned *s, float *L, float *R, long at, long n, double sr)
{
    double w = TAU * f / sr, r = exp(-w / (2 * q)), c = 2 * r * cos(w), y1 = 0, y2 = 0, d = exp(-6.908 / (t60 * sr)), e = a * (1 - r) * 2; long k, m = (long)(t60 * 1.2 * sr);
    for (k = 0; k < m && at + k < n; k++) { double y = c * y1 - r * r * y2 + e * rs(s); y2 = y1; y1 = y; e *= d; if (at + k >= 0) { L[at + k] += (float)y; R[at + k] += (float)y; } }
}

/* A tubular bell is a free tube: its modes go as the squares of 3, 5, 7, 9 ... The ear takes 9, 11 and 13 (close to 2 : 3 : 4) for
 * harmonics and hears a strike note an octave under the first of them. Every mode is a slightly split pair, hence the slow waver. */
static void chime(double f0, double vel, unsigned *s, float *L, float *R, long at, long n, double sr)
{
    static const double A[12] = {.10, .28, .55, 1, .95, .72, .5, .36, .25, .17, .11, .07}; int i, j;
    for (i = 0; i < 12; i++) {
        double q = 2 * i + 3, f = 2 * f0 * q * q / 81 / sqrt(1 + 2.2e-4 * q * q) * sqrt(1 + 2.2e-4 * 81), T = 11 / (1 + pow(f / 1500, 1.15)), split = .12 + .5 * rnd(s);
        for (j = 0; j < 2; j++) mode(f + (j ? split : 0), .085 * vel * A[i] * mallet(f, .00045 / (.55 + .6 * vel)) * (j ? .45 : 1), T * (j ? 1.15 : 1), .0006, TAU * rnd(s), .25 * rs(s), 0, 0, L, R, at, n, sr);
    }
    knock(1900, 1.2, .10 * vel, .05, s, L, R, at, n, sr);
}
static void glock(double f0, double vel, unsigned *s, float *L, float *R, long at, long n, double sr)
{
    static const double Q[5] = {1, 2.756, 5.404, 8.933, 13.34}, A[5] = {1, .34, .2, .1, .05}; int i;
    for (i = 0; i < 5; i++) { double f = f0 * Q[i]; mode(f, .2 * vel * A[i] * mallet(f, .00009 / (.5 + .6 * vel)), 3.4 / (1 + pow(f / 3200, 1.3)), .0002, TAU * rnd(s), .1 * rs(s), 0, 0, L, R, at, n, sr); }
    mode(f0 * 1.0007, .05 * vel, 3 / (1 + f0 / 3200), .0002, 0, 0, 0, 0, L, R, at, n, sr);
    knock(5200, 1, .09 * vel, .012, s, L, R, at, n, sr);
}
/* One shake of a stick of 25 small bells: the set is always the same, which jingles and how often is not */
static void sleigh(double vel, unsigned *s, float *L, float *R, long at, long n, double sr)
{
    unsigned set = 4711; int b, i, k;
    for (b = 0; b < 25; b++) {
        double base = 2300 * pow(2, 1.15 * rnd(&set)), pan = .7 * rs(&set), F[4], G[4];
        for (i = 0; i < 4; i++) { F[i] = base * (i ? 1 + .47 * i + .25 * rnd(&set) : 1); G[i] = (.4 + rnd(&set)) / (1 + .5 * i); }
        for (k = 0; k < 4; k++) {
            double t = k * .021 + .016 * rnd(s) + (k > 1 ? .02 : 0), a = .02 * vel * pow(rnd(s), 1.6) / (1 + .9 * k);
            for (i = 0; i < 4; i++) mode(F[i], a * G[i], .32 / (1 + F[i] / 7000), .0002, TAU * rnd(s), pan, 0, 0, L, R, at + (long)(t * sr), n, sr);
        }
    }
}
/* A kettledrum's air pulls the modes that move sideways towards 2 : 3 : 4 : 5, which is why it has a pitch; the ones that pump the
 * kettle's air die at once and are the thump. A hard stroke starts a little sharp. */
static void timpani(double f0, double vel, unsigned *s, float *L, float *R, long at, long n, double sr)
{
    static const double Q[9] = {1, 1.504, 1.983, 2.44, 2.89, 3.33, .85, 1.72, 2.62}, A[9] = {1, .62, .4, .24, .14, .08, .8, .45, .3}, T[9] = {2.8, 2.6, 2.1, 1.7, 1.3, 1, .35, .22, .18}; int i;
    double tc = .0055 - .0032 * vel, bend = .012 * vel * vel;
    for (i = 0; i < 9; i++) mode(f0 * Q[i], .42 * vel * A[i] * mallet(f0 * Q[i], tc), T[i] * pow(110 / f0, .3), .0015, TAU * .25 * rs(s), .12 * rs(s), bend, 9, L, R, at, n, sr);
    knock(230, .8, .5 * vel * vel, .06, s, L, R, at, n, sr); knock(1400, .7, .10 * vel * vel, .02, s, L, R, at, n, sr);
}
static void bassdrum(double vel, unsigned *s, float *L, float *R, long at, long n, double sr)
{
    static const double Q[9] = {1, 1.58, 2.1, 2.24, 2.9, 3.3, 3.62, 4.4, 5.2}; int i;
    for (i = 0; i < 9; i++) mode(41 * Q[i], .5 * vel / (1 + .55 * i) * mallet(41 * Q[i], .009 - .005 * vel), 2.3 / (1 + .35 * i), .003, TAU * .2 * rs(s), .15 * rs(s), .05 * vel, 7, L, R, at, n, sr);
    knock(120, .7, .8 * vel * vel, .09, s, L, R, at, n, sr); knock(900, .6, .05 * vel * vel, .03, s, L, R, at, n, sr);
}
/* A roll on a hanging cymbal: hundreds of modes fed by the sticks; the louder it gets, the more energy climbs into the high ones */
static void swell(double vel, double hold, unsigned *s, float *L, float *R, long at, long n, double sr)
{
    int i; long k, h = (long)(hold * sr);
    for (i = 0; i < 420; i++) {
        double u = (i + rnd(s)) / 420, f = 260 * pow(52, u), T = 5.5 / (1 + pow(f / 2600, .9)), r = exp(-6.908 / (T * sr)), w = TAU * f / sr, c = r * cos(w), q = r * sin(w), x = 0, y = 0, pan = .8 * rs(s), gl = sqrt(.5 * (1 - pan)), gr = sqrt(.5 * (1 + pan)), p = 1.6 + 2.6 * u, e = 0, g = .009 * vel * sqrt(1 - r) * (f < 700 ? .5 : 1) * pow(3000 / (f + 1500), .35) * 9;
        long m = h + (long)(1.1 * T * sr);
        for (k = 0; k < m && at + k < n; k++) {
            if (k % 256 == 0) { double t = (double)k / h; e = k < h ? g * pow(t, p) * (.75 + .25 * sin(TAU * 13.5 * k / sr + (i & 1) * 3.1)) : 0; }
            double z = x * c - y * q + (e > 0 ? e * rs(s) : 0); y = x * q + y * c; x = z;
            if (at + k >= 0) { L[at + k] += (float)(gl * y); R[at + k] += (float)(gr * y); }
        }
    }
}
/* A principal chorus: 8', 4', 2 2/3', 2' and a mixture, and from vel .8 a reed. Every pipe is tuned by hand, speaks with a breath of its
 * own noise, and rides on the same slightly unsteady wind. */
static void organ(double f0, double vel, double hold, unsigned *s, float *L, float *R, long at, long n, double sr)
{
    static const double M[8] = {1, 2, 3, 4, 6, 8, 1, .5}, G[8] = {1, .7, .3, .42, .2, .2, .55, .5}; int i, h; long k;
    for (i = 0; i < 8; i++) {
        int reed = i == 6; double g = G[i] * (i > 3 && i < 6 ? mn(1, 1.4 * vel) : 1), pf = f0 * M[i] * pow(2, rs(s) * 2.2 / 1200), pan = .55 * rs(s), gl, gr, w1 = 1.1 + rnd(s), w2 = 2.9 + rnd(s), p1 = TAU * rnd(s);
        if ((reed && vel < .8) || (i == 7 && f0 > 140)) continue;
        while (pf > 4200) pf /= 2;                                /* mixtures break back */
        gl = sqrt(.5 * (1 - pan)); gr = sqrt(.5 * (1 + pan));
        double on = .018 + 5. / pf + .012 * rnd(s), off = .05 + 5. / pf, lag = .012 * rnd(s); long m = (long)((hold + off * 7) * sr), a0 = at + (long)(lag * sr);
        for (h = 1; h <= (reed ? 26 : 9) && h * pf < 11000; h++) {
            double a = .05 * g * (reed ? 1 / (1 + .16 * h) * (1 / (1 + pow(h * pf / 3000, 2))) : pow(h, h & 1 ? -1.35 : -1.6)), ph = TAU * rnd(s), e = 0, x = 0, y = 0, c = 1, si = 0, w = TAU * pf * h / sr, up = 1 - exp(-(1 + .25 * h) / (on * sr)), dn = exp(-1 / (off * sr)), dw = 0;
            for (k = 0; k < m && a0 + k < n; k++) {
                if (k % 64 == 0) { double t = k / sr; dw = w * (1 + 3.5e-4 * (sin(w1 * t * TAU + p1) + .6 * sin(w2 * t * TAU))); x = cos(ph); y = sin(ph); c = cos(dw); si = sin(dw); ph = fmod(ph + 64 * dw, TAU); }
                e = k < hold * sr ? e + up * (1 - e) : e * dn; { double z = x * c - y * si; y = x * si + y * c; x = z; }
                if (a0 + k >= 0) { double v = a * e * y; L[a0 + k] += (float)(gl * v); R[a0 + k] += (float)(gr * v); }
            }
        }
        if (!reed) knock(mn(pf * 3, 6000), 5, .05 * g, .07, s, L, R, a0, n, sr);
    }
}
/* A section of singers on one note. Each has a voice (formants), a vibrato and a moment of coming in of their own. */
static void choir(double midi, double vel, double hold, int oo, unsigned *s, float *L, float *R, long at, long n, double sr)
{
    static const double Fm[2][5] = {{650, 1080, 2500, 2900, 3350}, {330, 720, 2400, 2850, 3300}}, Ff[2][5] = {{820, 1220, 2850, 3600, 4500}, {370, 800, 2750, 3500, 4400}}, A[2][5] = {{1, .55, .22, .24, .1}, {1, .22, .045, .05, .02}}, B[5] = {95, 110, 160, 190, 240};
    int men = midi < 59, v, h, i; long k;
    for (v = 0; v < 7; v++) {
        double f0 = 440 * pow(2, (midi - 69 + .09 * rs(s)) / 12), size = 1 + .06 * rs(s), rate = 4.9 + 1.1 * rnd(s), dep = (.18 + .22 * rnd(s)) / 12 * .693, vp = TAU * rnd(s), pan = .85 * rs(s), gl = sqrt(.5 * (1 - pan)), gr = sqrt(.5 * (1 + pan));
        double lag = .07 * rnd(s), on = .07 + .09 * rnd(s) + .1 * (1 - vel), off = .09 + .06 * rnd(s), ph = rnd(s), e = 0, j = 0, jt = 0, am = 1, amt = 1, y1[5] = {0}, y2[5] = {0}, amp[64] = {0}, step[64] = {0};
        int H = (int)mn(60, 5600 / f0); long m = (long)((hold + 7 * off) * sr), a0 = at + (long)(lag * sr); double up = 1 - exp(-1 / (on * sr)), dn = exp(-1 / (off * sr)), dph = 0, tilt = 1.75 - .55 * vel;
        for (k = 0; k < m && a0 + k < n; k++) {
            if (k % 64 == 0) {
                double t = k / sr, vib = dep * mn(1, t / .5) * sin(TAU * rate * t + vp); if (k % 2048 == 0) { jt = .006 * rs(s); amt = 1 + .16 * rs(s); } j += .03 * (jt - j); am += .03 * (amt - am);
                double f = f0 * (1 + vib + j - .012 * exp(-t / .06)); dph = f / sr;
                for (h = 1; h <= H; h++) {
                    double x = 0, g = pow(h, -tilt); for (i = 0; i < 5; i++) { double F = (men ? Fm : Ff)[oo][i] * size, d = (h * f - F) / B[i]; x += A[oo][i] / sqrt(1 + d * d); }
                    step[h] = (g * (x + .015) * am - amp[h]) / 64; if (k == 0) { amp[h] = g * x; step[h] = 0; }
                }
            }
            e = k < hold * sr ? e + up * (1 - e) : e * dn; ph += dph; if (ph >= 1) ph -= 1;
            /* harmonics by the angle-sum recurrence */
            double c = cos(TAU * ph), si = sin(TAU * ph), cr = 1, sn = 0, y = 0;
            for (h = 1; h <= H; h++) { double z = cr * c - sn * si; sn = cr * si + sn * c; cr = z; amp[h] += step[h]; y += amp[h] * (h & 1 ? sn : cr); }
            { double ns = rs(s) * .012; for (i = 1; i < 4; i++) { double F = (men ? Fm : Ff)[oo][i] * size, r = 1 - 3.14 * 1.6 * B[i] / sr, z = 2 * r * cos(TAU * F / sr) * y1[i] - r * r * y2[i] + ns; y2[i] = y1[i]; y1[i] = z; y += .06 * z; } }
            y *= .075 * e * (.25 + .75 * vel); if (a0 + k >= 0) { L[a0 + k] += (float)(gl * y); R[a0 + k] += (float)(gr * y); }
        }
    }
}
void pf_orch_note(int kind, double midi, double vel, double hold, unsigned seed, float *L, float *R, long at, long n, double sr)
{
    unsigned s = seed * 2654435761u + 12345u; double f = 440 * pow(2, (midi - 69) / 12); rnd(&s);
    switch (kind) {
    case PF_CHIME: chime(f, vel, &s, L, R, at, n, sr); break;
    case PF_GLOCK: glock(f, vel, &s, L, R, at, n, sr); break;
    case PF_SLEIGH: sleigh(vel, &s, L, R, at, n, sr); break;
    case PF_TIMPANI: timpani(f, vel, &s, L, R, at, n, sr); break;
    case PF_BASSDRUM: bassdrum(vel, &s, L, R, at, n, sr); break;
    case PF_SWELL: swell(vel, hold, &s, L, R, at, n, sr); break;
    case PF_ORGAN: organ(f, vel, hold, &s, L, R, at, n, sr); break;
    case PF_CHOIR_AH: case PF_CHOIR_OO: choir(midi, vel, hold, kind == PF_CHOIR_OO, &s, L, R, at, n, sr); break;
    }
}
