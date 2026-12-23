/* pf_turntable.c - see pf_turntable.h. */
#include "pf_turntable.h"
#include <math.h>
#include <string.h>
#define TAU 6.283185307179586
const pf_param PF_TURNTABLE_PARAMS[PF_TURNTABLE_NPARAM] = {
    {"Sample","Record",1,PF_NSAMPLES,1,0,0},{"Keys","Record",0,1,1,"cue points, from C-3|pitch",0},{"Slices","Record",1,64,16,0,0},{"Tune","Record",-24,24,0,0,0},{"Fine","Record",-1,1,0,0,0},{"Start","Record",0,1,0,0,0},{"At the end","Record",0,1,0,"stop|loop",0},
    {"Motor start","Deck",.005f,3,.01f,0,1},{"Brake","Deck",.02f,5,.7f,0,1},{"Note off","Deck",0,2,0,"fader shut|motor off|spin back",0},
    {"Scratch","Scratch",0,13,0,"off: let it play|baby|forward cut|back cut|chirp|transformer|one-click flare|two-click flare|crab|tear|scribble|hydroplane|stab|drag",0},{"Stroke rows","Scratch",.5f,16,2,0,1},{"Reach","Scratch",.02f,1,.16f,0,1},{"Then","Scratch",0,2,0,"again|let it play|hold still",0},{"Looseness","Scratch",0,1,.35f,0,0},
    {"Wow","Vinyl",0,1,.15f,0,0},{"Crackle","Vinyl",0,1,.3f,0,0},{"Surface noise","Vinyl",0,1,.2f,0,0},{"Rumble","Vinyl",0,1,.12f,0,0},{"Wear","Vinyl",0,1,.25f,0,0},{"Vel to volume","Vinyl",0,1,.8f,0,0},
    {"Level","Mix",-40,12,-6,0,0},{"Pan","Mix",-1,1,0,0,0},{"Chorus","Mix",0,1,0,0,0},{"Delay","Mix",0,1,0,0,0},{"Reverb","Mix",0,1,0,0,0},{"Duck","Mix",0,1,0,0,0}};
static unsigned hash(unsigned x) { x = (x ^ (x >> 16)) * 0x45d9f3bu; x = (x ^ (x >> 16)) * 0x45d9f3bu; return x ^ (x >> 16); }
static float rnd(unsigned *r) { *r = *r * 1664525u + 1013904223u; return (float)(*r >> 8) / 8388608.f - 1; }
static void stroke(pf_turntable_voice *v, const float *p)      /* a hand never makes the same stroke twice */
{
    float q = p[PT_LOOSE]; v->reach = p[PT_REACH] * (1 + .25f * q * rnd(&v->rng)); v->tgt = 0; v->fl = .03f * q * rnd(&v->rng);
}
void pf_turntable_start(pf_turntable_voice *v, const float *p, double sr, float note, float vel, double row, unsigned seed)
{
    float spin = v->on ? (float)v->plat : 0; memset(v, 0, sizeof *v); int slot = (int)(p[PT_SAMPLE] + .5f); const pf_sample *s = &pf_samples[slot]; if (!s->n) return;
    int k = (int)(p[PT_SLICES] + .5f); double tune = p[PT_TUNE] + p[PT_FINE], cue = p[PT_START] * s->n; if (p[PT_MODE] < .5f) { int i = (int)floorf(note + .5f) - 48; if (i < 0 || i >= k) return; cue += (double)i * s->n / k; } else tune += note - 60;
    v->on = 1; v->scratch = -1; v->slot = slot; v->sr = sr; v->vel = vel; v->cue = v->pos = cue; v->base = pow(2, tune / 12) * s->sr / sr; v->rng = seed; v->seed = 9176u * (unsigned)slot; v->bucket = -1; v->cut = 1; v->prev = -1e9; v->len = p[PT_STROKE] * (row > 0 ? row : .1); v->plat = p[PT_MOTOR] < .02f ? 1 : spin; stroke(v, p);
}
void pf_turntable_release(pf_turntable_voice *v, const float *p) { if (!v->off) { v->off = 1 + (int)(p[PT_OFF] + .5f); v->t = 0; } }
static float at(const float *x, int n, double pos, double step)       /* cubic; faster than life, an average, so nothing folds back */
{
    int k = (int)ceil(fabs(step) - .01); if (k > 1) { if (k > 8) k = 8; float a = 0; for (int j = 0; j < k; j++) { double q = pos + step * ((j + .5) / k - .5); int i = (int)floor(q); float t = (float)(q - i); if (i >= 0 && i + 1 < n) a += x[i] * (1 - t) + x[i + 1] * t; } return a / k; }
    int i = (int)floor(pos); float t = (float)(pos - i), y[4]; for (int j = 0; j < 4; j++) { int q = i - 1 + j; y[j] = q < 0 || q >= n ? 0 : x[q]; }
    float c1 = .5f * (y[2] - y[0]), c2 = y[0] - 2.5f * y[1] + 2 * y[2] - .5f * y[3], c3 = .5f * (y[3] - y[0]) + 1.5f * (y[1] - y[2]); return ((c3 * t + c2) * t + c1) * t + y[1];
}
/* The hand through one stroke, pushed out and pulled back. A real hand holds a fairly steady speed (close to the record's own) and turns quickly; it pulls
 * about a tenth faster than it pushes; and the fader usually hides the turns, opening a moment after the hand has started. */
const int PF_SCRATCH_N = 13;
static double ease(double x) { return x <= 0 ? 0 : x >= 1 ? 1 : x * x * (3 - 2 * x); }
double pf_scratch_hand(int m, double f, double t, int *open)
{
    static const float SPLIT[14] = {.53f, .53f, .55f, .5f, .52f, .53f, .53f, .53f, .6f, .46f, .5f, .53f, .42f, .8f}; double w = SPLIT[m], fwd = f < w, h = fwd ? f / w : (f - w) / (1 - w), r = m == 10 ? .5 : fwd ? .16 : .2, q = m == 10 ? .5 : .24, s = ease(h / r) * ease((1 - h) / q) / (1 - .5 * r - .5 * q); int o = 1;
    switch (m) {
    case 2: o = fwd && h > .06 && h < .9; break; case 3: o = !fwd && h > .06 && h < .9; break;
    case 4: o = fwd ? h < .56 : h > .46; break;
    case 5: o = h > .04 && h < .97 && fmod((h - .04) * 4.3, 1) < .52; break;
    case 6: o = h < .45 || h > .57; break;
    case 7: o = !((h > .28 && h < .37) || (h > .61 && h < .7)); break;
    case 8: o = fwd && h > .1 && h < .94 && fmod((h - .1) * 4.76, 1) < .66; break;
    case 9: if (!fwd) { double d = (h - .5) / .13; s *= (1 - .93 * exp(-d * d)) / .8; } break;             /* the pull halts half way */
    case 11: s *= 1 + .85 * sin(TAU * 30 * t); break;                                                  /* a finger skipping over the surface */
    case 12: o = fwd && h > .07 && h < .62; break;
    case 13: o = fwd && h > .03 && h < .95; break;
    }
    *open = o; return (fwd ? s : -s) / (fwd ? w : 1 - w);
}
/* A record is cut with its bass down and its treble up, and the pickup undoes that as it plays. The cut: the exact inverse of deemph() below. */
static void riaa(double sr, double *b0, double *b1, double *a1, double *a2, double *z)
{
    double k = 2 * sr, t1 = 3180e-6, t2 = 318e-6, t3 = 75e-6, p1 = (1 - k * t1) / (1 + k * t1), p3 = (1 - k * t3) / (1 + k * t3); *z = (1 - k * t2) / (1 + k * t2); *a1 = p1 + p3; *a2 = p1 * p3;
    double w = TAU * 1000 / sr, nr = 1 + *z * cos(w), ni = -*z * sin(w), dr = 1 + *a1 * cos(w) + *a2 * cos(2 * w), di = -*a1 * sin(w) - *a2 * sin(2 * w), g = sqrt((dr * dr + di * di) / (nr * nr + ni * ni)); *b0 = g; *b1 = g * *z;      /* 1 at 1 kHz */
}
void pf_turntable_cut(pf_sample *s)
{
    double b0, b1, a1, a2, z; riaa(s->sr, &b0, &b1, &a1, &a2, &z);
    for (int c = 0; c < 2; c++) { const float *x = c ? s->r : s->l; float *y = c ? s->gr : s->gl; if (!x || !y) continue; double x1 = 0, x2 = 0, y1 = 0; for (int i = 0; i < s->n; i++) { double v = (x[i] + a1 * x1 + a2 * x2) / b0 - z * y1; x2 = x1; x1 = x[i]; y1 = v; y[i] = (float)v; } }
}
void pf_turntable_run(pf_turntable_voice *v, const float *p, float *L, float *R, int n)
{
    const pf_sample *s = &pf_samples[v->slot]; if (!v->on || !s->n || !s->gl) { v->on = 0; return; } double b0, b1, a1, a2, zz; riaa(v->sr, &b0, &b1, &a1, &a2, &zz);
    int m = v->scratch >= 0 ? v->scratch : (int)(p[PT_SCRATCH] + .5f), then = (int)(p[PT_THEN] + .5f), loop = p[PT_END] > .5f; double sr = v->sr, dt = 1 / sr, up = dt / p[PT_MOTOR], dn = dt / p[PT_BRAKE], slip = 1 - exp(-dt / .03), grip = 1 - exp(-dt / .003); float g0 = 1 - p[PT_VEL] + p[PT_VEL] * v->vel * v->vel * 1.78f;
    float fd = 1 - expf((float)(-dt / .0005)), wear = p[PT_WEAR], dens = p[PT_CRACKLE], fc = 19000 * powf(.27f, wear); fc *= exp2f(v->cutmod); if (fc > .45f * sr) fc = .45f * (float)sr; float lp = 1 - expf((float)(-TAU * fc * dt)), hp = 1 - expf((float)(-TAU * 28 * dt)), pop = expf((float)(-dt / .00035)), rl = 1 - expf((float)(-TAU * 42 * dt)); double bend = exp2(v->bend / 12);
    float trk = 1 - expf((float)(-TAU * 7 * dt)), dust = .05f * p[PT_DUST] * p[PT_DUST];
    for (int i = 0; i < n; i++) {
        int open = 1; double want = -100; v->t += dt;
        if (v->off == 2) { v->plat -= dn; if (v->plat < 0) v->plat = 0; } else if (v->plat < 1) { v->plat += up; if (v->plat > 1) v->plat = 1; }
        if (v->off == 3) { double x = v->t / (p[PT_BRAKE] * 1.3); want = x < 1 ? -5.5 * (1 - x) * (1 - x) * (1 - exp(-v->t / .02)) : 0; }
        else if (v->path) { double q = v->path[i]; if (q > -1e8) { want = 22 * (q - (v->pos - v->cue) / s->sr); if (v->prev > -1e8) want += (q - v->prev) / dt; if (want > 14) want = 14; if (want < -14) want = -14; } v->prev = q; }
        else if (v->held) want = v->hand;
        else if (m && (v->stroke == 0 || then == 0)) {
            double T = m == 10 ? .1 : v->len * (1 + v->fl), re = m == 10 ? v->reach * .2 : v->reach, sp = pf_scratch_hand(m, v->ph, v->t, &open) * re / T;
            v->tz += (rnd(&v->rng) - v->tz) * trk; v->tr += (v->tz - v->tr) * trk; sp *= 1 + 9 * p[PT_LOOSE] * v->tr; v->tgt += sp * dt; want = sp + 18 * (v->tgt - (v->pos - v->cue) / s->sr) * (v->tgt - (v->pos - v->cue) / s->sr > -.05);
            v->ph += dt / T; if (v->ph >= 1) { v->ph -= 1; if (m != 10 || v->t >= v->len * (v->stroke + 1)) v->stroke++; stroke(v, p); }
        } else if (m && then == 2) { want = 0; open = 0; }
        v->wow += dt * .5556; if (v->wow >= 1) v->wow -= 1; double wob = p[PT_WOW] * (.011 * sin(TAU * v->wow) + .0016 * sin(TAU * 6.3 * v->t));
        if (want > -99) v->w += (want - v->w) * grip; else v->w += (v->plat * (1 + wob) - v->w) * slip;
        double step = v->w * v->base * (want > -99 && !v->held && !v->off ? 1 : bend), a = fabs(v->w), ps = v->pos; float x[2] = {0, 0};
        if (loop) { ps = fmod(fmod(ps, s->n) + s->n, s->n); } if (ps >= 0 && ps < s->n) { x[0] = at(s->gl, s->n, ps, step); x[1] = at(s->gr, s->n, ps, step); } else if (ps > s->n + .25 * s->sr && want < -99) { v->on = 0; return; }
        if (dens > 0 || p[PT_DUST] > 0) {      /* the groove's own dust: 2 ms cells, plus one deep scratch across every turn */
            int b = (int)floor(v->pos / s->sr / .002); if (b != v->bucket) { v->bucket = b; unsigned h = hash((unsigned)b + v->seed), q = hash(h + 1); float u = (h & 0xffff) / 65536.f, z = (q & 0xffff) / 65536.f; float amp = u < .03f * dens * dens + .002f * dens ? .55f * z * z * z + .02f : 0; if (dens > .55f && ((b % 900) + 900) % 900 == 37) amp = .4f * dens; if (a > .02) { float side = ((q >> 16) & 255) / 255.f; v->ck[0][0] += amp * dens * (1 - .7f * side); v->ck[1][0] -= amp * dens * (.3f + .7f * side); } }
        }
        for (int c = 0; c < 2; c++) {
            if (dust > 0) { int q = (int)floor(v->pos); float t = (float)(v->pos - q); x[c] += dust * ((float)(hash((unsigned)q * 2u + c) & 0xffff) * (1 - t) + (float)(hash((unsigned)(q + 1) * 2u + c) & 0xffff) * t - 32768.f) / 32768.f; }
            { double u = x[c] * v->w; double y = b0 * u + b1 * v->de[c][0] - a1 * v->de[c][1] - a2 * v->de[c][2]; v->de[c][0] = (float)u; v->de[c][2] = v->de[c][1]; v->de[c][1] = (float)y; x[c] = (float)y; }        /* the pickup feels speed; the preamp undoes the cut */
            if (wear > 0) { float k = 1 + 2.4f * wear; x[c] = tanhf(k * x[c] + .12f * wear * x[c] * x[c]) / k; }
            float ck = v->ck[c][0]; v->ck[c][0] *= -pop * .55f; v->ck[c][1] += .6f * (ck - v->ck[c][1]); x[c] += v->ck[c][1];
            float ns = rnd(&v->rng); v->rum[c] += (ns - v->rum[c]) * rl; x[c] += .7f * p[PT_RUMBLE] * p[PT_RUMBLE] * v->rum[c] * (float)v->plat;
            v->lp[c][0] += (x[c] - v->lp[c][0]) * lp; v->lp[c][1] += (v->lp[c][0] - v->lp[c][1]) * lp; x[c] = v->lp[c][1]; v->hp[c][0] += (x[c] - v->hp[c][0]) * hp; x[c] -= v->hp[c][0];
        }
        v->fade += ((v->gate ? (v->off == 1 ? 0 : v->gate[i]) : open && v->off != 1 ? v->cut : 0) - v->fade) * fd; L[i] += x[0] * v->fade * g0; R[i] += x[1] * v->fade * g0; v->pos += step;
        if ((v->off == 1 && v->fade < 1e-4f) || (v->off == 2 && v->w < .01 && !v->held) || (v->off == 3 && v->t > p[PT_BRAKE] * 1.3)) { v->on = 0; return; }
    }
}
