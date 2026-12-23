/* sqt_wasm.c - SQTracker in the browser: one WebAssembly module, three uses (src/sqt/web):
 *   the page    the screen and the editor (sqtw_ui_*), its host callbacks imported from JavaScript (env.js_*)
 *   a worklet   the engine on the audio thread (sqtw_eng_*), fed the song as text
 *   a worker    the high-quality render (sqtw_ren_*)
 * The song travels between them as .sqt text; the engine's status as the raw sqt_status bytes (same module, same
 * layout). */
#include "sqt_ui.h"
#include <stdlib.h>
#include <string.h>
#define EXPORT(name) __attribute__((export_name(#name))) name
#define IMPORT(name) __attribute__((import_module("env"), import_name(#name))) name

void IMPORT(js_play)(int mode, int pattern, int ord, int row);
void IMPORT(js_stop)(void);
void IMPORT(js_changed)(void);
void IMPORT(js_audition)(int player, int note, int velocity);
void IMPORT(js_audition_row)(int ord, int row, int player);
void IMPORT(js_save)(int save_as);
void IMPORT(js_open)(void);
void IMPORT(js_render)(void);
double IMPORT(js_cpu)(void);
void IMPORT(js_pick)(int index);

static sqt_song song;                 /* the page's song, or the worklet's / worker's copy */
static sqt_ui *ui; static sqt_status status; static uint32_t pixels[SQT_W * SQT_H];
static char *text; static int text_len, text_cap;
static char err[200];

void *EXPORT(sqtw_alloc)(int n) { return malloc((size_t)n); }
void EXPORT(sqtw_free)(void *p) { free(p); }
static void song_to_text(void)
{
    int n = sqt_song_save(&song, 0, 0);
    if (n + 1 > text_cap) { free(text); text_cap = n + 4096; text = malloc((size_t)text_cap); }
    sqt_song_save(&song, text, text_cap); text_len = n;
}
const char *EXPORT(sqtw_text)(void) { song_to_text(); return text; }
int EXPORT(sqtw_text_len)(void) { return text_len; }
const char *EXPORT(sqtw_error)(void) { return err; }
int EXPORT(sqtw_status_size)(void) { return (int)sizeof(sqt_status); }

/* ---- the page ---- */
static void h_play(void *c, const sqt_song *s, int mode, int pat, int ord, int row) { (void)c; (void)s; js_play(mode, pat, ord, row); }
static void h_stop(void *c) { (void)c; js_stop(); }
static void h_changed(void *c, const sqt_song *s) { (void)c; (void)s; js_changed(); }
static void h_status(void *c, sqt_status *st) { (void)c; *st = status; }
static void h_audition(void *c, const sqt_song *s, int p, int note, int vel) { (void)c; (void)s; js_audition(p, note, vel); }
static void h_audition_row(void *c, const sqt_song *s, int ord, int row, int p) { (void)c; (void)s; js_audition_row(ord, row, p); }
static void h_save(void *c, const sqt_song *s, int as) { (void)c; (void)s; js_save(as); }
static void h_open(void *c) { (void)c; js_open(); }
static void h_render(void *c, const sqt_song *s) { (void)c; (void)s; js_render(); }
static double h_cpu(void *c) { (void)c; return js_cpu(); }
static void h_pick(void *c, int i) { (void)c; js_pick(i); }

void EXPORT(sqtw_ui_init)(void)
{
    sqt_demo_song(&song);
    sqt_host h = {0, h_play, h_stop, h_changed, h_status, h_audition, h_audition_row, h_save, h_open, h_render, h_cpu, h_pick};
    ui = sqt_ui_new(&h, &song, 1);
}
int EXPORT(sqtw_ui_load)(const char *t)            /* 0, or -1 (sqtw_error says why) */
{
    static sqt_song tmp; if (sqt_song_load(&tmp, t, err, sizeof err)) return -1;
    memcpy(&song, &tmp, sizeof song); sqt_ui_song_loaded(ui); return 0;
}
void EXPORT(sqtw_ui_key)(int key, int ch, int mods) { sqt_ui_key(ui, key, ch, mods); }
void EXPORT(sqtw_ui_mouse)(int x, int y, int b, int down) { sqt_ui_mouse(ui, x, y, b, down); }
void EXPORT(sqtw_ui_wheel)(int dy) { sqt_ui_wheel(ui, dy); }
sqt_status *EXPORT(sqtw_ui_status)(void) { return &status; }
uint32_t *EXPORT(sqtw_ui_frame)(double t) { sqt_ui_tick(ui, t); sqt_ui_draw(ui, pixels); return pixels; }
void EXPORT(sqtw_ui_message)(const char *m) { sqt_ui_message(ui, m); }
void EXPORT(sqtw_ui_browse)(const char *title, const char *labels) { sqt_ui_browse(ui, title, labels); }
void EXPORT(sqtw_ui_progress)(double p) { sqt_ui_progress(ui, p); }
void EXPORT(sqtw_ui_file)(const char *f) { sqt_ui_set_file(ui, f); }
int EXPORT(sqtw_ui_cursor)(void) { return sqt_ui_cursor_x(ui); }
int EXPORT(sqtw_ui_dirty)(void) { return sqt_ui_dirty(ui); }
void EXPORT(sqtw_ui_saved)(void) { sqt_ui_saved(ui); }
const char *EXPORT(sqtw_ui_title)(void) { return song.title; }

/* ---- the worklet ---- */
static sqt_engine *eng; static float *out; static int out_cap;
void EXPORT(sqtw_eng_init)(double sr) { eng = sqt_engine_new(sr); }
int EXPORT(sqtw_eng_song)(const char *t)
{
    static sqt_song tmp; if (sqt_song_load(&tmp, t, err, sizeof err)) return -1;
    memcpy(&song, &tmp, sizeof song); sqt_engine_song(eng, &song); return 0;
}
void EXPORT(sqtw_eng_play)(int mode, int pat, int ord, int row) { sqt_engine_play(eng, &song, mode, pat, ord, row); }
void EXPORT(sqtw_eng_stop)(void) { sqt_engine_stop(eng); }
void EXPORT(sqtw_eng_audition)(int p, int note, int vel) { sqt_engine_audition(eng, &song, p, note, vel); }
void EXPORT(sqtw_eng_audition_row)(int ord, int row, int p) { sqt_engine_audition_row(eng, &song, ord, row, p); }
int EXPORT(sqtw_eng_body)(int inst, const float *ir, int n) { return sqt_engine_body(eng, inst, ir, n); }
float *EXPORT(sqtw_eng_render)(int frames)
{
    if (frames > out_cap) { free(out); out_cap = frames; out = malloc(sizeof(float) * 2 * (size_t)frames); }
    sqt_engine_render(eng, out, frames); return out;
}
sqt_status *EXPORT(sqtw_eng_status)(void) { sqt_engine_status(eng, &status); return &status; }

/* ---- the render worker (bodies go to its engine first: sqtw_eng_init + sqtw_eng_body) ---- */
static sqt_render *ren;
int EXPORT(sqtw_ren_begin)(const char *t)
{
    static sqt_song tmp; if (sqt_song_load(&tmp, t, err, sizeof err)) return -1;
    memcpy(&song, &tmp, sizeof song); if (ren) sqt_render_free(ren); ren = sqt_render_begin(&song, 44100, eng); return 0;
}
double EXPORT(sqtw_ren_step)(void) { double p = 0; return sqt_render_step(ren, &p) ? 2.0 : p; }   /* 2 = done */
const float *EXPORT(sqtw_ren_buffer)(void) { return sqt_render_buffer(ren); }
int EXPORT(sqtw_ren_frames)(void) { return (int)sqt_render_frames(ren); }
double EXPORT(sqtw_ren_peak)(void) { return sqt_render_peak_db(ren); }
