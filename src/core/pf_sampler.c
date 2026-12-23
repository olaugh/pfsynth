/* pf_sampler.c - see pf_sampler.h. */
#include "pf_sampler.h"
#include <math.h>
#include <string.h>
pf_sample pf_samples[PF_NSAMPLES + 1];
const pf_param PF_SAMPLER_PARAMS[PF_SAMPLER_NPARAM] = {
    {"Sample","Sample",1,PF_NSAMPLES,1,0,0},{"Keys","Sample",0,1,0,"slices, from C-3|pitch",0},{"Slices","Sample",1,64,16,0,0},{"Tune","Sample",-24,24,0,0,0},{"Fine","Sample",-1,1,0,0,0},{"Start","Sample",0,1,0,0,0},{"Length","Sample",.02f,1,1,0,0},
    {"Direction","Sample",0,1,0,"forward|backward",0},{"At the end","Sample",0,3,0,"stop|play on|loop|ping-pong",0},{"Loop from","Sample",0,.98f,0,0,0},{"Attack","Sample",.0005f,2,.001f,0,1},{"Release","Sample",.002f,4,.012f,0,1},
    {"Stretch","Stretch",0,4,0,"off|cycles|smooth|cloud|beats",0},{"Time","Stretch",.25f,16,1,0,1},{"Cycle","Stretch",.004f,.25f,.045f,0,1},
    {"Filter","Colour",0,3,0,"off|low|band|high",0},{"Cutoff","Colour",0,1,.8f,0,0},{"Resonance","Colour",0,1,.1f,0,0},{"Drive","Colour",0,1,0,0,0},{"Rough","Colour",0,1,0,0,0},{"Vel to volume","Colour",0,1,.8f,0,0},
    {"Level","Mix",-40,12,-6,0,0},{"Pan","Mix",-1,1,0,0,0},{"Chorus","Mix",0,1,0,0,0},{"Delay","Mix",0,1,0,0,0},{"Reverb","Mix",0,1,0,0,0},{"Duck","Mix",0,1,0,0,0}};
void pf_sampler_start(pf_sampler_voice *v, const float *p, double sr, float note, float vel, float from, int back)
{
    memset(v, 0, sizeof *v); int slot = (int)(p[PM_SAMPLE] + .5f); const pf_sample *s = &pf_samples[slot]; if (!s->n) return;
    int k = (int)(p[PM_SLICES] + .5f), i = 0; double w = s->n, tune = p[PM_TUNE] + p[PM_FINE]; if (k < 1) k = 1;
    if (p[PM_MODE] < .5f) { i = (int)floorf(note + .5f) - 48; if (i < 0 || i >= k) return; w /= k; } else tune += note - 60;
    v->on = 1; v->slot = slot; v->sr = sr; v->vel = vel; v->res = -1; v->back = back ^ (p[PM_REVERSE] > .5f); v->a = i * w + p[PM_START] * w; v->b = v->a + p[PM_LENGTH] * w; if (v->b > (i + 1) * w) v->b = (i + 1) * w;
    v->pos = v->back ? v->b - 1 - from * (v->b - v->a) : v->a + from * (v->b - v->a); v->base = pow(2, tune / 12) * s->sr / sr; v->fade = .002 * sr; v->time = 1; v->rng = 77777u + (unsigned)note; v->seg = -1; v->lev = 1;
}
void pf_sampler_release(pf_sampler_voice *v) { v->rel = 1; }
static float at(const float *x, int n, double pos)       /* four points, cubic */
{
    int i = (int)floor(pos); float t = (float)(pos - i), y[4]; for (int k = 0; k < 4; k++) { int j = i - 1 + k; y[k] = j < 0 || j >= n ? 0 : x[j]; }
    float c1 = .5f * (y[2] - y[0]), c2 = y[0] - 2.5f * y[1] + 2 * y[2] - .5f * y[3], c3 = .5f * (y[3] - y[0]) + 1.5f * (y[1] - y[2]); return ((c3 * t + c2) * t + c1) * t + y[1];
}
static float rd(const float *x, const pf_sample *s, double p, double lo, double hi, int end)
{
    if (p < lo || p >= hi) { if (end < 2) return 0; if (end == 3) p = p < lo ? 2 * lo - p : 2 * hi - p - 1; else p = lo + fmod(fmod(p - lo, hi - lo) + hi - lo, hi - lo); } return at(x, s->n, p);
}
static void piece(pf_sampler_voice *v, const pf_sample *s, int m, double dir, double step, float cyc, double lo, double hi)      /* where the next piece begins */
{
    double g = v->pos; v->gb = v->ga; v->db = v->da; v->da = dir; int c = (int)(cyc * v->sr); if (c < 16) c = 16; v->hop = m == 3 ? c / 2 : c; v->age = v->hop > 0 && v->seg < 0 ? v->hop : 0; int first = v->seg < 0; v->seg = 1; if (first) v->age = 0;
    if (m == 3 && !first) { v->rng = v->rng * 1664525u + 1013904223u; g += ((v->rng >> 8) / 16777216. - .5) * 1.4 * cyc * s->sr; }
    if (m == 2 && !first) {
        double best = -1e9, w = .5 * cyc * s->sr, bg = g; if (w > .012 * s->sr) w = .012 * s->sr; double inc = 2;
        for (double o = -w; o <= w; o += inc) { double q = g + o, sxy = 0, syy = 1e-9; if (q < 0 || q >= s->n) continue; for (int i = 0; i < 48; i++) { double t = dir * i * 11; int a = (int)(v->gb + t), b = (int)(q + t); if (a < 0 || b < 0 || a >= s->n || b >= s->n) break; sxy += s->l[a] * s->l[b]; syy += s->l[b] * s->l[b]; } sxy /= sqrt(syy); if (sxy > best) { best = sxy; bg = q; } } g = bg;
    }
    v->ga = g; if (first) v->gb = g; (void)step; (void)lo; (void)hi;
}
void pf_sampler_run(pf_sampler_voice *v, const float *p, float *L, float *R, int n)
{
    const pf_sample *s = &pf_samples[v->slot]; if (!v->on || !s->n) { v->on = 0; return; }
    double step = v->base * exp2((v->bend > 60 ? 60 : v->bend < -60 ? -60 : v->bend) / 12); int f = (int)(p[PM_FILTER] + .5f), end = (int)(p[PM_LOOP] + .5f); float up = (float)(1 / (p[PM_ATTACK] * v->sr)), dn = (float)exp(-4.6 / (p[PM_RELEASE] * v->sr)), g0 = 1 - p[PM_VEL] + p[PM_VEL] * v->vel * v->vel * 1.78f;
    double fc = 20 * exp2(10 * p[PM_CUTOFF] + v->cutmod); if (fc > .45 * v->sr) fc = .45 * v->sr; if (fc < 20) fc = 20; float rs = v->res >= 0 ? v->res : p[PM_RES], g = (float)tan(3.14159265 * fc / v->sr), k = 2 - 1.9f * rs, a1 = 1 / (1 + g * (g + k)), dr = 1 + 9 * p[PM_DRIVE] * p[PM_DRIVE], ro = p[PM_CRUSH], bits = exp2f(12 - 7 * ro);
    double every = ro > 0 ? v->sr / (26000 * exp2(-2.6 * ro)) : 0; double lo = v->a, hi = end == 1 ? s->n : v->b; if (v->back && end == 1) lo = 0;
    int m = (int)(p[PM_STRETCH] + .5f); double rate = m ? s->sr / v->sr / (p[PM_TIME] * v->time) : step, dir = v->back ? -1 : 1; float cyc = p[PM_CYCLE]; double ls = end > 1 ? lo + p[PM_LOOPFROM] * (hi - lo) : lo; if (hi - ls < 32) ls = hi - 32 > 0 ? hi - 32 : 0; double sw = (double)s->n / (s->grid > 0 ? s->grid : 16);
    for (int i = 0; i < n; i++) {
        double left = v->back ? v->pos - ls : hi - 1 - v->pos; if (left < 0) { if (end == 2) { v->pos += v->back ? hi - ls : ls - hi; left = hi - ls; } else if (end == 3) { v->back = !v->back; dir = -dir; v->pos = v->back ? hi - 1 + left : ls - left; left = hi - ls; } else { v->on = 0; return; } }
        if (v->rel) { v->env *= dn; if (v->env < 1e-4f) { v->on = 0; return; } } else if (v->env < 1) v->env = v->env + up > 1 ? 1 : v->env + up;
        double tail = left / rate; float e = v->env * g0 * (end < 2 && tail < v->fade ? (float)(tail / v->fade) : 1), x[2]; int st = s->r != s->l;
        if (!m) { x[0] = at(s->l, s->n, v->pos); x[1] = st ? at(s->r, s->n, v->pos) : x[0]; }
        else {
            float X; if (m == 4) {
                int k = (int)floor(v->pos / sw); if (k != v->seg) { int first = v->seg < 0; v->gb = first ? v->pos : v->ga; v->db = v->da; v->sa = k * sw; v->sb = v->sa + sw; v->ga = v->pos; v->da = dir; v->seg = k; v->age = first ? 1 << 20 : 0; v->lev = 1; v->hop = 0; }
                if (v->ga >= v->sb - 1 || v->ga < v->sa) { v->da = v->ga < v->sa + 1 ? 1 : -1; v->hop = 1; } else if (v->hop && v->ga < v->sb - .45 * sw && dir > 0) v->da = 1; else if (v->hop && v->ga > v->sa + .45 * sw && dir < 0) v->da = -1;
                if (v->hop) v->lev *= (float)(1 - 2.2 * rate / sw); X = (float)(.0015 * v->sr);
            } else { if (v->seg < 0 || v->age >= v->hop) piece(v, s, m, dir, step, cyc, lo, hi); X = m == 1 ? (float)(.0012 * v->sr) : m == 2 ? .45f * v->hop : (float)v->hop; if (X > .5f * v->hop && m == 1) X = .5f * v->hop; }
            float w = v->age < X ? v->age / X : 1, u = 1 - w; if (m == 3) { w = sqrtf(w); u = sqrtf(u); } v->age++;
            for (int c = 0; c < 2; c++) { if (c && !st) { x[1] = x[0]; break; } const float *q = c ? s->r : s->l; x[c] = w * v->lev * rd(q, s, v->ga, end > 1 ? ls : lo, hi, end); if (u > 0) x[c] += u * rd(q, s, v->gb, end > 1 ? ls : lo, hi, end); }
            v->ga += v->da * step; v->gb += v->db * step;
        }
        if (ro > 0) { if (++v->hc >= every) { v->hc -= every; for (int c = 0; c < 2; c++) v->hold[c] = floorf(x[c] * bits + .5f) / bits; } x[0] = v->hold[0]; x[1] = v->hold[1]; }
        for (int c = 0; c < 2; c++) {
            if (dr > 1) x[c] = tanhf(x[c] * dr) / powf(dr, .6f);
            if (f) { float *z = v->z[c], v3 = x[c] - z[1], bp = a1 * (z[0] + g * v3), low = z[1] + g * bp; z[0] = 2 * bp - z[0]; z[1] = 2 * low - z[1]; x[c] = f == 1 ? low : f == 2 ? bp * k : x[c] - k * bp - low; }
        }
        L[i] += x[0] * e; R[i] += x[1] * e; v->pos += dir * rate;
    }
}
