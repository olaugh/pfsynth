#include "pf_fiddle.h"
#include <math.h>
#include <string.h>

const double PF_FIDDLE_OPEN[4] = {76, 69, 62, 55};
/* sqrt(tension x linear density) of a typical set: E steel 73 N, 0.38 g/m; A 50 N, 0.6; D 43 N,
 * 1.0; G 45 N, 2.6 (wound) */
static const double Z0[4] = {0.167, 0.173, 0.207, 0.342};

void pf_fiddle_init(pf_fiddle *f, double sr)
{
    memset(f, 0, sizeof *f); f->sr = sr; f->rng = 0x5eed;
    pf_fiddle_friction(f, 0.8, 0.3, 0.1, 0.15);
    pf_fiddle_brightness(f, 0.5); f->bridge_loss = 0.04; pf_fiddle_torsion(f, 0, 5, 0.1);
    for (int k = 0; k < 4; k++) {
        pf_fiddle_string *s = &f->s[k]; s->Z = f->z0[k] = Z0[k];
        s->hz = s->thz = 440 * pow(2, (PF_FIDDLE_OPEN[k] - 69) / 12); s->beta = s->tbeta = 0.1; s->stick = 1; s->ano = -1; s->abo = -1;
    }
}
void pf_fiddle_friction(pf_fiddle *f, double mu_s, double mu_d, double v0, double noise)
{
    f->mu_s = mu_s; f->mu_d = mu_d < mu_s ? mu_d : mu_s * 0.9; f->v0 = v0 > 1e-4 ? v0 : 1e-4; f->noise = noise;
}
void pf_fiddle_brightness(pf_fiddle *f, double b)
{
    if (b < 0) b = 0; if (b > 1) b = 1;
    f->ab = 0.45 - 0.4 * b; f->an = f->ab + 0.1;        /* the finger's end a little duller than the bridge's */
    f->gb = 0.997; f->gn = 0.99;
}
void pf_fiddle_impedance(pf_fiddle *f, double scale) { for (int k = 0; k < 4; k++) f->s[k].Z = f->z0[k] * scale; }
void pf_fiddle_stiffness(pf_fiddle *f, int k, double a, int m, double delay)
{
    if (k < 0 || k > 3) return; if (m < 0) m = 0; if (m > 4) m = 4; if (a > -1e-6 || a < -.9995) m = 0;
    pf_fiddle_string *s = &f->s[k]; if (m != s->disp_m) for (int q = 0; q < 4; q++) s->ap[q] = 0;
    s->disp_m = m; s->disp_a = m ? a : 0; s->disp_d = !m ? 0 : delay > 0 ? delay : m * (1 - a) / (1 + a);
}
void pf_fiddle_strings(pf_fiddle *f, const double *z) { for (int k = 0; k < 4; k++) if (z[k] > 0) f->s[k].Z = f->z0[k] = z[k]; }
void pf_fiddle_bridge_loss(pf_fiddle *f, double c) { f->bridge_loss = c < 0 ? 0 : c; }
void pf_fiddle_torsion(pf_fiddle *f, double ratio, double speed, double loss)
{
    f->torsion = ratio < 0 ? 0 : ratio; f->tspeed = speed < 1 ? 1 : speed;
    if (loss < 0) loss = 0; if (loss > .9) loss = .9; f->tgain = 1 - loss; f->ta = .3;
}
void pf_fiddle_seed(pf_fiddle *f, int k, double periods) { if (k >= 0 && k < 4) { f->s[k].seed = periods * f->sr / f->s[k].thz; f->s[k].seed_phase = 0; } }
void pf_fiddle_finger(pf_fiddle *f, int k, double midi) { if (k >= 0 && k < 4) f->s[k].thz = 440 * pow(2, (midi - 69) / 12); }
void pf_fiddle_push(pf_fiddle *f, int k, double force, double tau)
{
    if (k < 0 || k > 3) return;
    f->s[k].tpF = force; f->s[k].pk = 1 - exp(-1 / ((tau > 1e-6 ? tau : 1e-6) * f->sr));
}
void pf_fiddle_end(pf_fiddle *f, int k, double gain, double lowpass)
{
    if (k < 0 || k > 3) return;
    f->s[k].gno = gain > 0 && gain < 1 ? gain : 0; f->s[k].ano = lowpass >= 0 && lowpass < .95 ? lowpass : -1;
}
void pf_fiddle_grip(pf_fiddle *f, int k, double scale) { if (k >= 0 && k < 4) f->s[k].mu_k = scale > 0 && scale != 1 ? scale : 0; }
void pf_fiddle_coupling(pf_fiddle *f, double amount) { f->couple = amount > 0 ? amount : 0; }
void pf_fiddle_damping(pf_fiddle *f, int k, double lp) { if (k >= 0 && k < 4) f->s[k].abo = lp >= 0 && lp < .95 ? lp : -1; }
void pf_fiddle_bridge(pf_fiddle *f, int n, const double *hz, const double *q, const double *mass)
{
    if (n > 12) n = 12; if (n < 0) n = 0;
    f->nmodes = n; f->y0 = f->bridge_loss / 2;         /* the resistance that gives each string the loss it had at a rigid-but-lossy bridge */
    for (int m = 0; m < n; m++) {                       /* Y(s) = s / (M (s^2 + (w/Q) s + w^2)), bilinear with prewarping at w */
        double w = 6.283185307179586 * hz[m], K = w / tan(w / (2 * f->sr)), a0 = K * K + w * K / q[m] + w * w;
        f->mb0[m] = K / (mass[m] * a0); f->mb2[m] = -f->mb0[m];
        f->ma1[m] = (2 * w * w - 2 * K * K) / a0; f->ma2[m] = (K * K - w * K / q[m] + w * w) / a0; f->ms1[m] = f->ms2[m] = 0;
    }
}
void pf_fiddle_thermal(pf_fiddle *f, double amount) { f->thermal = amount > 0 ? (amount < 1 ? amount : 1) : 0; }
void pf_fiddle_bow_width(pf_fiddle *f, double m) { f->width = m > 0 ? (m < .03 ? m : .03) : 0; }
void pf_fiddle_rocking(pf_fiddle *f, int on, const double *low, const double *hill, const double *rad_low, const double *rad_high)
{
    f->rock = on && low && hill && rad_low && rad_high;
    for (int k = 0; k < 4; k++) {
        for (int m = 0; m < 12; m++) f->wm[m][k] = !f->rock ? 1 : m == f->nmodes - 1 ? hill[k] : low[k];   /* the last mode is the bridge hill */
        f->wlo[k] = f->rock ? rad_low[k] : 1; f->whi[k] = f->rock ? rad_high[k] : 1; f->yl[k] = 0;
    }
}
void pf_fiddle_tilt(pf_fiddle *f, int k, double a) { if (k >= 0 && k < 4) f->s[k].ttilt = a > 0 ? (a < 1 ? a : 1) : 0; }
void pf_fiddle_width(pf_fiddle *f, int k, double a) { if (k >= 0 && k < 4) f->s[k].ra = a > 0 && a < .95 ? a : 0; }
void pf_fiddle_bow(pf_fiddle *f, int k, double speed, double force, double contact)
{
    if (k < 0 || k > 3) return;
    if (contact < 0.02) contact = 0.02; if (contact > 0.45) contact = 0.45; if (force < 0) force = 0;
    f->s[k].tv = speed; f->s[k].tF = force; f->s[k].tbeta = contact;
}

static double rd(const float *d, int cur, double delay)  /* 4-point Lagrange read, `delay` samples back */
{
    if (delay < 2) delay = 2;   /* less would read the slot not written yet, a whole buffer old: high notes near the bridge blew up */
    if (delay > PF_FIDDLE_DELAY - 3) delay = PF_FIDDLE_DELAY - 3;
    int n = (int)delay; double x = delay - n;
    double y0 = d[(cur - n + 1) & (PF_FIDDLE_DELAY - 1)], y1 = d[(cur - n) & (PF_FIDDLE_DELAY - 1)];
    double y2 = d[(cur - n - 1) & (PF_FIDDLE_DELAY - 1)], y3 = d[(cur - n - 2) & (PF_FIDDLE_DELAY - 1)];
    double xm1 = x - 1, xm2 = x - 2, xp1 = x + 1;
    return -y0 * x * xm1 * xm2 / 6 + y1 * xp1 * xm1 * xm2 / 2 - y2 * xp1 * x * xm2 / 2 + y3 * xp1 * x * xm1 / 6;
}

/* The bow's force on the string, given v_h (the string's speed at the bow if the bow were
 * not there) - the intersection of the friction curve with f = 2 Z (v - v_h), with hysteresis. */
static double friction(double F, double vb, double v0, int *stick, double *dv, double vh, double mu_s, double mu_d, double Z2)
{
    double A = vb - vh, fs = mu_s * F;   /* Z2: the contact's impedance, 2Z in parallel with the torsional 2Zt */
    if (F <= 1e-9) { *stick = 0; *dv = A; return 0; }
    if (*stick) {
        if (fabs(Z2 * A) <= fs) { *dv = 0; return Z2 * A; }
        *stick = 0; *dv = A > 0 ? 1e-9 : -1e-9;
    }
    /* slipping: on the slip branch of the current direction (the larger root), else the other
     * direction, else stick. x = |dv| solves 2Z x^2 + (2Z v0 + F mu_d - 2Z A') x + v0 (F mu_s - 2Z A') = 0, A' = sign * A */
    int sgn = *dv >= 0 ? 1 : -1;
    for (int k = 0; k < 2; k++, sgn = -sgn) {
        double Ap = sgn * A, a = Z2, b = Z2 * v0 + F * mu_d - Z2 * Ap, c = v0 * (F * mu_s - Z2 * Ap), disc = b * b - 4 * a * c;
        if (disc < 0) continue;
        double r = sqrt(disc), x = (-b + r) / (2 * a);
        if (x <= 0) continue;
        *dv = sgn * x; return Z2 * (A - sgn * x);
    }
    *stick = 1; *dv = 0; { double fr = Z2 * A; return fr > fs ? fs : fr < -fs ? -fs : fr; }
}

/* Thermal friction (Smith & Woodhouse 2000; the enhanced law of Woodhouse & Galluzzo 2025, euphonics.org 9.6.2):
 * mu = h(dv) Y(T)/Y(T0). h is their fit to the jumps at a slip's start, 0.5 (|dv| + .27)^-.4 - here as a hyperbolic
 * curve (mu_s .844, mu_d .25, v0 .6) so the same solver applies; Y(T)/Y(T0) ~ exp(-(T - 26.2)/20) is what makes
 * steady sliding follow their measured 0.2 (|dv| + .011)^-.4 with the heat balance below. The temperature is lumped:
 * the contact patch (heated by mu |dv| per unit force over its heat capacity, 0.26 mm x 0.26 mm x 1 um of rosin per
 * newton; cooled by conduction ~ sqrt(sliding speed): steady T = 232 mu sqrt|dv| K as in their model) plus the
 * warmed surroundings (a slow 4 ms memory across periods). A stroke is held at the crossing temperature T0 until its
 * first slip (their "blatant fudge"); a cold, stuck contact never exceeds 1.25 x h. */
static double thermal_y(double T, int hold) { if (hold && T < 26.2) T = 26.2; double y = exp(-(T - 26.2) / 20); return y > 1.25 ? 1.25 : y; }
static void heat(double sr, double *Tp, double *Tb, int *hold, double fr, double dv, double F)
{
    double a = fabs(dv), q = (F > 1e-6 ? fabs(fr) / F : 0) * a / 5.36e-8, g = sqrt(a + .002) / 1.24e-5, teq = q / g;   /* K/s per unit force; 1/s */
    *Tp = teq + (*Tp - teq) * exp(-g / sr); *Tb += (.018 * q - *Tb / .004) / sr;
    if (a > 1e-6 && F > 1e-6) *hold = 0;
}
static double rd64(const float *d, int cur, double delay)  /* rd on a 64-sample line (the string under the bow's hair) */
{
    if (delay < 2) delay = 2; if (delay > 60) delay = 60;
    int n = (int)delay; double x = delay - n;
    double y0 = d[(cur - n + 1) & 63], y1 = d[(cur - n) & 63], y2 = d[(cur - n - 1) & 63], y3 = d[(cur - n - 2) & 63];
    double xm1 = x - 1, xm2 = x - 2, xp1 = x + 1;
    return -y0 * x * xm1 * xm2 / 6 + y1 * xp1 * xm1 * xm2 / 2 - y2 * xp1 * x * xm2 / 2 + y3 * xp1 * x * xm1 / 6;
}
#ifdef PF_FAST
/* A string nobody is bowing or plucking only carries waves between its ends (the other strings move it through the bridge). The friction is
 * zero there, so the two contacts, the torsion and the sliding heat can be left out, and the fixed delays need their interpolation worked out once. */
typedef struct { int n, m; double c[4]; } tap;
static tap tapof(double d, int lo, int hi, int mask) { tap t; if (d < lo) d = lo; if (d > hi) d = hi; t.n = (int)d; t.m = mask; double x = d - t.n, a = x - 1, b = x - 2, p = x + 1; t.c[0] = -x * a * b / 6; t.c[1] = p * a * b / 2; t.c[2] = -p * x * b / 2; t.c[3] = p * x * a / 6; return t; }
static inline double tapped(const float *d, int cur, const tap *t) { int q = cur - t->n; return t->c[0] * d[(q + 1) & t->m] + t->c[1] * d[q & t->m] + t->c[2] * d[(q - 1) & t->m] + t->c[3] * d[(q - 2) & t->m]; }
#endif
static const double FO[4] = {659.2551138257398, 440, 293.6647679174076, 195.99771799087463};   /* the open strings, Hz: the stopped length */

void pf_fiddle_process(pf_fiddle *f, float *out, int frames)
{
    const double kc = 1 - exp(-1 / (0.002 * f->sr)), kp = 1 - exp(-1 / (0.0008 * f->sr));   /* 2 ms controls, 0.8 ms finger */
    const double gd = f->an / (1 - f->an) + f->ab / (1 - f->ab);                             /* the reflections' delay */
#ifdef PF_FAST
    double J[4][4], I4[4][8]; const int NM = f->nmodes;       /* the rocking bridge: its equations' inverse, once a block */
    if (NM && f->rock) {
        for (int a = 0; a < 4; a++) for (int b = 0; b < 4; b++) { double A = f->y0; for (int m = 0; m < NM; m++) A += f->mb0[m] * f->wm[m][a] * f->wm[m][b]; J[a][b] = A; I4[a][b] = (a == b) + A * f->s[b].Z; I4[a][4 + b] = a == b; }
        for (int c = 0; c < 4; c++) { double q = 1 / I4[c][c]; for (int j = 0; j < 8; j++) I4[c][j] *= q; for (int r = 0; r < 4; r++) if (r != c) { q = I4[r][c]; for (int j = 0; j < 8; j++) I4[r][j] -= q * I4[c][j]; } }
    }
    const double rockc = 1 - exp(-6.283185307179586 * 1500 / f->sr);
    int rest[4]; tap T1[4], T2[4], T3[4];
    for (int k = 0; k < 4; k++) {
        pf_fiddle_string *s = &f->s[k]; int off = s->F < 1e-9 && s->tF <= 0 && s->tpF == 0 && s->pF == 0; s->idle = off ? (s->idle < 1 << 28 ? s->idle + frames : s->idle) : 0;
        rest[k] = s->idle > .15 * f->sr && fabs(s->thz - s->hz) < 1e-7 * s->hz && fabs(s->tbeta - s->beta) < 1e-7; if (!rest[k]) continue;
        if (s->idle - frames <= .15 * f->sr) { memset(s->tnut, 0, sizeof s->tnut); memset(s->tbridge, 0, sizeof s->tbridge); memset(s->tm12, 0, sizeof s->tm12); memset(s->tm21, 0, sizeof s->tm21); s->tzn = s->tzb = 0; }
        double an = s->ano >= 0 ? s->ano : f->an, ab = s->abo >= 0 ? s->abo : f->ab, N = f->sr / s->hz - (an / (1 - an) + ab / (1 - ab)); if (s->disp_m) N -= s->disp_d; if (s->ra > 0) N -= 2 * s->ra / (1 - s->ra);
        if (!(f->width > 0)) { T1[k] = tapof(s->beta * N, 2, PF_FIDDLE_DELAY - 3, PF_FIDDLE_DELAY - 1); T2[k] = tapof(N - s->beta * N, 2, PF_FIDDLE_DELAY - 3, PF_FIDDLE_DELAY - 1); s->hold = 1; continue; }
        double wN = f->width / (.328 * FO[k] / s->hz) * N * .5; if (wN > 58) wN = 58; if (wN < 2) wN = 2; double db = s->beta * N - wN; if (db < 3) db = 3;
        T1[k] = tapof(db, 2, PF_FIDDLE_DELAY - 3, PF_FIDDLE_DELAY - 1); T2[k] = tapof(N - db - 2 * wN, 2, PF_FIDDLE_DELAY - 3, PF_FIDDLE_DELAY - 1); T3[k] = tapof(wN, 2, 60, 63);
    }
#endif
    for (int i = 0; i < frames; i++) {
        double y = 0, wz[4] = {0, 0, 0, 0}, wsum = 0;
        f->rng = f->rng * 1664525u + 1013904223u; double nz = (((f->rng >> 8) & 0xffff) / 32768.0 - 1) * f->noise;
        double mus = f->mu_s * (1 + 0.05 * nz), mud = f->mu_d * (1 + 0.05 * nz);
        for (int k = 0; k < 4; k++) {
            pf_fiddle_string *s = &f->s[k];
            double an, ab, gn, out_n, out_b;
#ifdef PF_FAST
            if (rest[k]) {
                an = s->ano >= 0 ? s->ano : f->an; gn = s->gno > 0 ? s->gno : f->gn; ab = s->abo >= 0 ? s->abo : f->ab; const int c = f->cursor;
                double vb = tapped(s->bridge, c, &T1[k]), vn = tapped(s->nut, c, &T2[k]);
                if (!(f->width > 0)) { if (s->ra > 0) { vn = s->vfn += (1 - s->ra) * (vn - s->vfn); vb = s->vfb += (1 - s->ra) * (vb - s->vfb); } out_n = vb; out_b = vn; s->stick = 0; goto ends; }
                out_b = tapped(s->m21, c, &T3[k]); out_n = tapped(s->m12, c, &T3[k]);
                s->m12[c & 63] = (float)vb; s->m21[c & 63] = (float)vn; goto ends;
            }
#endif
            s->v += (s->tv - s->v) * kc; s->F += (s->tF - s->F) * kc; s->beta += (s->tbeta - s->beta) * kc; s->hz += (s->thz - s->hz) * kp;
            int pushed = s->tpF != 0 || s->pF != 0;
            if (pushed) { s->pF += (s->tpF - s->pF) * s->pk; if (s->tpF == 0 && fabs(s->pF) < 1e-9) s->pF = 0; }
            if (!pushed && !f->couple && !f->nmodes && s->F < 1e-7 && fabs(s->zb) < 1e-12 && fabs(s->zn) < 1e-12) continue;     /* silent and unbowed (coupled: every string can be driven) */
            an = s->ano >= 0 ? s->ano : f->an; gn = s->gno > 0 ? s->gno : f->gn;   /* the stopped end: the instrument's, or a technique's */
            ab = s->abo >= 0 ? s->abo : f->ab;
            double N = f->sr / s->hz - (s->ano >= 0 || s->abo >= 0 ? an / (1 - an) + ab / (1 - ab) : gd);
            if (s->disp_m) N -= s->disp_d;              /* stiffness: the allpasses' delay at the fundamental */
            double db = s->beta * N, dn = N - db;
            if (s->ra > 0) { double w = s->ra / (1 - s->ra); N -= 2 * w; db = s->beta * N; dn = N - db; }   /* the wide bow's averaging delays each pass: kept in tune */
            double tor = f->torsion > 0, Zt = f->torsion * s->Z;
            double Z2 = tor ? 1 / (1 / (2 * s->Z) + 1 / (2 * Zt)) : 2 * s->Z;
            double ms = mus, md = mud, v0 = f->v0;
            if (f->thermal > 0) {                         /* the rosin's temperature: the curve scaled by Y(T)/Y(T0) */
                double r = f->thermal, nf = 1 + .05 * nz, y = thermal_y(s->Tp + s->Tb, s->hold);
                ms = (1 - r) * mus + r * .844 * y * nf; md = (1 - r) * mud + r * .25 * y * nf; v0 = (1 - r) * f->v0 + r * .6;
                if (s->F < 1e-4) s->hold = 1;             /* off the string: the next stroke starts at the crossing temperature */
            }
            if (s->mu_k > 0) { ms *= s->mu_k; md *= s->mu_k; }
            if (f->width > 0) {                           /* a wide bow: two contacts, the hair's edges, the string between them */
                double L = .328 * FO[k] / s->hz, wN = f->width / L * N * .5;   /* one way across the hair, samples */
                if (wN > 58) wN = 58; if (wN < 2) wN = 2;
                double db1 = s->beta * N - wN; if (db1 < 3) db1 = 3;
                double dn2 = N - db1 - 2 * wN;
                double vb = rd(s->bridge, f->cursor, db1), vn = rd(s->nut, f->cursor, dn2), a21 = rd64(s->m21, f->cursor, wN), a12 = rd64(s->m12, f->cursor, wN);
                double tb = 0, tn = 0, t21 = 0, t12 = 0;
                if (tor) { double r = 1 / f->tspeed; tb = rd(s->tbridge, f->cursor, db1 * r + 1.5); tn = rd(s->tnut, f->cursor, dn2 * r + 1.5); t21 = rd64(s->tm21, f->cursor, wN * r); t12 = rd64(s->tm12, f->cursor, wN * r); }
                double y1 = f->thermal > 0 ? thermal_y(s->Tp2 + s->Tb2, s->hold) / thermal_y(s->Tp + s->Tb, s->hold) : 1;   /* the far edge's own temperature */
                double F1 = s->F / 2, F2 = s->F / 2;
                if (s->tilt != 0 || s->ttilt != 0) {      /* a tilted bow: the weight on the fingerboard-side edge */
                    s->tilt += (s->ttilt - s->tilt) * kc; if (s->ttilt == 0 && s->tilt < 1e-9) s->tilt = 0;
                    F1 = s->F * (1 - s->tilt) / 2; F2 = s->F * (1 + s->tilt) / 2;
                }
                double fr1 = friction(F1, s->v, v0, &s->stick, &s->dv, vb + a21 + tb + t21, ms, md, Z2);
                double fr2 = friction(F2, s->v, v0, &s->stick2, &s->dv2, vn + a12 + tn + t12, ms * y1, md * y1, Z2);
                if (f->thermal > 0) { heat(f->sr, &s->Tp, &s->Tb, &s->hold, fr1, s->dv, F1); heat(f->sr, &s->Tp2, &s->Tb2, &s->hold, fr2, s->dv2, F2); }
                double i1 = (pushed ? fr1 + s->pF : fr1) / (2 * s->Z), i2 = fr2 / (2 * s->Z);
                s->m12[f->cursor & 63] = (float)(vb + i1); s->m21[f->cursor & 63] = (float)(vn + i2);
                if (tor) {
                    double ti1 = fr1 / (2 * Zt), ti2 = fr2 / (2 * Zt), to_n = t12 + ti2, to_b = t21 + ti1;
                    s->tm12[f->cursor & 63] = (float)(tb + ti1); s->tm21[f->cursor & 63] = (float)(tn + ti2);
                    s->tzn = (1 - f->ta) * to_n + f->ta * s->tzn; s->tzb = (1 - f->ta) * to_b + f->ta * s->tzb;
                    s->tnut[f->cursor] = (float)(-f->tgain * s->tzn); s->tbridge[f->cursor] = (float)(-f->tgain * s->tzb);
                }
                out_n = a12 + i2; out_b = a21 + i1;
            } else {
            double vin_n = rd(s->nut, f->cursor, dn), vin_b = rd(s->bridge, f->cursor, db);
            if (s->ra > 0) { s->vfn += (1 - s->ra) * (vin_n - s->vfn); s->vfb += (1 - s->ra) * (vin_b - s->vfb); vin_n = s->vfn; vin_b = s->vfb; }   /* a wide bow */
            double tin_n = 0, tin_b = 0;
            if (tor) { double Nt = N / f->tspeed; tin_n = rd(s->tnut, f->cursor, Nt * (1 - s->beta) + 1.5); tin_b = rd(s->tbridge, f->cursor, Nt * s->beta + 1.5); }
            double vsurf = vin_n + vin_b + tin_n + tin_b;
            double fr;
            if (s->seed > 0 && fabs(s->v) > 1e-6) {          /* a clean start: the string made to move as in Helmholtz motion */
                double b = s->beta, ph = s->seed_phase - floor(s->seed_phase), vs = ph < 1 - b ? s->v : -s->v * (1 - b) / b;
                fr = Z2 * (vs - vsurf); s->seed--; s->seed_phase += s->hz / f->sr;
                s->stick = ph < 1 - b; s->dv = s->v - vs;
            } else {
                fr = friction(s->F, s->v, v0, &s->stick, &s->dv, vsurf, ms, md, Z2);
                if (f->thermal > 0) heat(f->sr, &s->Tp, &s->Tb, &s->hold, fr, s->dv, s->F);
            }
            double inj = (pushed ? fr + s->pF : fr) / (2 * s->Z);
            if (tor) {                                    /* the twist: the same force on the torsional waves, reflected lossily at both ends */
                double ti = fr / (2 * Zt), to_n = tin_b + ti, to_b = tin_n + ti;
                s->tzn = (1 - f->ta) * to_n + f->ta * s->tzn; s->tzb = (1 - f->ta) * to_b + f->ta * s->tzb;
                s->tnut[f->cursor] = (float)(-f->tgain * s->tzn); s->tbridge[f->cursor] = (float)(-f->tgain * s->tzb);
            }
            out_n = vin_b + inj; out_b = vin_n + inj;
            }
#ifdef PF_FAST
            ends:
#endif
            s->zn = (1 - an) * out_n + an * s->zn; s->zb = (1 - ab) * out_b + ab * s->zb;
            double gb = 1 - f->bridge_loss * s->Z; if (gb > f->gb) gb = f->gb;              /* the body takes more from a heavier string */
            double zbo = s->zb;
            double zno = s->zn;
            for (int q = 0; q < s->disp_m; q++) { double yq = s->disp_a * zno + s->ap[q]; s->ap[q] = zno - s->disp_a * yq; zno = yq; }   /* stiffness */
            s->nut[f->cursor] = (float)(-gn * zno); s->bridge[f->cursor] = (float)(f->nmodes ? -zbo : -gb * zbo);   /* resonant: the junction below adds the bridge's motion */
            if (f->couple || f->nmodes) { wz[k] = s->Z * zbo; wsum += wz[k]; }
            if (f->rock) {                                /* a rocking bridge: each string's lever arm on the body, below and above the hill */
                double ys = 2 * s->Z * out_b;
#ifdef PF_FAST
                f->yl[k] += rockc * (ys - f->yl[k]);
#else
                f->yl[k] += (1 - exp(-6.283185307179586 * 1500 / f->sr)) * (ys - f->yl[k]);
#endif
                y += f->wlo[k] * f->yl[k] + f->whi[k] * (ys - f->yl[k]);
            } else
            y += 2 * s->Z * out_b;                                                        /* the wave arriving at the bridge */
        }
        if (f->nmodes && f->rock) {                   /* the rocking bridge: string k's notch moves at v_k = y0 sum F + sum_m w_mk u_m, each mode
                                                       * driven by sum_k w_mk F_k; F_k = Z_k (2 a_k - v_k), solved with the modes' instantaneous parts */
#ifdef PF_FAST
            double h[4], vb[4], F4[4]; for (int a = 0; a < 4; a++) { h[a] = 2 * (J[a][0] * wz[0] + J[a][1] * wz[1] + J[a][2] * wz[2] + J[a][3] * wz[3]); }
            for (int m = 0; m < NM; m++) { double q = f->ms1[m]; for (int a = 0; a < 4; a++) h[a] += f->wm[m][a] * q; }
            for (int a = 0; a < 4; a++) { vb[a] = I4[a][4] * h[0] + I4[a][5] * h[1] + I4[a][6] * h[2] + I4[a][7] * h[3]; F4[a] = 2 * wz[a] - f->s[a].Z * vb[a]; }
#else
            double M[4][5];
            for (int a = 0; a < 4; a++) {
                double h = 0; for (int m = 0; m < f->nmodes; m++) h += f->wm[m][a] * f->ms1[m];
                M[a][4] = h;
                for (int b = 0; b < 4; b++) {
                    double A = f->y0; for (int m = 0; m < f->nmodes; m++) A += f->mb0[m] * f->wm[m][a] * f->wm[m][b];
                    M[a][b] = (a == b) + A * f->s[b].Z; M[a][4] += A * 2 * wz[b];
                }
            }
            for (int c = 0; c < 4; c++) {                 /* Gaussian elimination (the matrix is diagonally dominant: no pivoting) */
                for (int r = c + 1; r < 4; r++) { double q = M[r][c] / M[c][c]; for (int j = c; j < 5; j++) M[r][j] -= q * M[c][j]; }
            }
            double vb[4]; for (int r = 3; r >= 0; r--) { double x = M[r][4]; for (int j = r + 1; j < 4; j++) x -= M[r][j] * vb[j]; vb[r] = x / M[r][r]; }
#endif
            for (int m = 0; m < f->nmodes; m++) {
#ifdef PF_FAST
                double Fm = f->wm[m][0] * F4[0] + f->wm[m][1] * F4[1] + f->wm[m][2] * F4[2] + f->wm[m][3] * F4[3];
#else
                double Fm = 0; for (int a = 0; a < 4; a++) Fm += f->wm[m][a] * (2 * wz[a] - f->s[a].Z * vb[a]);
#endif
                double ym = f->mb0[m] * Fm + f->ms1[m]; f->ms1[m] = -f->ma1[m] * ym + f->ms2[m]; f->ms2[m] = f->mb2[m] * Fm - f->ma2[m] * ym;
            }
            for (int a = 0; a < 4; a++) f->s[a].bridge[f->cursor] += (float)vb[a];
        } else if (f->nmodes) {                       /* the resonant bridge: its velocity from all four strings' forces (solved with its instantaneous part) */
            double yd = f->y0, hst = 0, zt = 0; for (int m = 0; m < f->nmodes; m++) { yd += f->mb0[m]; hst += f->ms1[m]; } for (int k = 0; k < 4; k++) zt += f->s[k].Z;
            double vB = (yd * 2 * wsum + hst) / (1 + yd * zt), Ft = 2 * wsum - zt * vB;    /* F_k = Z_k (2 v_k+ - vB) */
            for (int m = 0; m < f->nmodes; m++) { double ym = f->mb0[m] * Ft + f->ms1[m]; f->ms1[m] = -f->ma1[m] * ym + f->ms2[m]; f->ms2[m] = f->mb2[m] * Ft - f->ma2[m] * ym; }
            for (int k = 0; k < 4; k++) f->s[k].bridge[f->cursor] += (float)vB;      /* each string's reflection: vB - v_k+ */
        } else if (f->couple)                         /* the bridge's motion, from all the strings' forces, sent back into each of the others */
            for (int k = 0; k < 4; k++) f->s[k].bridge[f->cursor] += (float)(f->couple * f->bridge_loss * (wsum - wz[k]));
        else for (int k = 0; k < 4; k++) if (f->s[k].F < 1e-7 && f->s[k].tpF == 0 && f->s[k].pF == 0 && fabs(f->s[k].zb) < 1e-12 && fabs(f->s[k].zn) < 1e-12) {   /* keep silent lines advancing cleanly */
            f->s[k].nut[f->cursor] = 0; f->s[k].bridge[f->cursor] = 0; f->s[k].tnut[f->cursor] = 0; f->s[k].tbridge[f->cursor] = 0;
        }
        f->cursor = (f->cursor + 1) & (PF_FIDDLE_DELAY - 1);
        double hp = y - f->dc_x + (1 - 125.6 / f->sr) * f->dc_y; f->dc_x = y; f->dc_y = hp;   /* ~20 Hz */
        out[i] += (float)hp;
    }
}
