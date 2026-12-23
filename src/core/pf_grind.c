/* pf_grind.c - see pf_grind.h. */
#include "pf_grind.h"
#include <math.h>
#include <string.h>
#define OS 4
#define TP PF_GRIND_TP
#define N PF_GRIND_N
#define PI 3.141592653589793
typedef pf_grind_bq bq;
static double run(bq *f, double x) { double y = f->b0 * x + f->z1; f->z1 = f->b1 * x - f->a1 * y + f->z2; f->z2 = f->b2 * x - f->a2 * y; return y; }
static void set(bq *f, double b0, double b1, double b2, double a0, double a1, double a2) { f->b0 = b0 / a0; f->b1 = b1 / a0; f->b2 = b2 / a0; f->a1 = a1 / a0; f->a2 = a2 / a0; }
static void pass(bq *f, double fc, double q, int high, double sr)
{
    double w = 2 * PI * fc / sr, c = cos(w), a = sin(w) / (2 * q), b = high ? (1 + c) / 2 : (1 - c) / 2; set(f, b, high ? -2 * b : 2 * b, b, 1 + a, -2 * c, 1 - a);
}
static void bell(bq *f, double fc, double q, double db, double sr)
{
    double A = pow(10, db / 40), w = 2 * PI * fc / sr, a = sin(w) / (2 * q), c = cos(w); set(f, 1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A);
}
static void shelf(bq *f, double fc, double db, int high, double sr)
{
    double A = pow(10, db / 40), w = 2 * PI * fc / sr, c = cos(w) * (high ? 1 : -1), s = sin(w) / 2 * sqrt((A + 1 / A) * (1 / .6 - 1) + 2) * 2 * sqrt(A), h = high ? 1 : -1;
    set(f, A * ((A + 1) + (A - 1) * c + s), -2 * h * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s), (A + 1) - (A - 1) * c + s, 2 * h * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
}
void pf_grind_reset(pf_grind *g)
{
    memset(g->up, 0, sizeof g->up); memset(g->ld, 0, sizeof g->ld); memset(g->dn, 0, sizeof g->dn); g->di = 0; g->h2 = g->e = g->ih = g->il = g->l1 = g->l2 = 0;
    for (int i = 0; i < 3; i++) g->pre[i].z1 = g->pre[i].z2 = g->eq[i].z1 = g->eq[i].z2 = 0;
    for (int i = 0; i < 8; i++) g->spk[i].z1 = g->spk[i].z2 = 0;
}
void pf_grind_update(pf_grind *g)
{
    double sr = g->sr, so = sr * OS;
    pass(&g->pre[0], g->hp, sqrt(.5), 1, sr); bell(&g->pre[1], g->midf, .72, g->mid, sr); shelf(&g->pre[2], 2200, g->top, 1, sr);
    g->c[0] = 1 - exp(-2 * PI * g->hp2 / sr); g->c[1] = 1 - exp(-1 / (g->dtau * so)); g->c[2] = 1 - exp(-2 * PI * g->ihp / so); g->c[3] = 1 - exp(-2 * PI * g->ilp / so); g->c[4] = 1 - exp(-2 * PI * g->lowf / sr);
    /* the speaker and its microphone: a fit to the approved tone's filter, 60 Hz - 8 kHz, 1.5 dB rms */
    pass(&g->spk[0], 96, 2.02, 1, sr); pass(&g->spk[1], 4540, 2.72, 0, sr); pass(&g->spk[2], 3500, 1.64, 0, sr); bell(&g->spk[3], 153, 1.45, 14, sr);
    bell(&g->spk[4], 165, .37, 16, sr); bell(&g->spk[5], 940, 4.59, -5.6, sr); bell(&g->spk[6], 2783, .97, 12.9, sr); bell(&g->spk[7], 5597, 2.86, 14, sr);
    shelf(&g->eq[0], 160, g->bass, 0, sr); bell(&g->eq[1], 750, .7, g->middle, sr); shelf(&g->eq[2], 2600, g->treble, 1, sr);
}
void pf_grind_init(pf_grind *g, double sr)
{
    memset(g, 0, sizeof *g); g->sr = sr; g->cab = 1;
    g->hp = 48.1; g->mid = 10.61; g->midf = 1200; g->top = -10.85; g->hp2 = 21.85; g->g1 = 21.59; g->bias = .649; g->duck = 2.66; g->dtau = .00634;
    g->ihp = 74.1; g->ilp = 11656; g->g2 = 4.94; g->low = .0415; g->lowf = 318.8; g->lowg = 17.23;
    for (int i = 0; i < N; i++) { double x = (i - N / 2 + .5) / OS, u = (i + .5) / N; g->k[i] = sin(PI * x * .94) / (PI * x) * (.42 - .5 * cos(2 * PI * u) + .08 * cos(4 * PI * u)); }
    pf_grind_update(g);
}
void pf_grind_process(pf_grind *g, float *x, int n)
{
    const double g1 = .3 * pow(10, (g->g1 + g->gain) / 20), g2 = pow(10, g->g2 / 20), gl = pow(10, (g->lowg + .5 * g->gain) / 20), sp = pow(10, -13.4 / 20) * .0384 * pow(10, g->out / 20), *c = g->c;
    for (int i = 0; i < n; i++) {
        double in = x[i], v = run(&g->pre[2], run(&g->pre[1], run(&g->pre[0], in))); g->h2 += c[0] * (v - g->h2); v -= g->h2;
        g->l1 += c[4] * (in - g->l1); g->l2 += c[4] * (g->l1 - g->l2); double low = g->low * tanh(g->l2 * gl) / gl;
        memmove(g->up + 1, g->up, sizeof g->up - sizeof *g->up); g->up[0] = v; memmove(g->ld + 1, g->ld, sizeof g->ld - sizeof *g->ld); g->ld[0] = low;
        for (int o = 0; o < OS; o++) {
            double s = 0; for (int j = 0; j < 2 * TP; j++) s += g->up[j] * g->k[j * OS + o];
            s *= g1; double ex = fabs(s) - 1; g->e += c[1] * ((ex > 0 ? ex : 0) - g->e);
            double b = g->bias + g->duck * tanh(.5 * g->e), y = tanh(s - b) + tanh(b);
            g->ih += c[2] * (y - g->ih); y -= g->ih; g->il += c[3] * (y - g->il);
            g->di = g->di ? g->di - 1 : N - 1; g->dn[g->di] = g->dn[g->di + N] = tanh(g->il * g2);
        }
        double y = 0; const double *d = g->dn + g->di; for (int j = 0; j < N; j++) y += d[j] * g->k[j];
        y = y / OS + g->ld[2 * TP - 1];
        if (g->cab) { for (int j = 0; j < 8; j++) y = run(&g->spk[j], y); y *= sp; } else y *= .02 * pow(10, g->out / 20);
        x[i] = (float)run(&g->eq[2], run(&g->eq[1], run(&g->eq[0], y)));
    }
}
