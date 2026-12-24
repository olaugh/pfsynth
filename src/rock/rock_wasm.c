/* rock_wasm.c - one player of the rock editor's band, for a worker: a guitar take (0), the bass (1) or the drums (2).
 * The page hands over a performance (src/rock/web/perform.js) and pulls 48 kHz audio; the dry strings can be kept by the
 * page and sent through the amp again when a knob moves. */
#include "core/pf_hand.h"
#include "core/pf_grind.h"
#include "core/pf_kit.h"
#include "core/pf_pedals.h"
#include "core/pf_synth.h"
#include "host/pf_instrument.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define X(n) __attribute__((export_name(#n)))
#define SR 48000.
#define BLOCK 4800
enum { AMP, GAIN, BASS, MID, TREBLE, GRIT = 11, PICK, STYLE, SIDE, TUNE, BEAT = 21, G7, KIT, BTUNE, HATS = BTUNE + 5, SNARES, RATTLE, SIZZLE, BTUNE6, NSET, PEDALS = 100 };
static int role; static double set[NSET];
static pf_hand H; static pf_grind G; static pf_amp A; static pf_pedals P; static double *wah; static int cap_w; static pf_kit K;
static double *notes; static int cap_n; static double *curves; static int cap_c; static pf_hand_note *hn;
static float dry[BLOCK], L[BLOCK], R[BLOCK];
static void *bass; static pf_note *bn; static pf_score bs; static signed char btun[6] = {43, 38, 33, 28, 23, 18};
static pf_drum_voice ev[PF_KIT_NUM + 1]; static unsigned eseed;
typedef struct { double b0, b1, b2, a1, a2, z1, z2; } bq; static bq xo[4], beq[4];
static struct { double t, vel; int drum; } *hits; static int nh, ih; static long pos;
static double run(bq *f, double x) { double y = f->b0 * x + f->z1; f->z1 = f->b1 * x - f->a1 * y + f->z2; f->z2 = f->b2 * x - f->a2 * y; return y; }
static void lp(bq *f, double fc) { double w = 2 * M_PI * fc / SR, c = cos(w), a = sin(w) * sqrt(.5), n = 1 + a; *f = (bq){(1 - c) / 2 / n, (1 - c) / n, (1 - c) / 2 / n, -2 * c / n, (1 - a) / n, 0, 0}; }
static void bell(bq *f, double fc, double q, double db) { double k = pow(10, db / 40), w = 2 * M_PI * fc / SR, a = sin(w) / (2 * q), c = cos(w), n = 1 + a / k, z1 = f->z1, z2 = f->z2; *f = (bq){(1 + a * k) / n, -2 * c / n, (1 - a * k) / n, -2 * c / n, (1 - a / k) / n, z1, z2}; }

/* amp: 0 thrash, 1 lead (both pf_grind), 2 Mark, 3 crunch, 4 clean; every one about as loud on the same riff */
static void tone(void)
{
    P.beat = set[BEAT] > 0 ? set[BEAT] : .5; pf_pedals_update(&P);
    double b = set[BASS] - .5, m = set[MID] - .5, t = set[TREBLE] - .5, g = set[GAIN] - .5; int a = (int)set[AMP];
    if (role == 0) {
        if (a < 2) { G.g1 = 21.59 + 3 * a; G.mid = 10.61 + 2 * a; G.gain = 24 * g; G.bass = 14 * b; G.middle = 14 * m; G.treble = 14 * t; G.out = 0; pf_grind_update(&G); }
        else {
            static const double E[3][5] = {{1.1, -8.4, 2.1, 2.8, -12}, {0}, {0}}; int i = a - 2; A.model = i == 0 ? 4 : i == 1 ? 2 : 1; A.cab = i < 2 ? 7 : 3; A.master = i == 2 ? .35 : i == 1 ? .6 : .45; A.pedal = 0; A.wah = 0;
            A.gain = i == 0 ? fmin(1, .07 + set[GAIN]) : i == 1 ? .75 : .5 * set[GAIN]; A.bass = i == 0 ? .6 * set[BASS] * set[BASS] : set[BASS] + .05 * (i == 1); A.mid = i == 0 ? .13 * set[MID] : set[MID] + .1 * (i == 1); A.treble = i == 0 ? .5 + .5 * set[TREBLE] : set[TREBLE] + .2 * (i == 1); for (int k = 0; k < 5; k++) A.eq[k] = E[i][k]; pf_amp_update(&A);
        }
    } else if (role == 1) {
        A.model = 1; A.cab = 7; A.gain = .2 + .8 * set[GAIN]; A.bass = A.mid = A.treble = .5; A.master = .45; pf_amp_update(&A);
        bell(&beq[0], 95, 1.1, 3 + 14 * b); bell(&beq[1], 500, .8, -5 + 14 * m); bell(&beq[2], 2600, .9, 3 + 14 * t); bell(&beq[3], 45, 1, -5 + 6 * b);
    }
}
static void style(void)     /* how the hand plays: 0 rhythm, 1 lead, 2 clean */
{
    double *p = H.p, side = set[SIDE]; pf_hand_defaults(p); p[PF_HAND_POS] *= 1 + .065 * side; p[PF_HAND_RHO] *= 1 - .1 * side; p[PF_HAND_PUX] *= 1 + .02 * side;
    if (set[STYLE] == 1) { p[PF_HAND_POS] = .11; p[PF_HAND_ANGLE] = 1; p[PF_HAND_RATTLE] *= .35; p[PF_HAND_ACTION] = .0035; p[PF_HAND_LIFTNOISE] = .3; }
    if (set[STYLE] == 2) { p[PF_HAND_POS] = .14; p[PF_HAND_ANGLE] = 1; p[PF_HAND_RATTLE] = 0; p[PF_HAND_SCRAPE] = .08; p[PF_HAND_KC] = 0; p[PF_HAND_ACTION] = .004; p[PF_HAND_STOP] = 65; p[PF_HAND_SLIP] *= .6; }
    if (set[STYLE] < 2 && set[AMP] >= 3) {     /* crunch and clean: a softer pick and no string rattle, or the amp turns the pick's noise into harshness */
        p[PF_HAND_POS] = .13; p[PF_HAND_ANGLE] = 1; p[PF_HAND_RATTLE] = 0; p[PF_HAND_SCRAPE] = .08; p[PF_HAND_KC] = 0; p[PF_HAND_ACTION] = .004; p[PF_HAND_STOP] = 65; p[PF_HAND_SLIP] *= .6; p[PF_HAND_LIFTNOISE] = .2; }
    for (int i = 0; i < 6; i++) H.open[i] = set[TUNE + i];
    H.open[6] = set[G7] > 0 ? set[G7] : 35;
    if (set[TUNE + 5] < 40 || set[G7] > 0) p[PF_HAND_KC] *= .2, p[PF_HAND_STOP] = 80;     /* tuned low: heavier strings, so a hard stroke doesn't start 20 cents sharp */
}
X(rk_init) void rk_init(int r, int seed)
{
    static const double T[6] = {64, 59, 55, 50, 45, 40}; role = r; for (int i = 0; i < NSET; i++) set[i] = 0; set[GAIN] = set[BASS] = set[MID] = set[TREBLE] = .5; set[GRIT] = .5; set[RATTLE] = set[SIZZLE] = 1; memcpy(set + TUNE, T, sizeof T);
    pf_hand_init(&H, SR, seed); pf_grind_init(&G, SR); pf_amp_init(&A, SR); pf_pedals_init(&P, SR); pf_kit_init(&K, SR, seed); for (int i = 0; i < 4; i++) lp(&xo[i], 320);
    if (r == 1) {
        const pf_instrument *I = &pf_instrument_guitar; bass = calloc(1, I->size() + 16); I->init(bass, SR);
        static const struct { const char *n; double v; } B[] = {{"Instrument", 1}, {"Pickup", 4}, {"Amp", 0}, {"High-frequency damping", 3.354}, {"Air damping", 2.048}, {"Tone knob", .8016}, {"Pluck softness", 443.8}, {"Softness tracking", .2279}, {"Pluck position", .1209}, {"Let strings ring", 0}, {"Damper", 30}};
        for (unsigned i = 0; i < sizeof B / sizeof *B; i++) I->set(bass, pf_param_find(I, B[i].n), B[i].v);
    }
    tone(); style();
}
X(rk_set) void rk_set(int i, double v) { if (i >= 0 && i < NSET) set[i] = v; else if (i >= PEDALS && i < PEDALS + 4 * PF_PED_NUM) P.k[(i - PEDALS) / 4][i % 4] = v; }
X(rk_wah) double *rk_wah(int n) { if (2 * n > cap_w) { free(wah); wah = malloc(sizeof(double) * 2 * n); cap_w = 2 * n; } P.wah = wah; P.nwah = n; P.iw = 0; return wah; }   /* pairs {s of the song, 0 heel .. 1 toe} */
X(rk_at) void rk_at(double frame) { P.frame = (long)frame; }
static void bhand(void)     /* fingers, pick or thumb; a riff may change it on the way */
{
    static const struct { const char *n; double finger, slap; } S[] = {{"Pluck softness", 443.8, 720}, {"Softness tracking", .2279, 0}, {"Pluck position", .1209, .21}, {"Bass fret clearance", -1, 1.6}, {"Bass dead touch", -1, 45}, {"Bass dead damping", -1, 6}, {"Bass dead attack", -1, .45}};
    const pf_instrument *I = &pf_instrument_guitar; int slap = set[PICK] > 1.5;
    for (unsigned i = 0; i < sizeof S / sizeof *S; i++) { int k = pf_param_find(I, S[i].n); I->set(bass, k, slap ? S[i].slap : S[i].finger >= 0 ? S[i].finger : I->param_info(k)->def); }
    I->set(bass, pf_param_find(I, "Pick attack"), set[PICK] == 1 ? .6 : 0);
}
X(rk_apply) void rk_apply(void) { tone(); if (role == 1) bhand(); }
X(rk_notes) double *rk_notes(int n) { if (n > cap_n) { free(notes); notes = malloc(sizeof(double) * n); cap_n = n; } return notes; }
X(rk_curves) double *rk_curves(int n) { if (n > cap_c) { free(curves); curves = malloc(sizeof(double) * n); cap_c = n; } return curves; }
/* guitar and bass: 13 numbers a note (pf_hand_note's order); bass uses t end string midi force(=velocity 0..1) and legato(=articulation); drums: t drum vel */
X(rk_load) void rk_load(int n, double dur)
{
    pos = 0;
    if (role == 0) {
        style(); free(hn); hn = malloc(sizeof *hn * (n + 1)); for (int i = 0; i < n; i++) { const double *q = notes + 13 * i; hn[i] = (pf_hand_note){q[0], q[1], (int)q[2], q[3], q[4], q[5], q[6], q[7] < 0 ? -q[7] * H.p[PF_HAND_POS] : q[7], q[8] < 0 ? -q[8] * H.p[PF_HAND_ANGLE] : q[8], (int)q[9], (int)q[10], (int)q[11], (int)q[12]}; }
        pf_hand_load(&H, hn, n, curves); pf_grind_reset(&G); pf_amp_reset(&A); pf_pedals_reset(&P);
    } else if (role == 1) {
        const pf_instrument *I = &pf_instrument_guitar; free(bn); bn = calloc(n + 1, sizeof *bn);
        bhand(); int five = set[BTUNE + 4] > 0, six = set[BTUNE6] > 0; btun[5] = (signed char)(six ? set[BTUNE6] : 18); for (int i = 0; i < 5; i++) btun[i] = (signed char)(set[BTUNE + i] > 0 ? set[BTUNE + i] : i < 4 ? set[TUNE + 2 + i] - 12 : 23);
        for (int i = 0; i < n; i++) { const double *q = notes + 13 * i; pf_note *b = &bn[i]; b->start = q[0]; b->end = q[1]; b->string = (signed char)q[2]; b->pitch = (float)q[3]; b->fret = (signed char)lround(b->pitch - btun[b->string - 1]); b->finger = -1; b->velocity = (int)fmax(1, fmin(127, 127 * q[4])); b->articulation = (int)q[9] % 100; if (q[9] >= 100) b->flags = PF_FLAG_BASS_DEAD; }
        memset(&bs, 0, sizeof bs); bs.notes = bn; bs.n_notes = n; bs.tuning = btun; bs.n_strings = 4 + five + six; bs.duration = dur; I->load(bass, &bs); I->seek(bass, 0); pf_amp_reset(&A); pf_pedals_reset(&P);
    } else {
        free(hits); hits = malloc(sizeof *hits * (n + 1)); for (int i = 0; i < n; i++) { hits[i].t = notes[3 * i]; hits[i].drum = (int)notes[3 * i + 1]; hits[i].vel = notes[3 * i + 2]; } nh = n; ih = 0; unsigned s = K.rng; pf_kit_init(&K, SR, s >> 8); memset(ev, 0, sizeof ev);
    }
}
X(rk_dry) float *rk_dry(int n)
{
    if (role == 0) pf_hand_render(&H, dry, n);
    else if (role == 1) { for (int i = 0; i < n; i += 480) pf_instrument_guitar.render(bass, dry + i, R, n - i < 480 ? n - i : 480); }
    return dry;
}
X(rk_buf) float *rk_buf(void) { return dry; }
X(rk_amp) float *rk_amp(int n)          /* dry -> the finished sound, mono, in L */
{
    static const double lev[3] = {.091, .083, .70}; memcpy(L, dry, sizeof(float) * n);
    if (role == 1) for (int i = 0; i < n; i++) L[i] *= 30; pf_pedals_front(&P, L, n); if (role == 1) for (int i = 0; i < n; i++) L[i] *= 1 / 30.f;
    if (role == 1) {
        /* Grit blends the upper band. Keep the slap transient at zero, without
         * leaking the saturated amp. From halfway up use the original voicing. */
        static float w[BLOCK];
        double wet = fmin(1, 2 * set[GRIT]);
        double mix = wet * pow(10, (-18 + 24 * set[GRIT]) / 20);
        for (int i = 0; i < n; i++) w[i] = L[i] * 5.f;
        pf_amp_process(&A, w, n);
        for (int i = 0; i < n; i++) {
            double lo = run(&xo[1], run(&xo[0], L[i])), hi = w[i];
            hi -= run(&xo[2], hi);
            double y = lo * 26 + (1 - wet) * (L[i] - lo) * 9 + mix * hi * 5.3;
            for (int k = 0; k < 4; k++) y = run(&beq[k], y);
            L[i] = (float)(.048 * y);
        }
        pf_pedals_back(&P, L, n); return L;
    }
    int a = (int)set[AMP];
    if (a < 2) pf_grind_process(&G, L, n);
    else { float in = .014f * (a == 3 ? .93f * (float)pow(10, 1.2 * (set[GAIN] - .5)) : 1.5f);     /* crunch: Gain also turns the guitar's level down, 24 dB in all, so chords can clean up */
        float out = (float)(lev[a - 2] * (a == 3 ? pow(10, .15 * pow(1 - set[GAIN], 1.5)) : 1));
        for (int i = 0; i < n; i++) L[i] *= in; pf_amp_process(&A, L, n); for (int i = 0; i < n; i++) L[i] *= out; }
    pf_pedals_back(&P, L, n); return L;
}
/* the electronic kit: pf_synth's drum machine behind the same twelve pads; a snare is a snare and a clap */
static const struct { float type, tune, len, tone, snap, drive, lev, pan; } EK[PF_KIT_NUM + 1] = {
    {0, -3, 2.1f, .4f, .55f, .4f, .6f, 0}, {1, 1, 1, .6f, .7f, .35f, .95f, 0}, {3, 0, .9f, .55f, .5f, .1f, .5f, .22f}, {4, 0, 1, .5f, .4f, .1f, .42f, .22f}, {3, 0, .5f, .4f, .2f, .1f, .35f, .22f},
    {8, 0, 1.1f, .5f, .4f, .2f, .5f, -.5f}, {8, 3, .8f, .6f, .4f, .2f, .45f, .5f}, {8, 5, .25f, .5f, .5f, .1f, .3f, -.35f}, {6, 4, 1, .6f, .5f, .1f, .5f, -.3f}, {5, 7, 1, .5f, .5f, .2f, .38f, .3f}, {5, 2, 1.1f, .5f, .5f, .2f, .38f, 0}, {5, -3, 1.3f, .5f, .5f, .2f, .42f, -.3f}, {0}, {2, 0, 1, .55f, .6f, .1f, .5f, 0}};
static void ekit(int d, double vel)
{
    if (d < 0 || d >= PF_KIT_CHOKE) return; pf_drum_start(&ev[d], SR, 60, (float)vel, ++eseed); if (d == PF_KIT_SNARE) pf_drum_start(&ev[PF_KIT_NUM], SR, 60, (float)vel, ++eseed);
    if (d == PF_KIT_HAT || d == PF_KIT_HAT_FOOT) ev[PF_KIT_HAT_OPEN].choke = fminf(ev[PF_KIT_HAT_OPEN].choke, .99f);
}
static void emix(float *l, float *r, int n)
{
    static float m[BLOCK]; for (int d = 0; d <= PF_KIT_NUM; d++) { if (!ev[d].on) continue; float p[PF_DRUM_NPARAM] = {EK[d].type, EK[d].tune, EK[d].len, EK[d].tone, EK[d].snap, EK[d].drive}; memset(m, 0, sizeof(float) * n); pf_drum_run(&ev[d], p, m, n);
        float a = EK[d].lev * sqrtf(1 - EK[d].pan), b = EK[d].lev * sqrtf(1 + EK[d].pan); for (int i = 0; i < n; i++) { l[i] += a * m[i]; r[i] += b * m[i]; } }
}
X(rk_drums) void rk_drums(int n)
{
    int i = 0; while (i < n) { int e = n; while (ih < nh && hits[ih].t * SR <= pos + i) { if (set[KIT] > .5) ekit(hits[ih].drum, hits[ih].vel); else { pf_kit_hats(&K, (int)set[HATS]); pf_kit_snares(&K, (int)set[SNARES]); K.rattle = set[RATTLE]; K.sizzle = set[SIZZLE]; pf_kit_hit(&K, hits[ih].drum, hits[ih].vel); } ih++; } if (ih < nh && hits[ih].t * SR < pos + n) e = (int)ceil(hits[ih].t * SR - pos); if (e <= i) e = i + 1; pf_kit_render(&K, L + i, R + i, e - i); emix(L + i, R + i, e - i); i = e; } pos += n; for (i = 0; i < n; i++) { L[i] *= .3f; R[i] *= .3f; }
}
X(rk_l) float *rk_l(void) { return L; }
X(rk_r) float *rk_r(void) { return R; }
