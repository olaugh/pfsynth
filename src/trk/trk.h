/* PFTracker: a tracker for the pf_synth synthesizer and drum machine. Song model, text format, and the player; no platform code.
 * Every channel plays one note at a time (its earlier notes ring out their releases). A row's cell: note, instrument, volume, two effects. */
#ifndef TRK_H
#define TRK_H
#include "core/pf_synth.h"
#include "core/pf_acid.h"
#include "core/pf_reverb.h"
#include "core/pf_sampler.h"
#include "core/pf_turntable.h"
#define TRK_CH 16
#define TRK_ROWS 256
#define TRK_PATS 100
#define TRK_ORD 256
#define TRK_INST 64
#define TRK_NONE 0
#define TRK_CUT 254
#define TRK_OFF 255
typedef struct { unsigned char note /* 0, MIDI + 1, CUT, OFF */, inst /* 0 = none */, vol /* 0..64, 255 = none */, fx[2] /* letter or 0 */, par[2]; } trk_cell;
#define TRK_VOL .75f   /* a note without a volume plays at 30 (hex) of 40, so there is room for accents */
typedef struct { int rows; trk_cell c[TRK_ROWS][TRK_CH]; } trk_pattern;
#define TRK_MAXPARAM 64
typedef struct { int kind /* 0 empty, else TRK_KINDS index + 1 */; char name[32]; float p[TRK_MAXPARAM]; } trk_inst;
typedef struct {
    char title[96]; float bpm; int speed /* ticks a row */, lpb, nch; float swing;
    float dl_rows, dl_fb, dl_tone, rv_size, rv_damp, ch_rate, master;
    int n_ord, restart; unsigned char ord[TRK_ORD]; trk_inst inst[TRK_INST+1]; trk_pattern pat[TRK_PATS];
} trk_song;
void trk_song_init(trk_song *s);
int trk_song_load(trk_song *s, const char *text, char *err, int cap);   /* 0, or -1 with err */

#define TRK_TAILS 4
#define TRK_KEYS 10
#define TRK_SCOPE 128
typedef struct { int on, kind, inst; unsigned serial; float hand, time; int held; union { pf_synth_voice synth; pf_drum_voice drum; pf_acid_voice acid; pf_sampler_voice smp; pf_turntable_voice deck; } u; } trk_voice;
/* An instrument kind: what a new instrument has to provide. Add one: its voice to the union above, its functions and one line to TRK_KINDS
 * (trk_kinds.c). Its parameter table ends with the PC_N mixer settings; the song file, editor and sliders follow from the table. */
typedef struct { float note, vel, from /* glide start or < 0 */; double sr, step /* seconds of the row, 0 = hold: the next row slides */; unsigned seed; float off /* 0..1: begin this far in */; int back; double row; } trk_start;
typedef struct {
    const char *id, *label; const pf_param *par; int npar, mono /* one voice a channel, retriggered in place */, kick /* starts can duck the others */;
    void (*start)(trk_voice *v, const float *p, const trk_start *s); void (*legato)(trk_voice *v, const float *p, const trk_start *s); void (*release)(trk_voice *v, const float *p);
    void (*choke)(trk_voice *v, const float *p, const float *newp) /* another note of the same kind began on any channel, or 0 */;
    void (*run)(trk_voice *v, const float *p, float bend, float cut_oct, float res, float *L, float *R, int n);   /* additive; clears v->on when silent */
} trk_kind;
extern const trk_kind TRK_KINDS[]; extern const int TRK_NKINDS;
typedef struct {
    int inst, cur, delay, cut, retrig, gl_on, muted; float note, vol, pan, bend, target, glide, slide, vslide, cut_oct, cut_slide, res, vib_r, vib_d, arp1, arp2, send_d, send_r, v0, gz, hand, time, kill; int held, k_on, k_off, k_at; double vph; trk_cell pend;
    unsigned char mem[128]; trk_voice v[TRK_TAILS];
} trk_chan;
typedef struct {
    int playing, order, pattern, row, nch, cpu_voices; float peak[2], level[TRK_CH]; int inst[TRK_CH]; float note[TRK_CH]; float scope[TRK_CH][TRK_SCOPE]; int loops;
} trk_status;
typedef struct {
    double sr; int mode /* 0 stopped, 1 song, 2 pattern */, ord, pat, row, tick, nord, nrow, looped, stop_at_end; double left; float bpm; int speed; unsigned serial, rng;
    trk_chan ch[TRK_CH]; trk_voice key[TRK_KEYS]; int keynote[TRK_KEYS];
    float duck, ducktgt; pf_reverb rv; float dl[2][1<<18], cb[2][4096]; int dp, cp; double cph; float dz[2], dh[2], dlen; float mz[2];
    trk_status st; int sp;
} trk_engine;
void trk_init(trk_engine *e, double sr);
void trk_play(trk_engine *e, const trk_song *s, int mode, int ord, int pat, int row);
void trk_stop(trk_engine *e, const trk_song *s);
void trk_setup(trk_engine *e, const trk_song *s);                       /* after the song's reverb settings change */
void trk_key(trk_engine *e, const trk_song *s, int inst, int note, float vel);   /* audition; vel 0 = release */
void trk_hand(trk_engine *e, int inst, int held, float speed);          /* a hand on the auditioned record: 1 = the record's own speed */
void trk_row(trk_engine *e, const trk_song *s, int pat, int row);        /* play one row, stopped */
void trk_render(trk_engine *e, const trk_song *s, float *out, int frames);   /* interleaved stereo */
#endif
