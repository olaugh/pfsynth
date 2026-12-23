/* sqt_main.c - SQTracker, the native program (SDL3): a window showing the 640 x 480 screen (scaled), the engine in
 * SDL's audio callback, open / save dialogs, high-quality renders on a thread.
 *
 *     sqtracker [song.sqt]          (no song: the built-in demo) */
#include <SDL3/SDL.h>
#include "sqt_ui.h"
#include "sqt_hostio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>

#define SR 44100
static struct {
    SDL_Window *win; SDL_Renderer *ren; SDL_Texture *tex; SDL_AudioStream *stream;
    sqt_engine *e; sqt_ui *ui; sqt_song song; char path[1024];
    double cpu; float buf[2 * 8192];
    SDL_Mutex *lock; char pending_open[1024], pending_save[1024]; int want_open, want_save;
    SDL_Thread *render_thread; SDL_AtomicInt render_done; double render_progress; char render_msg[300];
    sqt_song render_song;
} app;

static void SDLCALL audio_cb(void *ud, SDL_AudioStream *s, int additional, int total)
{
    (void)ud; (void)total;
    Uint64 t0 = SDL_GetTicksNS();
    int frames = additional / 8;
    while (frames > 0) {
        int n = frames > 4096 ? 4096 : frames; sqt_engine_render(app.e, app.buf, n);
        SDL_PutAudioStreamData(s, app.buf, n * 8); frames -= n;
        double load = (double)(SDL_GetTicksNS() - t0) / (n * 1e9 / SR); app.cpu += (load - app.cpu) * .1; t0 = SDL_GetTicksNS();
    }
}

static void lock(void) { SDL_LockAudioStream(app.stream); }
static void unlock(void) { SDL_UnlockAudioStream(app.stream); }
static void h_play(void *c, const sqt_song *s, int mode, int pat, int ord, int row) { (void)c; lock(); sqt_engine_play(app.e, s, mode, pat, ord, row); unlock(); }
static void h_stop(void *c) { (void)c; lock(); sqt_engine_stop(app.e); unlock(); }
static void h_changed(void *c, const sqt_song *s) { (void)c; lock(); sqt_engine_song(app.e, s); unlock(); }
static void h_status(void *c, sqt_status *st) { (void)c; lock(); sqt_engine_status(app.e, st); unlock(); }
static void h_audition(void *c, const sqt_song *s, int p, int note, int vel) { (void)c; lock(); sqt_engine_audition(app.e, s, p, note, vel); unlock(); }
static void h_audition_row(void *c, const sqt_song *s, int ord, int row, int p) { (void)c; lock(); sqt_engine_audition_row(app.e, s, ord, row, p); unlock(); }
static double h_cpu(void *c) { (void)c; return app.cpu; }

static const char *base_name(const char *p) { const char *b = strrchr(p, '/'); return b ? b + 1 : p; }
static void set_title(void)
{
    char t[1200]; snprintf(t, sizeof t, "SQTracker - %s", app.path[0] ? base_name(app.path) : "untitled");
    SDL_SetWindowTitle(app.win, t); sqt_ui_set_file(app.ui, app.path[0] ? base_name(app.path) : "");
}
static int save_to(const char *path)
{
    int n = sqt_song_save(&app.song, 0, 0); char *b = malloc((size_t)n + 1); sqt_song_save(&app.song, b, n + 1);
    int r = sqt_write_file(path, b, n); free(b);
    char m[1200]; snprintf(m, sizeof m, r ? "could not write %s" : "saved %s", base_name(path)); sqt_ui_message(app.ui, m);
    if (!r) { snprintf(app.path, sizeof app.path, "%s", path); sqt_ui_saved(app.ui); set_title(); }
    return r;
}
static int open_path(const char *path)
{
    long n; char *t = sqt_read_file(path, &n), err[200], m[1300];
    if (!t) { snprintf(m, sizeof m, "could not read %s", path); sqt_ui_message(app.ui, m); return -1; }
    static sqt_song tmp; int r = sqt_song_load(&tmp, t, err, sizeof err); free(t);
    if (r) { snprintf(m, sizeof m, "%s: %s", base_name(path), err); sqt_ui_message(app.ui, m); return -1; }
    lock(); sqt_engine_stop(app.e); unlock();
    memcpy(&app.song, &tmp, sizeof tmp); snprintf(app.path, sizeof app.path, "%s", path);
    sqt_ui_song_loaded(app.ui); lock(); sqt_engine_song(app.e, &app.song); unlock(); set_title();
    snprintf(m, sizeof m, "opened %s", base_name(path)); sqt_ui_message(app.ui, m); return 0;
}

static const SDL_DialogFileFilter FILTERS[] = {{"SQTracker songs", "sqt"}, {"All files", "*"}};
static void SDLCALL open_cb(void *ud, const char *const *files, int filter)
{
    (void)ud; (void)filter; if (!files || !files[0]) return;
    SDL_LockMutex(app.lock); snprintf(app.pending_open, sizeof app.pending_open, "%s", files[0]); app.want_open = 1; SDL_UnlockMutex(app.lock);
}
static void SDLCALL save_cb(void *ud, const char *const *files, int filter)
{
    (void)ud; (void)filter; if (!files || !files[0]) return;
    SDL_LockMutex(app.lock); snprintf(app.pending_save, sizeof app.pending_save, "%s", files[0]); app.want_save = 1; SDL_UnlockMutex(app.lock);
}
/* the song browser: a folder's subfolders and songs (by title), "..", and the system's dialog */
static char bdir[1024]; static char bent[512][1024]; static int bkind[512], bcount;   /* kind: 0 file, 1 folder, 2 parent, 3 other */
static int cmpname(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }
static void song_title(const char *path, char *out, int cap)
{
    FILE *f = fopen(path, "rb"); out[0] = 0; if (!f) return; char line[256];
    for (int k = 0; k < 12 && fgets(line, sizeof line, f); k++) if (!strncmp(line, "title ", 6)) { line[strcspn(line, "\r\n")] = 0; snprintf(out, (size_t)cap, "%s", line + 6); break; }
    fclose(f);
}
static void browse(const char *dir)
{
    char real[1024]; if (!realpath(dir, real)) snprintf(real, sizeof real, "%s", dir); snprintf(bdir, sizeof bdir, "%s", real);
    DIR *d = opendir(bdir); if (!d) { sqt_ui_message(app.ui, "cannot read that folder"); return; }
    static char dirs[512][256], files[512][256]; int nd = 0, nf = 0; struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char full[1300]; snprintf(full, sizeof full, "%s/%s", bdir, e->d_name); struct stat st; if (stat(full, &st)) continue;
        if (S_ISDIR(st.st_mode) && nd < 512) snprintf(dirs[nd++], 256, "%s", e->d_name);
        else if (strlen(e->d_name) > 4 && !strcmp(e->d_name + strlen(e->d_name) - 4, ".sqt") && nf < 512) snprintf(files[nf++], 256, "%s", e->d_name);
    }
    closedir(d); qsort(dirs, (size_t)nd, 256, cmpname); qsort(files, (size_t)nf, 256, cmpname);
    static char labels[512 * 140]; int n = 0; bcount = 0; labels[0] = 0;
    #define ENT(kind, path, ...) do { if (bcount < 512) { snprintf(bent[bcount], 1024, "%s", path); bkind[bcount++] = kind; n += snprintf(labels + n, sizeof labels - n, __VA_ARGS__); } } while (0)
    if (strcmp(bdir, "/")) ENT(2, "..", "../\n");
    for (int i = 0; i < nd; i++) { char full[1300]; snprintf(full, sizeof full, "%s/%s", bdir, dirs[i]); ENT(1, full, "%s/\n", dirs[i]); }
    for (int i = 0; i < nf; i++) { char full[1300], t[200]; snprintf(full, sizeof full, "%s/%s", bdir, files[i]); song_title(full, t, sizeof t); ENT(0, full, "%s\n", t[0] ? t : files[i]); }
    ENT(3, "", "[Other location...]\n");
    #undef ENT
    if (n && labels[n - 1] == '\n') labels[n - 1] = 0;
    char title[1200]; snprintf(title, sizeof title, "Open: %s", bdir); sqt_ui_browse(app.ui, title, labels);
}
static void h_pick(void *c, int i)
{
    (void)c; if (i < 0 || i >= bcount) return;
    if (bkind[i] == 0) open_path(bent[i]);
    else if (bkind[i] == 1) browse(bent[i]);
    else if (bkind[i] == 2) { char up[1100]; snprintf(up, sizeof up, "%s/..", bdir); browse(up); }
    else SDL_ShowOpenFileDialog(open_cb, 0, app.win, FILTERS, 2, bdir, false);
}
static void h_open(void *c)
{
    (void)c; char dir[1024];
    if (app.path[0]) { snprintf(dir, sizeof dir, "%s", app.path); char *sl = strrchr(dir, '/'); if (sl) *sl = 0; else strcpy(dir, "."); }
    else { static const char *cands[] = {"src/sqt/songs", "../src/sqt/songs", "../../src/sqt/songs", "."}; struct stat st; int k = 0; while (k < 3 && (stat(cands[k], &st) || !S_ISDIR(st.st_mode))) k++; snprintf(dir, sizeof dir, "%s", cands[k]); }
    browse(dir);
}
static void h_save(void *c, const sqt_song *s, int as) { (void)c; (void)s; if (app.path[0] && !as) save_to(app.path); else SDL_ShowSaveFileDialog(save_cb, 0, app.win, FILTERS, 2, app.path[0] ? app.path : "quartet.sqt"); }

static int SDLCALL render_main(void *ud)
{
    (void)ud; sqt_render *r = sqt_render_begin(&app.render_song, SR, app.e); double p = 0;
    while (!sqt_render_step(r, &p)) app.render_progress = p;
    char out[1100];
    if (app.path[0]) { snprintf(out, sizeof out, "%s", app.path); char *dot = strrchr(out, '.'); if (dot && !strchr(dot, '/')) *dot = 0; strncat(out, ".wav", sizeof out - strlen(out) - 1); }
    else snprintf(out, sizeof out, "sqtracker-render.wav");
    int err = sqt_wav_write24(out, sqt_render_buffer(r), sqt_render_frames(r), SR);
    snprintf(app.render_msg, sizeof app.render_msg, err ? "could not write %s" : "rendered %s (%.0f s, 24-bit, peak normalized from %.1f dBFS)", out,
             (double)sqt_render_frames(r) / SR, sqt_render_peak_db(r));
    sqt_render_free(r); SDL_SetAtomicInt(&app.render_done, 1); return 0;
}
static void h_render(void *c, const sqt_song *s)
{
    (void)c; if (app.render_thread) return;
    memcpy(&app.render_song, s, sizeof *s); app.render_progress = 0; SDL_SetAtomicInt(&app.render_done, 0);
    sqt_ui_progress(app.ui, 0); app.render_thread = SDL_CreateThread(render_main, "render", 0);
}

static int us_key(SDL_Scancode sc)          /* the US-layout key at this position (the piano keys are positions) */
{
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) return 'a' + (sc - SDL_SCANCODE_A);
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) return '1' + (sc - SDL_SCANCODE_1);
    switch (sc) {
    case SDL_SCANCODE_0: return '0'; case SDL_SCANCODE_COMMA: return ','; case SDL_SCANCODE_PERIOD: return '.'; case SDL_SCANCODE_SLASH: return '/';
    case SDL_SCANCODE_SEMICOLON: return ';'; case SDL_SCANCODE_LEFTBRACKET: return '['; case SDL_SCANCODE_RIGHTBRACKET: return ']';
    case SDL_SCANCODE_GRAVE: return '`'; case SDL_SCANCODE_MINUS: return '-'; case SDL_SCANCODE_EQUALS: return '='; case SDL_SCANCODE_APOSTROPHE: return '\'';
    case SDL_SCANCODE_SPACE: return ' ';
    case SDL_SCANCODE_UP: return SQT_K_UP; case SDL_SCANCODE_DOWN: return SQT_K_DOWN; case SDL_SCANCODE_LEFT: return SQT_K_LEFT; case SDL_SCANCODE_RIGHT: return SQT_K_RIGHT;
    case SDL_SCANCODE_PAGEUP: return SQT_K_PGUP; case SDL_SCANCODE_PAGEDOWN: return SQT_K_PGDN; case SDL_SCANCODE_HOME: return SQT_K_HOME; case SDL_SCANCODE_END: return SQT_K_END;
    case SDL_SCANCODE_TAB: return SQT_K_TAB; case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return SQT_K_ENTER; case SDL_SCANCODE_ESCAPE: return SQT_K_ESC;
    case SDL_SCANCODE_BACKSPACE: return SQT_K_BACKSPACE; case SDL_SCANCODE_DELETE: return SQT_K_DELETE; case SDL_SCANCODE_INSERT: return SQT_K_INSERT;
    default: break;
    }
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) return SQT_K_F1 + (sc - SDL_SCANCODE_F1);
    return 0;
}
static int typed(SDL_Keycode k, int shift)   /* the character a key types (US shift pairs for the symbols) */
{
    if (k >= 'a' && k <= 'z') return shift ? k - 32 : (int)k;
    if (k < 32 || k > 126) return 0;
    if (!shift) return (int)k;
    static const char *a = "1234567890-=[];',./`", *b = "!@#$%^&*()_+{}:\"<>?~"; const char *p = strchr(a, (int)k);
    return p ? b[p - a] : (int)k;
}

int main(int argc, char **argv)
{
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    app.e = sqt_engine_new(SR); app.lock = SDL_CreateMutex();
    char msg[200]; sqt_load_bodies(app.e, 0, msg, sizeof msg);
    sqt_demo_song(&app.song);
    sqt_host h = {0, h_play, h_stop, h_changed, h_status, h_audition, h_audition_row, h_save, h_open, h_render, h_cpu, h_pick};
    app.ui = sqt_ui_new(&h, &app.song, 0);
    if (!SDL_CreateWindowAndRenderer("SQTracker", 1280, 960, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &app.win, &app.ren)) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_SetRenderLogicalPresentation(app.ren, SQT_W, SQT_H, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_SetRenderVSync(app.ren, 1);
    app.tex = SDL_CreateTexture(app.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SQT_W, SQT_H);
    SDL_SetTextureScaleMode(app.tex, SDL_SCALEMODE_NEAREST);
    SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, SR};
    app.stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, audio_cb, 0);
    if (!app.stream) { fprintf(stderr, "audio: %s\n", SDL_GetError()); return 1; }
    SDL_ResumeAudioStreamDevice(app.stream);
    if (argc > 1) open_path(argv[1]); else { set_title(); sqt_ui_message(app.ui, msg); }
    static uint32_t pixels[SQT_W * SQT_H]; int quit = 0;
    while (!quit) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
            case SDL_EVENT_QUIT:
                if (sqt_ui_dirty(app.ui)) {
                    const SDL_MessageBoxButtonData bt[3] = {{SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Save"}, {0, 2, "Discard"}, {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel"}};
                    const SDL_MessageBoxData md = {SDL_MESSAGEBOX_WARNING, app.win, "SQTracker", "The song has unsaved edits.", 3, bt, 0}; int which = 0;
                    SDL_ShowMessageBox(&md, &which);
                    if (which == 1) { if (app.path[0]) { if (!save_to(app.path)) quit = 1; } else h_save(0, &app.song, 1); }
                    else if (which == 2) quit = 1;
                } else quit = 1;
                break;
            case SDL_EVENT_KEY_DOWN: {
                int mods = (ev.key.mod & SDL_KMOD_SHIFT ? SQT_MOD_SHIFT : 0) | (ev.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI) ? SQT_MOD_CTRL : 0) | (ev.key.mod & SDL_KMOD_ALT ? SQT_MOD_ALT : 0);
                int k = us_key(ev.key.scancode); if (k) sqt_ui_key(app.ui, k, typed(ev.key.key, mods & SQT_MOD_SHIFT), mods);
                break; }
            case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP:
                SDL_ConvertEventToRenderCoordinates(app.ren, &ev);
                sqt_ui_mouse(app.ui, (int)ev.button.x, (int)ev.button.y, ev.button.button == SDL_BUTTON_RIGHT ? 3 : 1, ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN); break;
            case SDL_EVENT_MOUSE_WHEEL: sqt_ui_wheel(app.ui, ev.wheel.y > 0 ? -1 : ev.wheel.y < 0 ? 1 : 0); break;
            case SDL_EVENT_DROP_FILE: if (ev.drop.data) open_path(ev.drop.data); break;
            }
        }
        SDL_LockMutex(app.lock);
        if (app.want_open) { app.want_open = 0; char p[1024]; snprintf(p, sizeof p, "%s", app.pending_open); SDL_UnlockMutex(app.lock); open_path(p); SDL_LockMutex(app.lock); }
        if (app.want_save) { app.want_save = 0; char p[1024]; snprintf(p, sizeof p, "%s", app.pending_save); SDL_UnlockMutex(app.lock);
            if (!strchr(base_name(p), '.')) strncat(p, ".sqt", sizeof p - strlen(p) - 1); save_to(p); SDL_LockMutex(app.lock); }
        SDL_UnlockMutex(app.lock);
        if (app.render_thread) {
            if (SDL_GetAtomicInt(&app.render_done)) { SDL_WaitThread(app.render_thread, 0); app.render_thread = 0; sqt_ui_progress(app.ui, -1); sqt_ui_message(app.ui, app.render_msg); }
            else sqt_ui_progress(app.ui, app.render_progress);
        }
        sqt_ui_tick(app.ui, SDL_GetTicks() / 1000.0);
        sqt_ui_draw(app.ui, pixels);
        SDL_UpdateTexture(app.tex, 0, pixels, SQT_W * 4);
        SDL_SetRenderDrawColor(app.ren, 0, 0, 0, 255); SDL_RenderClear(app.ren); SDL_RenderTexture(app.ren, app.tex, 0, 0); SDL_RenderPresent(app.ren);
    }
    if (app.render_thread) SDL_WaitThread(app.render_thread, 0);
    SDL_DestroyAudioStream(app.stream); SDL_Quit(); sqt_engine_free(app.e); return 0;
}
