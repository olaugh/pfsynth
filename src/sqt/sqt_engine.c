/* sqt_engine.c - see sqt_engine.h.
 *
 * Bodies: uniform partitioned overlap-save convolution (256-sample blocks, the spectra shared between the
 * players with the same instrument), so an 8192-tap body costs a few hundred operations a sample. It delays
 * every player by the same 256 samples. The live room is pf_reverb (Freeverb). The offline render uses the same
 * players and a convolution hall: a synthesized impulse response (early reflections, then decorrelated noise
 * decaying faster in the treble than the bass), the dry path delayed to match the convolution's block. */
#include "sqt_engine.h"
#include "../host/pf_instrument.h"
#include "../core/pf_reverb.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MAXN 16384
#define MAXC 32768
#define MAXB 8192
#define MAXROWS 65536
#define BODY_B 256
#define HALL_B 2048
#define LIVE_IR 4096
/* s: each seat's arrival difference at a spaced pair of microphones (decorrelates the highs like a recording's). Different for each seat, so the
 * mid channel's comb notches (1 / 2 tau and its odd multiples) don't pile up in one band. */
#ifndef MIC_SCALE
#define MIC_SCALE .7          /* (the fit's knobs, for sweeps: cc -DMIC_SCALE=.8 -DHALL_WET=1.0) */
#ifndef ENS_PONT_C
#define ENS_PONT_C .035       /* the ensemble players' sul ponticello contact / force and vibrato rate (compile-time knobs for A/B clips) */
#endif
#ifndef ENS_PONT_F
#define ENS_PONT_F 1.0
#endif
#ifndef ENS_VIB_RATE
#define ENS_VIB_RATE 5.4
#endif
#ifndef LIVE_ROOM
#define LIVE_ROOM .76      /* the live room (pf_reverb): size, damping, wet factor */
#endif
#ifndef LIVE_DAMP
#define LIVE_DAMP .25
#endif
#ifndef LIVE_WET
#define LIVE_WET .5
#endif
#ifndef SIDE_EQ
#define SIDE_EQ ((const double[3][3]){{450, 1.0, 3.2}, {6200, .6, -2.25}, {15000, 1.5, 4}})   /* pass 2: the 6.2 kHz cut halved (-4.5 -> -2.25). {frequency Hz, Q, gain dB}: held-out side - recordings' side within +-1.7 dB from 200 Hz to 8 kHz (was -2.6..+5.1) */
#endif
#endif
#ifndef HALL_WET
#define HALL_WET 1.2
#endif
#ifndef HALL_T60S
#define HALL_T60S 1.0           /* the hall's decay times x this (sweeps) */
#endif
#ifndef HALL_HI
#define HALL_HI .9
#endif
#ifndef HALL_LEN
#define HALL_LEN 2.6            /* the hall's impulse response, seconds */
#endif
static const double MIC_ITD[SQT_PLAYERS] = {.00017 * MIC_SCALE, .00007 * MIC_SCALE, .0001 * MIC_SCALE, .00015 * MIC_SCALE};
#define LIM_L 128                 /* the live limiter's look-ahead: 2.9 ms */
#define LIM_CEIL .891f           /* -1 dBFS */
#define CHUNK 256
#define PI 3.141592653589793

static const pf_instrument *const INST[SQT_NINST] = {&pf_instrument_violin, &pf_instrument_viola, &pf_instrument_cello, &pf_instrument_doublebass};
static int param_find(const pf_instrument *in, const char *name)
{
    for (int i = 0; i < in->param_count(); i++) if (!strcmp(in->param_info(i)->name, name)) return i;
    return -1;
}

/* level: each instrument alone at mezzo forte through its body, so the violin sits at -30 dB RMS and the others match
 * it halfway between equal RMS and equal perceived loudness (an ear-weighted ERB loudness; the two disagree by up to
 * 8 dB on the dark-bodied viola): sqt_calibrate.c. Provisional until balanced by ear. */
static const double MAKEUP_DB[SQT_NINST] = {-24.9, -7.6, -7.8, 0.2};   /* the bass: now with a dynamic law (+register tilt) in pf_violin, 0.2 keeps its old mean level; section_trim_db() balances other scorings */
/* (before round 2: {-24.9, -7.6, -7.8, 1.8}, all 6 dB lower than earlier: the demo's fff chords, four players with
                                                                          * triple stops in the room, peaked at +0.4 dBFS live; now -2.6) */

/* ---- FFT (radix 2, interleaved complex) ---- */
static void fft(float *x, int n, const float *tw, int inv)
{
    for (int i = 1, j = 0; i < n; i++) {
        int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j |= b;
        if (i < j) { float t = x[2 * i]; x[2 * i] = x[2 * j]; x[2 * j] = t; t = x[2 * i + 1]; x[2 * i + 1] = x[2 * j + 1]; x[2 * j + 1] = t; }
    }
    for (int len = 2; len <= n; len <<= 1) {
        int h = len >> 1, step = n / len;
        for (int i = 0; i < n; i += len)
            for (int k = 0; k < h; k++) {
                float wr = tw[2 * k * step], wi = inv ? -tw[2 * k * step + 1] : tw[2 * k * step + 1];
                float *a = x + 2 * (i + k), *b = x + 2 * (i + k + h);
                float br = b[0] * wr - b[1] * wi, bi = b[0] * wi + b[1] * wr;
                b[0] = a[0] - br; b[1] = a[1] - bi; a[0] += br; a[1] += bi;
            }
    }
}
static float *twiddles(int n)
{
    float *t = malloc(sizeof(float) * n);
    for (int k = 0; k < n / 2; k++) { t[2 * k] = (float)cos(-2 * PI * k / n); t[2 * k + 1] = (float)sin(-2 * PI * k / n); }
    return t;
}

/* ---- partitioned convolution ---- */
typedef struct { int B, N, P; float *H, *tw; } convir;
typedef struct { const convir *ir; float *X, *in, *out, *w; int xi, fill; } conv;

static convir *convir_new(const float *h, int n, int B)
{
    convir *c = calloc(1, sizeof *c); c->B = B; c->N = 2 * B; c->P = (n + B - 1) / B; if (c->P < 1) c->P = 1;
    c->tw = twiddles(c->N); c->H = calloc((size_t)c->P * c->N * 2, sizeof(float));
    for (int p = 0; p < c->P; p++) {
        float *Hp = c->H + (size_t)p * c->N * 2;
        for (int k = 0; k < B && p * B + k < n; k++) Hp[2 * k] = h[p * B + k];
        fft(Hp, c->N, c->tw, 0);
    }
    return c;
}
static void convir_free(convir *c) { if (c) { free(c->H); free(c->tw); free(c); } }
static void conv_init(conv *c, const convir *ir)
{
    free(c->X); free(c->in); free(c->out); free(c->w); memset(c, 0, sizeof *c); if (!ir) return;
    c->ir = ir; c->X = calloc((size_t)ir->P * ir->N * 2, sizeof(float)); c->in = calloc((size_t)ir->N, sizeof(float));
    c->out = calloc((size_t)ir->B, sizeof(float)); c->w = calloc((size_t)ir->N * 2, sizeof(float));
}
static void conv_free(conv *c) { free(c->X); free(c->in); free(c->out); free(c->w); memset(c, 0, sizeof *c); }
static void conv_reset(conv *c)
{
    if (!c->ir) return;
    memset(c->X, 0, sizeof(float) * c->ir->P * c->ir->N * 2); memset(c->in, 0, sizeof(float) * c->ir->N);
    memset(c->out, 0, sizeof(float) * c->ir->B); c->xi = c->fill = 0;
}
static void conv_block(conv *c)
{
    const convir *ir = c->ir; int N = ir->N, B = ir->B, P = ir->P; float *X0 = c->X + (size_t)c->xi * N * 2, *w = c->w;
    for (int k = 0; k < N; k++) { X0[2 * k] = c->in[k]; X0[2 * k + 1] = 0; }
    fft(X0, N, ir->tw, 0);
    memset(w, 0, sizeof(float) * N * 2);
    for (int p = 0; p < P; p++) {
        const float *Xp = c->X + (size_t)((c->xi - p + P) % P) * N * 2, *Hp = ir->H + (size_t)p * N * 2;
        for (int k = 0; k < N; k++) { float a = Xp[2 * k], b = Xp[2 * k + 1], h = Hp[2 * k], g = Hp[2 * k + 1]; w[2 * k] += a * h - b * g; w[2 * k + 1] += a * g + b * h; }
    }
    fft(w, N, ir->tw, 1);
    for (int k = 0; k < B; k++) c->out[k] = w[2 * (B + k)] / N;
    memmove(c->in, c->in + B, sizeof(float) * B); c->xi = (c->xi + 1) % P; c->fill = 0;
}
static inline float conv_tick(conv *c, float x)   /* the input's convolution, B samples late */
{
    float y = c->out[c->fill]; c->in[c->ir->B + c->fill] = x;
    if (++c->fill == c->ir->B) conv_block(c);
    return y;
}

/* ---- engine ---- */
typedef struct {
    int inst; const pf_instrument *in; void *mem; int loaded;
    conv body; const convir *body_of;
    float scope[SQT_SCOPE]; int sp; float peak;
    double gl, gr; int on, body_on;
    float md[2][128]; int mp, mnl, mnr;   /* the pair of microphones: each side's arrival delay for this player's seat (a spaced pair, as recordings are made) */
    double dynk_applied;                  /* the song's dynamic range the instrument's ensemble parameters were set for */
    int idle; long quiet;                 /* resting: not computed (no note near, its sound long gone, or muted) */
    sqt_override ovr[SQT_MAXOVR]; int n_ovr;
} eplayer;

struct sqt_engine {
    double sr; eplayer pl[SQT_PLAYERS];
    convir *bodies[SQT_NINST], *body2;   /* body2: the second violin's, the same wood VIOLIN2_SIZE larger */
    float *body_raw[SQT_NINST]; int body_n[SQT_NINST];
    sqt_part part[2][SQT_PLAYERS]; sqt_timeline tl[2]; int cur;
    int playing, mode, pattern, overflow; long pos, end; float fade; int stopping;
    pf_reverb rev; double wet;
    float tmp[CHUNK];
    int hq; conv hall[2]; convir *hall_ir[2]; float *dly; int dpos;
    eplayer aud; pf_note aud_note[8]; pf_control aud_ctl[3]; pf_score aud_score; int aud_on, aud_player;   /* the audition voice */
    double sq[3][5], sz[3][2];                      /* the side channel's two peaking filters (SIDE_EQ): coefficients, state */
    float lim_x[LIM_L + 1][2], lim_req[LIM_L + 1]; double lim_h[LIM_L]; double lim_sum, lim_rel, lim_r; int lim_p, lim_q;   /* the live limiter */
    sqt_limiter_stats ls;                           /* what it has done (sqt_engine_limiter) */
};

static void part_alloc(sqt_part *p)
{
    p->notes = calloc(MAXN, sizeof(pf_note)); p->max_notes = MAXN; p->ctl = calloc(MAXC, sizeof(pf_control)); p->max_ctl = MAXC;
    p->bends = calloc(MAXB, sizeof(pf_bend_point)); p->max_bends = MAXB;
}

sqt_engine *sqt_engine_new(double sr)
{
    sqt_engine *e = calloc(1, sizeof *e); e->sr = sr; e->pattern = 0;
    for (int b = 0; b < 2; b++) {
        for (int p = 0; p < SQT_PLAYERS; p++) part_alloc(&e->part[b][p]);
        sqt_timeline *tl = &e->tl[b]; tl->max = MAXROWS; tl->t = calloc(MAXROWS + 1, sizeof(double));
        tl->ord = calloc(MAXROWS + 1, 1); tl->row = calloc(MAXROWS + 1, 1);
    }
    for (int p = 0; p < SQT_PLAYERS; p++) e->pl[p].inst = -1;
    pf_reverb_init(&e->rev, sr); e->wet = .25;
    for (int k = 0; k <= LIM_L; k++) e->lim_req[k] = 1;
    for (int k = 0; k < LIM_L; k++) e->lim_h[k] = 1;
    e->ls.min_gain = 1;
    for (int k = 0; k < 3; k++) {                    /* RBJ peaking filters on the side channel: recordings carry more difference signal in the low mids and less at 3-8 kHz than the model's mics and rooms give (held-out set: side -2.6..-0.7 dB at 315-800 Hz, +2.3..+5.1 dB at 3-8 kHz against the recordings) */
        if (SIDE_EQ[k][0] > .47 * sr) { e->sq[k][0] = 1; continue; }        /* not at a low sample rate */
        double f = SIDE_EQ[k][0], q = SIDE_EQ[k][1], g = SIDE_EQ[k][2], A = pow(10, g / 40), w = 2 * PI * f / sr, al = sin(w) / (2 * q), a0 = 1 + al / A;
        e->sq[k][0] = (1 + al * A) / a0; e->sq[k][1] = -2 * cos(w) / a0; e->sq[k][2] = (1 - al * A) / a0; e->sq[k][3] = -2 * cos(w) / a0; e->sq[k][4] = (1 - al / A) / a0;
    }
    e->lim_sum = LIM_L; e->lim_r = 1; e->lim_rel = 1 - exp(-1 / (.15 * sr));
    return e;
}

void sqt_engine_free(sqt_engine *e)
{
    if (!e) return;
    free(e->aud.mem); conv_free(&e->aud.body);
    for (int p = 0; p < SQT_PLAYERS; p++) { free(e->pl[p].mem); conv_free(&e->pl[p].body); }
    for (int b = 0; b < 2; b++) {
        for (int p = 0; p < SQT_PLAYERS; p++) { free(e->part[b][p].notes); free(e->part[b][p].ctl); free(e->part[b][p].bends); }
        free(e->tl[b].t); free(e->tl[b].ord); free(e->tl[b].row);
    }
    convir_free(e->body2); for (int i = 0; i < SQT_NINST; i++) { convir_free(e->bodies[i]); free(e->body_raw[i]); }
    for (int c = 0; c < 2; c++) { conv_free(&e->hall[c]); convir_free(e->hall_ir[c]); }
    free(e->dly); free(e);
}

#define VIOLIN2_SIZE 1.04
static convir *body_ir(const sqt_engine *e, const float *h, int n)   /* live: the first 4096 taps (over 99.9% of each body's energy), faded */
{
    if (e->hq || n <= LIVE_IR) return convir_new(h, n, BODY_B);
    float *hl = malloc(sizeof(float) * LIVE_IR); for (int i = 0; i < LIVE_IR; i++) hl[i] = h[i] * (i < LIVE_IR - 512 ? 1.0f : (float)(LIVE_IR - i) / 512);
    convir *c = convir_new(hl, LIVE_IR, BODY_B); free(hl); return c;
}
static const convir *seat_body(const sqt_engine *e, const sqt_song *s, int p, int inst)   /* every other violin plays the larger one */
{
    int before = 0; if (inst != SQT_I_VIOLIN || !e->body2) return e->bodies[inst];
    for (int q = 0; q < p; q++) before += s->player[q].instrument == SQT_I_VIOLIN;
    return before & 1 ? e->body2 : e->bodies[inst];
}

int sqt_engine_body(sqt_engine *e, int inst, const float *ir, int n)
{
    if (inst < 0 || inst >= SQT_NINST) return 1;
    for (int p = 0; p < SQT_PLAYERS; p++) if (e->pl[p].body_of && (e->pl[p].body_of == e->bodies[inst] || (inst == SQT_I_VIOLIN && e->pl[p].body_of == e->body2))) { conv_free(&e->pl[p].body); e->pl[p].body_of = 0; }
    if (e->aud.body_of) { conv_free(&e->aud.body); e->aud.body_of = 0; }
    if (inst == SQT_I_VIOLIN) { convir_free(e->body2); e->body2 = 0; }
    convir_free(e->bodies[inst]); e->bodies[inst] = 0; free(e->body_raw[inst]); e->body_raw[inst] = 0; e->body_n[inst] = 0;
    if (!ir || n <= 0) return 0;
    double en = 0; for (int i = 0; i < n; i++) en += (double)ir[i] * ir[i];
    float g = en > 0 ? (float)(sqrt(e->sr < 44100 ? 44100 / e->sr : 1) / sqrt(en)) : 1, *h = malloc(sizeof(float) * n);
    for (int i = 0; i < n; i++) h[i] = ir[i] * g;
    e->bodies[inst] = body_ir(e, h, n);
    if (inst == SQT_I_VIOLIN) {
        float *z = malloc(sizeof(float) * n); double ez = 0, eh = 0;
        for (int i = 0; i < n; i++) { double x = i / VIOLIN2_SIZE; int j = (int)x; z[i] = (float)(h[j] + (x - j) * ((j + 1 < n ? h[j + 1] : 0) - h[j])); ez += (double)z[i] * z[i]; eh += (double)h[i] * h[i]; }
        for (int i = 0; ez > 0 && i < n; i++) z[i] *= (float)sqrt(eh / ez);
        e->body2 = body_ir(e, z, n); free(z);
    }
    e->body_raw[inst] = h; e->body_n[inst] = n;
    return 0;
}

static int ovr_same(const eplayer *pl, const sqt_player *sp)
{
    if (pl->n_ovr != sp->n_ovr) return 0;
    for (int i = 0; i < sp->n_ovr; i++) if (strcmp(pl->ovr[i].name, sp->ovr[i].name) || pl->ovr[i].value != sp->ovr[i].value) return 0;
    return 1;
}

/* A quartet player (research/quartets/SYNTH_FIT.md): the instruments' ensemble parameters, which are off in the instruments themselves.
 *  Dynamic law: the player holds the loudness the dynamic asks for (pf_violin: level ~ velocity ^ exponent; the bow's own response is
 *    ~6 dB from pp to ff, recorded quartets run 16-24 dB). A song with a dynamic range (dynk, the compiler's expression law) has
 *    already widened the dynamics in the expression, so the player follows it 1:1 (exponent 1); without, exponent 2.
 *  Intonation scatter / drift: each note a few cents off equal temperament, the tuning wandering (recorded players: sd 10-16 cents, drift 4-7).
 *  A fixed seed per seat, so the players differ and a render repeats. */
#ifndef DYN_BRIGHT
#define DYN_BRIGHT 3            /* dB per doubling of the dynamic at the highs */
#endif
#ifndef PURE_BLEND
#define PURE_BLEND .3          /* a quartet's simultaneous thirds sit a third of the way from equal temperament to just (K.421 stems: M3 -4.5/-5.4 cents, just -13.7) */
#endif
#ifndef ENSEMBLE_TRIM
#define ENSEMBLE_TRIM 3          /* dB: the dynamic law makes ff passages up to ~10 dB hotter than the bare instruments (live peaks p90 +0.4 dBFS before the limiter); the offline render is normalized, so only live playback is affected */
#endif
#ifndef ENS_VN_CFOLLOW
#define ENS_VN_CFOLLOW 1.0       /* the ensemble violin's Contact follow (0 = the fiddle's fixed fraction) */
#endif
#ifndef INTON_SD
#define INTON_SD 7               /* each seat's note-to-note intonation scatter, cents (sd) */
#endif
#ifndef INTON_DRIFT
#define INTON_DRIFT 4            /* its slow drift, cents */
#endif
#ifndef NOISE_ADD
#define NOISE_ADD 0              /* (for sweeps: cc -DNOISE_ADD=-6) */
#endif
static void ensemble_player(eplayer *pl, double dynk, int seat, int intonation)
{
    static const struct { const char *name; } NAMES[] = {{"Dynamic law"}, {"Dynamic exponent"}, {"Intonation scatter"}, {"Intonation drift"}, {"Player seed"}, {"Bow noise"}, {"Dynamic brightness"}, {"Attack law"}, {"Vibrato variety"}, {"Pure double stops"}, {"Mute floor"}, {"Ponticello contact"}, {"Ponticello force"}, {"Vibrato rate"}};
    static const double NOISE_DB[SQT_NINST] = {-24, -30, -17, -60};   /* pass 2: the cello -17 (its wide-bow model off: the bare cello 6.5 dB cleaner between harmonics) */   /* viola, cello re-levelled 2026-10-04: the fitted viola alone is as noisy
                                                                       * between its harmonics as Iowa's (-43 dB); -30 keeps it there, the cello -23 (research/strings/VIOLA_CELLO_FIT.md) */   /* the hiss of the hair: Iowa's anechoic viola notes are 12-24 dB noisier between the harmonics than the bare model (harmonic /
                                                                       * inter-harmonic energy 4.5 / 11.7 / 19 dB at C3-B3 / C4-B4 / C5-B5, the model 16 / 35 / 39); matched part-way (a heard hiss is
                                                                       * louder than that ratio looks): -14 dB. The cello is nearer (19 / 17 vs 8 / 9): -22. The bass: none fitted. */
    double val[14] = {1, dynk > 0 ? 1 : 2, intonation ? INTON_SD : 0, intonation ? INTON_DRIFT : 0, seat, NOISE_DB[pl->inst >= 0 && pl->inst < SQT_NINST ? pl->inst : 0] + (NOISE_DB[pl->inst >= 0 && pl->inst < SQT_NINST ? pl->inst : 0] > -59 ? NOISE_ADD : 0), DYN_BRIGHT, .35, .8, PURE_BLEND, -9, ENS_PONT_C, ENS_PONT_F, ENS_VIB_RATE};   /* the last three: vibrato 5.4 Hz (K.421 stems: 5.4 Hz, the model's 5.8 measured 5.7-5.9), sul ponticello at 0.035 of the string and force 1.0: the 3-12 kHz band +5 dB over ordinary bowing as in Op. 131 and Janacek 1 (the old 0.026 / 0.7 gave +10-11) */
    for (int i = 0; i < 14; i++) { int k = param_find(pl->in, NAMES[i].name); if (k >= 0) pl->in->set(pl->mem, k, val[i]); }
    /* Retain the viola body/profile;
     * selected bow/string qualities halfway toward the violin. Song overrides win. */
    if (pl->inst == SQT_I_VIOLA) {
        static const char *names[] = {"Brightness", "Friction speed", "Bow width", "Force brightness", "Torsion"};
        static const double values[] = {.89245, .06825, 1.1367, 2, 3.69935};
        for (int i = 0; i < 5; i++) { int k = param_find(pl->in, names[i]); if (k >= 0) pl->in->set(pl->mem, k, values[i]); }
    }
    /* Bass preferences, 2026-10-04 Pacific: gentler starts and string loss
     * were chosen by listening. Keep these ensemble-only. */
    if (pl->inst == SQT_I_BASS) {
        static const char *names[] = {"Bite", "Starting force", "Attack", "Loss law"};
        static const double values[] = {.35, .35, 55, .15};
        for (int i = 0; i < 4; i++) { int k = param_find(pl->in, names[i]); if (k >= 0) pl->in->set(pl->mem, k, values[i]); }
    }
    /* Hiss that thins as the note gets louder (Bow noise -24 here, and its law; TU Berlin's violin is 10-28 dB
     * cleaner at ff than at pp), a wider dynamic brightness, with the softer body violin-cc-quartet3. */
    if (pl->inst == SQT_I_VIOLIN) {
        static const char *names[] = {"Bow noise law", "Dynamic brightness"}; static const double values[] = {8, 6};
        for (int i = 0; i < 2; i++) { int k = param_find(pl->in, names[i]); if (k >= 0) pl->in->set(pl->mem, k, values[i]); }
    }
    if (pl->inst == SQT_I_VIOLIN) { int k = param_find(pl->in, "Contact follow"); if (k >= 0) pl->in->set(pl->mem, k, ENS_VN_CFOLLOW); }   /* pass 2: the quartet violin's bow stays nearer
                                                                       * the bridge up the string (TU Berlin violin, sphere power: harmonics 1-10 above C6 14.3 -> 12.0 dB rms, centroid -0.44 -> -0.36 oct; the fiddle keeps 0) */
}

/* A section of one instrument must not play at another level than a quartet: the instruments' levels (above, fitted so a standard quartet's long-term
 * spectrum matches recordings) differ a lot per player (a cello's mf is 12 dB under a violin's and 20 under a viola's), so the whole song is trimmed
 * by what its four instruments add up to against a standard quartet's (two violins, viola, cello): four cellos +15 dB, four violas -5. The levels are the
 * K-weighted mf levels of each instrument (mean over its range, dry; build/synth-night/an/tilt.py): -37.3, -30.1, -49.6, -33.4 dB. */
static double section_trim_db(const sqt_song *s)
{
    static const double L[SQT_NINST] = {-37.3, -38.9, -46.7, -33.4};   /* pass 2 (2026-10-04, refit viola / cello; solved for both): the four-viola Debussy
                                                                       * played 4.6 dB under its quartet original, the four-cello Emperor 4 dB over; now each at its original's loudness */
    double ps = 0, pr = 0, ref[SQT_PLAYERS] = {L[SQT_I_VIOLIN], L[SQT_I_VIOLIN], L[SQT_I_VIOLA], L[SQT_I_CELLO]};
    for (int p = 0; p < SQT_PLAYERS; p++) { int i = s->player[p].instrument; ps += pow(10, L[i >= 0 && i < SQT_NINST ? i : 0] / 10); pr += pow(10, ref[p] / 10); }
    double d = 10 * log10(pr / ps); return d < -6 ? -6 : d > 18 ? 18 : d;
}

static void setup_players(sqt_engine *e, const sqt_song *s, int *reinit)   /* instruments, parameters, levels */
{
    const double trim = section_trim_db(s);
    int solo = 0; for (int p = 0; p < SQT_PLAYERS; p++) solo |= s->player[p].solo;
    for (int p = 0; p < SQT_PLAYERS; p++) {
        eplayer *pl = &e->pl[p]; const sqt_player *sp = &s->player[p]; reinit[p] = 0;
        int inst = sp->instrument >= 0 && sp->instrument < SQT_NINST ? sp->instrument : 0;
        if (pl->inst != inst || !pl->mem) {
            pl->in = INST[inst]; free(pl->mem); pl->mem = calloc(1, pl->in->size() + 16);
            pl->in->init(pl->mem, e->sr); pl->inst = inst; pl->loaded = 0; pl->n_ovr = -1; reinit[p] = 1;
        }
        if (!ovr_same(pl, sp) || pl->dynk_applied != s->dynk) {   /* parameters: the instrument's defaults, the quartet player's, then the song's */
            int n = pl->in->param_count();
            for (int i = 0; i < n; i++) pl->in->set(pl->mem, i, pl->in->param_info(i)->def);
            ensemble_player(pl, s->dynk, p + 1, 1);
            for (int i = 0; i < sp->n_ovr; i++) { int k = param_find(pl->in, sp->ovr[i].name); if (k >= 0) pl->in->set(pl->mem, k, sp->ovr[i].value); }
            memcpy(pl->ovr, sp->ovr, sizeof pl->ovr); pl->n_ovr = sp->n_ovr; pl->dynk_applied = s->dynk;
        }
        const convir *want = sp->body ? seat_body(e, s, p, inst) : 0;
        if (pl->body_of != want) { conv_init(&pl->body, want); pl->body_of = want; }
        pl->body_on = want != 0;
        double pan = sp->pan < -1 ? -1 : sp->pan > 1 ? 1 : sp->pan, th = (pan + 1) * PI / 4, g = pow(10, (sp->volume_db + MAKEUP_DB[inst] + trim - 26 * s->dynk - ENSEMBLE_TRIM) / 20);   /* a song with a dynamic range (dynk dB a velocity unit) plays its loud passages up to 4-5 dB hotter: the whole song drops 26 x dynk dB (about the headroom from mf to ff), so they stay where they were */
        pl->gl = g * cos(th) * sqrt(2.0); pl->gr = g * sin(th) * sqrt(2.0);
        { double itd = MIC_ITD[p] * e->sr; pl->mnl = pan > 0 ? (int)lrint(itd) : 0; pl->mnr = pan < 0 ? (int)lrint(itd) : 0; }   /* the far side hears it later */
        pl->on = !sp->mute && (!solo || sp->solo);
    }
    e->wet = s->reverb < 0 ? 0 : s->reverb > 1 ? 1 : s->reverb;
    pf_reverb_set(&e->rev, LIVE_ROOM, LIVE_DAMP, e->wet * LIVE_WET);
}

void sqt_engine_song(sqt_engine *e, const sqt_song *s)
{
    int reinit[SQT_PLAYERS]; setup_players(e, s, reinit);
    if (!e->playing) return;
    int b = 1 - e->cur;
    e->overflow = sqt_compile(s, e->mode, e->pattern, e->part[b], &e->tl[b]);
    double t = (double)e->pos / e->sr;
    for (int p = 0; p < SQT_PLAYERS; p++) {
        eplayer *pl = &e->pl[p];
        if (reinit[p] || !pl->loaded) { pl->in->load(pl->mem, &e->part[b][p].score); pl->in->seek(pl->mem, t); pl->loaded = 1; }
        else pf_violin_swap(pl->mem, &e->part[b][p].score);
    }
    e->cur = b; e->end = (long)(e->tl[b].duration * e->sr);
}

void sqt_engine_play(sqt_engine *e, const sqt_song *s, int mode, int pattern, int ord, int row)
{
    int reinit[SQT_PLAYERS]; setup_players(e, s, reinit);
    int b = 1 - e->cur; e->mode = mode; e->pattern = pattern;
    e->overflow = sqt_compile(s, mode, pattern, e->part[b], &e->tl[b]);
    double t0 = sqt_timeline_time(&e->tl[b], mode == SQT_PLAY_PATTERN ? 0 : ord, row); if (t0 < 0) t0 = 0;
    for (int p = 0; p < SQT_PLAYERS; p++) {
        eplayer *pl = &e->pl[p]; pl->in->load(pl->mem, &e->part[b][p].score); pl->in->seek(pl->mem, t0); pl->loaded = 1;
        conv_reset(&pl->body); pl->peak = 0; pl->idle = 0; pl->quiet = 0;
    }
    e->cur = b; e->pos = (long)(t0 * e->sr); e->end = (long)(e->tl[b].duration * e->sr);
    pf_reverb_reset(&e->rev); memset(e->sz, 0, sizeof e->sz); e->playing = 1; e->stopping = 0; e->fade = 1;
}

void sqt_engine_stop(sqt_engine *e) { if (e->playing) e->stopping = 1; }

/* a resting player: a note of its score starting in [t, t + ahead], or sounding at t (ringing up to 1 s past its end) */
static int note_near(const pf_score *sc, double t, double ahead)
{
    int lo = 0, hi = sc->n_notes;                         /* the first note starting after t + ahead */
    while (lo < hi) { int m = (lo + hi) / 2; if (sc->notes[m].start <= t + ahead) lo = m + 1; else hi = m; }
    for (int i = lo - 1; i >= 0; i--) { if (sc->notes[i].end + 1.0 >= t) return 1; if (t - sc->notes[i].start > 60) break; }
    return 0;
}

static void silence(sqt_engine *e)
{
    e->playing = 0; e->stopping = 0; pf_reverb_reset(&e->rev);
    for (int p = 0; p < SQT_PLAYERS; p++) conv_reset(&e->pl[p].body);
}

/* the live output's peak limiter: the stereo frame delayed LIM_L samples, its gain the moving average (over LIM_L) of the
 * least gain any frame in the coming LIM_L needs to stay under the ceiling (each average includes the delayed frame's own
 * need, so the output never passes the ceiling), released over ~150 ms. Both channels share one gain. */
#ifndef SAT_T
#define SAT_T .5f           /* the soft clipper's knee (linear, -6 dBFS) */
#endif
static void soft_sat(float *o, int len)   /* plucked chords peak 24-26 dB over their RMS (a bowed note ~12): ff pizzicato chords reached +9..+11 dBFS before the limiter (12 dB cuts that duck the whole quartet for 150 ms). Above the knee the peaks are rounded off by a tanh that tops out at full scale; the transient is a few ms, what remains is the pluck's click, not its pitch. */
{
    for (int i = 0; i < 2 * len; i++) {
        float a = fabsf(o[i]); if (a <= SAT_T) continue;
        float y = SAT_T + (1 - SAT_T) * tanhf((a - SAT_T) / (1 - SAT_T)); o[i] = o[i] < 0 ? -y : y;
    }
}
static void side_eq(sqt_engine *e, float *o, int len)   /* mid/side: the side channel through two peaking filters */
{
    for (int i = 0; i < len; i++) {
        double m = .5 * ((double)o[2 * i] + o[2 * i + 1]), sd = .5 * ((double)o[2 * i] - o[2 * i + 1]);
        for (int k = 0; k < 3; k++) { double y = e->sq[k][0] * sd + e->sz[k][0]; e->sz[k][0] = e->sq[k][1] * sd - e->sq[k][3] * y + e->sz[k][1]; e->sz[k][1] = e->sq[k][2] * sd - e->sq[k][4] * y; sd = y; }
        o[2 * i] = (float)(m + sd); o[2 * i + 1] = (float)(m - sd);
    }
}
static void limit(sqt_engine *e, float *o, int len)
{
    for (int i = 0; i < len; i++) {
        float l = o[2 * i], r = o[2 * i + 1];
        if (!isfinite(l) || !isfinite(r)) { e->ls.nonfinite++; l = r = 0; }   /* never a NaN to the speakers */
        float a = fabsf(l) > fabsf(r) ? fabsf(l) : fabsf(r); if (a > e->ls.peak_in) e->ls.peak_in = a;
        int p = e->lim_p; e->lim_x[p][0] = l; e->lim_x[p][1] = r; e->lim_req[p] = a > LIM_CEIL ? LIM_CEIL / a : 1;
        float h = 1; for (int k = 0; k <= LIM_L; k++) if (e->lim_req[k] < h) h = e->lim_req[k];   /* the coming need, this frame included */
        e->lim_r += e->lim_rel * (1 - e->lim_r); if (h < e->lim_r) e->lim_r = h;                       /* instant down, slow up */
        e->lim_sum += e->lim_r - e->lim_h[e->lim_q]; e->lim_h[e->lim_q] = (float)e->lim_r; e->lim_q = (e->lim_q + 1) % LIM_L;
        int d = (p + 1) % (LIM_L + 1); float g = (float)(e->lim_sum / LIM_L); if (g > 1) g = 1;   /* the oldest frame: LIM_L ago */
        o[2 * i] = e->lim_x[d][0] * g; o[2 * i + 1] = e->lim_x[d][1] * g;
        e->lim_p = d;
        e->ls.frames++; if (g < e->ls.min_gain) e->ls.min_gain = g; if (g < .9989f) e->ls.limited++;   /* gain below -0.01 dB */
        float oa = fabsf(o[2 * i]) > fabsf(o[2 * i + 1]) ? fabsf(o[2 * i]) : fabsf(o[2 * i + 1]); if (oa > e->ls.peak_out) e->ls.peak_out = oa;
    }
}

void sqt_engine_render(sqt_engine *e, float *out, int frames)
{
    int done = 0;
    while (done < frames) {
        int len = frames - done; if (len > CHUNK) len = CHUNK; float *o = out + 2 * done;
        memset(o, 0, sizeof(float) * 2 * len);
        if (e->aud_on) {                                 /* the note being typed */
            eplayer *pl = &e->aud; pl->in->render(pl->mem, e->tmp, 0, len); const eplayer *of = &e->pl[e->aud_player];
            for (int i = 0; i < len; i++) { float y = pl->body_on ? conv_tick(&pl->body, e->tmp[i]) : e->tmp[i]; o[2 * i] += (float)(y * of->gl); o[2 * i + 1] += (float)(y * of->gr); }
            if (pl->in->time(pl->mem) > e->aud_score.duration) e->aud_on = 0;
        }
        if (!e->playing) { limit(e, o, len); done += len; continue; }
        for (int p = 0; p < SQT_PLAYERS; p++) {
            eplayer *pl = &e->pl[p]; double t = (double)e->pos / e->sr; const pf_score *sc = &e->part[e->cur][p].score;
            if (pl->idle) {                              /* resting: wake just before its next note (strings start from rest) */
                if (!pl->on || !note_near(sc, t, .1)) { for (int k = 0; k < len; k++) { pl->scope[pl->sp] = 0; pl->sp = (pl->sp + 1) % SQT_SCOPE; } continue; }
                pl->in->seek(pl->mem, t); conv_reset(&pl->body); pl->idle = 0; pl->quiet = 0;
            }
            pl->in->render(pl->mem, e->tmp, 0, len);
            float mx = 0; int bad = 0; for (int i = 0; i < len; i++) { float a = fabsf(e->tmp[i]); if (!(a < 1e6f)) bad = 1; else if (a > mx) mx = a; }
            if (bad) { memset(e->tmp, 0, sizeof(float) * len); conv_reset(&pl->body); pl->on = 0; pl->inst = -1; mx = 0; }   /* a voice that blew up falls silent; the next play builds it anew */
            pl->quiet = mx < 1e-6f ? pl->quiet + len : 0;  /* -120 dB re full scale before the makeup (the strings' output is hot) */
            if (!e->hq && (!pl->on || (pl->quiet > e->sr / 2 && !note_near(sc, t, .1)))) { pl->idle = 1; conv_reset(&pl->body); }
            for (int i = 0; i < len; i++) {
                float y = pl->body_on ? conv_tick(&pl->body, e->tmp[i]) : e->tmp[i];
                if (!pl->on) y = 0;
                pl->scope[pl->sp] = y; pl->sp = (pl->sp + 1) % SQT_SCOPE;
                float a = fabsf(y) * (float)(pl->gl > pl->gr ? pl->gl : pl->gr); if (a > pl->peak) pl->peak = a;   /* the meter: as it reaches the mix */
                pl->md[0][pl->mp] = (float)(y * pl->gl); pl->md[1][pl->mp] = (float)(y * pl->gr);
                o[2 * i] += pl->md[0][(pl->mp - pl->mnl) & 127]; o[2 * i + 1] += pl->md[1][(pl->mp - pl->mnr) & 127]; pl->mp = (pl->mp + 1) & 127;
            }
        }
        for (int i = 0; i < len; i++) {
            float l = o[2 * i], r = o[2 * i + 1];
            if (e->hq) {                                     /* the hall: the dry path delayed by the convolution's block */
                float wl = conv_tick(&e->hall[0], l + .3f * r), wr = conv_tick(&e->hall[1], r + .3f * l);
                float dl = e->dly[2 * e->dpos], dr = e->dly[2 * e->dpos + 1]; e->dly[2 * e->dpos] = l; e->dly[2 * e->dpos + 1] = r; e->dpos = (e->dpos + 1) % HALL_B;
                l = dl + (float)e->wet * wl; r = dr + (float)e->wet * wr;
            } else { double ol, orr; pf_reverb_tick(&e->rev, l, r, &ol, &orr); l = (float)ol; r = (float)orr; }
            if (e->stopping) { e->fade -= 1.0f / (.03f * (float)e->sr); if (e->fade < 0) e->fade = 0; l *= e->fade; r *= e->fade; }
            o[2 * i] = l; o[2 * i + 1] = r;
        }
        side_eq(e, o, len); soft_sat(o, len);
        if (!e->hq) limit(e, o, len);                    /* live: never past -1 dBFS (the offline render normalizes instead) */
        done += len; e->pos += len;
        if (e->stopping && e->fade <= 0) silence(e);
        else if (e->pos >= e->end && !e->hq) {
            if (e->mode == SQT_PLAY_PATTERN) { for (int p = 0; p < SQT_PLAYERS; p++) e->pl[p].in->seek(e->pl[p].mem, 0); e->pos = 0; }
            else silence(e);
        }
    }
}

void sqt_engine_status(sqt_engine *e, sqt_status *st)
{
    memset(st, 0, sizeof *st);
    st->playing = e->playing; st->mode = e->mode; st->pattern = e->pattern; st->t = (double)e->pos / e->sr; st->overflow = e->overflow;
    st->ord = st->row = -1;
    if (e->playing) {
        const sqt_timeline *tl = &e->tl[e->cur]; double lat = (double)(BODY_B + LIM_L) / e->sr;   /* what is heard: the bodies' block and the limiter's look-ahead */
        int i = sqt_timeline_find(tl, st->t - lat); if (i >= 0) { st->ord = tl->ord[i]; st->row = tl->row[i]; }
    }
    for (int p = 0; p < SQT_PLAYERS; p++) {
        eplayer *pl = &e->pl[p]; st->peak[p] = pl->peak; pl->peak = 0;
        for (int k = 0; k < SQT_SCOPE; k++) st->scope[p][k] = pl->scope[(pl->sp + k) % SQT_SCOPE];
        if (e->playing && pl->mem) {
            pf_sounding s[4]; int n = pl->in->sounding(pl->mem, s, 4);
            for (int k = 0; k < n; k++) { st->snd[p][k].pitch = s[k].pitch; st->snd[p][k].level = s[k].level; st->snd[p][k].string = s[k].string;
                st->snd[p][k].pitch_offset = s[k].pitch_offset;
                const pf_score *score = &e->part[e->cur][p].score;
                if (s[k].note_index >= 0 && s[k].note_index < score->n_notes) {
                    const pf_note *note = &score->notes[s[k].note_index];
                    st->snd[p][k].articulation = note->articulation;
                    st->snd[p][k].touch = note->art_param;
                }
            }
            st->n_snd[p] = n;
        }
    }
}

static eplayer *aud_setup(sqt_engine *e, const sqt_song *s, int player)   /* the audition voice as this player's instrument */
{
    int reinit[SQT_PLAYERS]; setup_players(e, s, reinit);
    eplayer *pl = &e->aud; const sqt_player *sp = &s->player[player]; int inst = sp->instrument;
    if (pl->inst != inst || !pl->mem) { pl->in = INST[inst]; free(pl->mem); pl->mem = calloc(1, pl->in->size() + 16); pl->in->init(pl->mem, e->sr); pl->inst = inst; pl->n_ovr = -1; }
    if (!ovr_same(pl, sp) || pl->dynk_applied != s->dynk) { int n = pl->in->param_count(); for (int i = 0; i < n; i++) pl->in->set(pl->mem, i, pl->in->param_info(i)->def);
        ensemble_player(pl, s->dynk, player + 1, 0);       /* a typed note is heard in tune */
        for (int i = 0; i < sp->n_ovr; i++) { int k = param_find(pl->in, sp->ovr[i].name); if (k >= 0) pl->in->set(pl->mem, k, sp->ovr[i].value); }
        memcpy(pl->ovr, sp->ovr, sizeof pl->ovr); pl->n_ovr = sp->n_ovr; pl->dynk_applied = s->dynk; }
    const convir *want = sp->body ? seat_body(e, s, player, inst) : 0; if (pl->body_of != want) { conv_init(&pl->body, want); pl->body_of = want; } else conv_reset(&pl->body);
    pl->body_on = want != 0; e->aud_player = player;
    return pl;
}
void sqt_engine_audition(sqt_engine *e, const sqt_song *s, int player, int note, int velocity)
{
    if (player < 0 || player >= SQT_PLAYERS || note < 1 || note > 127) return;
    eplayer *pl = aud_setup(e, s, player); pf_note *n = &e->aud_note[0];
    memset(n, 0, sizeof *n); n->start = .005; n->end = .75; n->pitch = (float)note; n->velocity = (float)velocity;
    n->string = n->fret = n->finger = -1; n->flags = PF_FLAG_DOWN_BOW;
    e->aud_score = (pf_score){e->aud_note, 1, 0, 0, 0, 0, 0, 0, 2.0};
    pl->in->load(pl->mem, &e->aud_score); e->aud_on = 1;
}
static double ctl_value(const sqt_part *pt, int kind, double t, double dflt)   /* a control's value at t (the last point before it) */
{
    double v = dflt; for (int k = 0; k < pt->n_ctl && pt->ctl[k].t <= t; k++) if (pt->ctl[k].kind == kind) v = pt->ctl[k].value;
    return v;
}
void sqt_engine_audition_row(sqt_engine *e, const sqt_song *s, int ord, int row, int player)
{
    if (player < 0 || player >= SQT_PLAYERS) return;
    int b = 1 - e->cur;                                   /* the back buffers: free between swaps */
    sqt_compile(s, SQT_PLAY_SONG, 0, e->part[b], &e->tl[b]);
    const sqt_timeline *tl = &e->tl[b]; double t = sqt_timeline_time(tl, ord, row); if (t < 0) return;
    int i = sqt_timeline_find(tl, t); double t1 = tl->t[i + 1] - .015; t -= .015;   /* (humanized onsets scatter +-10 ms) */
    const sqt_part *pt = &e->part[b][player]; int n = 0;
    for (int k = 0; k < pt->n_notes && n < 8; k++) if (pt->notes[k].start >= t && pt->notes[k].start < t1) e->aud_note[n++] = pt->notes[k];
    if (!n) for (int k = 0; k < pt->n_notes && n < 3; k++) if (pt->notes[k].start <= t + .015 && pt->notes[k].end > t + .015) e->aud_note[n++] = pt->notes[k];   /* the notes sounding */
    if (!n) return;
    double t0 = e->aud_note[0].start;
    for (int k = 0; k < n; k++) { pf_note *x = &e->aud_note[k]; double d = x->end - x->start; if (d > 1.5) d = 1.5;
        x->start = x->start - t0 + .005; x->end = x->start + d; x->bend_count = 0; x->bend_first = 0; }
    double tc = t + .015;
    e->aud_ctl[0] = (pf_control){0, (float)ctl_value(pt, PF_CTL_MUTE, tc, 0), PF_CTL_MUTE};
    e->aud_ctl[1] = (pf_control){0, (float)ctl_value(pt, PF_CTL_VIBRATO, tc, 1), PF_CTL_VIBRATO};
    e->aud_ctl[2] = (pf_control){0, (float)ctl_value(pt, PF_CTL_EXPRESSION, tc, 1), PF_CTL_EXPRESSION};
    eplayer *pl = aud_setup(e, s, player);
    e->aud_score = (pf_score){e->aud_note, n, e->aud_ctl, 3, 0, 0, 0, 0, 2.0};
    pl->in->load(pl->mem, &e->aud_score); e->aud_on = 1;
}

double sqt_engine_duration(const sqt_engine *e) { return e->tl[e->cur].duration; }
void sqt_engine_limiter(sqt_engine *e, sqt_limiter_stats *st, int reset) { if (st) *st = e->ls; if (reset) { memset(&e->ls, 0, sizeof e->ls); e->ls.min_gain = 1; } }

/* ---- offline ---- */
struct sqt_render { sqt_engine *e; long frames, done, lat; float *buf; float peak; };

static unsigned rng_next(unsigned *s) { *s = *s * 1664525u + 1013904223u; return *s; }
static double gauss(unsigned *s) { double u = ((rng_next(s) >> 8) + .5) / 16777216.0, v = ((rng_next(s) >> 8) + .5) / 16777216.0; return sqrt(-2 * log(u)) * cos(2 * PI * v); }

/* the tail's two ears share part of their noise: the coherence of the diffuse sound field falls with frequency (two spaced mics: high below a few
 * hundred Hz, small above 2 kHz; coincident mics keep more), so each band mixes a noise common to both sides with each side's own */
#ifndef HALL_COH
#define HALL_COH {0, 0, 0, 0}          /* the coherence (0..1) of the four bands: below 250 Hz, 250-4k, 4-9k, above 9k (0 = independent tails, as before) */
#endif
typedef struct { double lo, hi, hi2; } split3;
static void split_bands(split3 *st, double x, double clo, double chi, double chi2, double *b)   /* b[0..3] = lo, mid, hi2, top2 */
{
    st->lo = clo * st->lo + (1 - clo) * x; double rest = x - st->lo; st->hi = chi * st->hi + (1 - chi) * rest; double top = rest - st->hi;
    st->hi2 = chi2 * st->hi2 + (1 - chi2) * top; b[0] = st->lo; b[1] = st->hi; b[2] = st->hi2; b[3] = top - st->hi2;
}
static void make_hall(float *h, int n, double sr, unsigned seed)   /* one side of a medium hall, unit energy */
{
    const double t60_lo = 2.2 * HALL_T60S, t60_mid = 1.8 * HALL_T60S, t60_hi = HALL_HI * HALL_T60S;          /* below ~250 Hz, the middle, above ~4 kHz */
    const double gam[4] = HALL_COH; unsigned cseed = 424242u;
    split3 si = {0, 0, 0}, sc = {0, 0, 0};
    double clo = exp(-2 * PI * 250 / sr), chi = exp(-2 * PI * 4000 / sr), chi2 = exp(-2 * PI * 9000 / sr), en = 0;
    for (int i = 0; i < n; i++) {
        double t = i / sr, bi[4], bc[4], b[4];
        split_bands(&si, gauss(&seed), clo, chi, chi2, bi); split_bands(&sc, gauss(&cseed), clo, chi, chi2, bc);
        for (int k = 0; k < 4; k++) b[k] = sqrt(gam[k]) * bc[k] + sqrt(1 - gam[k]) * bi[k];
        double y = b[0] * exp(-6.91 * t / t60_lo) + b[1] * exp(-6.91 * t / t60_mid) + b[2] * exp(-6.91 * t / t60_hi) + b[3] * exp(-6.91 * t / .35);   /* above ~9 kHz the air takes the tail within a third of a second */
        double on = t < .012 ? 0 : t < .045 ? (t - .012) / .033 : 1;   /* the late sound builds up after the pre-delay */
        h[i] = (float)(y * on);
    }
    static const double ER_T[8] = {.013, .019, .023, .029, .034, .041, .047, .056}, ER_G[8] = {.9, .7, .75, .55, .5, .4, .35, .3};
    for (int k = 0; k < 8; k++) { int i = (int)(ER_T[k] * sr); if (i < n) h[i] += (float)(ER_G[k] * ((seed >> (k + 3)) & 1 ? 2.5 : -2.5)); }
    for (int i = 0; i < n; i++) en += (double)h[i] * h[i];
    for (int i = 0; i < n; i++) h[i] = (float)(h[i] / sqrt(en));
}

sqt_render *sqt_render_begin(const sqt_song *s, double sr, sqt_engine *from)
{
    sqt_render *r = calloc(1, sizeof *r); sqt_engine *e = r->e = sqt_engine_new(sr); e->hq = 1;
    if (from) for (int i = 0; i < SQT_NINST; i++) if (from->body_raw[i]) sqt_engine_body(e, i, from->body_raw[i], from->body_n[i]);
    int n = (int)(HALL_LEN * sr); float *h = malloc(sizeof(float) * n);
    for (int c = 0; c < 2; c++) { make_hall(h, n, sr, 12345u + 777u * (unsigned)c); e->hall_ir[c] = convir_new(h, n, HALL_B); conv_init(&e->hall[c], e->hall_ir[c]); }
    free(h); e->dly = calloc(2 * HALL_B, sizeof(float)); e->dpos = 0;
    sqt_engine_play(e, s, SQT_PLAY_SONG, 0, 0, 0);
    e->wet = (s->reverb < 0 ? 0 : s->reverb > 1 ? 1 : s->reverb) * HALL_WET;   /* the hall's wet level: fitted to recorded quartets' inter-channel correlation (.4), side-to-mid ratio and decay (research/quartets/SYNTH_FIT.md); was .55 */
    r->lat = BODY_B + HALL_B; r->frames = (long)(e->tl[e->cur].duration * sr);
    r->buf = calloc((size_t)r->frames * 2 + 2 * CHUNK, sizeof(float));
    return r;
}
long sqt_render_frames(const sqt_render *r) { return r->frames; }
float sqt_render_peak_db(const sqt_render *r) { return (float)(20 * log10(r->peak + 1e-12)); }

const float *sqt_render_buffer(const sqt_render *r) { return r->buf; }
int sqt_render_step(sqt_render *r, double *progress)
{
    float *out = r->buf;
    long total = r->frames + r->lat, sec = (long)r->e->sr;
    float blk[2 * CHUNK];
    for (long k = 0; k < sec && r->done < total; k += CHUNK) {
        int len = CHUNK; if (r->done + len > total) len = (int)(total - r->done);
        sqt_engine_render(r->e, blk, len);
        for (int i = 0; i < len; i++) {
            long j = r->done + i - r->lat; if (j < 0 || j >= r->frames) continue;
            out[2 * j] = blk[2 * i]; out[2 * j + 1] = blk[2 * i + 1];
            if (fabsf(blk[2 * i]) > r->peak) r->peak = fabsf(blk[2 * i]); if (fabsf(blk[2 * i + 1]) > r->peak) r->peak = fabsf(blk[2 * i + 1]);
        }
        r->done += len;
    }
    if (progress) *progress = (double)r->done / total;
    if (r->done < total) return 0;
    float g = r->peak > 0 ? .891f / r->peak : 1;                      /* -1 dBFS */
    for (long j = 0; j < 2 * r->frames; j++) out[j] *= g;
    return 1;
}
void sqt_render_free(sqt_render *r) { if (r) { sqt_engine_free(r->e); free(r->buf); free(r); } }
