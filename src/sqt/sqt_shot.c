/* sqt_shot.c - SQTracker's screen without a window: drives the UI (keys as arguments), plays the engine offline for
 * a while, writes the frame as a PPM. For checking the screen while developing.
 *     sqt-shot out.ppm [song.sqt] [--play SECONDS] [--keys "esc,down,down,f1"] */
#include "sqt_ui.h"
#include "sqt_hostio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static sqt_engine *E; static sqt_song S;
static void h_play(void *c, const sqt_song *s, int m, int p, int o, int r) { (void)c; sqt_engine_play(E, s, m, p, o, r); }
static void h_stop(void *c) { (void)c; sqt_engine_stop(E); }
static void h_changed(void *c, const sqt_song *s) { (void)c; sqt_engine_song(E, s); }
static void h_status(void *c, sqt_status *st) { (void)c; sqt_engine_status(E, st); }
static void h_aud(void *c, const sqt_song *s, int p, int n, int v) { (void)c; sqt_engine_audition(E, s, p, n, v); }
static void h_arow(void *c, const sqt_song *s, int o, int r, int p) { (void)c; sqt_engine_audition_row(E, s, o, r, p); }
static double h_cpu(void *c) { (void)c; return .08; }
static int keyname(const char *k, int *mods)
{
    *mods = 0; while (!strncmp(k, "ctrl+", 5) || !strncmp(k, "shift+", 6) || !strncmp(k, "alt+", 4)) { if (k[0] == 'c') { *mods |= SQT_MOD_CTRL; k += 5; } else if (k[0] == 'a') { *mods |= SQT_MOD_ALT; k += 4; } else { *mods |= SQT_MOD_SHIFT; k += 6; } }
    static const char *N[] = {"up", "down", "left", "right", "pgup", "pgdn", "home", "end", "tab", "enter", "esc", "bs", "del", "ins", "f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8"};
    for (int i = 0; i < 22; i++) if (!strcmp(k, N[i])) return SQT_K_UP + i;
    if (!strcmp(k, "space")) return ' ';
    if (!strcmp(k, "comma")) return ',';
    return (unsigned char)k[0];
}
int main(int argc, char **argv)
{
    char msg[200]; E = sqt_engine_new(44100); sqt_load_bodies(E, 0, msg, sizeof msg); sqt_demo_song(&S);
    double play = 0; const char *keys = 0;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--play") && i + 1 < argc) play = atof(argv[++i]);
        else if (!strcmp(argv[i], "--keys") && i + 1 < argc) keys = argv[++i];
        else { char err[200]; char *t = sqt_read_file(argv[i], 0); if (!t || sqt_song_load(&S, t, err, sizeof err)) { fprintf(stderr, "%s: %s\n", argv[i], t ? err : "unreadable"); return 1; } free(t); }
    }
    sqt_host h = {0, h_play, h_stop, h_changed, h_status, h_aud, h_arow, 0, 0, 0, h_cpu};
    sqt_ui *ui = sqt_ui_new(&h, &S, 0); static uint32_t px[SQT_W * SQT_H]; static float buf[2 * 44100]; double t = 0;
    if (keys) { char k[512]; snprintf(k, sizeof k, "%s", keys); for (char *tok = strtok(k, ","); tok; tok = strtok(0, ",")) {
        if (!strncmp(tok, "wait", 4)) { double w = atof(tok + 4); for (double x = 0; x < w; x += .05) { sqt_engine_render(E, buf, 2205); t += .05; sqt_ui_tick(ui, t); } continue; }
        int m, c = keyname(tok, &m); int ch = c < 256 ? c : 0; if (m & SQT_MOD_SHIFT && ch >= 'a' && ch <= 'z') ch -= 32;
        if (!strncmp(tok, "char:", 5)) { c = tok[5]; ch = tok[5]; m = 0; }
        sqt_ui_key(ui, c, ch, m); t += .3; sqt_ui_tick(ui, t); } }
    for (double x = 0; x < play; x += .05) { sqt_engine_render(E, buf, 2205); t += .05; sqt_ui_tick(ui, t); }
    sqt_ui_tick(ui, t); sqt_ui_draw(ui, px);
    FILE *f = fopen(argv[1], "wb"); fprintf(f, "P6\n%d %d\n255\n", SQT_W, SQT_H);
    for (int i = 0; i < SQT_W * SQT_H; i++) { unsigned char rgb[3] = {(unsigned char)(px[i] >> 16), (unsigned char)(px[i] >> 8), (unsigned char)px[i]}; fwrite(rgb, 1, 3, f); }
    fclose(f); return 0;
}
