/* sqt_cli.c - SQTracker without its screen: render a song at high quality, or time the live engine.
 *
 *     sqtracker-render song.sqt out.wav        the high-quality render (24-bit stereo, 44.1 kHz)
 *     sqtracker-render --bench song.sqt        live engine speed (x real time) and compile + swap times
 *     sqtracker-render --demo out.sqt          write the built-in demo song */
#include "sqt_hostio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static sqt_song song;

static int load(const char *path)
{
    char err[200]; char *txt = sqt_read_file(path, 0);
    if (!txt) { fprintf(stderr, "cannot read %s\n", path); return -1; }
    if (sqt_song_load(&song, txt, err, sizeof err)) { fprintf(stderr, "%s: %s\n", path, err); free(txt); return -1; }
    free(txt); return 0;
}

int main(int argc, char **argv)
{
    char msg[200]; const double sr = 44100;
    if (argc == 3 && !strcmp(argv[1], "--demo")) {
        sqt_demo_song(&song); int n = sqt_song_save(&song, 0, 0); char *b = malloc((size_t)n + 1); sqt_song_save(&song, b, n + 1);
        return sqt_write_file(argv[2], b, n);
    }
    if (argc >= 5 && !strcmp(argv[1], "--tuning")) {           /* --tuning equal|pure|good|typical|loose in.sqt out.sqt [seed]: the preset applied to a song file */
        static sqt_song tsong; char err[200]; char *t = sqt_read_file(argv[3], 0); if (!t || sqt_song_load(&tsong, t, err, sizeof err)) { fprintf(stderr, "%s\n", t ? err : "unreadable"); return 1; }
        int k = !strncmp(argv[2], "eq", 2) ? 0 : !strncmp(argv[2], "pu", 2) ? 1 : !strncmp(argv[2], "go", 2) ? 2 : !strncmp(argv[2], "ty", 2) ? 3 : 4;
        unsigned seed = argc > 5 ? (unsigned)atoi(argv[5]) : 0; if (argc <= 5) for (const char *q = tsong.title; *q; q++) seed = seed * 31 + (unsigned char)*q;   /* by default the title picks the draw */
        sqt_tuning_preset(&tsong, k, seed); int n = sqt_song_save(&tsong, 0, 0); char *b = malloc((size_t)n + 1); sqt_song_save(&tsong, b, n + 1);
        return sqt_write_file(argv[4], b, n);
    }
    if (argc == 3 && !strcmp(argv[1], "--bench")) {
        if (load(argv[2])) return 1;
        sqt_engine *e = sqt_engine_new(sr); sqt_load_bodies(e, 0, msg, sizeof msg); printf("%s\n", msg);
        double t0 = now(); sqt_engine_play(e, &song, SQT_PLAY_SONG, 0, 0, 0); double tp = now() - t0;
        double dur = sqt_engine_duration(e); static float buf[2 * 512]; long frames = (long)(dur * sr);
        t0 = now(); for (long i = 0; i < frames; i += 512) sqt_engine_render(e, buf, 512); double tr = now() - t0;
        sqt_engine_play(e, &song, SQT_PLAY_SONG, 0, 0, 0); for (int i = 0; i < 200; i++) sqt_engine_render(e, buf, 512);
        t0 = now(); for (int k = 0; k < 20; k++) sqt_engine_song(e, &song); double ts = (now() - t0) / 20;
        printf("%.1f s of music: live engine %.1fx real time (%.1f%% of a core); start %.1f ms; an edit (compile + swap) %.2f ms\n",
               dur, dur / tr, 100 * tr / dur, 1e3 * tp, 1e3 * ts);
        sqt_engine_free(e); return 0;
    }
    if (argc != 3) { fprintf(stderr, "usage: %s song.sqt out.wav | --bench song.sqt | --demo out.sqt\n", argv[0]); return 2; }
    if (load(argv[1])) return 1;
    sqt_engine *bodies = sqt_engine_new(sr); sqt_load_bodies(bodies, 0, msg, sizeof msg); printf("%s\n", msg);
    double t0 = now(); sqt_render *r = sqt_render_begin(&song, sr, bodies); double pr = 0; int last = -1;
    while (!sqt_render_step(r, &pr)) { int pc = (int)(pr * 100); if (pc / 10 != last) { printf("\r%3d%%", pc); fflush(stdout); last = pc / 10; } }
    long n = sqt_render_frames(r); double el = now() - t0;
    if (sqt_wav_write24(argv[2], sqt_render_buffer(r), n, (int)sr)) { fprintf(stderr, "cannot write %s\n", argv[2]); return 1; }
    printf("\r%s: %.1f s, rendered in %.1f s (%.1fx real time), peak before normalizing %.1f dBFS\n", argv[2], n / sr, el, n / sr / el, sqt_render_peak_db(r));
    sqt_render_free(r); sqt_engine_free(bodies); return 0;
}
