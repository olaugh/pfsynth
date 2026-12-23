/* rock_orch.c - the riff editor's piano (role 3), string section (role 4, one line of it: a few players of one instrument; line 5 is a solo cello), timpani (role 5),
 * choir, organ, bells and percussion (role 6: whatever pf_orch.c plays) and classical guitar (role 7), for a worker.
 * It has rock_wasm.c's interface, so web/worker.js drives both; the page loads it only for a song that has one of these parts.
 * All are stereo and have no amp. The performance comes from web/perform.js: every player's notes are already their own. */
#ifndef PF_GRAND
#define PF_GRAND
#endif
#include "core/pf_orch.h"
#include "host/pfplayer.h"
#include "host/pf_instrument.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define X(n) __attribute__((export_name(#n)))
#define SR 48000
#define BLOCK 4800
#define SEATS 8
static int role, line; static float L[BLOCK], R[BLOCK], tmp[256], side[256]; static double *notes, *wah; static int cap_n, cap_w, nwah;
static pf_player P; static pf_midi_event *ev; static int seed0; static void *nylon; static pf_note *ny; static pf_score nys;

/* ---- a body: the section's left and right go through one real impulse response as one complex signal */
#define B 256
#define PARTS 32                 /* 8192 taps: the cello's and the bass's bodies ring that long */
static float ir[B * PARTS], H[PARTS][4 * B], Q[PARTS][4 * B], tw[2 * B], in[4 * B], w[4 * B], out[2 * B]; static int xi, fill, body;
static void fft(float *x, int inv)
{
    const int N = 2 * B; for (int i = 1, j = 0; i < N; i++) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { float a = x[2 * i], c = x[2 * i + 1]; x[2 * i] = x[2 * j]; x[2 * i + 1] = x[2 * j + 1]; x[2 * j] = a; x[2 * j + 1] = c; } }
    for (int m = 1; m < N; m *= 2) for (int k = 0, s = B / m; k < m; k++) { float c = tw[2 * k * s], d = inv ? -tw[2 * k * s + 1] : tw[2 * k * s + 1]; for (int i = k; i < N; i += 2 * m) { float *a = x + 2 * i, *b = a + 2 * m, r = b[0] * c - b[1] * d, q = b[0] * d + b[1] * c; b[0] = a[0] - r; b[1] = a[1] - q; a[0] += r; a[1] += q; } }
}
static void body_reset(void) { memset(Q, 0, sizeof Q); memset(in, 0, sizeof in); memset(out, 0, sizeof out); xi = fill = 0; }
static void body_run(float *l, float *r, int n)       /* B samples late, the same for everyone and made up for in rk_load */
{
    for (int i = 0; i < n; i++) {
        float a = out[2 * fill], b = out[2 * fill + 1]; in[2 * (B + fill)] = l[i]; in[2 * (B + fill) + 1] = r[i]; l[i] = a; r[i] = b; if (++fill < B) continue; fill = 0;
        memcpy(Q[xi], in, sizeof in); fft(Q[xi], 0); memset(w, 0, sizeof w);
        for (int p = 0; p < PARTS; p++) { const float *x = Q[(xi - p + PARTS) % PARTS], *h = H[p]; for (int k = 0; k < 4 * B; k += 2) { w[k] += x[k] * h[k] - x[k + 1] * h[k + 1]; w[k + 1] += x[k] * h[k + 1] + x[k + 1] * h[k]; } }
        fft(w, 1); for (int k = 0; k < 2 * B; k++) out[k] = w[2 * B + k] / (2 * B); memmove(in, in + 2 * B, sizeof(float) * 2 * B); xi = (xi + 1) % PARTS;
    }
}
X(rk_body) float *rk_body(void) { return ir; }
X(rk_body_set) void rk_body_set(int n) { for (int k = 0; k < B; k++) { tw[2 * k] = (float)cos(M_PI * k / B); tw[2 * k + 1] = (float)-sin(M_PI * k / B); } for (int i = 0; i < B * PARTS; i++) if (i >= n) ir[i] = 0; else if (i >= B * PARTS - 512) ir[i] *= (float)(B * PARTS - i) / 512;
    memset(H, 0, sizeof H); for (int p = 0; p < PARTS; p++) { for (int k = 0; k < B; k++) H[p][2 * k] = ir[p * B + k]; fft(H[p], 0); } body = 1; body_reset(); }

/* ---- the players: SQTracker's ensemble settings (sqt_engine.c), a little more spread in tuning and vibrato, as in a section */
typedef struct { const char *n; double v; } set1;
static const pf_instrument *const INST[6] = {&pf_instrument_violin, &pf_instrument_violin, &pf_instrument_viola, &pf_instrument_cello, &pf_instrument_doublebass, &pf_instrument_cello};
static const double LEVEL_DB[6] = {-18.9, -21.1, -12.7, 3.5, -2.9, 3.5}     /* measured over each one's range: about -28 dB a line, the first violins on top */,
    NOISE_DB[6] = {-14, -14, -30, -17, -60, -17};
static const double PAN[6][2] = {{-.75, -.25}, {-.45, .1}, {.1, .5}, {.3, .75}, {.35, .7}, {-.05, -.05}};
static struct { void *mem; pf_note *n; pf_score s; double gl, gr; } seat[SEATS]; static int seats; static pf_control *ctl;
static void put(void *m, const char *n, double v) { const pf_instrument *I = INST[line]; int k = pf_param_find(I, n); if (k >= 0) I->set(m, k, v); }
static void dress(void *m, int k)
{
    static const set1 ALL[] = {{"Dynamic law", 1}, {"Dynamic exponent", 1.6}, {"Dynamic brightness", 3}, {"Intonation scatter", 8}, {"Intonation drift", 5}, {"Attack law", .35}, {"Vibrato variety", .8}, {"Pure double stops", .3}, {"Mute floor", -9}},
        VLA[] = {{"Brightness", .89245}, {"Friction speed", .06825}, {"Bow width", 1.1367}, {"Force brightness", 2}, {"Torsion", 3.69935}}, BASS[] = {{"Bite", .35}, {"Starting force", .35}, {"Attack", 55}, {"Loss law", .15}};
    for (unsigned i = 0; i < sizeof ALL / sizeof *ALL; i++) put(m, ALL[i].n, ALL[i].v);
    if (line == 2) for (unsigned i = 0; i < 5; i++) put(m, VLA[i].n, VLA[i].v);
    if (line == 4) for (unsigned i = 0; i < 4; i++) put(m, BASS[i].n, BASS[i].v);
    if (line < 2) put(m, "Contact follow", 1);
    if (line == 5) { put(m, "Intonation scatter", 5); put(m, "Intonation drift", 3); }
    put(m, "Bow noise", NOISE_DB[line]); put(m, "Player seed", 1 + line * SEATS + k); put(m, "Vibrato rate", 5.4 + .35 * sin(2.4 * (line * SEATS + k) + 1));
}
X(rk_init) void rk_init(int r, int seed)
{
    role = r; seed0 = seed; line = seed < 0 ? 0 : seed > 5 ? 5 : seed;       /* for the strings the seed is the line */
    if (role == 3) { pf_player_options o; pf_player_defaults(&o); o.limiter = 0; o.gain = 1; o.voice = 2; o.grand = 0; pf_player_init(&P, SR, &o); }
}
X(rk_set) void rk_set(int i, double v) { (void)i; (void)v; }
X(rk_apply) void rk_apply(void) {}
X(rk_at) void rk_at(double f) { (void)f; }
X(rk_notes) double *rk_notes(int n) { if (n > cap_n) { free(notes); notes = malloc(sizeof(double) * n); cap_n = n; } return notes; }
X(rk_wah) double *rk_wah(int n) { if (2 * n > cap_w) { free(wah); wah = malloc(sizeof(double) * 2 * n); cap_w = 2 * n; } nwah = n; return wah; }    /* pairs {s, value}: the piano's pedal in steps, or the strings' swells, joined */
/* ---- the timpani: every stroke is written whole into a few seconds of sound to come */
#define TAIL (SR * 9 / 2)
static float *tail; static int drum_n, drum_i; static long drum_at;
static void kettles(int n)
{
    for (; drum_i < drum_n && notes[6 * drum_i] * SR < drum_at + n; drum_i++) {
        const double *q = notes + 6 * drum_i; long at = (long)(q[0] * SR) - drum_at; if (at < 0) at = 0;
        if (q[5] < .5) pf_orch_note(PF_TIMPANI, q[3], q[4] / 127, 0, 7919u * drum_i + 17, tail, tail + TAIL, at, TAIL, SR);
        else for (long i = at; i < TAIL; i++) { float g = (float)exp(-(double)(i - at) / (.05 * SR)); tail[i] *= g; tail[TAIL + i] *= g; }      /* a hand on the skins */
    }
    for (int c = 0; c < 2; c++) { float *t = tail + c * TAIL; memcpy(c ? R : L, t, sizeof(float) * n); memmove(t, t + n, sizeof(float) * (TAIL - n)); memset(t + TAIL - n, 0, sizeof(float) * n); }
    drum_at += n;
}
/* ---- choir, organ, bells, percussion: every note is written whole into the sound to come. 6 numbers a note: start, end, which (pf_orch.h), pitch, velocity, 0 */
static float *roll; static long roll_n, roll_cap;
static double rings(int kind, double hold) { return kind == PF_CHIME ? 14 : kind == PF_GLOCK ? 4.5 : kind == PF_BASSDRUM ? 3.5 : kind == PF_SWELL ? hold + 6.5 : kind == PF_SLEIGH ? 1 : hold + 1.6; }
static void orch(int n)
{
    long t0 = drum_at;
    for (; drum_i < drum_n && notes[6 * drum_i] * SR < drum_at + n; drum_i++) { const double *q = notes + 6 * drum_i; long at = (long)(q[0] * SR) - drum_at; pf_orch_note((int)q[2], q[3], q[4] / 127, q[1] - q[0], 7919u * drum_i + 100003u * (unsigned)seed0 + 17, roll, roll + roll_n, at < 0 ? 0 : at, roll_n, SR); }
    for (int c = 0; c < 2; c++) { float *t = roll + c * roll_n; memcpy(c ? R : L, t, sizeof(float) * n); memmove(t, t + n, sizeof(float) * (roll_n - n)); memset(t + roll_n - n, 0, sizeof(float) * n); }
    drum_at += n; if (nwah) for (int i = 0, k = 0; i < n; i++) { double t = (double)(t0 + i) / SR; while (k + 1 < nwah && wah[2 * k + 2] <= t) k++; const double *a = wah + 2 * k; double g = t <= a[0] || k + 1 >= nwah ? a[1] : a[1] + (a[3] - a[1]) * (t - a[0]) / fmax(1e-6, a[2] - a[0]); L[i] *= (float)g; R[i] *= (float)g; }      /* the swells */
}
/* ---- the classical guitar: the strings and pluck that won their listening round, on one guitar's body */
static void guitar_load(int n, double dur)
{
    static const set1 NY[] = {{"String loss fit", 1}, {"Bridge loading", 1}, {"Second polarization", .3}, {"Polarization detune", 1.5}, {"Finger softness", 6500}, {"Finger dynamics", 1.7}, {"Finger preload", 30}, {"Let strings ring", 0}};
    static const signed char TUNING[6] = {64, 59, 55, 50, 45, 40}; const pf_instrument *I = &pf_instrument_guitar; const double lag = body ? (double)B / SR : 0;
    if (!nylon) { nylon = calloc(1, I->size() + 16); I->init(nylon, SR); for (unsigned i = 0; i < sizeof NY / sizeof *NY; i++) { int k = pf_param_find(I, NY[i].n); if (k >= 0) I->set(nylon, k, NY[i].v); } }
    free(ny); ny = calloc(n + 1, sizeof *ny); for (int i = 0; i < n; i++) { const double *q = notes + 6 * i; ny[i].start = fmax(0, q[0] - lag); ny[i].end = q[1] - lag; ny[i].pitch = (float)q[3]; ny[i].velocity = (float)fmax(1, fmin(127, q[4])); ny[i].string = ny[i].fret = ny[i].finger = -1; }
    memset(&nys, 0, sizeof nys); nys.notes = ny; nys.n_notes = n; nys.tuning = TUNING; nys.n_strings = 6; nys.duration = dur; I->load(nylon, &nys); I->seek(nylon, 0); if (body) body_reset();
}
static int by_t(const void *a, const void *b) { const pf_midi_event *p = a, *q = b; if (p->t != q->t) return p->t < q->t ? -1 : 1; return (p->type == PF_EV_NOTE_ON) - (q->type == PF_EV_NOTE_ON); }
/* 6 numbers a note: start, end, player, pitch, velocity, articulation + 100 x flags */
X(rk_load) void rk_load(int n, double dur)
{
    if (role == 5) { if (!tail) tail = malloc(sizeof(float) * 2 * TAIL); memset(tail, 0, sizeof(float) * 2 * TAIL); drum_n = n; drum_i = 0; drum_at = 0; return; }
    if (role == 6) { double most = 1; for (int i = 0; i < n; i++) most = fmax(most, rings((int)notes[6 * i + 2], notes[6 * i + 1] - notes[6 * i])); roll_n = (long)(most * SR) + 2 * BLOCK; if (roll_n > roll_cap) { free(roll); roll = malloc(sizeof(float) * 2 * roll_n); roll_cap = roll_n; } memset(roll, 0, sizeof(float) * 2 * roll_n); drum_n = n; drum_i = 0; drum_at = 0; return; }
    if (role == 7) { guitar_load(n, dur); return; }
    if (role == 3) {
        int m = 0; free(ev); ev = malloc(sizeof *ev * (2 * n + nwah + 1));
        for (int i = 0; i < n; i++) { const double *q = notes + 6 * i; ev[m++] = (pf_midi_event){q[0], PF_EV_NOTE_ON, (unsigned char)q[3], (unsigned char)fmax(1, fmin(127, q[4]))}; ev[m++] = (pf_midi_event){q[1], PF_EV_NOTE_OFF, (unsigned char)q[3], 0}; }
        for (int i = 0; i < nwah; i++) ev[m++] = (pf_midi_event){wah[2 * i], PF_EV_PEDAL, 0, (unsigned char)(127 * wah[2 * i + 1])};
        qsort(ev, m, sizeof *ev, by_t); pf_player_load(&P, ev, m, dur); pf_player_seek(&P, 0); return;
    }
    const pf_instrument *I = INST[line]; const double lag = body ? (double)B / SR : 0; int most = 0; for (int i = 0; i < n; i++) if (notes[6 * i + 2] >= most) most = (int)notes[6 * i + 2] + 1; if (most > SEATS) most = SEATS;
    free(ctl); ctl = calloc(nwah + 1, sizeof *ctl); for (int i = 0; i < nwah; i++) ctl[i] = (pf_control){fmax(0, wah[2 * i] - lag), (float)wah[2 * i + 1], PF_CTL_EXPRESSION};
    seats = most; for (int k = 0; k < seats; k++) {
        if (!seat[k].mem) { seat[k].mem = calloc(1, I->size() + 16); I->init(seat[k].mem, SR); dress(seat[k].mem, k); }
        double x = seats > 1 ? (double)k / (seats - 1) : .5, th = (PAN[line][0] + (PAN[line][1] - PAN[line][0]) * x + 1) * M_PI / 4, g = pow(10, LEVEL_DB[line] / 20) / pow(seats, .5); seat[k].gl = g * cos(th); seat[k].gr = g * sin(th);
        free(seat[k].n); pf_note *a = seat[k].n = calloc(n + 1, sizeof *a); int c = 0;
        for (int i = 0; i < n; i++) { const double *q = notes + 6 * i; if ((int)q[2] != k) continue; a[c].start = fmax(0, q[0] - lag); a[c].end = q[1] - lag; a[c].pitch = (float)q[3]; a[c].velocity = (float)fmax(1, fmin(127, q[4])); a[c].string = a[c].fret = a[c].finger = -1; a[c].articulation = (unsigned char)((int)q[5] % 100); a[c].flags = (int)q[5] / 100; c++; }
        pf_score *s = &seat[k].s; memset(s, 0, sizeof *s); s->notes = a; s->n_notes = c; s->controls = ctl; s->n_controls = nwah; s->duration = dur; I->load(seat[k].mem, s);       /* the instrument keeps the pointer */ I->seek(seat[k].mem, 0);
    }
    if (body) body_reset();
}
X(rk_drums) void rk_drums(int n)          /* n finished stereo samples, whichever instrument this is */
{
    if (role == 5) { kettles(n); return; } if (role == 6) { orch(n); return; }
    memset(L, 0, sizeof(float) * n); memset(R, 0, sizeof(float) * n);
    if (role == 3) { for (int i = 0; i < n; i += 256) { int m = n - i < 256 ? n - i : 256; memset(side, 0, sizeof side); P.side = side; pf_player_render(&P, tmp, m); for (int k = 0; k < m; k++) { L[i + k] = tmp[k] + side[k]; R[i + k] = tmp[k] - side[k]; } } return; }
    if (role == 7) { static float r[256]; for (int i = 0; i < n; i += 256) { int m = n - i < 256 ? n - i : 256; pf_instrument_guitar.render(nylon, tmp, r, m); for (int k = 0; k < m; k++) L[i + k] = R[i + k] = tmp[k]; } if (body) body_run(L, R, n); return; }
    for (int s = 0; s < seats; s++) { static float r[256]; for (int i = 0; i < n; i += 256) { int m = n - i < 256 ? n - i : 256; INST[line]->render(seat[s].mem, tmp, r, m); float a = (float)seat[s].gl, b = (float)seat[s].gr; for (int k = 0; k < m; k++) { L[i + k] += a * tmp[k]; R[i + k] += b * tmp[k]; } } }
    if (body) body_run(L, R, n);
}
X(rk_l) float *rk_l(void) { return L; }
X(rk_r) float *rk_r(void) { return R; }
X(rk_curves) double *rk_curves(int n) { (void)n; return 0; }
