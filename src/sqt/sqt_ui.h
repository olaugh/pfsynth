/* sqt_ui.h - SQTracker's screen: a 640 x 480 pixel buffer and the editor behind it. Platform-free: the host
 * passes keys, typed characters, the mouse and the time, shows the pixels, and does what the callbacks ask
 * (audio, files). The same code runs in the native window and the web page. */
#ifndef SQT_UI_H
#define SQT_UI_H
#include <stdint.h>
#include "sqt_song.h"
#include "sqt_engine.h"

#define SQT_W 640
#define SQT_H 480

enum { SQT_K_UP = 256, SQT_K_DOWN, SQT_K_LEFT, SQT_K_RIGHT, SQT_K_PGUP, SQT_K_PGDN, SQT_K_HOME, SQT_K_END, SQT_K_TAB,
       SQT_K_ENTER, SQT_K_ESC, SQT_K_BACKSPACE, SQT_K_DELETE, SQT_K_INSERT, SQT_K_F1, SQT_K_F2, SQT_K_F3, SQT_K_F4,
       SQT_K_F5, SQT_K_F6, SQT_K_F7, SQT_K_F8, SQT_K_F9, SQT_K_F10, SQT_K_F11, SQT_K_F12 };
enum { SQT_MOD_SHIFT = 1, SQT_MOD_CTRL = 2, SQT_MOD_ALT = 4 };   /* CTRL: Control, or Command on a Mac */

typedef struct {
    void *ctx;
    void (*play)(void *ctx, const sqt_song *s, int mode, int pattern, int ord, int row);
    void (*stop)(void *ctx);
    void (*changed)(void *ctx, const sqt_song *s);          /* any edit: the engine follows while playing */
    void (*status)(void *ctx, sqt_status *st);
    void (*audition)(void *ctx, const sqt_song *s, int player, int note, int velocity);
    void (*audition_row)(void *ctx, const sqt_song *s, int ord, int row, int player);   /* an edit: the player's notes on that row, as
                                                                                         * they play there (technique, dynamic, marks) */
    void (*save)(void *ctx, const sqt_song *s, int save_as);
    void (*open)(void *ctx);
    void (*render)(void *ctx, const sqt_song *s);
    double (*cpu)(void *ctx);                               /* the audio thread's load, 0..1 (or < 0: unknown) */
    void (*pick)(void *ctx, int index);                     /* an entry of sqt_ui_browse's list chosen (-1: closed) */
} sqt_host;

typedef struct sqt_ui sqt_ui;
sqt_ui *sqt_ui_new(const sqt_host *host, sqt_song *song, int abgr);   /* abgr: pixel bytes R,G,B,A (a canvas) */
void sqt_ui_key(sqt_ui *ui, int key, int ch, int mods);   /* key: the US-layout key ('z', '2', ',', ...) or SQT_K_*;
                                                           * ch: the character it types (0 if none) */
void sqt_ui_mouse(sqt_ui *ui, int x, int y, int button, int down);   /* button 0 = move */
void sqt_ui_wheel(sqt_ui *ui, int dy);
void sqt_ui_tick(sqt_ui *ui, double seconds);               /* the time; once a frame */
void sqt_ui_draw(sqt_ui *ui, uint32_t *pixels);             /* 640 x 480 */
void sqt_ui_message(sqt_ui *ui, const char *msg);
void sqt_ui_progress(sqt_ui *ui, double p);                 /* a render in progress: 0..1, < 0 when finished */
void sqt_ui_set_file(sqt_ui *ui, const char *name);
void sqt_ui_song_loaded(sqt_ui *ui);                        /* the song was replaced: cursor home, undo cleared */
int sqt_ui_cursor_x(const sqt_ui *u);      /* the cursor cell: x << 8 | width, or -1 */
int  sqt_ui_dirty(const sqt_ui *ui);                        /* unsaved edits */
void sqt_ui_browse(sqt_ui *ui, const char *title, const char *labels);   /* a list to choose from (one entry a line): the song browser */
void sqt_ui_saved(sqt_ui *ui);

#endif
