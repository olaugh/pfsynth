#include "pf_perc.h"
#include <math.h>
#include <string.h>

#define PI 3.141592653589793
static double urand(unsigned *r) { *r = *r * 1664525u + 1013904223u; return ((*r >> 8) & 0xffffff) / 16777216.0; }   /* [0, 1) */
static double srand1(unsigned *r) { return 2 * urand(r) - 1; }
static double hash01(unsigned k) { k = (k ^ 61u) ^ (k >> 16); k *= 9u; k ^= k >> 4; k *= 0x27d4eb2du; k ^= k >> 15; return (k & 0xffff) / 65535.0; }

/* a resonator: y = a1 y1 - a2 y2 + g x, heard as y - y2 (zeros at DC and Nyquist: a struck mode, no static push);
 * ringing at hz for t60 s, an impulse ringing at ~amp */
static void mode_set(pf_modes *m, int i, double hz, double t60, double amp, double sr)
{
    if (hz > 0.45 * sr) { m->g[i] = 0; m->a1[i] = m->a2[i] = 0; return; }
    double w = 2 * PI * hz / sr, R = exp(-6.907755 / (t60 * sr));
    m->a1[i] = 2 * R * cos(w); m->a2[i] = R * R; m->g[i] = amp / 2; m->y1[i] = m->y2[i] = 0;
}
static double modes_tick(pf_modes *m, double x)
{
    double s = 0;
    for (int i = 0; i < m->n; i++) { double y = m->a1[i] * m->y1[i] - m->a2[i] * m->y2[i] + m->g[i] * x; s += y - m->y2[i]; m->y2[i] = m->y1[i]; m->y1[i] = y; }
    return s;
}
static double hp1(double *st, double *xprev, double x, double c) { *st = c * (*st + x - *xprev); *xprev = x; return *st; }   /* one-pole high-pass, c = exp(-2 pi fc / sr) */

/* ---------------- brushes ---------------- */
static const double MEMBRANE[16] = {1, 1.594, 2.136, 2.296, 2.653, 2.918, 3.156, 3.501, 3.600, 3.652, 4.060, 4.154, 4.230, 4.601, 4.832, 4.903};

void pf_brushes_init(pf_brushes *b, double sr)
{
    memset(b, 0, sizeof *b); b->sr = sr; b->rng = 0xb705u;
    b->snares = 1; b->sweep_gain = 1; b->kick_gain = 1; b->hh_gain = 1;
    pf_brushes_tune(b, 185);
    b->kick.n = 6;                                   /* a 20" bass drum, felt-damped */
    for (int i = 0; i < 6; i++) mode_set(&b->kick, i, 56 * MEMBRANE[i], 0.32 / pow(MEMBRANE[i], 1.2), (i ? 0.45 : 1) / sqrt(MEMBRANE[i]), sr);
}
void pf_brushes_tune(pf_brushes *b, double hz)
{
    b->tone = hz; b->head.n = 16;                    /* struck off centre: the (1,1)-family modes speak as much as the fundamental */
    for (int i = 0; i < 16; i++) mode_set(&b->head, i, hz * MEMBRANE[i], 0.3 / pow(MEMBRANE[i], 0.9), (i ? 0.8 : 1) * (0.6 + 0.4 * hash01(i + 7)) / sqrt(MEMBRANE[i]), b->sr);
}
void pf_brushes_tap(pf_brushes *b, double vel)
{
    if (vel < 0) vel = 0; if (vel > 1) vel = 1;
    b->tap.rate = 5000 * (0.5 + vel); b->tap.len = 0.013 - 0.007 * vel; b->tap.amp = vel; b->tap.t = 0; b->tap.grain = 0.6;
}
void pf_brushes_sweep(pf_brushes *b, double secs, double vel, double rev, int stroke)
{
    if (vel < 0) vel = 0; if (vel > 1) vel = 1;
    b->sweep.t = 0; b->sweep.len = secs; b->sweep.v = stroke ? 0.5 + 0.9 * vel : 0.25 + 0.45 * vel; b->sweep.press = 0.4 + 0.6 * vel;
    b->sweep.rev = rev > 0 ? rev : 0.8; b->sweep.kind = stroke;
}
void pf_brushes_kick(pf_brushes *b, double vel) { b->kick_env = vel; b->kick_beat = 0; }
void pf_brushes_chick(pf_brushes *b, double vel) { b->hh_env = vel; }

void pf_brushes_process(pf_brushes *b, float *out, int n)
{
    const double dt = 1 / b->sr, clp = 1 - exp(-2 * PI * 7000 / b->sr), csn = exp(-2 * PI * 1800 / b->sr), cck = exp(-2 * PI * 3000 / b->sr), chh = exp(-2 * PI * 6500 / b->sr);
    const double rel = exp(-dt / 0.025), att = exp(-dt / 0.0008), gdec = exp(-dt / 0.0006), hdec = exp(-dt / 0.035);
    static const double HH[6] = {205.3, 304.4, 369.6, 522.7, 540, 800};   /* six inharmonic squares (the classic cymbal-clap recipe), x4 below */
    for (int i = 0; i < n; i++) {
        double xh = 0, y = 0, imp = 0;
        if (b->tap.t < b->tap.len) {                 /* the tap: bristles landing */
            double env = sin(PI * b->tap.t / b->tap.len);
            if (urand(&b->rng) < b->tap.rate * dt * env * 2) { double a = b->tap.amp * env * (0.3 + 0.7 * urand(&b->rng)); xh += a; imp += a * b->tap.grain; }
            b->tap.t += dt;
        }
        if (b->sweep.t < b->sweep.len) {             /* the sweep: bristles sliding on the coated head */
            pf_slide *s = &b->sweep; double ph = s->t / s->len, fade = fmin(1, fmin(s->t, s->len - s->t) / 0.03);
            double v = s->kind ? s->v * pow(sin(PI * ph), 0.7) : s->v * (0.72 + 0.28 * cos(4 * PI * s->rev * s->t)) * fade;
            double lvl = b->sweep_gain * s->press * pow(v / 0.5, 0.8) * 0.5, nz = srand1(&b->rng);
            double fc = 1400 + 6500 * fmin(v / 1.2, 1), c = 1 - exp(-2 * PI * fc / b->sr);
            b->sw_lp += c * (nz - b->sw_lp); b->sw_bp1 += (1 - exp(-2 * PI * 450 / b->sr)) * (b->sw_lp - b->sw_bp1);
            b->sw_bp2 += c * (b->sw_lp - b->sw_bp2);   /* two poles: the coating's hiss falls off above the speed's corner */
            y += lvl * (b->sw_bp2 - b->sw_bp1) * 3.5;
            if (urand(&b->rng) < 2500 * v * dt) b->grain_env += lvl * (0.5 + urand(&b->rng));   /* a bristle snags and lets go */
            xh += 0.04 * lvl * nz;
            s->t += dt;
        }
        b->grain_env *= gdec; y += b->grain_env * srand1(&b->rng) * 0.7;
        double m = modes_tick(&b->head, xh);
        double a = fabs(m); b->snare_env = a > b->snare_env ? att * b->snare_env + (1 - att) * a : rel * b->snare_env;   /* the snares follow the head */
        b->snare_lp += clp * (b->snare_env * hp1(&b->snare_hp, &b->snare_x, srand1(&b->rng), csn) - b->snare_lp);   /* the wires' buzz: 2-8 kHz */
        b->snare_lp2 += clp * (b->snare_lp - b->snare_lp2); y += 0.6 * m + b->snares * 1.6 * b->snare_lp2;
        b->click = b->click * 0.82 + imp; b->click_lp += clp * (hp1(&b->click_hp, &b->click_x, b->click * srand1(&b->rng), cck) - b->click_lp); b->click_lp2 += clp * (b->click_lp - b->click_lp2); y += 0.35 * b->click_lp2;
        double kf = 0;
        if (b->kick_env > 0 && b->kick_beat < 0.008) { kf = b->kick_env * 0.5 * (1 - cos(2 * PI * b->kick_beat / 0.008)) * 0.25; b->kick_beat += dt; }
        y += b->kick_gain * 0.09 * modes_tick(&b->kick, kf);
        if (b->hh_env > 1e-4) {
            double sq = 0; for (int k = 0; k < 6; k++) { b->hh_ph[k] += 4 * HH[k] * dt; b->hh_ph[k] -= floor(b->hh_ph[k]); sq += b->hh_ph[k] < 0.5 ? 1 : -1; }
            y += b->hh_gain * 3.2 * b->hh_env * hp1(&b->hh_hp, &b->hh_x, sq + 1.5 * srand1(&b->rng), chh); b->hh_env *= hdec;
        }
        out[i] += (float)y;
    }
}

/* ---------------- washboard ---------------- */
void pf_washboard_init(pf_washboard *w, double sr)
{
    memset(w, 0, sizeof *w); w->sr = sr; w->rng = 0x3a5bu; w->ridge = 0.008; w->brightness = 1; w->damping = 1;
    w->plate.n = 20;                                 /* thin corrugated steel, held against the chest: modes 0.4-9 kHz, well damped */
    for (int i = 0; i < 20; i++) {
        double f = 420 * pow(9000 / 420.0, (i + 0.5 * hash01(i + 3)) / 20);
        mode_set(&w->plate, i, f, 0.22 * pow(1000 / f, 0.3), (0.4 + 0.6 * hash01(i + 41)) * pow(f / 1000, 0.15), sr);
    }
    w->frame.n = 3; mode_set(&w->frame, 0, 190, 0.07, 1, sr); mode_set(&w->frame, 1, 460, 0.05, 0.6, sr); mode_set(&w->frame, 2, 830, 0.04, 0.4, sr);
    for (int k = 0; k < 4; k++) w->flam[k] = -1;
}
void pf_washboard_tap(pf_washboard *w, double vel, int th)
{
    if (th < 1) th = 1; if (th > 4) th = 4;
    w->flam_amp = vel < 0 ? 0 : vel > 1 ? 1 : vel;
    for (int k = 0; k < 4; k++) w->flam[k] = k < th ? k * (0.0018 + 0.0017 * urand(&w->rng)) : -1;
}
void pf_washboard_scrape(pf_washboard *w, double secs, double vel, int up)
{
    if (vel < 0) vel = 0; if (vel > 1) vel = 1;
    w->sv = 0.3 + 0.8 * vel; w->st = 0; w->slen = secs; w->spress = 0.35 + 0.65 * vel; w->sdir = up;
    for (int k = 0; k < 3; k++) w->sph[k] = urand(&w->rng);
}
void pf_washboard_process(pf_washboard *w, float *out, int n)
{
    const double dt = 1 / w->sr, cck = exp(-2 * PI * 3200 / w->sr);
    for (int i = 0; i < n; i++) {
        double x = 0, xf = 0, imp = 0;
        if (w->st < w->slen) {                       /* a scrape: each thimble knocks every ridge it crosses */
            double env = pow(sin(PI * w->st / w->slen), 0.6), v = w->sv * env * (1 + 0.04 * srand1(&w->rng));
            for (int k = 0; k < 3; k++) {
                w->sph[k] += v / w->ridge * dt;
                if (w->sph[k] >= 1) { w->sph[k] -= 1 + 0.03 * srand1(&w->rng); double a = w->spress * (0.5 + 0.5 * env) * (0.7 + 0.3 * urand(&w->rng)) * (k ? 0.7 : 1); x += a; xf += 0.15 * a; imp += a * (w->sdir ? 1.25 : 1); }
            }
            w->st += dt;
        }
        for (int k = 0; k < 4; k++) if (w->flam[k] >= 0) {   /* a tap: the thimbles land a few ms apart */
            w->flam[k] -= dt;
            if (w->flam[k] < 0) { double a = w->flam_amp * (0.8 + 0.2 * urand(&w->rng)) * (k ? 0.75 : 1); x += 1.3 * a; xf += 0.8 * a; imp += 1.4 * a; w->flam[k] = -1; }
        }
        double y = 0.5 * w->brightness * modes_tick(&w->plate, x) + 0.6 * modes_tick(&w->frame, xf);
        w->click = w->click * 0.7 + imp; y += 0.35 * hp1(&w->click_hp, &w->click_x, w->click * (0.6 + 0.4 * srand1(&w->rng)), cck);
        out[i] += (float)y;
    }
}

/* ---------------- rock kick and snare ---------------- */
static void bq_band(double *c, double f1, double f2, double sr)   /* first-order Butterworth band-pass f1..f2 as one biquad: b0 b1 b2 a1 a2 */
{
    if (f2 > 0.45 * sr) f2 = 0.45 * sr;
    double w1 = tan(PI * f1 / sr), w2 = tan(PI * f2 / sr), B = w2 - w1, w0 = w1 * w2, a0 = 1 + B + w0;
    c[0] = B / a0; c[1] = 0; c[2] = -B / a0; c[3] = 2 * (w0 - 1) / a0; c[4] = (1 - B + w0) / a0;
}
static void bq_edge(double *c, double f, double sr, int high)     /* second-order Butterworth low- or high-pass */
{
    double K = tan(PI * f / sr), nrm = 1 / (1 + 1.41421356 * K + K * K);
    c[0] = (high ? 1 : K * K) * nrm; c[1] = (high ? -2 : 2) * c[0]; c[2] = c[0]; c[3] = 2 * (K * K - 1) * nrm; c[4] = (1 - 1.41421356 * K + K * K) * nrm;
}
static double bq(const double *c, double *s, double x) { double y = c[0] * x + s[0]; s[0] = c[1] * x - c[3] * y + s[1]; s[1] = c[2] * x - c[4] * y; return y; }
static double gauss(unsigned *r) { return (urand(r) + urand(r) + urand(r) + urand(r) - 2) * 1.7320508; }
static void rot_set(double *rot, double hz, double tau, double sr) { double R = exp(-1 / (tau * sr)), w = 2 * PI * hz / sr; rot[0] = R * cos(w); rot[1] = R * sin(w); }
static double rot_tick(double *z, const double *rot) { double re = z[0] * rot[0] - z[1] * rot[1]; z[1] = z[0] * rot[1] + z[1] * rot[0]; z[0] = re; return z[1]; }

/* fitted constants (build/drums-2026-11-12/fit-kick.json, fit-snare.json) */
#define RK_T1 0.0379
#define RK_F2 (119.52 / 52.98)
#define RK_A2 0.2829
#define RK_T2 0.0792
#define RK_AC 0.4741
#define RK_AN 0.5808
#define RK_AR 0.0598
#define RK_GLIDE 0.8378
#define RK_TG 0.0128
static const double RS_RATIO[5] = {147 / 174., 1, 209 / 174., 238 / 174., 336 / 174.}, RS_AMP[5] = {0.3715, 1, 0.9653, 0.4748, 0.1709}, RS_PH[5] = {0, 0.7, 2.1, 2.8, 3.5};
#define RS_TH 0.07441
#define RS_AW 1.577
#define RS_W2 0.6223
static const double RS_BAND[5] = {0.6365, 0.288, 0.3208, 0.17, 0.02};   /* wire colour: < 490 Hz, 800, 2000, 5000, > 8000 Hz */

void pf_rock_init(pf_rock *r, double sr)
{
    memset(r, 0, sizeof *r); r->sr = sr; r->rng = 0x70c4u;
    r->variation = r->kick_gain = r->snare_gain = r->wires = 1; r->kick_hz = 52.98; r->kick_t = RK_T1; r->snare_hz = 172.02; r->cym_gain = r->hat_gain = r->tom_gain = 1; r->kgdec = exp(-1 / (RK_TG * sr));
    bq_band(r->kc[0], 1647.3 / 1.8565, 1647.3 * 1.8565, sr); bq_band(r->kc[1], 202.5 / 1.6407, 202.5 * 1.6407, sr); bq_band(r->kc[2], 2500 / 2.3784, 2500 * 2.3784, sr);
    r->kdec[0] = exp(-1 / (0.0061 * sr)); r->kdec[1] = exp(-1 / (0.05999 * sr)); r->kdec[2] = exp(-1 / (0.29884 * sr)); r->kdec[3] = exp(-1 / (0.004 * sr));
    bq_edge(r->wc[0], 490, sr, 0); bq_edge(r->wc[4], 8000, sr, 1);
    for (int i = 1; i < 4; i++) { double f = i == 1 ? 800 : i == 2 ? 2000 : 5000; bq_band(r->wc[i], f / 1.5422, f * 1.5422, sr); }
    const double ta = 0.006376, tw = 0.03629, tw2 = 0.10979;
    r->wdec[0] = exp(-1 / (tw * sr)); r->wdec[1] = exp(-(1 / tw + 1 / ta) / sr); r->wdec[2] = exp(-1 / (tw2 * sr)); r->wdec[3] = exp(-(1 / tw2 + 1 / ta) / sr);
}
void pf_rock_kick(pf_rock *r, double vel)
{
    if (vel < 0) vel = 0; if (vel > 1) vel = 1;
    double v = r->variation, g = vel * r->kick_gain, hz = r->kick_hz * exp(0.01 * v * gauss(&r->rng));
    r->khz = hz; r->kgl = RK_GLIDE; rot_set(r->kr[1], hz * RK_F2, RK_T2, r->sr);
    r->kz[0][0] += g; r->kz[1][0] += g * RK_A2 * exp(0.2 * v * gauss(&r->rng));
    r->kenv[0] += g * sqrt(vel) * RK_AC * exp(0.15 * v * gauss(&r->rng)); r->kenv[1] += g * RK_AN * exp(0.15 * v * gauss(&r->rng));
    r->kenv[2] += g * RK_AR; r->kenv[3] += g * RK_AR;
}
void pf_rock_snare(pf_rock *r, double vel)
{
    if (vel < 0) vel = 0; if (vel > 1) vel = 1;
    double v = r->variation, g = vel * r->snare_gain, hz = r->snare_hz * exp(0.006 * v * gauss(&r->rng)); int n = (int)(0.001 * r->sr) + 1;
    for (int k = 0; k < 5; k++) {
        rot_set(r->srot[k], hz * RS_RATIO[k], RS_TH / RS_RATIO[k], r->sr);
        r->sz[k][0] += r->sp[k][0] * r->sp_n; r->sz[k][1] += r->sp[k][1] * r->sp_n;   /* a push still under way lands at once */
        double a = g * RS_AMP[k] * exp(0.25 * v * gauss(&r->rng)) / n; r->sp[k][0] = a * cos(RS_PH[k]); r->sp[k][1] = a * sin(RS_PH[k]);
    }
    r->sp_n = n;
    double w = g * pow(vel > 1e-4 ? vel : 1e-4, 0.3) * RS_AW * r->wires * exp(0.1 * v * gauss(&r->rng));
    for (int b = 0; b < 5; b++) {
        double a = w * RS_BAND[b] * (b == 3 ? sqrt(vel) : b == 4 ? vel : 1);   /* a softer hit: duller wires */
        r->wenv[b][0] += a * (1 - RS_W2); r->wenv[b][1] += a * (1 - RS_W2); r->wenv[b][2] += a * RS_W2; r->wenv[b][3] += a * RS_W2;
    }
}
static const double RC_F[6] = {630, 1250, 2500, 5000, 8000, 11000}, RC_G[6] = {0.25, 0.5, 1, 1.86, 1.46, 0.83}, RC_T[6] = {2.6, 2.4, 2.1, 1.8, 1.4, 1.0};   /* crash: band centres, levels (the record's), ring times */
static const double RH_F[8] = {3180, 4115, 5260, 6480, 7410, 8390, 9730, 11200};   /* hi-hat: metallic modes */
static const double RT_F[3] = {88, 122, 158};
void pf_rock_crash(pf_rock *r, double vel, int grab)
{
    if (vel < 0) vel = 0; if (vel > 1) vel = 1;
    double v = r->variation, g = vel * r->cym_gain;
    r->cchoke = 1; r->cgrab = grab; r->cgrab_t = 0.25;
    for (int k = 0; k < PF_ROCK_CYM; k++) {                 /* modes spread evenly in log frequency, 350 Hz .. 9.5 kHz, each a little off its place */
        double f = 350 * pow(27.0, (k + hash01(k * 31 + 5)) / PF_ROCK_CYM), lvl = 1, ph = 2 * PI * urand(&r->rng);
        for (int b = 0; b < 5; b++) if (f >= RC_F[b]) lvl = RC_G[b] + (RC_G[b + 1] - RC_G[b]) * fmin(1, log(f / RC_F[b]) / log(RC_F[b + 1] / RC_F[b]));
        if (f < RC_F[0]) lvl = RC_G[0];
        rot_set(r->crot[k], f, 2.6 * pow(1000 / f, 0.35), r->sr);
        double a = 0.09 * g * lvl * exp(0.35 * v * gauss(&r->rng)); r->cz[k][0] += a * cos(ph); r->cz[k][1] += a * sin(ph);
    }
    for (int b = 0; b < 6; b++) { double a = 0.22 * g * RC_G[b] * exp(0.1 * v * gauss(&r->rng)); r->cenv[b][0] += a * 2.2 * (0.5 + 0.5 * vel); r->cenv[b][1] += a; }   /* the stick: +7 dB for 50 ms */
}
void pf_rock_hat(pf_rock *r, double vel, int kind)
{
    if (vel < 0) vel = 0; if (vel > 1) vel = 1;
    double v = r->variation, g = vel * r->hat_gain * (kind == 2 ? 0.45 : 1), tau = kind == 1 ? 0.28 : kind == 2 ? 0.03 : 0.045 + 0.02 * vel;
    r->hopen = kind == 1; r->hdec = exp(-1 / (tau * r->sr));
    for (int k = 0; k < 8; k++) {
        if (kind != 1) { r->hz_[k][0] *= 0.2; r->hz_[k][1] *= 0.2; }                 /* the cymbals close on whatever was ringing */
        rot_set(r->hrot[k], RH_F[k], tau * 1.3, r->sr);
        double a = 0.06 * g * exp(0.3 * v * gauss(&r->rng)), ph = 2 * PI * urand(&r->rng); r->hz_[k][0] += a * cos(ph); r->hz_[k][1] += a * sin(ph);
    }
    if (kind != 1) { r->henv[0] *= 0.2; r->henv[1] *= 0.2; }
    r->henv[0] += 0.5 * g * exp(0.1 * v * gauss(&r->rng)); r->henv[1] += 0.25 * g * sqrt(vel);
}
void pf_rock_tom(pf_rock *r, double vel, int w)
{
    if (vel < 0) vel = 0; if (vel > 1) vel = 1; if (w < 0) w = 0; if (w > 2) w = 2;
    double v = r->variation, g = vel * r->tom_gain;
    r->thz[w] = RT_F[w] * exp(0.008 * v * gauss(&r->rng)); r->tgl[w] = 0.25 * sqrt(vel);
    rot_set(r->trot[w][1], r->thz[w] * 1.59, 0.07, r->sr);
    r->tz[w][0][0] += g; r->tz[w][1][0] += 0.45 * g * exp(0.25 * v * gauss(&r->rng)); r->tenv += 0.5 * g * sqrt(vel);
}
void pf_rock_process(pf_rock *r, float *out, int n)
{
    if (r->cc[0][0] == 0) {                                  /* cymbal and tom filters, once */
        for (int b = 0; b < 5; b++) bq_band(r->cc[b], RC_F[b] / 1.4142, RC_F[b] * 1.4142, r->sr);
        bq_edge(r->cc[5], 10000, r->sr, 1); bq_edge(r->hc[0], 7000, r->sr, 1); bq_band(r->hc[1], 3000, 6500, r->sr); bq_band(r->tc_, 1200, 4500, r->sr);
        for (int b = 0; b < 6; b++) { r->cdec[b][0] = exp(-1 / (0.05 * r->sr)); r->cdec[b][1] = exp(-1 / (RC_T[b] * r->sr)); }
    }
    const double grabdec = exp(-1 / (0.047 * r->sr)), tgdec = exp(-1 / (0.03 * r->sr)), tkdec = exp(-1 / (0.006 * r->sr));   /* a grab: 80 dB / s on top */
    for (int i = 0; i < n; i++) {
        rot_set(r->kr[0], r->khz * (1 + r->kgl), r->kick_t, r->sr); r->kgl *= r->kgdec;
        double y = rot_tick(r->kz[0], r->kr[0]) + rot_tick(r->kz[1], r->kr[1]);
        y += bq(r->kc[0], r->ks[0], gauss(&r->rng)) * r->kenv[0] + bq(r->kc[1], r->ks[1], gauss(&r->rng)) * r->kenv[1] + bq(r->kc[2], r->ks[2], gauss(&r->rng)) * (r->kenv[2] - r->kenv[3]);
        for (int k = 0; k < 4; k++) r->kenv[k] *= r->kdec[k];
        if (r->sp_n > 0) { for (int k = 0; k < 5; k++) { r->sz[k][0] += r->sp[k][0]; r->sz[k][1] += r->sp[k][1]; } r->sp_n--; }
        for (int k = 0; k < 5; k++) y += rot_tick(r->sz[k], r->srot[k]);
        for (int b = 0; b < 5; b++) {
            double *e = r->wenv[b]; y += bq(r->wc[b], r->ws[b], gauss(&r->rng)) * (e[0] - e[1] + e[2] - e[3]);
            e[0] *= r->wdec[0]; e[1] *= r->wdec[1]; e[2] *= r->wdec[2]; e[3] *= r->wdec[3];
        }
        /* crash */
        if (r->cgrab) { if (r->cgrab_t > 0) r->cgrab_t -= 1 / r->sr; else r->cchoke *= grabdec; }
        if (r->cchoke > 1e-5) {
            double cy = 0;
            for (int k = 0; k < PF_ROCK_CYM; k++) cy += rot_tick(r->cz[k], r->crot[k]);
            for (int b = 0; b < 6; b++) { cy += bq(r->cc[b], r->cs[b], gauss(&r->rng)) * (r->cenv[b][0] + r->cenv[b][1]); r->cenv[b][0] *= r->cdec[b][0]; r->cenv[b][1] *= r->cdec[b][1]; }
            y += cy * r->cchoke;
        }
        /* hi-hat */
        if (r->henv[0] > 1e-6 || r->hopen) {
            double hy = 0;
            for (int k = 0; k < 8; k++) hy += rot_tick(r->hz_[k], r->hrot[k]);
            hy += bq(r->hc[0], r->hs[0], gauss(&r->rng)) * r->henv[0] + bq(r->hc[1], r->hs[1], gauss(&r->rng)) * r->henv[1];
            r->henv[0] *= r->hdec; r->henv[1] *= r->hdec; y += hy;
        }
        /* toms */
        for (int w = 0; w < 3; w++) {
            if (r->thz[w] == 0) continue;
            rot_set(r->trot[w][0], r->thz[w] * (1 + r->tgl[w]), 0.16, r->sr); r->tgl[w] *= tgdec;
            y += rot_tick(r->tz[w][0], r->trot[w][0]) + rot_tick(r->tz[w][1], r->trot[w][1]);
        }
        y += bq(r->tc_, r->ts, gauss(&r->rng)) * r->tenv; r->tenv *= tkdec;
        out[i] += (float)y;
    }
}
