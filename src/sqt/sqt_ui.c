/* sqt_ui.c - SQTracker's screen and editor (see sqt_ui.h).
 *
 * Layout (640 x 480): a title bar; the song panel (transport, files, song settings), the order list and the four
 * players (clef, name, instrument, a scope, the four strings showing where each sounding note is stopped and how
 * strongly it rings, level, mute / solo / body); then the pattern editor (or the help, or a player's settings);
 * a status line. Everything is drawn every frame from the song and the engine's status. */
#include "sqt_ui.h"
#include "sqt_font.h"
#include "sqt_string_view.h"
#include "../host/pf_instrument.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <strings.h>
#include <stdarg.h>

enum { C_BG, C_PANEL, C_HI, C_LO, C_TEXT, C_DIM, C_ACCENT, C_PATBG, C_BEAT, C_BAR, C_CURROW, C_CURCELL, C_PLAYROW,
       C_NOTE, C_BOW, C_DYN, C_ART, C_CMD, C_PAR, C_SEL, C_RED, C_GREEN, C_TITLE, C_BUTTON, C_PRESSED, C_P0, C_P1, C_P2, C_P3, NCOL };
static const unsigned RGB[NCOL] = {
    0x1d2129, 0x2c323d, 0x4a5366, 0x12151a, 0xe8e3d3, 0x5f6778, 0xe3a548, 0x0b0d11, 0x13171e, 0x1b2029, 0x232c42, 0x3b5793, 0x3d3518,
    0xefe8d4, 0xe8b25a, 0xec8a86, 0x9dd59d, 0x86bff2, 0xbdc6d8, 0x24443a, 0xd9534f, 0x6fbf73, 0x14171d, 0x384050, 0x252b35,
    0xe8b04a, 0xe07b53, 0xa98be0, 0x52b8c4};
#define PCOL(p) (C_P0 + (p))

enum { F_N0, F_N1, F_N2, F_BOW, F_DYN, F_ART, F_CMD, F_PAR, NF };
/* the pattern editor is set in the small 5 x 8 face: a note is a double-width letter, a wide accidental (two cells) and the
 * octave (25 pixels); then the bow, dynamic, marks, command and parameter, 154 pixels in all */
static const int FX[NF] = {1, 28, 55, 81, 87, 107, 119, 139}, FW[NF] = {25, 25, 25, 5, 19, 10, 20, 15};
#define TRACK_W 154      /* a player's channel (its param's last column is blank: the next separator sits there) */
#define TRACK_X0 24      /* the row column: its number, then its count (1 e & a) */
#define PAT_Y 184
#define ROWS_Y 198
#define NROWS 21      /* rows of the 6x12 views (help, player) */
#define ROW_H 11
#define PROWS 20                /* rows of the pattern editor */
#define UNDO 64
enum { V_PATTERN, V_HELP, V_PLAYER, V_BROWSE };

typedef struct { int x, y, w, h, id, arg; } hit;
#define MAXHIT 512   /* the main screen alone fills over 100; a dialog adds its buttons last */

struct sqt_ui {
    sqt_host h; sqt_song *s; uint32_t pal[NCOL]; uint32_t *px;
    int ord, row, track, field, edit, octave, step, follow, view, help_top, psel, prow, dkey, count;
    int lay_n, lay_row[64], lay_y[64], lay_h[64];
    char tmp[64];
    char btitle[128], *blabels; int bn, bsel, btop; char **bline; char btype[24]; double btype_t;   /* the browser */      /* the pattern rows drawn this frame: row, top, height (for the mouse) */   /* count: rows labelled 1 e & a */   /* dkey: the key the row being drawn is written in */
    int sel, sr0, st0, sr1, st1; sqt_cell *clip; int clip_r, clip_t;
    char tb[8]; int tl; double tlast; int trow, ttrack, tfield, tord;
    int prompting; char pbuf[64]; char hist[8][64]; int nhist, hpos;   /* the slash-command prompt */
    sqt_pattern *undo; int undo_pat[UNDO], undo_n, undo_head;
    char msg[160]; double msg_t, now; char file[96];
    sqt_status st; double progress; int dirty, confirm_new;
    int texting; char *text_dst; int text_cap; char text[64]; int text_act;   /* text_act: 1 = the row inspector's entry */
    int insp, isel, insp_auto;                       /* insp_auto: opened by typing a command name: closes after it */                                  /* the row inspector: every command at the cursor row (the overflow view) */
    unsigned char tcmd0; unsigned short tpar0;       /* the cell's command before a command name was typed */
    sqt_xcmd *clip_x; int clip_nx, clip_ens;
    hit hits[MAXHIT]; int nhit; int pressed_id, pressed_arg;
    int modal, mplayer, mshift, mout, mlow, mhigh;   /* the out-of-range dialog after an instrument change */
};
/* the playable range (MIDI) of each instrument: its lowest open string to about three octaves above the top string's open pitch */
static const int RANGE_LO[SQT_NINST] = {55, 48, 36, 28}, RANGE_HI[SQT_NINST] = {103, 91, 84, 67};

/* ---- pixels ---- */
static uint32_t pack(unsigned rgb, int abgr) { unsigned r = rgb >> 16 & 255, g = rgb >> 8 & 255, b = rgb & 255; return abgr ? 0xff000000u | b << 16 | g << 8 | r : 0xff000000u | r << 16 | g << 8 | b; }
static void rect(sqt_ui *u, int x, int y, int w, int h, int c)
{
    if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; } if (x + w > SQT_W) w = SQT_W - x; if (y + h > SQT_H) h = SQT_H - y;
    for (int j = 0; j < h; j++) { uint32_t *p = u->px + (y + j) * SQT_W + x; for (int i = 0; i < w; i++) p[i] = u->pal[c]; }
}
static void pset(sqt_ui *u, int x, int y, int c) { if (x >= 0 && y >= 0 && x < SQT_W && y < SQT_H) u->px[y * SQT_W + x] = u->pal[c]; }
static void blend(sqt_ui *u, int x, int y, int c, double a)
{
    if (x < 0 || y < 0 || x >= SQT_W || y >= SQT_H || a <= 0) return; if (a > 1) a = 1;
    uint32_t d = u->px[y * SQT_W + x], s = u->pal[c], o = 0xff000000u;
    for (int k = 0; k < 24; k += 8) { double v = (d >> k & 255) * (1 - a) + (s >> k & 255) * a; o |= (uint32_t)(v + .5) << k; }
    u->px[y * SQT_W + x] = o;
}
static void bevel(sqt_ui *u, int x, int y, int w, int h, int up)
{
    rect(u, x, y, w, h, C_PANEL); rect(u, x, y, w, 1, up ? C_HI : C_LO); rect(u, x, y, 1, h, up ? C_HI : C_LO);
    rect(u, x, y + h - 1, w, 1, up ? C_LO : C_HI); rect(u, x + w - 1, y, 1, h, up ? C_LO : C_HI);
}
static void glyph(sqt_ui *u, int x, int y, int ch, int c)
{
    const unsigned char *g = SQT_GLYPH[ch & 255];
    for (int j = 0; j < SQT_FH; j++) if (g[j]) for (int i = 0; i < SQT_FW; i++) if (g[j] >> (5 - i) & 1) pset(u, x + i, y + j, c);
}
static void sglyph(sqt_ui *u, int x, int y, int ch, int c)       /* the small face: 5 x 8 */
{
    const unsigned char *g = SQT_SMALL[ch & 255];
    for (int j = 0; j < SQT_SH; j++) if (g[j]) for (int i = 0; i < SQT_SW; i++) if (g[j] >> (4 - i) & 1) pset(u, x + i, y + j, c);
}
static void swide(sqt_ui *u, int x, int y, int which, int c)     /* a wide accidental: 10 x 8 */
{
    for (int j = 0; j < SQT_SH; j++) { unsigned short b = SQT_WIDE[which][j]; if (b) for (int i = 0; i < 10; i++) if (b >> (9 - i) & 1) pset(u, x + i, y + j, c); }
}
static void sletter(sqt_ui *u, int x, int y, int ch, int c)      /* a note's letter: the hand-drawn wide capital */
{
    if (ch < 'A' || ch > 'G') { sglyph(u, x, y, ch, c); return; }
    for (int j = 0; j < SQT_SH; j++) { unsigned short b = SQT_WLETTER[ch - 'A'][j]; if (b) for (int i = 0; i < 10; i++) if (b >> (9 - i) & 1) pset(u, x + i, y + j, c); }
}
/* a dynamic's letters: hand-drawn italics (x-height rows 4-8, f's ascender from row 2, descenders to row 10), kerned
 * pairwise so their slants nest: each letter as close to the last as keeps a pixel's gap (diagonal neighbours count) */
static const char DYN_LETTERS[] = "pmfszr";
static const char *const DYN_ROWS[6][SQT_SH] = {
    {"", "", "", "", "..###.", "..#..#", ".#...#", ".#..#.", ".###..", ".#....", "##...."},                    /* p */
    {"", "", "", "", ".####.##.", "..#..#..#", ".#..#..#.", ".#..#..#.", "#..#..##.", "", ""},              /* m */
    {"", "", "....##", "...#..", ".####.", "..#...", "..#...", "..#...", ".#....", ".#....", "#....."},       /* f */
    {"", "", "", "", "...###", "..#...", "...#..", "....#.", ".###..", "", ""},                               /* s */
    {"", "", "", "", "..####", "....#.", "...#..", "..#...", "####..", "", ""},                               /* z */
    {"", "", "", "", ".##.##", "..##..", ".#....", ".#....", "#.....", "", ""},                               /* r */
};
static int dyn_letter(int ch) { const char *p = strchr(DYN_LETTERS, ch); return ch && p ? (int)(p - DYN_LETTERS) : -1; }
static void dyn_span(int g, int j, int *lo, int *hi)
{
    const char *r = DYN_ROWS[g][j]; *lo = 99; *hi = -99;
    for (int i = 0; r[i]; i++) if (r[i] == '#') { if (i < *lo) *lo = i; *hi = i; }
}
static int dyn_kern(int a, int b)
{
    int off = 0;
    for (int j = 0; j < SQT_SH; j++) { int alo, ahi; dyn_span(a, j, &alo, &ahi); if (ahi < 0) continue;
        for (int k = j - 1; k <= j + 1; k++) { if (k < 0 || k >= SQT_SH) continue; int blo, bhi; dyn_span(b, k, &blo, &bhi);
            if (bhi >= 0 && ahi - blo + (k == j ? 2 : 1) > off) off = ahi - blo + (k == j ? 2 : 1); } }
    return off;
}
static int dyn_layout(const char *n, int *pos)        /* each letter's x, and the word's width */
{
    int x = 0, w = 0;
    for (int k = 0; n[k]; k++) { int g = dyn_letter(n[k]); if (g < 0) return 0;
        if (k) x += dyn_kern(dyn_letter(n[k - 1]), g);
        pos[k] = x; for (int j = 0; j < SQT_SH; j++) { int lo, hi; dyn_span(g, j, &lo, &hi); if (x + hi + 1 > w) w = x + hi + 1; } }
    return w;
}
static void sdyn(sqt_ui *u, int x, int y, int ch, int c)
{
    int g = dyn_letter(ch); if (g < 0) return;
    for (int j = 0; j < SQT_SH; j++) for (int i = 0; DYN_ROWS[g][j][i]; i++) if (DYN_ROWS[g][j][i] == '#') pset(u, x + i, y + j, c);
}
static int is_iv(const char *s, const char *start)  /* the Roman numeral IV, a word of its own */
{
    return s[0] == 'I' && s[1] == 'V' && !isalnum((unsigned char)s[2]) && (s == start || !isalnum((unsigned char)s[-1]));
}
static void iv_ligature(sqt_ui *u, int x, int y, int top, int c)   /* rows top..top+7 (UI face) or top..top+6 (pattern face) */
{
    int h = top == 1 ? 8 : 7, vb = h - 2;                  /* the V: arms down to its point over the last two rows */
    for (int j = 0; j < h; j++) {
        pset(u, x, y + top + j, c);
        int a = j < 3 ? 0 : j < vb ? 1 : 2;
        pset(u, x + 2 + a, y + top + j, c); pset(u, x + 6 - a, y + top + j, c);
    }
}
static int stext(sqt_ui *u, int x, int y, const char *t, int c)
{
    for (const char *s = t; *s; s++) { if (is_iv(s, t)) { iv_ligature(u, x, y, 2, c); x += 8; s++; continue; } sglyph(u, x, y, (unsigned char)*s, c); x += SQT_SW; }
    return x;
}
static int text(sqt_ui *u, int x, int y, const char *t, int c)
{
    for (const char *s = t; *s; s++) { if (is_iv(s, t)) { iv_ligature(u, x, y, 1, c); x += 8; s++; continue; } glyph(u, x, y, (unsigned char)*s, c); x += SQT_FW; }
    return x;
}
static int text_w(const char *t)                    /* the width text() draws */
{
    int w = 0; for (const char *s = t; *s; s++) { if (is_iv(s, t)) { w += 8; s++; } else w += SQT_FW; }
    return w;
}
static int textf(sqt_ui *u, int x, int y, int c, const char *fmt, ...) __attribute__((format(printf, 5, 6)));
static int textf(sqt_ui *u, int x, int y, int c, const char *fmt, ...)
{
    char b[256]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap); return text(u, x, y, b, c);
}
static void art24(sqt_ui *u, int x, int y, const char *const *rows, int c)
{
    for (int j = 0; j < 24; j++) for (int i = 0; i < 12; i++) if (rows[j][i] == '#') pset(u, x + i, y + j, c);
}
static __attribute__((unused)) void line(sqt_ui *u, int x0, int y0, int x1, int y1, int c)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) { pset(u, x0, y0, c); if (x0 == x1 && y0 == y1) break; int e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
}

/* ---- buttons: drawn and remembered for the mouse ---- */
enum { B_PLAY_SONG = 1, B_PLAY_PAT, B_STOP, B_EDIT, B_NEW, B_OPEN, B_SAVE, B_RENDER, B_FIELD_DEC, B_FIELD_INC, B_ORD, B_ORD_INS, B_ORD_DEL,
       B_BROWSE, B_COUNT, B_KEY, B_INSP, B_ILINE, B_MODAL_UP, B_MODAL_DOWN, B_MODAL_APPLY, B_MODAL_KEEP, B_MUTE, B_SOLO, B_BODY, B_VOL_DEC, B_VOL_INC, B_PAN_DEC, B_PAN_INC, B_INST, B_PLAYERVIEW, B_HELP, B_TITLE, B_FOLLOW };
static void addhit(sqt_ui *u, int x, int y, int w, int h, int id, int arg) { if (u->nhit < MAXHIT) u->hits[u->nhit++] = (hit){x, y, w, h, id, arg}; }
static void button(sqt_ui *u, int x, int y, int w, int h, const char *label, int lit, int id, int arg)
{
    int down = u->pressed_id == id && u->pressed_arg == arg;
    bevel(u, x, y, w, h, !down);
    if (lit) rect(u, x + 1, y + 1, w - 2, h - 2, C_PRESSED);
    int tw = text_w(label); text(u, x + (w - tw) / 2 + down, y + (h - SQT_FH) / 2 + down, label, lit ? C_ACCENT : C_TEXT);
    addhit(u, x, y, w, h, id, arg);
}

/* ---- song helpers ---- */
static int curpat(const sqt_ui *u) { return u->s->order[u->ord < u->s->n_order ? u->ord : 0]; }
static sqt_pattern *pat(sqt_ui *u) { return &u->s->pat[curpat(u)]; }
static sqt_cell *cur(sqt_ui *u) { return &pat(u)->cell[u->row][u->track]; }
static void say(sqt_ui *u, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void say(sqt_ui *u, const char *fmt, ...) { va_list ap; va_start(ap, fmt); vsnprintf(u->msg, sizeof u->msg, fmt, ap); va_end(ap); u->msg_t = u->now; }
static void changed(sqt_ui *u) { u->dirty = 1; if (u->h.changed) u->h.changed(u->h.ctx, u->s); }
static void snapshot(sqt_ui *u)
{
    int k = u->undo_head; memcpy(&u->undo[k], pat(u), sizeof(sqt_pattern)); u->undo_pat[k] = curpat(u);
    u->undo_head = (k + 1) % UNDO; if (u->undo_n < UNDO) u->undo_n++;
}
static void undo(sqt_ui *u)
{
    if (!u->undo_n) { say(u, "nothing to undo"); return; }
    u->undo_head = (u->undo_head + UNDO - 1) % UNDO; u->undo_n--;
    int p = u->undo_pat[u->undo_head]; memcpy(&u->s->pat[p], &u->undo[u->undo_head], sizeof(sqt_pattern));
    if (u->row >= u->s->pat[p].rows) u->row = u->s->pat[p].rows - 1;
    say(u, "undone (pattern %02d)", p); changed(u);
}
static int field_shown(const sqt_ui *u, int t, int f) { return f > F_N2 || f < u->s->player[t].voices_shown; }
static int fx(const sqt_ui *u, int t, int f)
{
    int hidden = SQT_VOICES - u->s->player[t].voices_shown, x = FX[f];
    if (f > F_N2) x -= (FX[F_N1] - FX[F_N0]) * hidden;
    return TRACK_X0 + t * TRACK_W + x;
}
static const char *dyn_name(int d) { return d > 0 && d < SQT_NDYN ? SQT_DYN_NAMES[d] : ""; }

/* ---- slash commands ---- */
typedef struct { const char *name, *args, *help; } scmd;
static const scmd SCMDS[] = {
    {"help", "", "the help screen (F1)"},
    {"tuning", "equal|pure|good|typical|loose [seed]", "every player's strings: pure fifths + a realistic spread of how well they were tuned (good +-1.5 cents, typical 3, loose 6)"},
    {"tune", "I|II|III|IV cents", "this player's string tuned that many cents from equal temperament (/tune I +3, /tune all 0)"},
    {"a4", "Hz", "concert pitch (440, 442 ...)"}, {"just", "on|off [all]", "double stops tuned pure (beatless thirds and sixths: just intonation) or equal-tempered; this player or all"},
    {"respell", "natural|sharp|flat|double-sharp|double-flat", "write the note (or the selection) with that accidental"},
    {"string", "I | II | III | IV | free", "the string the note (or the selection) is played on (Alt+1-4, Alt+0)"},
    {"key", "D | Bb | f# | Am | 2# | 3b | 0", "this pattern's key (on its first row), else a key change at the cursor row; spelling only"},
    {"modulate", "key", "a key change at the cursor row (the same arguments as /key)"},
    {"tempo", "20-400", "a tempo change at the cursor row (the whole quartet)"}, {"rit", "bpm", "from this row, the tempo glides to bpm by the pattern's end"},
    {"rub", "0-100", "rubato from this row: the tempo shaped as players shape it (arch in the bar, slowing into thin texture / fermatas / jumps, a ritardando into the end); 0 off"},
    {"fer", "beats", "a fermata: this row held that many beats more (2 if none)"}, {"sub", "N:M", "from this row, N rows take the time of M (3:2 triplets)"},
    {"row", "", "every command at this row, the ensemble's and each part's (Ctrl+Enter)"}, {"add", "command [value]", "another command for this part at this row"},
    {"flats", "", "in C major (no signature) black keys are written as flats"}, {"sharps", "", "in C major, black keys are written as sharps"},
    {"transpose", "semitones", "the note or the selection up (or down, negative)"},
    {"octave", "0-8", "the keyboard's octave"}, {"step", "0-16", "rows the cursor moves after a note"},
    {"dynrange", "0-0.5", "dB each velocity unit adds, for the written dynamics: 0 = the instruments' own response (p to f ~4 dB); 0.22 = about a real quartet's 10 dB"},
    {"bpm", "20-400", "the song's tempo"}, {"lpb", "1-48", "this pattern's lines (rows) per quarter note"}, {"rows", "1-256", "this pattern's length"},
    {"room", "0-100", "the room's level, %"}, {"title", "text", "the song's title"},
    {"name", "text", "this player's name"}, {"instrument", "violin|viola|cello|bass", "this player's instrument"},
    {"vol", "dB", "this player's volume"}, {"pan", "-100..100", "this player's place, left to right"},
    {"humanize", "0-100", "this player's timing and velocity scatter, %"}, {"columns", "1-3", "note columns shown for this player"},
    {"mute", "", "this player off / on"}, {"solo", "", "this player alone / with the others"}, {"body", "", "this player's body response off / on"},
    {"goto", "position [row]", "jump to an order position (and a row)"},
    {"play", "", "the song from this pattern"}, {"loop", "", "this pattern, over and over"}, {"stop", "", "stop playing"},
    {"follow", "", "the cursor follows playback / stays"}, {"reset", "", "this player's instrument settings back to factory"}, {"count", "", "the rows' count (1 e & a) beside their numbers, on / off (Ctrl+L, or click the row column header)"}, {"meter", "3/4 | 6/8 | 2/2 ...", "this pattern's time signature (on its first row), else a change at the cursor row"}, {"clear", "", "the selection (or this cell)"}, {"undo", "", "the last pattern edit"},
    {"new", "", "an empty song (asks twice)"}, {"open", "", "a song"}, {"save", "", "the song"}, {"saveas", "", "the song, under a new name"},
    {"render", "", "the song at high quality, as a WAV"},
};
#define NSCMD (int)(sizeof SCMDS / sizeof SCMDS[0])
static int scmd_matches(const char *w, int *first)   /* commands starting with w */
{
    int n = 0; size_t len = strlen(w);
    for (int i = 0; i < NSCMD; i++) if (!strncmp(SCMDS[i].name, w, len)) { if (!n && first) *first = i; n++; }
    return n;
}
static void audition_row(sqt_ui *u, int note_edit);
static void changed(sqt_ui *u);
static const char *ROMAN[5] = {"free", "I", "II", "III", "IV"};

static int count_out(sqt_ui *u, int p, int shift_oct)      /* the player's notes outside the range after a shift, in every pattern */
{
    int ins = u->s->player[p].instrument, n = 0;
    for (int q = 0; q < u->s->n_pat; q++) for (int r = 0; r < u->s->pat[q].rows; r++) for (int v = 0; v < SQT_VOICES; v++) {
        int x = u->s->pat[q].cell[r][p].note[v]; if (!x || x == SQT_OFF) continue; x += 12 * shift_oct;
        if (x < RANGE_LO[ins] || x > RANGE_HI[ins]) n++;
    }
    return n;
}
static void change_instrument(sqt_ui *u, int p, int k)
{
    sqt_player *pl = &u->s->player[p]; pl->instrument = k; pl->n_ovr = 0; changed(u);
    int out = count_out(u, p, 0); if (!out) return;
    int best = 0, bn = out; for (int d = 1; d <= 5; d++) for (int sg = -1; sg <= 1; sg += 2) { int c = count_out(u, p, sg * d); if (c < bn) { bn = c; best = sg * d; } }
    int low = 0, high = 0, ins = k;
    for (int q = 0; q < u->s->n_pat; q++) for (int r = 0; r < u->s->pat[q].rows; r++) for (int v = 0; v < SQT_VOICES; v++) {
        int x = u->s->pat[q].cell[r][p].note[v]; if (!x || x == SQT_OFF) continue; if (x < RANGE_LO[ins]) low++; else if (x > RANGE_HI[ins]) high++;
    }
    u->modal = 1; u->mplayer = p; u->mshift = best; u->mout = out; u->mlow = low; u->mhigh = high;
}
static void modal_apply(sqt_ui *u)
{
    int p = u->mplayer, sh = u->mshift; u->modal = 0;
    if (!sh) return;
    for (int q = 0; q < u->s->n_pat; q++) for (int r = 0; r < u->s->pat[q].rows; r++) for (int v = 0; v < SQT_VOICES; v++) {
        sqt_cell *c = &u->s->pat[q].cell[r][p]; int x = c->note[v]; if (!x || x == SQT_OFF) continue;
        x += 12 * sh; if (x < 1) x = 1; if (x > 127) x = 127; c->note[v] = (unsigned char)x; sqt_cell_set_spell(c, v, 0);
    }
    say(u, "%s transposed %+d octave%s; %d note%s still out of range", u->s->player[p].name, sh, sh == 1 || sh == -1 ? "" : "s", count_out(u, p, 0), count_out(u, p, 0) == 1 ? "" : "s");
    changed(u);
}
static void draw_modal(sqt_ui *u)
{
    int x = 150, y = 190, w = 340, h = 100; rect(u, x - 2, y - 2, w + 4, h + 4, C_LO); bevel(u, x, y, w, h, 1);
    const sqt_player *pl = &u->s->player[u->mplayer];
    textf(u, x + 8, y + 6, C_ACCENT, "%s is now a %s", pl->name, SQT_INST_NAME[pl->instrument]);
    textf(u, x + 8, y + 22, C_TEXT, "%d note%s outside its range (%d below, %d above).", u->mout, u->mout == 1 ? "" : "s", u->mlow, u->mhigh);
    textf(u, x + 8, y + 36, C_DIM, "Transpose the whole part by octaves?");
    textf(u, x + 8, y + 52, C_TEXT, "Shift %+d octave%s  ->  %d left outside", u->mshift, u->mshift == 1 || u->mshift == -1 ? "" : "s", count_out(u, u->mplayer, u->mshift));
    button(u, x + 8, y + 72, 36, 22, "Up", 0, B_MODAL_UP, 0); button(u, x + 48, y + 72, 52, 22, "Down", 0, B_MODAL_DOWN, 0);
    button(u, x + 160, y + 72, 80, 22, "Transpose", 0, B_MODAL_APPLY, 0); button(u, x + 246, y + 72, 86, 22, "Leave as is", 0, B_MODAL_KEEP, 0);
}

/* ---- the row inspector: every command at the cursor row, the ensemble's then each part's (the overflow view) ---- */
typedef struct { int who, xi; } iline;             /* xi: index in P->x; -1 the cell's own command; -2 the "add" line */
static int insp_lines(sqt_ui *u, iline *L, int max)
{
    const sqt_pattern *P = pat(u); int n = 0, r = u->row; static const int WHO[SQT_PLAYERS + 1] = {SQT_ENS, 0, 1, 2, 3};
    for (int wi = 0; wi <= SQT_PLAYERS; wi++) { int who = WHO[wi];
        if (who < SQT_PLAYERS && P->cell[r][who].cmd && n < max) L[n++] = (iline){who, -1};
        for (int i = 0; i < P->n_x; i++) if (P->x[i].row == r && P->x[i].who == who && n < max) L[n++] = (iline){who, i};
        if (n < max) L[n++] = (iline){who, -2};
    }
    return n;
}
static int iline_get(sqt_ui *u, iline l, int *param)
{
    const sqt_pattern *P = pat(u);
    if (l.xi == -1) { *param = P->cell[u->row][l.who].param; return P->cell[u->row][l.who].cmd; }
    if (l.xi >= 0 && l.xi < P->n_x) { *param = P->x[l.xi].param; return P->x[l.xi].cmd; }
    *param = 0; return 0;
}
static void iline_put(sqt_ui *u, iline l, int cmd, int param)   /* replace the line's command (keeping its place) */
{
    sqt_pattern *P = pat(u);
    if (l.xi == -1) { P->cell[u->row][l.who].cmd = (unsigned char)cmd; P->cell[u->row][l.who].param = (unsigned short)param; }
    else if (l.xi >= 0) { P->x[l.xi].cmd = (unsigned char)cmd; P->x[l.xi].param = (unsigned short)param; }
}
static const char *who_name(sqt_ui *u, int who) { return who == SQT_ENS ? "Ensemble" : u->s->player[who].name; }
static void insp_open(sqt_ui *u, int sel_who)       /* opens on the first line of who's group (or the ensemble's) */
{
    iline L[96]; int n = insp_lines(u, L, 96); u->insp = 1; u->isel = 0; u->insp_auto = 0;
    for (int i = 0; i < n; i++) if (L[i].who == sel_who) { u->isel = i; break; }
}
static int cmd_match(const char *nm)                 /* an exact name, else the first it begins */
{
    int k = sqt_cmd_find(nm); size_t n = strlen(nm);
    if (!k && n) for (int i = 1; i < SQT_NCMD; i++) if (!strncmp(SQT_CMDS[i].name, nm, n)) { k = i; break; }
    return k;
}
static void insp_commit(sqt_ui *u)                  /* the entry: "name [param]" added on an add line, else replacing the line's */
{
    iline L[96]; int n = insp_lines(u, L, 96); if (u->isel >= n) return; iline l = L[u->isel];
    char nm[16] = {0}; const char *a = u->text; int k = 0; while (*a == ' ') a++; while (*a && *a != ' ' && k < 15) nm[k++] = *a++;
    if (!nm[0]) return;
    int cmd = cmd_match(nm); if (!cmd) { say(u, "%s: no such command (F1 lists them)", nm); return; }
    int par = sqt_cmd_param_parse(cmd, a);
    if (par < 0) { char lo[16], hi[16]; sqt_cmd_param_text(cmd, SQT_CMDS[cmd].pmin, lo, sizeof lo); sqt_cmd_param_text(cmd, SQT_CMDS[cmd].pmax, hi, sizeof hi); say(u, "%s takes %s to %s", SQT_CMDS[cmd].name, lo, hi); return; }
    sqt_pattern *P = pat(u); int ens = sqt_is_ensemble(cmd); snapshot(u);
    if (l.xi != -2 && (l.who == SQT_ENS) == ens) iline_put(u, l, cmd, par);
    else {
        if (l.xi == -1) sqt_part_clear_cmd(P, u->row, l.who); else if (l.xi >= 0) sqt_x_del(P, l.xi);
        if (l.who == SQT_ENS && !ens) { say(u, "%s is a part's command: add it under a player", SQT_CMDS[cmd].name); changed(u); return; }
        if (sqt_part_add(P, u->row, l.who == SQT_ENS ? 0 : l.who, cmd, par)) { say(u, "this pattern holds no more commands"); return; }
    }
    char pt[16]; sqt_cmd_param_text(cmd, par, pt, sizeof pt);
    say(u, "%s: %s %s%s", ens ? "the ensemble" : who_name(u, l.who), SQT_CMDS[cmd].name, pt, ens && l.who != SQT_ENS ? "  (the whole quartet's)" : "");
    changed(u); audition_row(u, 0);
    n = insp_lines(u, L, 96); for (int i = 0; i < n; i++) { int p2; if (L[i].who == (ens ? SQT_ENS : l.who) && iline_get(u, L[i], &p2) == cmd) { u->isel = i; break; } }
}
static void insp_key(sqt_ui *u, int key, int ch, int shift)
{
    iline L[96]; int n = insp_lines(u, L, 96); if (u->isel >= n) u->isel = n - 1; if (u->isel < 0) u->isel = 0;
    iline l = L[u->isel]; int par, cmd = iline_get(u, l, &par); sqt_pattern *P = pat(u);
    if (key == SQT_K_ESC || (key == SQT_K_ENTER && shift)) { u->insp = 0; return; }
    if (key == SQT_K_UP) { if (u->isel > 0) u->isel--; return; }
    if (key == SQT_K_DOWN) { if (u->isel < n - 1) u->isel++; return; }
    if (key == SQT_K_ENTER) {
        u->texting = 1; u->text_act = 1; u->text_dst = u->text; u->text_cap = sizeof u->text; u->text[0] = 0;
        if (cmd) { char pt[16]; sqt_cmd_param_text(cmd, par, pt, sizeof pt); snprintf(u->text, sizeof u->text, "%s%s%s", SQT_CMDS[cmd].name, pt[0] ? " " : "", pt); }
        return;
    }
    if ((key == SQT_K_DELETE || key == SQT_K_BACKSPACE) && cmd) {
        snapshot(u); if (l.xi == -1) sqt_part_clear_cmd(P, u->row, l.who); else sqt_x_del(P, l.xi);
        say(u, "%s: %s off", who_name(u, l.who), SQT_CMDS[cmd].name); changed(u); audition_row(u, 0); return;
    }
    if ((key == SQT_K_LEFT || key == SQT_K_RIGHT) && cmd && SQT_CMDS[cmd].pmax > 0) {
        int d = (key == SQT_K_RIGHT ? 1 : -1) * (shift ? 10 : 1), v = par;
        if (cmd == SQT_C_METER) { int nu = par / 100 + (d > 0 ? 1 : -1); if (nu < 1 || nu > 32) return; v = nu * 100 + par % 100; }
        else if (cmd == SQT_C_SUB) { int nn = par / 10 + (d > 0 ? 1 : -1); if (nn < 1 || nn > 9) return; v = nn * 10 + par % 10; }
        else { v = par + d; if (v < SQT_CMDS[cmd].pmin) v = SQT_CMDS[cmd].pmin; if (v > SQT_CMDS[cmd].pmax) v = SQT_CMDS[cmd].pmax; }
        snapshot(u); iline_put(u, l, cmd, v); changed(u);
        char pt[16]; sqt_cmd_param_text(cmd, v, pt, sizeof pt); say(u, "%s %s", SQT_CMDS[cmd].name, pt); return;
    }
    (void)ch;
}
static void draw_inspector(sqt_ui *u)
{
    iline L[96]; int n = insp_lines(u, L, 96); if (u->isel >= n) u->isel = n - 1;
    int vis = n < 20 ? n : 20, top = u->isel - vis + 1 < 0 ? 0 : u->isel - vis + 1;
    int w = 520, h = 30 + vis * 12 + 16, x = (SQT_W - w) / 2, y = PAT_Y + 14 + (284 - 14 - h) / 2; if (y < PAT_Y + 14) y = PAT_Y + 14;
    rect(u, x - 2, y - 2, w + 4, h + 4, C_ACCENT); rect(u, x, y, w, h, C_PANEL);
    textf(u, x + 8, y + 4, C_ACCENT, "Row %03d: every command", u->row); text(u, x + w - 8 - 6 * 9, y + 4, "Esc close", C_DIM);
    for (int k = 0; k < vis; k++) {
        int i = top + k, ly = y + 22 + k * 12; iline l = L[i]; int par, cmd = iline_get(u, l, &par);
        if (i == u->isel) rect(u, x + 2, ly - 1, w - 4, 12, u->texting ? C_CURCELL : C_CURROW);
        if (i == 0 || L[i - 1].who != l.who) text(u, x + 8, ly, who_name(u, l.who), l.who == SQT_ENS ? C_ACCENT : PCOL(l.who));
        if (i == u->isel && u->texting && u->text_act) { char b[80]; snprintf(b, sizeof b, "%s_", u->text); text(u, x + 104, ly, b, C_ACCENT); }
        else if (cmd) { char pt[16], b[40]; sqt_cmd_param_text(cmd, par, pt, sizeof pt); snprintf(b, sizeof b, "%s %s", SQT_CMDS[cmd].name, pt);
            text(u, x + 104, ly, b, l.who == SQT_ENS ? C_ACCENT : C_CMD); text(u, x + 200, ly, SQT_CMDS[cmd].title, C_DIM); }
        else text(u, x + 104, ly, "+ add", C_DIM);
        addhit(u, x, ly - 1, w, 12, B_ILINE, i);
    }
    text(u, x + 8, y + h - 14, u->texting ? "type: name and value (bpm 96, key D, meter 3/4, sub 3:2, sord)  Enter done  Esc cancel"
                                          : "\xa1\xa2 select   \xa3\xa4 change   Enter edit / add   Del remove   Esc close", C_DIM);
}

/* ---- drawing the cells ---- */
/* the string a note is played on: a Roman numeral three pixels high, under the octave (a pattern with strings set has taller
 * rows to make room: STR_H) */
#define STR_H 2
#define BAND_H 11              /* the ensemble's marks (tempo, key, meter ...) above their row */
static void draw_string_mark(sqt_ui *u, int x, int y, int st)   /* x: the octave digit's left edge */
{
    static const char *R[5][3] = {{"", "", ""}, {"#", "#", "#"}, {"#.#", "#.#", "#.#"}, {"#.#.#", "#.#.#", "#.#.#"}, {"#.#...#", "#..#.#.", "#...#.."}};
    if (st < 1 || st > 4) return;
    int w = (int)strlen(R[st][0]), x0 = x + 2 - w / 2;
    for (int j = 0; j < 3; j++) for (int i = 0; i < w; i++) if (R[st][j][i] == '#') pset(u, x0 + i, y + SQT_SH - 1 + j, C_CMD);
}
static void draw_note(sqt_ui *u, int x, int y, int n, int spell, int c)
{
    if (!n) { for (int k = 0; k < 3; k++) sglyph(u, x + (k == 0 ? 3 : k == 1 ? 13 : 20), y, G_EMPTY, C_DIM); return; }
    if (n == SQT_OFF) { rect(u, x, y + 4, 25, 1, C_RED); rect(u, x, y + 6, 25, 1, C_RED); return; }   /* unbroken across the whole note cell */
    char nm[4]; sqt_note_text(n, spell, u->dkey, u->s->flats, nm);
    sletter(u, x, y, nm[0], c);
    int w = nm[1] == '#' ? W_SHARP : nm[1] == 'b' ? W_FLAT : nm[1] == 'x' ? W_DSHARP : nm[1] == 'd' ? W_DFLAT : -1;
    if (w >= 0) swide(u, x + 9, y, w, c); else rect(u, x + 13, y + 6, 2, 1, C_DIM);   /* a pixel nearer the letter: clear of the octave */
    sglyph(u, x + 20, y, nm[2], c);
}
static void draw_dyn(sqt_ui *u, int x, int y, int d)
{
    int W = FW[F_DYN];
    if (!d) { for (int k = 0; k < 3; k++) sglyph(u, x + 2 + 6 * k, y, G_EMPTY, C_DIM); return; }
    if (d == SQT_DYN_CRESC || d == SQT_DYN_DIM) {         /* a hairpin across the field: two lines from a point */
        int L = W - 2, cr = d == SQT_DYN_CRESC;                /* opening three pixels each way: steep enough to read as two lines */
        for (int i = 0; i < L; i++) { int k = cr ? i : L - 1 - i, dy = (3 * k + (L - 1) / 2) / (L - 1); pset(u, x + 1 + i, y + 5 - dy, C_DYN); pset(u, x + 1 + i, y + 5 + dy, C_DYN); }
        return;
    }
    const char *n = dyn_name(d); int pos[4], w = dyn_layout(n, pos), x0 = x + (W - w) / 2;
    for (int k = 0; n[k]; k++) sdyn(u, x0 + pos[k], y, n[k], C_DYN);
}
static void key_glyphs(const char *name, char *out, int cap)   /* a key's name with the font's own sharp and flat */
{
    int n = 0;
    for (const char *p = name; *p && n < cap - 1; p++) out[n++] = *p == '#' ? (char)G_SHARP : (*p == 'b' && p > name) ? (char)G_FLAT : *p;
    out[n] = 0;
}
static void draw_cell(sqt_ui *u, int t, int y, const sqt_cell *c, int playing)
{
    int ins = u->s->player[t].instrument;
    for (int v = 0; v < u->s->player[t].voices_shown; v++) { int n = c->note[v], out = n && n != SQT_OFF && (n < RANGE_LO[ins] || n > RANGE_HI[ins]);
        draw_note(u, fx(u, t, F_N0 + v), y, n, sqt_cell_spell(c, v), out ? C_RED : playing ? C_ACCENT : C_NOTE);
        if (n && n != SQT_OFF) draw_string_mark(u, fx(u, t, F_N0 + v) + 20, y, sqt_cell_string(c, v)); }
    static const int bowg[4] = {G_EMPTY, G_DOWNBOW, G_UPBOW, G_SLUR};
    sglyph(u, fx(u, t, F_BOW), y, bowg[c->bow & 3], c->bow ? C_BOW : C_DIM);
    draw_dyn(u, fx(u, t, F_DYN), y, c->dyn);
    static const int a1g[SQT_NA1] = {G_EMPTY, G_ACCENT, G_MARCATO, G_TENUTO}, a2g[SQT_NA2] = {G_EMPTY, G_STAC, G_WEDGE};
    int a1 = (c->art & 15) % SQT_NA1, a2 = (c->art >> 4) % SQT_NA2;
    sglyph(u, fx(u, t, F_ART), y, a1g[a1], a1 ? C_ART : C_DIM); sglyph(u, fx(u, t, F_ART) + 5, y, a2g[a2], a2 ? C_ART : C_DIM);
    int x = fx(u, t, F_CMD);
    if (c->cmd) {
        const sqt_cmd_info *ci = &SQT_CMDS[c->cmd]; stext(u, x, y, ci->name, ci->kind == SQT_K_SONG ? C_ACCENT : C_CMD);
        x = fx(u, t, F_PAR);
        if (ci->pmax > 0) {
            if (c->cmd == SQT_C_SUL) { static const char *rom[5] = {"--", "I", "II", "III", "IV"}; stext(u, x, y, c->param <= 4 ? rom[c->param] : "?", C_PAR); }
            else if (c->cmd == SQT_C_SUB) { char b[8]; snprintf(b, sizeof b, "%d:%d", c->param / 10 % 10, c->param % 10); stext(u, x, y, b, C_PAR); }
            else if (c->cmd == SQT_C_KEY) {                          /* a count and its accidental: 2 sharps, 3 flats */
                int k = (int)c->param - 7; if (k < -7 || k > 7) stext(u, x, y, "???", C_PAR);
                else { sglyph(u, x, y, '0' + (k < 0 ? -k : k), C_PAR); if (k) swide(u, x + 5, y, k > 0 ? W_SHARP : W_FLAT, C_PAR); }
            } else if (c->cmd == SQT_C_APP || c->cmd == SQT_C_ACC || c->cmd == SQT_C_FST || c->cmd == SQT_C_ROL || c->cmd == SQT_C_BAL) { char b[8]; snprintf(b, sizeof b, "%+d", (int)c->param - 50); stext(u, x, y, b, C_PAR); }   /* a grace note's interval, the balance: signed */
            else { char b[8]; snprintf(b, sizeof b, "%03d", c->param % 1000); stext(u, x, y, b, C_PAR); }
        } else for (int k = 0; k < 3; k++) sglyph(u, x + 5 * k, y, G_EMPTY, C_DIM);
    } else {
        for (int k = 0; k < 4; k++) sglyph(u, x + 5 * k, y, G_EMPTY, C_DIM);
        for (int k = 0; k < 3; k++) sglyph(u, fx(u, t, F_PAR) + 5 * k, y, G_EMPTY, C_DIM);
    }
}

/* ---- the panels ---- */
static const char *FIELD_NAMES[9] = {"Position", "Pattern", "Key", "Rows", "Tempo", "Lines/beat", "Octave", "Edit step", "Room"};
static void field_value(sqt_ui *u, int i, char *b)
{
    sqt_song *s = u->s;
    switch (i) {
    case 0: sprintf(b, "%02d/%02d", u->ord, s->n_order); break;
    case 1: sprintf(b, "%02d", curpat(u)); break;
    case 2: { char n[16], g[24]; sqt_key_name(pat(u)->key, n); key_glyphs(n, g, sizeof g); strcpy(b, g); break; }
    case 3: sprintf(b, "%d", pat(u)->rows); break;
    case 4: sprintf(b, "%g", s->bpm); break;
    case 5: sprintf(b, "%d%s", sqt_lpb(s, pat(u)), pat(u)->lpb ? "" : " (song)"); break;
    case 6: sprintf(b, "%d", u->octave); break;
    case 7: sprintf(b, "%d", u->step); break;
    case 8: sprintf(b, "%d%%", (int)lrint(s->reverb * 100)); break;
    }
}
static void field_adjust(sqt_ui *u, int i, int d, int big)
{
    sqt_song *s = u->s; int k = big ? 10 : 1;
    switch (i) {
    case 0: u->ord += d; if (u->ord < 0) u->ord = 0; if (u->ord >= s->n_order) u->ord = s->n_order - 1; if (u->row >= pat(u)->rows) u->row = pat(u)->rows - 1; return;
    case 1: { int p = curpat(u) + d; if (p < 0) p = 0; if (p >= SQT_MAXPAT) p = SQT_MAXPAT - 1;
        while (p >= s->n_pat) { sqt_pattern *N = &s->pat[s->n_pat], *C = pat(u); sqt_pattern_clear(N, C->rows); N->lpb = C->lpb; N->key = (signed char)sqt_key_at(s, u->ord, C->rows - 1); N->meter = C->meter; N->mden = C->mden; s->n_pat++; }   /* a new pattern goes on in this one's key and meter */
        s->order[u->ord] = (unsigned char)p; if (u->row >= pat(u)->rows) u->row = pat(u)->rows - 1; break; }
    case 2: { sqt_pattern *P = pat(u); int k = P->key + d; P->key = (signed char)(k < -7 ? -7 : k > 7 ? 7 : k); if (u->ord == 0) s->key = P->key; break; }   /* this pattern's key: sharps up, flats down */
    case 3: { snapshot(u); int r = pat(u)->rows + d * (big ? 16 : 1); if (r < 1) r = 1; if (r > SQT_MAXROWS) r = SQT_MAXROWS; pat(u)->rows = (unsigned short)r; if (u->row >= r) u->row = r - 1; break; }
    case 4: s->bpm += d * k; if (s->bpm < 20) s->bpm = 20; if (s->bpm > 400) s->bpm = 400; break;
    case 5: { int v = sqt_lpb(s, pat(u)) + d; if (v < 1) v = 1; if (v > 48) v = 48; pat(u)->lpb = (unsigned char)v; break; }   /* this pattern's grid */
    case 6: u->octave += d; if (u->octave < 0) u->octave = 0; if (u->octave > 8) u->octave = 8; return;
    case 7: u->step += d; if (u->step < 0) u->step = 0; if (u->step > 16) u->step = 16; return;
    case 8: s->reverb += d * .05; if (s->reverb < 0) s->reverb = 0; if (s->reverb > 1) s->reverb = 1; break;
    }
    changed(u);
}

static void draw_title(sqt_ui *u)
{
    rect(u, 0, 0, SQT_W, 16, C_TITLE);
    glyph(u, 4, 2, G_NOTE, C_ACCENT); int x = text(u, 12, 2, "SQTracker", C_ACCENT);
    text(u, x + 4, 2, "-", C_DIM);
    char t[96]; snprintf(t, sizeof t, "%s%s", u->s->title, u->dirty ? " *" : "");
    if (u->texting && u->text_dst == u->s->title) snprintf(t, sizeof t, "%s_", u->text);
    int tx = x + 16; char tt[128]; snprintf(tt, sizeof tt, "%s", t); /* the title, cut short of the right-hand text */
    int tx_dummy = 0; (void)tx_dummy; text(u, tx, 2, tt, u->texting && u->text_dst == u->s->title ? C_ACCENT : C_TEXT); addhit(u, tx, 0, 6 * (int)strlen(t) + 12, 16, B_TITLE, 0);
    double cpu = u->h.cpu ? u->h.cpu(u->h.ctx) : -1;
    char r[64] = ""; int n = 0;
    { int fl = (int)strlen(u->file); if (fl > 20) n += snprintf(r + n, sizeof r - n, "..%s  ", u->file + fl - 18); else if (fl) n += snprintf(r + n, sizeof r - n, "%s  ", u->file); }
    if (cpu >= 0) snprintf(r + n, sizeof r - n, "CPU %2d%%", (int)lrint(cpu * 100));
    int rx = SQT_W - 4 - 6 * (int)strlen(r), room = (rx - 8 - tx) / 6; if (room < 0) room = 0;
    if ((int)strlen(tt) > room) { if (room > 2) { tt[room - 2] = '.'; tt[room - 1] = '.'; } tt[room] = 0; }
    rect(u, tx, 0, SQT_W - tx, 16, C_TITLE); text(u, tx, 2, tt, u->texting && u->text_dst == u->s->title ? C_ACCENT : C_TEXT);
    text(u, rx, 2, r, cpu > .7 ? C_RED : C_DIM);
}

static void draw_song_panel(sqt_ui *u)
{
    bevel(u, 0, 16, 188, 168, 1);
    int pl = u->st.playing;
    button(u, 4, 20, 44, 14, "\x9d" "Song", pl && u->st.mode == SQT_PLAY_SONG, B_PLAY_SONG, 0);
    button(u, 50, 20, 40, 14, "\x9d" "Pat", pl && u->st.mode == SQT_PLAY_PATTERN, B_PLAY_PAT, 0);
    button(u, 92, 20, 40, 14, "\x9e" "Stop", 0, B_STOP, 0);
    button(u, 134, 20, 50, 14, "\x9f" "Edit", u->edit, B_EDIT, 0);
    button(u, 4, 37, 36, 14, "New", u->confirm_new, B_NEW, 0); button(u, 42, 37, 40, 14, "Open", 0, B_OPEN, 0);
    button(u, 84, 37, 40, 14, "Save", 0, B_SAVE, 0); button(u, 126, 37, 58, 14, u->progress >= 0 ? "..." : "Render", u->progress >= 0, B_RENDER, 0);
    for (int i = 0; i < 9; i++) {
        int y = 56 + i * 14; char v[24]; field_value(u, i, v);
        text(u, 6, y + 1, FIELD_NAMES[i], C_DIM); text(u, 100, y + 1, v, C_TEXT);
        button(u, 150, y, 16, 13, "-", 0, B_FIELD_DEC, i); button(u, 167, y, 16, 13, "+", 0, B_FIELD_INC, i);
    }
}

static void draw_order(sqt_ui *u)
{
    bevel(u, 188, 16, 56, 168, 1); text(u, 192, 19, "Order", C_DIM);
    int n = u->s->n_order, top = u->ord - 5; if (top > n - 10) top = n - 10; if (top < 0) top = 0;
    for (int k = 0; k < 10 && top + k < n; k++) {
        int i = top + k, y = 32 + k * 12, playing = u->st.playing && u->st.mode == SQT_PLAY_SONG && u->st.ord == i;
        if (i == u->ord) rect(u, 191, y, 50, 12, C_CURROW);
        if (playing) glyph(u, 192, y, G_PLAY, C_ACCENT);
        textf(u, 199, y, i == u->ord ? C_TEXT : C_DIM, "%02d", i); textf(u, 217, y, i == u->ord ? C_ACCENT : C_TEXT, "%02d", u->s->order[i]);
        addhit(u, 191, y, 50, 12, B_ORD, i);
    }
    button(u, 191, 155, 24, 13, "Ins", 0, B_ORD_INS, 0); button(u, 216, 155, 25, 13, "Del", 0, B_ORD_DEL, 0);
    button(u, 191, 169, 50, 13, "Follow", u->follow, B_FOLLOW, 0);
}

static void draw_player(sqt_ui *u, int p)
{
    const sqt_player *sp = &u->s->player[p]; int x0 = 244 + p * 99, w = 98, col = PCOL(p);
    bevel(u, x0, 16, w + 1, 168, 1);
    art24(u, x0 + 3, 20, sp->instrument == SQT_I_VIOLIN ? SQT_CLEF_TREBLE : sp->instrument == SQT_I_VIOLA ? SQT_CLEF_ALTO : SQT_CLEF_BASS, col);
    char nm[17]; snprintf(nm, sizeof nm, "%s", sp->name); text(u, x0 + 18, 19, nm, col); addhit(u, x0 + 18, 18, w - 20, 12, B_PLAYERVIEW, p);
    text(u, x0 + 18, 31, SQT_INST_NAME[sp->instrument], C_DIM); addhit(u, x0 + 18, 30, w - 20, 12, B_INST, p);
    /* scope */
    int sy = 46, sh = 36, sx = x0 + 3, sw = w - 6; rect(u, sx, sy, sw, sh, C_PATBG);
    float mx = 1e-6f; for (int k = 0; k < SQT_SCOPE; k++) if (fabsf(u->st.scope[p][k]) > mx) mx = fabsf(u->st.scope[p][k]);
    float g = mx > .02f ? .9f / mx : .9f / .02f;
    for (int i = 0; i < sw; i++) {
        int a = i * SQT_SCOPE / sw, b = (i + 1) * SQT_SCOPE / sw; float lo = 1, hi = -1;
        for (int k = a; k < b; k++) { float v = u->st.scope[p][k] * g; if (v < lo) lo = v; if (v > hi) hi = v; }
        int y0 = sy + sh / 2 - (int)(hi * sh / 2), y1 = sy + sh / 2 - (int)(lo * sh / 2);
        for (int y = y0; y <= y1; y++) pset(u, sx + i, y, col);
    }
    /* the strings: each sounding note where it is stopped (nut left, bridge right), glowing with its level */
    static const int OPEN[SQT_NINST][4] = {{76, 69, 62, 55}, {69, 62, 55, 48}, {57, 50, 43, 36}, {43, 38, 33, 28}};
    int fy = 88, nut = x0 + 6, bridge = x0 + w - 16;
    for (int k = 0; k < 4; k++) {
        int y = fy + 6 + k * 10; float lvl = 0, pitch = 0, written_pitch = 0, touch = 0; int art = 0;
        for (int q = 0; q < u->st.n_snd[p]; q++) if (u->st.snd[p][q].string == k + 1) { lvl = u->st.snd[p][q].level; written_pitch = u->st.snd[p][q].pitch; pitch = written_pitch + u->st.snd[p][q].pitch_offset; touch = u->st.snd[p][q].touch; art = u->st.snd[p][q].articulation; }
        rect(u, nut, y, bridge - nut, 1, C_HI);
        if (lvl > 0) {
            sqt_string_shape base = sqt_string_geometry(written_pitch, OPEN[sp->instrument][k], art, touch);
            sqt_string_shape shape = sqt_string_geometry(pitch, OPEN[sp->instrument][k], art, touch);
            int finger_down = base.stop > 1e-5;
            if (!finger_down) shape.stop = 0; /* open strings have no stopping finger */
            double finger_x = nut + shape.stop * (bridge - nut);
            int xs = (int)lrint(finger_x);
            if (xs > bridge - 4) xs = bridge - 4;
            double a = lvl > 1 ? 1 : lvl; int amp = (int)(1 + 2.5 * a);
            for (int x = xs; x <= bridge; x++) {
                double t = (double)(x - xs) / (bridge - xs);
                double ph = sin(3.141592653589793 * shape.partial * t);
                double motion = shape.partial > 1 ? sin(u->now * 60) : sin(u->now * 60 + x * .7);
                int dy = (int)lrint(amp * ph * motion);
                pset(u, x, y + dy, col); blend(u, x, y - dy, col, .5);
            }
            if (finger_down) {
                /* Fractional coverage makes small, actual vibrato visible without
                 * inventing extra pitch movement at this 640-pixel resolution. */
                if (finger_x > bridge - 4) finger_x = bridge - 4;
                int ix = (int)floor(finger_x); double frac = finger_x - ix;
                for (int yy = y - 2; yy <= y + 2; yy++) {
                    blend(u, ix - 1, yy, C_TEXT, 1 - frac);
                    pset(u, ix, yy, C_TEXT); pset(u, ix + 1, yy, C_TEXT);
                    blend(u, ix + 2, yy, C_TEXT, frac);
                }
            }
            if (shape.partial > 1) { /* hollow rectangle: light touch */
                int xt = xs + (int)lrint(shape.touch * (bridge - xs));
                rect(u, xt - 2, y - 3, 5, 1, C_TEXT);
                rect(u, xt - 2, y + 3, 5, 1, C_TEXT);
                rect(u, xt - 2, y - 2, 1, 5, C_TEXT);
                rect(u, xt + 2, y - 2, 1, 5, C_TEXT);
            }
        }
        char on[4]; sqt_note_name(OPEN[sp->instrument][k], on); glyph(u, bridge + 4, y - 6, on[0], lvl > 0 ? col : C_DIM);
    }
    rect(u, nut - 1, fy + 3, 2, 37, C_TEXT); rect(u, bridge, fy + 3, 1, 37, C_DIM);
    /* level */
    float pk = u->st.peak[p]; double db = 20 * log10(pk + 1e-9) + 30; int lw = (int)(db / 30 * (w - 8)); if (lw < 0) lw = 0; if (lw > w - 8) lw = w - 8;
    rect(u, x0 + 4, 133, w - 8, 3, C_LO); rect(u, x0 + 4, 133, lw, 3, db > 28 ? C_RED : C_GREEN);
    /* volume, pan, switches */
    textf(u, x0 + 4, 139, C_TEXT, "Vol%+3.0f", sp->volume_db); button(u, x0 + 64, 138, 15, 13, "-", 0, B_VOL_DEC, p); button(u, x0 + 80, 138, 15, 13, "+", 0, B_VOL_INC, p);
    int pan = (int)lrint(sp->pan * 50); textf(u, x0 + 4, 153, C_TEXT, "Pan %c%02d", pan < 0 ? 'L' : pan > 0 ? 'R' : 'C', abs(pan));
    button(u, x0 + 64, 152, 15, 13, "-", 0, B_PAN_DEC, p); button(u, x0 + 80, 152, 15, 13, "+", 0, B_PAN_INC, p);
    button(u, x0 + 4, 167, 26, 14, "M", sp->mute, B_MUTE, p); button(u, x0 + 32, 167, 26, 14, "S", sp->solo, B_SOLO, p); button(u, x0 + 60, 167, 35, 14, "Body", sp->body, B_BODY, p);
}

static void draw_band(sqt_ui *u, const sqt_pattern *P, int r, int y);
static void draw_pattern(sqt_ui *u)
{
    sqt_pattern *P = pat(u); int rows = P->rows;
    rect(u, 0, PAT_Y, SQT_W, 284, C_PATBG); rect(u, 0, PAT_Y, SQT_W, 14, C_PANEL);
    textf(u, 2, PAT_Y + 1, C_DIM, "%02d", curpat(u)); addhit(u, 0, PAT_Y, TRACK_X0 - 1, 14, B_COUNT, 0);
    if (pat(u)->name[0]) { char nb[12]; snprintf(nb, sizeof nb, "%s", pat(u)->name); text(u, TRACK_X0 + 3 * TRACK_W + TRACK_W - 6 * (int)strlen(nb) - 4, PAT_Y + 1, nb, C_DIM); }
    for (int t = 0; t < SQT_PLAYERS; t++) {
        int x = TRACK_X0 + t * TRACK_W; const sqt_player *sp = &u->s->player[t];
        rect(u, x - 1, PAT_Y, 1, 284, C_PANEL);
        text(u, x + 2, PAT_Y + 1, sp->name, sp->mute ? C_DIM : PCOL(t));
        if (sp->mute) text(u, x + TRACK_W - 40, PAT_Y + 1, "mute", C_RED); else if (sp->solo) text(u, x + TRACK_W - 40, PAT_Y + 1, "solo", C_ACCENT);
    }
    int play_row = -1;
    if (u->st.playing && u->st.row >= 0 && ((u->st.mode == SQT_PLAY_SONG && u->st.ord == u->ord) || (u->st.mode == SQT_PLAY_PATTERN && u->st.pattern == curpat(u)))) play_row = u->st.row;
    int lpb = sqt_lpb(u->s, P); if (lpb < 1) lpb = 4;
    static signed char beat[SQT_MAXROWS], tup[SQT_MAXROWS];   /* each row: starts a beat (1) or a bar (2); inside a subdivision */
    static double rpos[SQT_MAXROWS], rdur[SQT_MAXROWS]; static unsigned char rdiv[SQT_MAXROWS];   /* its place in beats; how many rows its beat holds */
    static double rblen[SQT_MAXROWS]; static unsigned char rmeter[SQT_MAXROWS], band[SQT_MAXROWS], subp[SQT_MAXROWS];   /* the counted beat and
                                                                  * beats to the bar at the row; marks above it (the ensemble's, but sub); a sub starting */
    int mnum = P->meter ? P->meter : 4, mden = P->mden ? P->mden : 4;
    double blen = mden == 8 && mnum % 3 == 0 ? 1.5 : 4.0 / mden;   /* the counted beat, in quarters: dotted quarters in 6/8 9/8 12/8, halves in 2/2 */
    int meter = mden == 8 && mnum % 3 == 0 ? mnum / 3 : mnum;           /* beats to the bar */
    { double pos = 0, bar0 = 0; int left = 0; double scale = 1;    /* the pattern's grid, walked: usual rows 1/lpb of a beat, subdivided rows shorter */
      for (int r = 0; r < rows; r++) {
          sqt_xcmd ec[16]; int ne = sqt_row_cmds(P, r, SQT_ENS, ec, 16); band[r] = 0; subp[r] = 0;
          for (int k = 0; k < ne; k++) {
              int prm = ec[k].param;
              if (ec[k].cmd == SQT_C_SUB) { if (prm / 10 >= 1 && prm % 10 >= 1) { left = prm / 10; scale = (double)(prm % 10) / (prm / 10); subp[r] = (unsigned char)prm; } }
              else if (ec[k].cmd == SQT_C_BEAT) { band[r] = 1; }
              else if (ec[k].cmd == SQT_C_LVL) {}                 /* dense (a level a bar): shown in the key line, not a band */
              else { band[r] = 1;
                  if (ec[k].cmd == SQT_C_METER) { mnum = prm / 100; mden = prm % 100; blen = mden == 8 && mnum % 3 == 0 ? 1.5 : 4.0 / mden; meter = mden == 8 && mnum % 3 == 0 ? mnum / 3 : mnum; bar0 = pos; } }
          }
          /* Apply phase after any meter change on the same row. */
          for (int k = 0; k < ne; k++) if (ec[k].cmd == SQT_C_BEAT) bar0 = pos - (ec[k].param / 100.0 - 1) * blen;
          if (meter < 1) meter = 1;
          double bq = (pos - bar0) / blen; int b = (int)floor(bq + 1e-6); beat[r] = fabs(bq - b) < 1e-6 ? (b % meter == 0 ? 2 : 1) : 0; rpos[r] = bq; rblen[r] = blen; rmeter[r] = (unsigned char)meter;
          tup[r] = left > 0; rdur[r] = left > 0 ? scale : 1.0; pos += rdur[r] / lpb; if (left > 0) left--;   /* pos: quarters */
      }
      for (int r = 0, r0 = 0; r <= rows; r++) if (r == rows || (r > r0 && beat[r])) { for (int q = r0; q < r; q++) rdiv[q] = (unsigned char)(r - r0); r0 = r; } }
    /* Keep duration-proportional spacing where it fits. Cap the scale so an isolated tiny subdivision does not make
     * ordinary rows enormous, then give every row enough room for its text and string numerals. Dense beats scroll
     * over more space; the accented row numbers still distinguish subdivisions when their heights reach the floor. */
    int strs = 0; for (int r = 0; r < rows && !strs; r++) for (int t = 0; t < SQT_PLAYERS; t++) if (P->cell[r][t].strs) { strs = 1; break; }
    const int RH = ROW_H + (strs ? STR_H : 0);                     /* room under the notes for their strings' numerals */
    double mind = 1; for (int r = 0; r < rows; r++) if (rdur[r] < mind) mind = rdur[r];
    double hb = RH / mind; if (hb > 3 * RH) hb = 3 * RH;
    static int ry[SQT_MAXROWS], rh[SQT_MAXROWS];
    { double acc = 0; for (int r = 0; r < rows; r++) { int y0 = (int)lrint(acc); acc += fmax(RH, hb * rdur[r]) + (band[r] ? BAND_H : 0); ry[r] = y0; rh[r] = (int)lrint(acc) - y0; } }   /* the ensemble's marks above their row */
    const int AREA_H = PROWS * ROW_H, anchor = ROWS_Y + AREA_H / 2 - RH / 2;      /* the cursor row's top stays here */
    int off = anchor - ry[u->row < rows ? u->row : 0];
    u->lay_n = 0;
    for (int r = 0; r < rows; r++) {
        int key = sqt_key_at(u->s, u->ord, r);                        /* the pattern's own key, then its changes */
        int y = ry[r] + off, h = rh[r];
        if (y + h <= ROWS_Y || y >= ROWS_Y + AREA_H) continue;
        if (y < ROWS_Y || y + h > ROWS_Y + AREA_H) continue;            /* only whole rows */
        if (u->lay_n < 64) { u->lay_row[u->lay_n] = r; u->lay_y[u->lay_n] = y; u->lay_h[u->lay_n] = h; u->lay_n++; }
        int bh = band[r] ? BAND_H : 0, ty = y + bh + (h - bh - SQT_SH - (strs ? STR_H : 0)) / 2;   /* the text centred in its row (under the
                                                                    * ensemble's marks, above the strings' numerals) */
        int bg = beat[r] == 2 ? C_BAR : beat[r] == 1 ? C_BEAT : C_PATBG;
        if (r == play_row) bg = C_PLAYROW;
        if (r == u->row) bg = u->edit ? C_CURROW : C_BAR;
        rect(u, 0, y, SQT_W, h, bg);
        if (r == u->row && u->edit) rect(u, 0, y, SQT_W, 1, C_CURCELL);
        { char nb[8]; snprintf(nb, sizeof nb, "%03d", r);   /* the row's number, then its count: 1 e & a; 1 & a in threes (triplets, 6/8) */
          stext(u, 1, ty, nb, tup[r] ? C_ACCENT : beat[r] == 2 ? C_ACCENT : beat[r] ? C_TEXT : C_DIM);
          if (u->count) {
              int b = (int)floor(rpos[r] + 1e-6); double f = rpos[r] - b; int n = rdiv[r], j = (int)lrint(f * n); char c = '.';
              if (f < 1e-6) c = (char)('0' + (b % rmeter[r] + 1) % 10);
              else if (n == 3 && j < 3) c = j == 1 ? '&' : 'a';                                    /* triplets, and compound time: 1 & a 2 & a */
              else if (n == 6 && j < 6) c = rblen[r] == 1.5 ? (j == 2 ? '&' : j == 4 ? 'a' : '.') : (j == 3 ? '&' : '.');
              else if (n == 4 && j < 4) c = " e&a"[j];
              else if (fabs(f - .5) < 1e-6) c = '&'; else if (fabs(f - .25) < 1e-6) c = 'e'; else if (fabs(f - .75) < 1e-6) c = 'a';
              char cb[2] = {c, 0}; stext(u, 18, ty, cb, f < 1e-6 ? (beat[r] == 2 ? C_ACCENT : C_TEXT) : tup[r] ? C_ACCENT : C_DIM);
          } }
        u->dkey = key;
        for (int t = 0; t < SQT_PLAYERS; t++) {
            int x = TRACK_X0 + t * TRACK_W; rect(u, x - 1, y, 1, h, C_PANEL);
            for (int v = 1; v < u->s->player[t].voices_shown; v++) { int sx = fx(u, t, F_N0 + v) - 2; for (int j = y + bh + ((y + bh) & 1); j < y + h; j += 2) pset(u, sx, j, C_PANEL); }   /* note columns: a dotted divider */
            if (u->sel && r >= u->sr0 && r <= u->sr1 && t >= u->st0 && t <= u->st1) rect(u, x, y + bh, TRACK_W - 1, h - bh, C_SEL);
            if (r == u->row && t == u->track) rect(u, fx(u, u->track, u->field) - 1, y + bh, FW[u->field] + 2, h - bh, C_CURCELL);
            draw_cell(u, t, ty, &P->cell[r][t], r == play_row);
            if (sqt_x_count(P, r, t)) { int cx = fx(u, t, F_PAR) + FW[F_PAR] - 2, cy = y + bh;   /* more commands than the slot shows: a corner */
                for (int j = 0; j < 3; j++) for (int i = j; i < 3; i++) pset(u, cx - 2 + i, cy + j, C_ACCENT); }
        }
        if (bh) draw_band(u, P, r, y);
    }
}

static void draw_band(sqt_ui *u, const sqt_pattern *P, int r, int y)   /* the ensemble's marks above a row, as a score writes them */
{
    sqt_xcmd ec[16]; int ne = sqt_row_cmds(P, r, SQT_ENS, ec, 16), x = TRACK_X0 + 3;
    rect(u, TRACK_X0 - 1, y, SQT_W - TRACK_X0 + 1, BAND_H, C_PATBG);
    for (int j = TRACK_X0; j < SQT_W; j += 2) pset(u, j, y + BAND_H - 1, C_PANEL);
    for (int k = 0; k < ne; k++) {
        int cmd = ec[k].cmd, prm = ec[k].param; char b[48];
        if (cmd == SQT_C_SUB || cmd == SQT_C_LVL) continue;
        if (cmd == SQT_C_KEY) { char kn[16], kg[24]; sqt_key_name(prm - 7, kn); key_glyphs(kn, kg, sizeof kg); snprintf(b, sizeof b, "key %s", kg); }
        else if (cmd == SQT_C_METER) snprintf(b, sizeof b, "%d/%d", prm / 100, prm % 100);
        else if (cmd == SQT_C_BPM) snprintf(b, sizeof b, "%c=%d", (char)G_NOTE, prm);
        else if (cmd == SQT_C_RIT) snprintf(b, sizeof b, "rit.%c%d", (char)G_RIGHT, prm);
        else if (cmd == SQT_C_FER) snprintf(b, sizeof b, "%c %d", (char)G_FERMATA, prm ? prm : 2);
        else { char pt[16]; sqt_cmd_param_text(cmd, prm, pt, sizeof pt); snprintf(b, sizeof b, "%s %s", SQT_CMDS[cmd].name, pt); }
        x = text(u, x, y - 1, b, C_ACCENT) + 12;
    }
}

/* '*' starts a heading; a line that starts with spaces continues, wrapped, under its own text. The commands follow, in three groups, from SQT_CMDS */
static const char *HELP[] = {
    "*QUICK START: YOUR FIRST NOTES",
    "  1.   Press Esc to leave this page. Click New twice (the second click confirms): an empty quartet.",
    "  2.   In the first player's channel, click the leftmost cell of row 000. That is a note cell.",
    "  3.   Press Z. That writes a C, and the cursor moves down one row.",
    "  4.   Press the down arrow three times, to row 004. Four rows are one beat.",
    "  5.   Press A. That writes a note-off (a red bar): the C stops here. Without it, it sounds until the next note.",
    "  6.   Press Space to play, and Space again to stop.",
    "  Then try X, C and V for more notes, and Ctrl+Z to undo. F1 brings you back here.",
    "",
    "*WHAT THE CELLS ARE",
    "  Each player has a channel. From left to right it holds:",
    "  - three note cells, for one note or for two or three played together;",
    "  - the bow;",
    "  - the dynamic;",
    "  - marks, such as staccato;",
    "  - one command, and the command's number (only some commands use one).",
    "  Time runs down the rows. \"Lines/beat\" at the top sets how many rows make a beat: with 4, a row is a sixteenth note.",
    "",
    "*PLAYING",
    "  Space              play the song from this pattern, or stop",
    "  Shift+Space        play the song from the cursor's row",
    "  Enter              repeat this pattern, or stop",
    "  F5  F6  F7  F8     song from the start / from the cursor / this pattern / stop",
    "  Ctrl+F             the screen follows the music, or stays where it is",
    "",
    "*MOVING AND EDITING",
    "  Esc                edit mode on or off. When it is off, the note keys only sound",
    "  arrows             move one cell or row.  Tab, Shift+Tab: next, previous player.  PgUp, PgDn: 16 rows",
    "  [  ]               lower or raise the keyboard's octave",
    "  {  }               how many rows the cursor moves after a note",
    "  Ctrl+Left, Right   previous, next pattern in the song",
    "  Delete             clear the cell and move on.  Backspace: clear the cell and stay",
    "  Shift+Enter        insert a row for this player.  Shift+Backspace: remove one",
    "  Shift+arrows       select.  Ctrl+C, X, V: copy, cut, paste.  Ctrl+Z: undo",
    "  Ctrl+Up, Down      move the note or the selection a semitone.  With Shift: an octave",
    "",
    "*NOTES",
    "  lower octave       Z S X D C V G B H N J M , L . ; /   (Z is C, S is C\x88, X is D ... up to E)",
    "  upper octave       Q 2 W 3 E R 5 T 6 Y 7 U I 9 O 0 P   (Q is C, one octave higher)",
    "  note-off           A, 1 or `",
    "  spelling           on a note: Shift+3 sharp, Shift+B flat, Shift+N natural, Shift+X double sharp, Shift+D double flat",
    "  string             on a note: Alt+1 to Alt+4 choose the string, Alt+0 leaves it to the player",
    "",
    "*BOW, DYNAMIC AND MARKS: CLICK THE CELL, THEN TYPE",
    "  bow                D \x80 down   U \x81 up   S \x82 slurred, the same bow goes on   . none.  Unmarked notes alternate",
    "  dynamic            pp p mp mf f ff, sfz, fp and so on.  < grows and > fades, up to the next dynamic",
    "  marks              > \x86 accent   ^ \x87 marcato   _ \x85 tenuto   . \x83 staccato   ' \x84 wedge.  The same key again removes it",
    "",
    "*A COMMAND FOR ONE PLAYER",
    "  A command changes how that one player plays: plucked, muted, with a trill. Example: pluck, then bow again.",
    "  1.   Click the player's command cell on row 000. It is the first cell to the right of the marks.",
    "  2.   Type pizz without pausing. This player now plucks every note from here on.",
    "  3.   Click the same player's command cell on row 008 and type arco. From here the bow is back.",
    "  Some commands take a number: type it straight after the name. tr 1 (type t r 1) is a trill of one semitone.",
    "  Delete clears a command. The other players are not affected.",
    "",
    "*A COMMAND FOR THE WHOLE QUARTET",
    "  Tempo, meter and key belong to everyone, so they do not use a player's cell. Example: tempo 72 from row 008.",
    "  1.   Click any note cell on row 008.",
    "  2.   Press Ctrl+Enter. A list opens with \"Ensemble\" at the top and \"+ add\" selected.",
    "  3.   Press Enter, type bpm 72 and press Enter again.",
    "  4.   Press Esc to close the list. The new tempo is written above row 008.",
    "  Shorter: with the cursor on row 008, type /tempo 72 and press Enter.",
    "  In the same way: key D, key Bb, meter 3/4, rit 60 (slow down to 60 by the end of the pattern).",
    "",
    "*SEVERAL COMMANDS ON ONE ROW",
    "  Ctrl+Enter lists everything on the row: first the quartet's commands, then each player's. Up and down select a line, "
    "Enter changes it or adds one, left and right change its number, Delete removes it, Esc closes the list. A player's cell shows "
    "only the first command; a mark in its corner means there are more.",
    "",
    "*FILES AND SETTINGS",
    "  Ctrl+S, Ctrl+O     save, open (or the buttons)",
    "  instrument         click the instrument under a player's name to change it: violin, viola, cello, double bass",
    "  F2                 this player's settings: instrument, volume, tuning and more. Or click the player's name",
    "  /                  type a command by name: /title, /new, /render (a WAV in high quality), /instrument bass. Tab completes it",
    "  desktop app only   Ctrl+N new, Ctrl+R render, Ctrl+T title. A browser keeps these keys for itself",
    "  On a Mac, Cmd works wherever this page says Ctrl.",
    0};


#define HELP_W 104              /* the panel's width in letters, less the scroll bar */
static int help_wrap(const char *t, int in, char (*out)[HELP_W + 1], int n, int max)   /* a long line continues under its own text: in = that column */
{
    int first = 1;
    while (n < max) {
        int pad = first ? 0 : in, room = HELP_W - pad, len = (int)strlen(t), cut = len;
        if (len > room) { for (cut = room; cut > 0 && t[cut] != ' '; cut--) {} if (cut <= (first ? in : 0)) cut = room; }
        int e = cut; while (e > 0 && t[e - 1] == ' ') e--;
        snprintf(out[n++], HELP_W + 1, "%*s%.*s", pad, "", e, t); t += cut; while (*t == ' ') t++;
        first = 0; if (!*t) break;
    }
    return n;
}
int sqt_ui_cursor_x(const sqt_ui *u) { return u->view == V_HELP ? -1 : (fx((sqt_ui *)u, u->track, u->field) << 8) | FW[u->field]; }   /* where the cursor cell is, and its width: a magnified screen follows it */
static void draw_help(sqt_ui *u)
{
    rect(u, 0, PAT_Y, SQT_W, 284, C_PATBG); rect(u, 0, PAT_Y, SQT_W, 14, C_PANEL); text(u, 4, PAT_Y + 1, "Help  (F1 or Esc: back;  arrows, PgUp PgDn or the wheel scroll)", C_ACCENT);
    enum { MAXL = 200 }; static char lines[MAXL][HELP_W + 1]; int n = 0;
    for (int i = 0; HELP[i]; i++) { const char *h = HELP[i]; int in = !strncmp(h, "  - ", 4) ? 4 : h[0] == ' ' && h[2] >= '1' && h[2] <= '9' && h[3] == '.' ? 7 : 2; if (strlen(h) > 20 && h[19] == ' ' && h[20] == ' ' && h[21] != ' ') in = 21; n = help_wrap(h, in, lines, n, MAXL); }
    static const char *const GROUP[3] = {"*ONE PLAYER'S COMMANDS THAT STAY ON UNTIL CHANGED", "*ONE PLAYER'S COMMANDS FOR A SINGLE ROW", "*THE WHOLE QUARTET'S COMMANDS (CTRL+ENTER)"};
    static const int KIND[3] = {SQT_K_MODE, SQT_K_NOTE, SQT_K_SONG};
    for (int g = 0; g < 3; g++) {
        n = help_wrap("", 0, lines, n, MAXL); n = help_wrap(GROUP[g], 0, lines, n, MAXL);
        for (int c = 1; c < SQT_NCMD; c++) { const sqt_cmd_info *ci = &SQT_CMDS[c]; if (ci->kind != KIND[g]) continue; char b[400]; snprintf(b, sizeof b, "  %-5s  %s: %s", ci->name, ci->title, ci->help); n = help_wrap(b, 9, lines, n, MAXL); }
    }
    if (u->help_top > n - NROWS) u->help_top = n - NROWS; if (u->help_top < 0) u->help_top = 0;
    for (int k = 0; k < NROWS && u->help_top + k < n; k++) {
        const char *l = lines[u->help_top + k]; int head = l[0] == '*';
        text(u, 4, ROWS_Y + k * 12, l + head, head ? C_ACCENT : C_TEXT);
    }
    { char b[40]; int last = u->help_top + NROWS < n ? u->help_top + NROWS : n, H = NROWS * 12, h = H * NROWS / n, y = ROWS_Y + (n > NROWS ? (H - h) * u->help_top / (n - NROWS) : 0);
      if (h > H) h = H; snprintf(b, sizeof b, "lines %d-%d of %d", u->help_top + 1, last, n); text(u, SQT_W - 6 * (int)strlen(b) - 8, PAT_Y + 1, b, C_TEXT);
      rect(u, SQT_W - 5, ROWS_Y, 4, H, C_PANEL); rect(u, SQT_W - 5, y, 4, h, C_ACCENT); }
}

/* the player's settings: song settings first, then the instrument's parameters */
static const pf_instrument *inst_of(int i)
{
    static const pf_instrument *const T[SQT_NINST] = {&pf_instrument_violin, &pf_instrument_viola, &pf_instrument_cello, &pf_instrument_doublebass};
    return T[i >= 0 && i < SQT_NINST ? i : 0];
}
static const char *const STR_NAMES[SQT_NINST][4] = {{"E", "A", "D", "G"}, {"A", "D", "G", "C"}, {"A", "D", "G", "C"}, {"G", "D", "A", "E"}};
#define PV_FIXED 12             /* name ... columns, the four strings' tuning (7-10), the concert pitch (11) */
static int pv_count(sqt_ui *u) { return PV_FIXED + inst_of(u->s->player[u->psel].instrument)->param_count(); }
static void draw_playerview(sqt_ui *u)
{
    sqt_player *sp = &u->s->player[u->psel]; const pf_instrument *in = inst_of(sp->instrument); int n = pv_count(u);
    rect(u, 0, PAT_Y, SQT_W, 284, C_PATBG); rect(u, 0, PAT_Y, SQT_W, 14, C_PANEL);
    textf(u, 4, PAT_Y + 1, PCOL(u->psel), "Player %d: %s", u->psel + 1, sp->name);
    { int nch = 0; for (int q = 0; q < in->param_count(); q++) { const pf_param_info *pq = in->param_info(q); if (sqt_override_get(sp, pq->name, pq->def) != pq->def) nch++; }
      if (nch) textf(u, 150, PAT_Y + 1, C_ACCENT, "%d changed from factory: Shift+Del resets all, Del this one", nch); else text(u, 150, PAT_Y + 1, "all factory settings", C_DIM); }
    if (u->prow >= n) u->prow = n - 1; int top = u->prow - 10; if (top > n - NROWS) top = n - NROWS; if (top < 0) top = 0;
    for (int k = 0; k < NROWS && top + k < n; k++) {
        int i = top + k, y = ROWS_Y + k * 12; char name[64], val[64], unit[96] = ""; int over = 0;
        if (i == u->prow) rect(u, 0, y, SQT_W, 12, C_CURROW);
        switch (i) {
        case 0: strcpy(name, "Name"); snprintf(val, sizeof val, "%s%s", u->texting && u->text_dst == sp->name ? u->text : sp->name, u->texting && u->text_dst == sp->name ? "_" : ""); strcpy(unit, "Enter to type"); break;
        case 1: strcpy(name, "Instrument"); snprintf(val, sizeof val, "%s", SQT_INST_NAME[sp->instrument]); break;
        case 2: strcpy(name, "Volume"); snprintf(val, sizeof val, "%+.1f", sp->volume_db); strcpy(unit, "dB"); break;
        case 3: strcpy(name, "Pan"); snprintf(val, sizeof val, "%+.2f", sp->pan); strcpy(unit, "-1 left .. 1 right"); break;
        case 4: strcpy(name, "Humanize"); snprintf(val, sizeof val, "%d", (int)lrint(sp->humanize * 100)); strcpy(unit, "% (timing and velocity scatter)"); break;
        case 5: strcpy(name, "Body response"); snprintf(val, sizeof val, "%s", sp->body ? "on" : "off"); strcpy(unit, "the fitted body (if found)"); break;
        case 6: strcpy(name, "Note columns"); snprintf(val, sizeof val, "%d", sp->voices_shown); strcpy(unit, "shown in the pattern"); break;
        case 7: case 8: case 9: case 10: { static const char *R[4] = {"I", "II", "III", "IV"}; int k = i - 7; snprintf(name, sizeof name, "Tuning, string %s (%s)", R[k], STR_NAMES[sp->instrument][k]);
            snprintf(val, sizeof val, "%+.1f", sp->tune[k]); strcpy(unit, "cents from equal temperament (/tuning presets)"); over = sp->tune[k] != 0; break; }
        case 11: strcpy(name, "Concert pitch A4"); snprintf(val, sizeof val, "%.1f", u->s->a4); strcpy(unit, "Hz, the whole quartet's"); over = u->s->a4 != 440; break;
        default: {
            const pf_param_info *pi = in->param_info(i - PV_FIXED); double v = sqt_override_get(sp, pi->name, pi->def);
            over = v != pi->def;
            snprintf(name, sizeof name, "%s: %s", pi->group, pi->name); snprintf(val, sizeof val, pi->integer ? "%.0f" : "%.4g", v);
            if (over) snprintf(unit, sizeof unit, "(factory %.4g) %s", pi->def, pi->unit); else snprintf(unit, sizeof unit, "%s", pi->unit);
        }
        }
        char nb[44]; snprintf(nb, sizeof nb, "%s", name); text(u, 6, y, nb, i < PV_FIXED ? C_TEXT : C_DIM);
        if (over) glyph(u, 258, y, G_REC, C_ACCENT);
        text(u, 270, y, val, over ? C_ACCENT : C_TEXT); char ub[52]; snprintf(ub, sizeof ub, "%s", unit); text(u, 340, y, ub, C_DIM);
    }
}
static void pv_adjust(sqt_ui *u, int d, int big)
{
    sqt_player *sp = &u->s->player[u->psel]; const pf_instrument *in = inst_of(sp->instrument);
    switch (u->prow) {
    case 0: return;
    case 1: change_instrument(u, u->psel, (sp->instrument + d + SQT_NINST) % SQT_NINST); return;
    case 2: sp->volume_db += d * (big ? 3 : .5); if (sp->volume_db < -40) sp->volume_db = -40; if (sp->volume_db > 20) sp->volume_db = 20; break;
    case 3: sp->pan += d * (big ? .25 : .05); if (sp->pan < -1) sp->pan = -1; if (sp->pan > 1) sp->pan = 1; break;
    case 4: sp->humanize += d * (big ? .25 : .05); if (sp->humanize < 0) sp->humanize = 0; if (sp->humanize > 1) sp->humanize = 1; break;
    case 5: sp->body = !sp->body; break;
    case 6: sp->voices_shown += d; if (sp->voices_shown < 1) sp->voices_shown = 1; if (sp->voices_shown > SQT_VOICES) sp->voices_shown = SQT_VOICES; break;
    case 7: case 8: case 9: case 10: { double *t = &sp->tune[u->prow - 7]; *t += d * (big ? 2 : .5); if (*t < -50) *t = -50; if (*t > 50) *t = 50; break; }
    case 11: u->s->a4 += d * (big ? 1 : .5); if (u->s->a4 < 415) u->s->a4 = 415; if (u->s->a4 > 466) u->s->a4 = 466; break;
    default: {
        const pf_param_info *pi = in->param_info(u->prow - PV_FIXED); double v = sqt_override_get(sp, pi->name, pi->def);
        double st = pi->integer ? 1 : (pi->max - pi->min) / (big ? 20 : 200); v += d * st; if (v < pi->min) v = pi->min; if (v > pi->max) v = pi->max;
        if (!pi->integer) v = lrint(v / st) * st;
        if (!pi->integer && pi->def == 0 && v > 0 && v < (pi->max - pi->min) / 20) v = d > 0 ? (pi->max - pi->min) / 20 : 0;   /* a switched-on feature (bow width ...): not a hair's breadth of it */
        sqt_override_set(sp, pi->name, v); say(u, "%s: %s = %.4g %s", sp->name, pi->name, v, pi->unit);
    }
    }
    changed(u);
}
static void pv_default(sqt_ui *u)
{
    sqt_player *sp = &u->s->player[u->psel];
    if (u->prow >= 7 && u->prow <= 10) { sp->tune[u->prow - 7] = 0; say(u, "tuning back to equal temperament"); changed(u); return; }
    if (u->prow == 11) { u->s->a4 = 440; say(u, "A4 = 440 Hz"); changed(u); return; }
    if (u->prow < PV_FIXED) return;
    const pf_param_info *pi = inst_of(sp->instrument)->param_info(u->prow - PV_FIXED);
    for (int i = 0; i < sp->n_ovr; i++) if (!strcmp(sp->ovr[i].name, pi->name)) { sp->ovr[i] = sp->ovr[--sp->n_ovr]; break; }
    say(u, "%s back to its default", pi->name); changed(u);
}

/* text with {keys} in the accent colour */
static void keytext(sqt_ui *u, int x, int y, const char *s, int maxx, int base)
{
    int col = base;
    for (; *s && x <= maxx - SQT_FW; s++) {
        if (*s == '{') { col = C_ACCENT; continue; }
        if (*s == '}') { col = base; continue; }
        glyph(u, x, y, (unsigned char)*s, col); x += SQT_FW;
    }
}
static void hotkeys(sqt_ui *u, char *b, int cap)   /* what the keys do here, now */
{
    int n = 0; b[0] = 0;
    #define ADD(...) do { if (n < cap) n += snprintf(b + n, (size_t)(cap - n), __VA_ARGS__); } while (0)
    if (u->prompting) {
        char w[24] = {0}; int k = 0; while (u->pbuf[k] && u->pbuf[k] != ' ' && k < 23) { w[k] = u->pbuf[k]; k++; }
        int first = -1, m = scmd_matches(w, &first);
        if (!m) ADD("no command starts with \"%s\"", w);
        else if (m == 1 || strchr(u->pbuf, ' ')) ADD("{/%s} %s  %s", SCMDS[first].name, SCMDS[first].args, SCMDS[first].help);
        else { ADD("{Tab} completes:"); for (int i = 0; i < NSCMD; i++) if (!strncmp(SCMDS[i].name, w, strlen(w))) ADD(" %s", SCMDS[i].name); }
        return;
    }
    if (u->texting) { ADD("type   {Enter} done   {Esc} cancel"); return; }
    if (u->view == V_BROWSE) { ADD("{\xa1\xa2} choose  {Enter} open  {type} jump to a name  {Esc} close"); return; }
    if (u->view == V_HELP) { ADD("{\xa1\xa2} scroll  {PgUp PgDn} pages  {F1 Esc} back  {/} commands"); return; }
    if (u->view == V_PLAYER) { ADD("{\xa1\xa2} choose  {\xa3\xa4} change ({Shift} more)  {Del} default  {Tab} next player  {Enter} name  {Esc} back  {/} commands"); return; }
    if (!u->edit) { ADD("edit mode off: the keys audition   {Esc} edit   {Space} play   {F1} help   {/} commands"); return; }
    const sqt_cell *c = cur(u); int kc = sqt_key_at(u->s, u->ord, u->row);
    switch (u->field) {
    case F_N0: case F_N1: case F_N2: {
        int note = c->note[u->field - F_N0];
        if (note && note != SQT_OFF) {
            static const char KEY[5] = {'D', 'B', 'N', '#', 'X'}; static const char ACC[5] = {'d', 'b', '-', '#', 'x'};
            ADD("spell (Shift):");
            char cur_t[4]; sqt_note_text(note, sqt_cell_spell(c, u->field - F_N0), kc, u->s->flats, cur_t);
            for (int a = -2; a <= 2; a++) {
                int sp = sqt_spell_for(note, a); if (!sp) continue;
                char nm[4]; sqt_note_text(note, sp, kc, u->s->flats, nm); int ag = ACC[a + 2] == '#' ? G_SHARP : ACC[a + 2] == 'b' ? G_FLAT : ACC[a + 2] == 'x' ? G_DSHARP : ACC[a + 2] == 'd' ? G_DFLAT : 0;
                int now = nm[0] == cur_t[0];
                if (ag) ADD(" {%c} %s%c%c%s", KEY[a + 2], now ? "[" : "", nm[0], ag, now ? "]" : ""); else ADD(" {%c} %s%c%s", KEY[a + 2], now ? "[" : "", nm[0], now ? "]" : "");
            }
            { int stc = sqt_cell_string(c, u->field - F_N0); ADD("   {Alt+1-4} string I-IV%s%s%s  {A} off  {/} commands", stc ? " [" : "", stc ? ROMAN[stc] : "", stc ? "]" : ""); }
        } else ADD("play the keys above (octave %d: {[ ]} change it)   {A} off   {Del} clear   {/} commands", u->octave);
        break; }
    case F_BOW: ADD("{D} \x80 down-bow  {U} \x81 up-bow  {S} \x82 slurred (same bow)  {.} none   unmarked notes alternate   {/} commands"); break;
    case F_DYN: ADD("type {p pp ppp mp mf f ff fff}  {sfz sf rfz fp sfp}   {<} crescendo  {>} diminuendo   {/} commands"); break;
    case F_ART: ADD("{>} \x86 accent  {^} \x87 marcato  {_} \x85 tenuto  {.} \x83 staccato  {'} \x84 wedge   (they toggle; _ + . = portato)"); break;
    case F_CMD: case F_PAR:
        if (u->tl && u->now - u->tlast < 1.2 && u->field == F_CMD) {
            ADD("\"%s\":", u->tb); for (int k = 1; k < SQT_NCMD; k++) if (!strncmp(SQT_CMDS[k].name, u->tb, (size_t)u->tl)) ADD(" {%s}", SQT_CMDS[k].name);
        } else if (c->cmd) {
            const sqt_cmd_info *ci = &SQT_CMDS[c->cmd]; int more = sqt_x_count(pat(u), u->row, u->track);
            if (more) ADD("{%s} %s  +%d more   {Ctrl+Enter} all this row's commands", ci->name, ci->title, more);
            else { ADD("{%s} %s: %s", ci->name, ci->title, ci->help); if (ci->pmax) ADD("  (%d-%d)", ci->pmin, ci->pmax); }
        } else ADD("this player: type {pizz arco trem spic tr sord} ...   whole quartet: {Ctrl+Enter}, or {/tempo 72}   {F1} help");
        break;
    }
    #undef ADD
}
/* the typing keyboard as a piano: two rows of keys, the lower from the octave, the upper an octave higher; the key for the note
 * under the cursor is lit */
/* one piano across the quartet's range (C2-C8, from C1 with a double bass): while playing, each key the players sound lit in their colours
 * (a unison in stripes, one per player); the typing keys lettered (lower row from the octave, upper row an octave higher); stopped, the
 * cursor's note lit */
static void key_fill(sqt_ui *u, int x, int y, int w, int h, const int *who, int n, int base)
{
    if (!n) { rect(u, x, y, w, h, base); return; }
    for (int k = 0; k < n; k++) { int y0 = y + h * k / n, y1 = y + h * (k + 1) / n; rect(u, x, y0, w, y1 - y0, PCOL(who[k])); }
}
static void draw_keyboard(sqt_ui *u)
{
    static const char *LOW = "zsxdcvgbhnjm", *HIGH = "q2w3er5t6y7ui9o0p";
    static const int WHITE[12] = {1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1};
    int lo = 36; for (int p = 0; p < SQT_PLAYERS; p++) if (u->s->player[p].instrument == SQT_I_BASS) lo = 24;
    const int KY = 425, KW = 13, BW = 9, WH = 27, BH = 15, X0 = 30, NW = 43;
    int active = u->edit && u->view == V_PATTERN && u->field <= F_N2, typ = 12 * (u->octave + 1);
    int lit = -1; if (!u->st.playing) { const sqt_cell *c = cur(u); int n = c->note[u->field <= F_N2 ? u->field - F_N0 : 0]; if (n && n != SQT_OFF) lit = n; }
    int who[128][SQT_PLAYERS], nwho[128]; memset(nwho, 0, sizeof nwho);
    if (u->st.playing) for (int p = 0; p < SQT_PLAYERS; p++) for (int q = 0; q < u->st.n_snd[p]; q++) {
        int m = (int)lrint(u->st.snd[p][q].pitch); if (m < 0 || m > 127 || u->st.snd[p][q].level < .02f) continue;
        int dup = 0; for (int k = 0; k < nwho[m]; k++) dup |= who[m][k] == p; if (!dup && nwho[m] < SQT_PLAYERS) who[m][nwho[m]++] = p;
    }
    rect(u, 0, KY - 1, SQT_W, WH + 2, C_PATBG);
    int nk = 0; for (int w = 0; nk < 128 && w < NW; nk++) if (WHITE[(lo + nk) % 12]) w++;   /* keys from lo up to the 43rd white key */
    for (int k = 0, wi = 0; k < nk; k++) {
        int m = lo + k; if (!WHITE[m % 12]) continue;
        int x = X0 + wi * KW, on = m == lit;
        key_fill(u, x, KY, KW - 1, WH, who[m], nwho[m], on ? C_ACCENT : active ? C_NOTE : C_HI); addhit(u, x, KY, KW, WH, B_KEY, m - typ);
        char ch = 0; if (m - typ >= 12 && m - typ < 12 + 17) ch = HIGH[m - typ - 12]; else if (m - typ >= 0 && m - typ < 12) ch = LOW[m - typ];
        if (ch) glyph(u, x + (KW - 1 - 5) / 2, KY + BH + (WH - BH - 8) / 2 - 1, ch >= 'a' ? ch - 32 : ch, nwho[m] ? C_BG : C_PATBG);
        else if (m % 12 == 0) { char o[4]; snprintf(o, sizeof o, "%d", m / 12 - 1); stext(u, x + 4, KY + WH - 10, o, nwho[m] ? C_BG : C_DIM); }   /* the Cs: their octave */
        wi++;
    }
    for (int k = 0, wi = 0; k < nk; k++) {
        int m = lo + k; if (WHITE[m % 12]) { wi++; continue; }
        int bx = X0 + wi * KW - BW / 2 - 1, on = m == lit;
        key_fill(u, bx, KY, BW, BH, who[m], nwho[m], on ? C_ACCENT : C_BG); rect(u, bx, KY, BW, 1, C_HI); addhit(u, bx, KY, BW, BH, B_KEY, m - typ);
        char ch = 0; if (m - typ >= 12 && m - typ < 12 + 17) ch = HIGH[m - typ - 12]; else if (m - typ >= 0 && m - typ < 12) ch = LOW[m - typ];
        if (ch) glyph(u, bx + (BW - 5) / 2, KY + (BH - 8) / 2 - 1, ch >= 'a' ? ch - 32 : ch, nwho[m] || on ? C_BG : active ? C_TEXT : C_DIM);
    }
}
static void draw_browse(sqt_ui *u)
{
    rect(u, 0, PAT_Y, SQT_W, 284, C_PATBG); rect(u, 0, PAT_Y, SQT_W, 14, C_PANEL);
    text(u, 4, PAT_Y + 1, u->btitle, C_ACCENT);
    if (u->bsel < u->btop) u->btop = u->bsel; if (u->bsel >= u->btop + NROWS) u->btop = u->bsel - NROWS + 1;
    for (int k = 0; k < NROWS && u->btop + k < u->bn; k++) {
        int i = u->btop + k, y = ROWS_Y + k * 12; const char *l = u->bline[i];
        if (i == u->bsel) rect(u, 0, y, SQT_W, 12, C_CURROW);
        int folder = l[0] && l[strlen(l) - 1] == '/', special = l[0] == '[';
        char b[106]; snprintf(b, sizeof b, "%s", l);
        text(u, 10, y, b, folder ? C_ACCENT : special ? C_CMD : C_TEXT);
        addhit(u, 0, y, SQT_W, 12, B_BROWSE, i);
    }
}
static void draw_status(sqt_ui *u)
{
    char hk[400]; hotkeys(u, hk, sizeof hk);
    if (u->view == V_PATTERN && !u->prompting && !u->texting) {    /* a subdivision starting on the cursor's row: its ratio first */
        int sp = -1, lv = -1; const sqt_pattern *P = pat(u);
        if (u->row < P->rows) { int i = sqt_x_find(P, u->row, SQT_ENS, SQT_C_SUB); if (i >= 0) sp = P->x[i].param; i = sqt_x_find(P, u->row, SQT_ENS, SQT_C_LVL); if (i >= 0) lv = P->x[i].param; }
        char pre[64] = ""; int pn = 0;
        if (sp > 0) pn += snprintf(pre + pn, sizeof pre - pn, "{%d:%d} subdivision   ", sp / 10, sp % 10);
        if (lv >= 0) pn += snprintf(pre + pn, sizeof pre - pn, "{lvl %+d} level   ", lv - 50);
        if (pn) { char t2[400]; snprintf(t2, sizeof t2, "%s%s", pre, hk); snprintf(hk, sizeof hk, "%s", t2); }
    }
    rect(u, 0, 455, SQT_W, 12, C_BG); keytext(u, 4, 455, hk, SQT_W - 2, C_DIM);
    rect(u, 0, 468, SQT_W, 12, C_TITLE);
    char kn[16], kg[24], r[96]; sqt_key_name(sqt_key_at(u->s, u->ord, u->row), kn); key_glyphs(kn, kg, sizeof kg);
    snprintf(r, sizeof r, "%s Key %s%s Oct %d Step %d %s", u->follow ? "Follow" : "", kg, !u->s->flats || strcmp(kn, "C") ? "" : " \x89", u->octave, u->step, u->edit ? "EDIT" : "    ");
    int rx = SQT_W - 4 - 6 * (int)strlen(r);
    if (u->prompting) { char b[80]; snprintf(b, sizeof b, "/%s_", u->pbuf); text(u, 4, 468, b, C_ACCENT); }
    else if (u->progress >= 0) { int w = (int)(u->progress * 200); rect(u, 4, 470, 200, 8, C_LO); rect(u, 4, 470, w, 8, C_ACCENT); textf(u, 210, 468, C_TEXT, "rendering %d%%", (int)(u->progress * 100)); }
    else if (u->msg[0] && u->now - u->msg_t < 8) { char b[100]; snprintf(b, sizeof b, "%s", u->msg); keytext(u, 4, 468, b, rx - 6, C_TEXT); }
    text(u, rx, 468, r, u->edit ? C_RED : C_DIM);
}

void sqt_ui_draw(sqt_ui *u, uint32_t *pixels)
{
    u->px = pixels; u->nhit = 0; rect(u, 0, 0, SQT_W, SQT_H, C_BG);
    draw_title(u); draw_song_panel(u); draw_order(u); for (int p = 0; p < SQT_PLAYERS; p++) draw_player(u, p);
    if (u->view == V_HELP) draw_help(u); else if (u->view == V_PLAYER) draw_playerview(u); else if (u->view == V_BROWSE) draw_browse(u); else draw_pattern(u);
    if (u->view == V_PATTERN) draw_keyboard(u);
    draw_status(u);
    if (u->insp && u->view == V_PATTERN) draw_inspector(u);
    if (u->modal) draw_modal(u);
}

/* ---- editing ---- */
static int piano(int key)
{
    static const char *lo = "zsxdcvgbhnjm,l.;", *hi = "q2w3er5t6y7ui9o0p";   /* ('/' opens the command prompt) */
    const char *a = strchr(lo, key); if (key && a) return (int)(a - lo);
    const char *b = strchr(hi, key); if (key && b) return 12 + (int)(b - hi);
    return -1;
}
static void move_row(sqt_ui *u, int d)
{
    int rows = pat(u)->rows; u->row += d;
    if (u->row < 0) u->row = u->follow && u->st.playing ? 0 : (u->row % rows + rows) % rows;
    if (u->row >= rows) u->row = u->row % rows;
}
static void move_field(sqt_ui *u, int d)
{
    for (int k = 0; k < NF * SQT_PLAYERS; k++) {
        u->field += d;
        if (u->field >= NF) { u->field = 0; u->track = (u->track + 1) % SQT_PLAYERS; }
        if (u->field < 0) { u->field = NF - 1; u->track = (u->track + SQT_PLAYERS - 1) % SQT_PLAYERS; }
        if (field_shown(u, u->track, u->field)) return;
    }
}
static void typing(sqt_ui *u, char c)
{
    if (u->now - u->tlast > 1.2 || u->trow != u->row || u->ttrack != u->track || u->tfield != u->field || u->tord != u->ord) u->tl = 0;
    if (u->tl < 7) u->tb[u->tl++] = c; u->tb[u->tl] = 0;
    u->tlast = u->now; u->trow = u->row; u->ttrack = u->track; u->tfield = u->field; u->tord = u->ord;
}
static void set_dyn(sqt_ui *u, char c)
{
    sqt_cell *x = cur(u);
    if (c == '<' || c == '>') { snapshot(u); x->dyn = c == '<' ? SQT_DYN_CRESC : SQT_DYN_DIM; u->tl = 0; changed(u); audition_row(u, 0); return; }
    if (!strchr("pmfszr", c)) return;
    for (int pass = 0; pass < 2; pass++) {
        typing(u, c); int prefix = 0;
        for (int d = 1; d < SQT_DYN_CRESC; d++) {
            if (!strcmp(SQT_DYN_NAMES[d], u->tb)) { snapshot(u); x->dyn = (unsigned char)d; changed(u); audition_row(u, 0); return; }
            if (!strncmp(SQT_DYN_NAMES[d], u->tb, (size_t)u->tl)) prefix = 1;
        }
        if (prefix) return;
        u->tl = 0;
    }
}
static void set_cmd(sqt_ui *u, char c)
{
    sqt_cell *x = cur(u); if (c < 'a' || c > 'z') return;
    for (int pass = 0; pass < 2; pass++) {
        typing(u, c); int pick = 0;
        if (u->tl == 1) { u->tcmd0 = x->cmd; u->tpar0 = x->param; }   /* a new name: what it replaces */
        for (int k = 1; k < SQT_NCMD; k++) if (!strcmp(SQT_CMDS[k].name, u->tb)) { pick = k; break; }
        if (!pick) for (int k = 1; k < SQT_NCMD; k++) if (!strncmp(SQT_CMDS[k].name, u->tb, (size_t)u->tl)) { pick = k; break; }
        if (pick && sqt_is_ensemble(pick)) {                      /* the whole quartet's: the inspector, the name so far in its entry */
            if (x->cmd != u->tcmd0 || x->param != u->tpar0) { snapshot(u); x->cmd = u->tcmd0; x->param = u->tpar0; changed(u); }
            insp_open(u, SQT_ENS); iline L[96]; int n = insp_lines(u, L, 96);
            for (int i = 0; i < n; i++) if (L[i].who == SQT_ENS && L[i].xi == -2) u->isel = i;
            u->texting = 1; u->text_act = 1; u->insp_auto = 1; u->text_dst = u->text; u->text_cap = sizeof u->text; snprintf(u->text, sizeof u->text, "%s", u->tb);
            say(u, "%s: %s (the whole quartet's)", SQT_CMDS[pick].name, SQT_CMDS[pick].help); u->tl = 0; return;
        }
        if (pick) {
            snapshot(u); if (pick != u->tcmd0) x->param = (unsigned short)SQT_CMDS[pick].pdef; else x->param = u->tpar0; x->cmd = (unsigned char)pick;
            char alts[64] = ""; int n = 0;
            for (int k = 1; k < SQT_NCMD; k++) if (k != pick && !strncmp(SQT_CMDS[k].name, u->tb, (size_t)u->tl)) n += snprintf(alts + n, sizeof alts - n, " %s", SQT_CMDS[k].name);
            say(u, "%s: %s%s%s", SQT_CMDS[pick].name, SQT_CMDS[pick].help, n ? "  | also:" : "", alts);
            changed(u); audition_row(u, 0); return;
        }
        u->tl = 0;
    }
}
static void set_param(sqt_ui *u, char c)
{
    sqt_cell *x = cur(u);
    if (c < '0' || c > '9') return;
    typing(u, c); snapshot(u);
    int v = u->tl == 1 ? c - '0' : (x->param * 10 + (c - '0')) % 1000;
    if (x->cmd == SQT_C_SUL && (c == 'i' || c == 'v')) v = x->param;
    x->param = (unsigned short)v;
    if (x->cmd && SQT_CMDS[x->cmd].pmax && v > SQT_CMDS[x->cmd].pmax) say(u, "%s takes %d to %d", SQT_CMDS[x->cmd].name, SQT_CMDS[x->cmd].pmin, SQT_CMDS[x->cmd].pmax);
    changed(u); audition_row(u, 0);
}
static void clear_field(sqt_ui *u)
{
    sqt_cell *x = cur(u); snapshot(u);
    switch (u->field) {
    case F_N0: case F_N1: case F_N2: x->note[u->field - F_N0] = 0; break;
    case F_BOW: x->bow = 0; break;
    case F_DYN: x->dyn = 0; break;
    case F_ART: x->art = 0; break;
    case F_CMD: case F_PAR: sqt_part_clear_cmd(pat(u), u->row, u->track); break;   /* its next command (if any) moves up */
    }
    changed(u); audition_row(u, 0);
}
static void sel_rect(sqt_ui *u, int *r0, int *r1, int *t0, int *t1)
{
    if (u->sel) { *r0 = u->sr0 < u->sr1 ? u->sr0 : u->sr1; *r1 = u->sr0 < u->sr1 ? u->sr1 : u->sr0; *t0 = u->st0 < u->st1 ? u->st0 : u->st1; *t1 = u->st0 < u->st1 ? u->st1 : u->st0; }
    else { *r0 = *r1 = u->row; *t0 = *t1 = u->track; }
}
static void copy(sqt_ui *u, int cut)
{
    int r0, r1, t0, t1; sel_rect(u, &r0, &r1, &t0, &t1); if (cut) snapshot(u);
    u->clip_r = r1 - r0 + 1; u->clip_t = t1 - t0 + 1;
    for (int r = 0; r < u->clip_r; r++) for (int t = 0; t < u->clip_t; t++) {
        u->clip[r * SQT_PLAYERS + t] = pat(u)->cell[r0 + r][t0 + t];
        if (cut) memset(&pat(u)->cell[r0 + r][t0 + t], 0, sizeof(sqt_cell));
    }
    sqt_pattern *P = pat(u); u->clip_nx = 0; u->clip_ens = t0 == 0 && t1 == SQT_PLAYERS - 1;
    for (int i = P->n_x - 1; i >= 0; i--) { sqt_xcmd x = P->x[i]; int ens = x.who == SQT_ENS;
        if (x.row < r0 || x.row > r1 || (ens ? !u->clip_ens : x.who < t0 || x.who > t1)) continue;
        if (u->clip_nx < SQT_MAXX) { x.row = (unsigned char)(x.row - r0); if (!ens) x.who = (unsigned char)(x.who - t0); u->clip_x[u->clip_nx++] = x; }
        if (cut) sqt_x_del(P, i); }
    say(u, "%s %d rows x %d players", cut ? "cut" : "copied", u->clip_r, u->clip_t); if (cut) changed(u);
}
static void paste(sqt_ui *u)
{
    if (!u->clip_r) { say(u, "nothing copied"); return; }
    snapshot(u);
    for (int r = 0; r < u->clip_r && u->row + r < pat(u)->rows; r++) for (int t = 0; t < u->clip_t && u->track + t < SQT_PLAYERS; t++)
        pat(u)->cell[u->row + r][u->track + t] = u->clip[r * SQT_PLAYERS + t];
    sqt_pattern *P = pat(u); int ens = u->clip_ens && u->track == 0;
    for (int i = P->n_x - 1; i >= 0; i--) { const sqt_xcmd *x = &P->x[i];      /* what was under the paste goes */
        if (x->row >= u->row && x->row < u->row + u->clip_r && (x->who == SQT_ENS ? ens : x->who >= u->track && x->who < u->track + u->clip_t)) sqt_x_del(P, i); }
    for (int i = u->clip_nx - 1; i >= 0; i--) { sqt_xcmd x = u->clip_x[i]; int row = u->row + x.row, who = x.who == SQT_ENS ? SQT_ENS : u->track + x.who;
        if (row < P->rows && (x.who == SQT_ENS ? ens : who < SQT_PLAYERS)) sqt_x_add(P, row, who, x.cmd, x.param); }
    say(u, "pasted"); changed(u);
}
static void transpose(sqt_ui *u, int d)
{
    int r0, r1, t0, t1; sel_rect(u, &r0, &r1, &t0, &t1); snapshot(u);
    for (int r = r0; r <= r1; r++) for (int t = t0; t <= t1; t++) for (int v = 0; v < SQT_VOICES; v++) {
        unsigned char *n = &pat(u)->cell[r][t].note[v]; if (!*n || *n == SQT_OFF) continue;
        int x = *n + d; if (x >= 1 && x <= 127) { *n = (unsigned char)x; sqt_cell_set_spell(&pat(u)->cell[r][t], v, 0); }
    }
    say(u, "transposed %+d", d); changed(u); audition_row(u, 0);
}
static const char *ACC_NAME[5] = {"double flat", "flat", "natural", "sharp", "double sharp"};
static void respell(sqt_ui *u, int acc)          /* write the note under the cursor (or every note in the selection) with this accidental */
{
    int r0, r1, t0, t1; sel_rect(u, &r0, &r1, &t0, &t1); int done = 0, cant = 0; snapshot(u);
    for (int r = r0; r <= r1; r++) for (int t = t0; t <= t1; t++) for (int v = 0; v < SQT_VOICES; v++) {
        if (!u->sel && (t != u->track || v != u->field - F_N0)) continue;
        sqt_cell *c = &pat(u)->cell[r][t]; int n = c->note[v]; if (!n || n == SQT_OFF) continue;
        int sp = sqt_spell_for(n, acc);
        if (sp) { sqt_cell_set_spell(c, v, sp); done++; }
        else if (u->sel && acc == 0) { sqt_cell_set_spell(c, v, 0); done++; }   /* a selection "natural": black keys back to the default */
        else cant++;
    }
    if (!u->sel && cant) { char nm[4]; sqt_note_text(cur(u)->note[u->field - F_N0], 0, sqt_key_at(u->s, u->ord, u->row), u->s->flats, nm); say(u, "%c%s can't be written with a %s", nm[0], nm[1] == '-' ? "" : nm[1] == '#' ? "\x88" : "\x89", ACC_NAME[acc + 2]); }
    else say(u, "%d note%s written with %s%s", done, done == 1 ? "" : "s", acc == 0 ? "no accidental" : ACC_NAME[acc + 2], acc == 1 || acc == -1 ? "s" : acc ? "s" : "");
    if (done) { changed(u); audition_row(u, 0); }
}
static void set_strings(sqt_ui *u, int st)          /* the string of the note under the cursor (or of every note in the selection); 0 = free */
{
    int r0, r1, t0, t1, done = 0; sel_rect(u, &r0, &r1, &t0, &t1); snapshot(u);
    for (int r = r0; r <= r1; r++) for (int t = t0; t <= t1; t++) for (int v = 0; v < SQT_VOICES; v++) {
        if (!u->sel && (t != u->track || v != u->field - F_N0)) continue;
        sqt_cell *c = &pat(u)->cell[r][t]; if (!c->note[v] || c->note[v] == SQT_OFF) continue;
        sqt_cell_set_string(c, v, st); done++;
    }
    if (!done) { say(u, "no note there"); return; }
    static const char *VN[4] = {"E", "A", "D", "G"}, *LO[4] = {"A", "D", "G", "C"};
    int ins = u->s->player[u->track].instrument; const char *nm = st ? (ins == SQT_I_VIOLIN ? VN[st - 1] : ins == SQT_I_BASS ? (const char *[]){"G", "D", "A", "E"}[st - 1] : LO[st - 1]) : "";
    if (st) say(u, "%d note%s on string %s (%s)", done, done == 1 ? "" : "s", ROMAN[st], nm); else say(u, "%d note%s: the player chooses the string", done, done == 1 ? "" : "s");
    changed(u); audition_row(u, 0);
}
static void shift_rows(sqt_ui *u, int insert)
{
    sqt_pattern *P = pat(u); int t = u->track; snapshot(u);
    if (insert) { for (int r = P->rows - 1; r > u->row; r--) P->cell[r][t] = P->cell[r - 1][t]; memset(&P->cell[u->row][t], 0, sizeof(sqt_cell)); }
    else { for (int r = u->row; r < P->rows - 1; r++) P->cell[r][t] = P->cell[r + 1][t]; memset(&P->cell[P->rows - 1][t], 0, sizeof(sqt_cell)); }
    sqt_x_shift(P, u->row, insert ? 1 : -1, t);         /* the part's other commands move with its cells */
    changed(u);
}
static void play(sqt_ui *u, int mode, int from_cursor, int from_start)
{
    if (!u->h.play) return;
    int ord = from_start ? 0 : u->ord, row = from_cursor ? u->row : 0;
    u->h.play(u->h.ctx, u->s, mode, curpat(u), ord, row);
}
static void stop(sqt_ui *u) { if (u->h.stop) u->h.stop(u->h.ctx); }
static void toggle_play(sqt_ui *u, int mode, int from_cursor) { if (u->st.playing) stop(u); else play(u, mode, from_cursor, 0); }

static void begin_text(sqt_ui *u, char *dst, int cap) { u->text_act = 0; u->texting = 1; u->text_dst = dst; u->text_cap = cap; snprintf(u->text, sizeof u->text, "%s", dst); }
static void text_key(sqt_ui *u, int key, int ch)
{
    int n = (int)strlen(u->text);
    if (key == SQT_K_ENTER && u->text_act) { u->texting = 0; u->text_act = 0; insp_commit(u); if (u->insp_auto) u->insp = 0; }
    else if (key == SQT_K_ENTER) { snprintf(u->text_dst, (size_t)u->text_cap, "%s", u->text); u->texting = 0; changed(u); }
    else if (key == SQT_K_ESC) { u->texting = 0; u->text_act = 0; if (u->insp_auto) u->insp = 0; }
    else if (key == SQT_K_BACKSPACE) { if (n) u->text[n - 1] = 0; }
    else if (ch >= 32 && ch < 127 && n < u->text_cap - 1 && n < (int)sizeof u->text - 1) { u->text[n] = (char)ch; u->text[n + 1] = 0; }
}

static void audition_row(sqt_ui *u, int note_edit)  /* an edit: hear the player's notes on this row as they play there */
{
    if (!u->h.audition_row || (u->st.playing && !note_edit)) return;
    u->h.audition_row(u->h.ctx, u->s, u->ord, u->row, u->track);
}

static void ens_cmd(sqt_ui *u, int cmd, int param)  /* the whole quartet's command at the cursor row (replacing one of its kind) */
{
    if (sqt_x_set(pat(u), u->row, SQT_ENS, cmd, param) < 0) { say(u, "this pattern holds no more commands"); return; }
    char pt[16]; sqt_cmd_param_text(cmd, param, pt, sizeof pt); say(u, "row %03d, the ensemble: %s %s", u->row, SQT_CMDS[cmd].name, pt); changed(u);
}
static void slash(sqt_ui *u, const char *line)
{
    char w[24] = {0}; const char *arg = line; int n = 0;
    while (*arg == ' ' || *arg == '/') arg++;
    while (*arg && *arg != ' ' && n < 23) w[n++] = *arg++;
    while (*arg == ' ') arg++;
    int first = -1, m = scmd_matches(w, &first), exact = -1;
    for (int i = 0; i < NSCMD; i++) if (!strcmp(SCMDS[i].name, w)) exact = i;
    if (exact < 0 && m != 1) { say(u, m ? "/%s: which one? (Tab shows them)" : "/%s: no such command (/help)", w); return; }
    const char *c = SCMDS[exact >= 0 ? exact : first].name; double x = atof(arg); sqt_player *pl = &u->s->player[u->track];
    if (!strcmp(c, "help")) u->view = V_HELP;
    else if (!strcmp(c, "respell")) {
        int acc = !strncmp(arg, "double-sharp", 3) && arg[7] == 's' ? 2 : !strncmp(arg, "double-flat", 8) ? -2 : !strcmp(arg, "x") || !strcmp(arg, "##") ? 2 : !strcmp(arg, "bb") || !strcmp(arg, "d") ? -2
                : !strncmp(arg, "sh", 2) || !strcmp(arg, "#") || !strcmp(arg, "s") ? 1 : !strncmp(arg, "fl", 2) || !strcmp(arg, "b") || !strcmp(arg, "f") ? -1 : !strncmp(arg, "na", 2) || !strcmp(arg, "n") ? 0 : 9;
        if (!strncmp(arg, "double-s", 8)) acc = 2;
        if (acc == 9 || u->field > F_N2) { say(u, acc == 9 ? "/respell natural | sharp | flat | double-sharp | double-flat" : "/respell: put the cursor on a note"); return; }
        respell(u, acc);
    }
    else if (!strcmp(c, "string")) {
        int st = !strcmp(arg, "IV") || !strcmp(arg, "iv") || !strcmp(arg, "4") ? 4 : !strcmp(arg, "III") || !strcmp(arg, "iii") || !strcmp(arg, "3") ? 3 : !strcmp(arg, "II") || !strcmp(arg, "ii") || !strcmp(arg, "2") ? 2
               : !strcmp(arg, "I") || !strcmp(arg, "i") || !strcmp(arg, "1") ? 1 : !strncmp(arg, "free", 4) || !strncmp(arg, "auto", 4) || !strcmp(arg, "0") ? 0 : -1;
        if (st < 0 || u->field > F_N2) { say(u, st < 0 ? "/string I | II | III | IV | free" : "/string: put the cursor on a note"); return; }
        set_strings(u, st);
    }
    else if (!strcmp(c, "tuning")) {
        int k = !strncmp(arg, "eq", 2) ? SQT_TUNE_EQUAL : !strncmp(arg, "pu", 2) ? SQT_TUNE_PURE : !strncmp(arg, "go", 2) ? SQT_TUNE_GOOD : !strncmp(arg, "ty", 2) ? SQT_TUNE_TYPICAL : !strncmp(arg, "lo", 2) ? SQT_TUNE_LOOSE : -1;
        if (k < 0) { say(u, "/tuning equal | pure | good | typical | loose [seed]"); return; }
        const char *sp2 = strchr(arg, ' '); unsigned seed = sp2 ? (unsigned)atoi(sp2) : (unsigned)(u->now * 1000) ;
        sqt_tuning_preset(u->s, k, seed);
        static const char *D[5] = {"equal temperament", "pure fifths", "a professional quartet just after tuning", "a few minutes in", "loose (cold hall, or long movement)"};
        say(u, "tuning: %s", D[k]); changed(u); }
    else if (!strcmp(c, "tune")) {
        static const char *R[5] = {"I", "II", "III", "IV", "all"}; int k = -1; for (int q = 0; q < 5; q++) { size_t n = strlen(R[q]); if (!strncasecmp(arg, R[q], n) && (arg[n] == ' ' || !arg[n])) k = q; }
        const char *num = strchr(arg, ' '); if (k < 0 || !num) { say(u, "/tune I | II | III | IV | all  cents  (e.g. /tune II -3)"); return; }
        double cv = atof(num); if (cv < -50) cv = -50; if (cv > 50) cv = 50; for (int q = 0; q < 4; q++) if (k == 4 || k == q) pl->tune[q] = cv;
        say(u, "%s: string %s %+.1f cents", pl->name, R[k], cv); changed(u); }
    else if (!strcmp(c, "a4")) { if (x >= 415 && x <= 466) { u->s->a4 = x; say(u, "concert pitch A4 = %g Hz", x); changed(u); } else say(u, "/a4 415-466 (440 is standard)"); }
    else if (!strcmp(c, "just")) {
        int on = !strncmp(arg, "on", 2) ? 1 : !strncmp(arg, "off", 3) ? 0 : -1; if (on < 0) { say(u, "/just on | off [all]: double stops pure (beatless) / equal-tempered"); return; }
        int all = strstr(arg, "all") != 0; for (int q = 0; q < SQT_PLAYERS; q++) if (all || q == u->track) sqt_override_set(&u->s->player[q], "Pure double stops", on);
        say(u, "double stops %s%s", on ? "pure (just intonation: beatless thirds, sixths ...)" : "equal-tempered", all ? " for everyone" : ""); changed(u); }
    else if (!strcmp(c, "key")) { int k = sqt_key_parse(arg); if (k == 99) { say(u, "/key D | Bb | f# | Am | c minor | 2# | 3b | 0"); return; }
        char kn[16]; sqt_key_name(k, kn); snapshot(u);
        if (u->row == 0) { sqt_pattern *P = pat(u); P->key = (signed char)k; sqt_x_del(P, sqt_x_find(P, 0, SQT_ENS, SQT_C_KEY)); if (u->ord == 0) u->s->key = k; say(u, "this pattern is in %s", kn); changed(u); }
        else ens_cmd(u, SQT_C_KEY, 7 + k); }
    else if (!strcmp(c, "modulate")) { int k = sqt_key_parse(arg); if (k == 99) { say(u, "/modulate D | Bb | f# | Am | 2# | 3b | 0"); return; } snapshot(u); ens_cmd(u, SQT_C_KEY, 7 + k); }
    else if (!strcmp(c, "tempo") || !strcmp(c, "rit") || !strcmp(c, "fer") || !strcmp(c, "sub")) {
        int cmd = c[0] == 't' ? SQT_C_BPM : c[0] == 'r' ? SQT_C_RIT : c[0] == 'f' ? SQT_C_FER : SQT_C_SUB, v = sqt_cmd_param_parse(cmd, arg);
        if (v < 0 || (!arg[0] && cmd != SQT_C_FER)) { char lo[16], hi[16]; sqt_cmd_param_text(cmd, SQT_CMDS[cmd].pmin, lo, sizeof lo); sqt_cmd_param_text(cmd, SQT_CMDS[cmd].pmax, hi, sizeof hi); say(u, "/%s %s-%s", c, lo, hi); return; }
        snapshot(u); ens_cmd(u, cmd, v); }
    else if (!strcmp(c, "rub")) { int v = sqt_cmd_param_parse(SQT_C_RUB, arg); if (v < 0 || !arg[0]) { say(u, "/rub 0-100 (40 is a modest default; 0 turns it off)"); return; } snapshot(u); ens_cmd(u, SQT_C_RUB, v); }
    else if (!strcmp(c, "row")) insp_open(u, u->field >= F_CMD ? u->track : SQT_ENS);
    else if (!strcmp(c, "add")) {
        char nm[16] = {0}; const char *a = arg; int k = 0; while (*a && *a != ' ' && k < 15) nm[k++] = *a++;
        int cmd = cmd_match(nm), v = cmd ? sqt_cmd_param_parse(cmd, a) : -1;
        if (!cmd || v < 0) { say(u, cmd ? "/add %s: a bad value" : "/add command [value] (F1 lists them)", nm); return; }
        snapshot(u); if (sqt_part_add(pat(u), u->row, u->track, cmd, v)) { say(u, "this pattern holds no more commands"); return; }
        char pt[16]; sqt_cmd_param_text(cmd, v, pt, sizeof pt); say(u, "%s: %s %s", sqt_is_ensemble(cmd) ? "the ensemble" : u->s->player[u->track].name, SQT_CMDS[cmd].name, pt); changed(u); audition_row(u, 0); }
    else if (!strcmp(c, "flats") || !strcmp(c, "sharps")) { u->s->flats = c[0] == 'f'; say(u, "in C major, black keys are written as %s", c); changed(u); }
    else if (!strcmp(c, "transpose")) { if ((int)x) transpose(u, (int)x); else say(u, "/transpose semitones (e.g. 2, -12)"); }
    else if (!strcmp(c, "octave")) { u->octave = x < 0 ? 0 : x > 8 ? 8 : (int)x; say(u, "octave %d", u->octave); }
    else if (!strcmp(c, "step")) { u->step = x < 0 ? 0 : x > 16 ? 16 : (int)x; say(u, "edit step %d", u->step); }
    else if (!strcmp(c, "dynrange")) { u->s->dynk = x < 0 ? 0 : x > .5 ? .5 : x; changed(u); say(u, u->s->dynk > 0 ? "dynamics: %.2f dB a velocity unit (p to f %.0f dB)" : "dynamics: the instruments' own response", u->s->dynk, u->s->dynk * 44); }
    else if (!strcmp(c, "bpm")) { if (x >= 20 && x <= 400) { u->s->bpm = x; changed(u); say(u, "tempo %g", x); } else say(u, "/bpm 20-400"); }
    else if (!strcmp(c, "lpb")) { if (x >= 1 && x <= 48) { pat(u)->lpb = (unsigned char)x; changed(u); say(u, "this pattern: %d lines per beat", (int)x); } else say(u, "/lpb 1-48"); }
    else if (!strcmp(c, "rows")) { if (x >= 1 && x <= SQT_MAXROWS) { snapshot(u); pat(u)->rows = (unsigned short)x;
            { sqt_pattern *P = pat(u); for (int i = P->n_x - 1; i >= 0; i--) if (P->x[i].row >= P->rows) sqt_x_del(P, i); } if (u->row >= (int)x) u->row = (int)x - 1; changed(u); } else say(u, "/rows 1-256"); }
    else if (!strcmp(c, "room")) { u->s->reverb = (x < 0 ? 0 : x > 100 ? 100 : x) / 100; changed(u); }
    else if (!strcmp(c, "title")) { if (*arg) { snprintf(u->s->title, sizeof u->s->title, "%s", arg); changed(u); } else begin_text(u, u->s->title, sizeof u->s->title); }
    else if (!strcmp(c, "name")) { if (*arg) { snprintf(pl->name, sizeof pl->name, "%s", arg); changed(u); } else begin_text(u, pl->name, sizeof pl->name); }
    else if (!strcmp(c, "instrument")) {
        int k = !strncmp(arg, "vla", 3) || !strncmp(arg, "viola", 5) ? SQT_I_VIOLA : !strncmp(arg, "vio", 3) ? SQT_I_VIOLIN : !strncmp(arg, "ce", 2) ? SQT_I_CELLO : !strncmp(arg, "bass", 4) || !strncmp(arg, "double", 6) ? SQT_I_BASS : -1;
        if (k < 0) { say(u, "/instrument violin | viola | cello | bass"); return; }
        change_instrument(u, u->track, k); say(u, "%s plays the %s", pl->name, SQT_INST_ID[k]);
    }
    else if (!strcmp(c, "vol")) { pl->volume_db = x < -40 ? -40 : x > 20 ? 20 : x; changed(u); }
    else if (!strcmp(c, "pan")) { pl->pan = (x < -100 ? -100 : x > 100 ? 100 : x) / 100; changed(u); }
    else if (!strcmp(c, "humanize")) { pl->humanize = (x < 0 ? 0 : x > 100 ? 100 : x) / 100; changed(u); }
    else if (!strcmp(c, "columns")) { pl->voices_shown = x < 1 ? 1 : x > 3 ? 3 : (int)x; changed(u); }
    else if (!strcmp(c, "mute")) { pl->mute = !pl->mute; changed(u); }
    else if (!strcmp(c, "solo")) { pl->solo = !pl->solo; changed(u); }
    else if (!strcmp(c, "body")) { pl->body = !pl->body; changed(u); }
    else if (!strcmp(c, "goto")) { int o = atoi(arg), r = 0; const char *sp = strchr(arg, ' '); if (sp) r = atoi(sp + 1);
        if (o >= 0 && o < u->s->n_order) { u->ord = o; u->row = r >= 0 && r < pat(u)->rows ? r : 0; } else say(u, "/goto 0-%d [row]", u->s->n_order - 1); }
    else if (!strcmp(c, "play")) play(u, SQT_PLAY_SONG, 0, 0);
    else if (!strcmp(c, "loop")) play(u, SQT_PLAY_PATTERN, 0, 0);
    else if (!strcmp(c, "stop")) stop(u);
    else if (!strcmp(c, "follow")) { u->follow = !u->follow; say(u, "follow playback %s", u->follow ? "on" : "off"); }
    else if (!strcmp(c, "count")) u->count = !u->count;
    else if (!strcmp(c, "meter")) { int nu = 0, de = 4; if (sscanf(arg, "%d/%d", &nu, &de) >= 1 && nu >= 1 && nu <= 32 && (de == 2 || de == 4 || de == 8 || de == 16)) {
        snapshot(u); if (u->row == 0) { sqt_pattern *P = pat(u); P->meter = (unsigned char)nu; P->mden = (unsigned char)de; sqt_x_del(P, sqt_x_find(P, 0, SQT_ENS, SQT_C_METER)); changed(u); say(u, "this pattern: %d/%d", nu, de); }
        else ens_cmd(u, SQT_C_METER, nu * 100 + de); } else say(u, "/meter 3/4 | 6/8 | 2/2 ..."); }
    else if (!strcmp(c, "reset")) { pl->n_ovr = 0; say(u, "%s: instrument settings back to factory", pl->name); changed(u); }
    else if (!strcmp(c, "clear")) { if (u->sel) { copy(u, 1); u->sel = 0; } else clear_field(u); }
    else if (!strcmp(c, "undo")) undo(u);
    else if (!strcmp(c, "new")) sqt_ui_key(u, 'n', 0, SQT_MOD_CTRL);
    else if (!strcmp(c, "open")) { if (u->h.open) u->h.open(u->h.ctx); }
    else if (!strcmp(c, "save") || !strcmp(c, "saveas")) { if (u->h.save) u->h.save(u->h.ctx, u->s, c[4] == 'a'); }
    else if (!strcmp(c, "render")) { if (u->h.render && u->progress < 0) u->h.render(u->h.ctx, u->s); }
}
static void prompt_key(sqt_ui *u, int key, int ch)
{
    int n = (int)strlen(u->pbuf);
    if (key == SQT_K_ESC) { u->prompting = 0; return; }
    if (key == SQT_K_ENTER) {
        u->prompting = 0; if (!n) return;
        memmove(u->hist[1], u->hist[0], sizeof u->hist[0] * 7); snprintf(u->hist[0], sizeof u->hist[0], "%s", u->pbuf); if (u->nhist < 8) u->nhist++;
        slash(u, u->pbuf); return;
    }
    if (key == SQT_K_BACKSPACE) { if (n) u->pbuf[n - 1] = 0; else u->prompting = 0; return; }
    if (key == SQT_K_UP || key == SQT_K_DOWN) {
        u->hpos += key == SQT_K_UP ? 1 : -1; if (u->hpos > u->nhist) u->hpos = u->nhist; if (u->hpos < 0) u->hpos = 0;
        snprintf(u->pbuf, sizeof u->pbuf, "%s", u->hpos ? u->hist[u->hpos - 1] : ""); return;
    }
    if (key == SQT_K_TAB) {                      /* complete the command word: the one match, or what all matches share */
        if (strchr(u->pbuf, ' ')) return;
        int first = -1, m = scmd_matches(u->pbuf, &first); if (!m) return;
        char common[24]; snprintf(common, sizeof common, "%s", SCMDS[first].name);
        for (int i = 0; i < NSCMD; i++) if (!strncmp(SCMDS[i].name, u->pbuf, (size_t)n)) { int k = 0; while (common[k] && common[k] == SCMDS[i].name[k]) k++; common[k] = 0; }
        snprintf(u->pbuf, sizeof u->pbuf, "%s%s", common, m == 1 ? " " : ""); return;
    }
    if (ch >= 32 && ch < 127 && n < (int)sizeof u->pbuf - 1) { u->pbuf[n] = (char)ch; u->pbuf[n + 1] = 0; }
}

void sqt_ui_key(sqt_ui *u, int key, int ch, int mods)
{
    int ctrl = mods & SQT_MOD_CTRL, shift = mods & SQT_MOD_SHIFT;
    if (u->modal) { if (key == SQT_K_UP) u->mshift++; else if (key == SQT_K_DOWN) u->mshift--; else if (key == SQT_K_ENTER) modal_apply(u); else if (key == SQT_K_ESC) u->modal = 0; return; }
    if (u->texting) { text_key(u, key, ch); return; }
    if (u->insp) { if (key == SQT_K_ENTER && ctrl) u->insp = 0; else insp_key(u, key, ch, shift); return; }
    if (u->prompting) { prompt_key(u, key, ch); return; }
    if (key == SQT_K_ENTER && ctrl && u->view == V_PATTERN) { insp_open(u, u->field >= F_CMD ? u->track : SQT_ENS); return; }
    if (ch == '/' && !ctrl) { u->prompting = 1; u->pbuf[0] = 0; u->hpos = 0; return; }
    if (key != 'n' || !ctrl) u->confirm_new = 0;
    /* everywhere */
    if (key == SQT_K_F1 || (ctrl && key == 'h')) { u->view = u->view == V_HELP ? V_PATTERN : V_HELP; return; }
    if (key == SQT_K_F2) { u->view = u->view == V_PLAYER ? V_PATTERN : V_PLAYER; u->psel = u->track; return; }
    if (key == SQT_K_F5) { play(u, SQT_PLAY_SONG, 0, 1); return; }
    if (key == SQT_K_F6) { play(u, SQT_PLAY_SONG, 1, 0); return; }
    if (key == SQT_K_F7) { play(u, SQT_PLAY_PATTERN, 0, 0); return; }
    if (key == SQT_K_F8) { stop(u); return; }
    if (ctrl) {
        switch (key) {
        case 's': if (u->h.save) u->h.save(u->h.ctx, u->s, shift); return;
        case 'o': if (u->h.open) u->h.open(u->h.ctx); return;
        case 'r': if (u->h.render && u->progress < 0) u->h.render(u->h.ctx, u->s); return;
        case 't': begin_text(u, u->s->title, sizeof u->s->title); return;
        case 'f': u->follow = !u->follow; say(u, "follow playback %s", u->follow ? "on" : "off"); return;
        case 'n': if (!u->confirm_new) { u->confirm_new = 1; say(u, "New again (or Ctrl+N): an empty song%s", u->dirty ? " (unsaved edits are lost)" : ""); return; }
                  stop(u); sqt_song_init(u->s); sqt_ui_song_loaded(u); u->file[0] = 0; changed(u); u->dirty = 0; say(u, "new song"); return;
        case 'z': undo(u); return;
        case 'l': u->count = !u->count; say(u, u->count ? "rows: number and count (1 e & a)" : "rows: number only"); return;
        case 'b': u->s->flats = !u->s->flats; say(u, "in C major, black keys are written as %s", u->s->flats ? "flats" : "sharps"); changed(u); return;
        }
    }
    if (u->view == V_BROWSE) {
        int n = u->bn;
        if (key == SQT_K_UP && u->bsel > 0) u->bsel--; else if (key == SQT_K_DOWN && u->bsel < n - 1) u->bsel++;
        else if (key == SQT_K_PGUP) { u->bsel -= 20; if (u->bsel < 0) u->bsel = 0; } else if (key == SQT_K_PGDN) { u->bsel += 20; if (u->bsel > n - 1) u->bsel = n - 1; }
        else if (key == SQT_K_HOME) u->bsel = 0; else if (key == SQT_K_END) u->bsel = n - 1;
        else if (key == SQT_K_ESC) { u->view = V_PATTERN; if (u->h.pick) u->h.pick(u->h.ctx, -1); }
        else if (key == SQT_K_ENTER) { int i = u->bsel; u->view = V_PATTERN; if (u->h.pick && i >= 0 && i < n) u->h.pick(u->h.ctx, i); }
        else if (ch > 32 && ch < 127) {                       /* type-ahead: the first entry starting with what was typed */
            int len = (int)strlen(u->btype); if (u->now - u->btype_t > 1.0) len = 0;
            if (len < 22) { u->btype[len++] = (char)ch; u->btype[len] = 0; } u->btype_t = u->now;
            for (int i = 0; i < n; i++) { const char *l = u->bline[i]; int ok = 1; for (int k = 0; k < len && ok; k++) ok = l[k] && (l[k] | 32) == (u->btype[k] | 32); if (ok) { u->bsel = i; break; } }
        }
        return;
    }
    if (u->view == V_HELP) {
        if (key == SQT_K_UP) u->help_top--; else if (key == SQT_K_DOWN) u->help_top++; else if (key == SQT_K_PGUP) u->help_top -= 20; else if (key == SQT_K_PGDN) u->help_top += 20;
        else if (key == SQT_K_ESC) u->view = V_PATTERN;
        else if (key == ' ') toggle_play(u, SQT_PLAY_SONG, shift);
        return;
    }
    if (u->view == V_PLAYER) {
        int n = pv_count(u);
        switch (key) {
        case SQT_K_UP: if (u->prow > 0) u->prow--; break;
        case SQT_K_DOWN: if (u->prow < n - 1) u->prow++; break;
        case SQT_K_PGUP: u->prow -= 20; if (u->prow < 0) u->prow = 0; break;
        case SQT_K_PGDN: u->prow += 20; if (u->prow > n - 1) u->prow = n - 1; break;
        case SQT_K_LEFT: pv_adjust(u, -1, shift); break;
        case SQT_K_RIGHT: pv_adjust(u, 1, shift); break;
        case SQT_K_DELETE: case SQT_K_BACKSPACE: if (shift) { u->s->player[u->psel].n_ovr = 0; say(u, "%s: all instrument settings back to factory", u->s->player[u->psel].name); changed(u); } else pv_default(u); break;
        case SQT_K_TAB: u->psel = (u->psel + (shift ? SQT_PLAYERS - 1 : 1)) % SQT_PLAYERS; break;
        case SQT_K_ENTER: if (u->prow == 0) begin_text(u, u->s->player[u->psel].name, sizeof u->s->player[0].name); break;
        case SQT_K_ESC: u->view = V_PATTERN; break;
        case ' ': toggle_play(u, SQT_PLAY_SONG, shift); break;
        }
        return;
    }
    /* the pattern */
    int rows = pat(u)->rows;
    if (shift && (key == SQT_K_UP || key == SQT_K_DOWN || key == SQT_K_LEFT || key == SQT_K_RIGHT) && !ctrl) {
        if (!u->sel) { u->sel = 1; u->sr0 = u->sr1 = u->row; u->st0 = u->st1 = u->track; }
        if (key == SQT_K_UP && u->row > 0) u->row--; if (key == SQT_K_DOWN && u->row < rows - 1) u->row++;
        if (key == SQT_K_LEFT && u->track > 0) u->track--; if (key == SQT_K_RIGHT && u->track < SQT_PLAYERS - 1) u->track++;
        u->sr1 = u->row; u->st1 = u->track; return;
    }
    if (ctrl) {
        switch (key) {
        case 'c': copy(u, 0); return;
        case 'x': copy(u, 1); return;
        case 'v': paste(u); return;
        case 'a': u->sel = 1; u->sr0 = 0; u->sr1 = rows - 1; u->st0 = u->st1 = u->track; return;
        case SQT_K_UP: transpose(u, shift ? 12 : 1); return;
        case SQT_K_DOWN: transpose(u, shift ? -12 : -1); return;
        case SQT_K_LEFT: field_adjust(u, 0, -1, 0); return;
        case SQT_K_RIGHT: field_adjust(u, 0, 1, 0); return;
        case '[': field_adjust(u, 1, -1, 0); return;
        case ']': field_adjust(u, 1, 1, 0); return;
        }
        return;
    }
    switch (key) {
    case SQT_K_UP: u->sel = 0; move_row(u, -1); return;
    case SQT_K_DOWN: u->sel = 0; move_row(u, 1); return;
    case SQT_K_LEFT: u->sel = 0; move_field(u, -1); return;
    case SQT_K_RIGHT: u->sel = 0; move_field(u, 1); return;
    case SQT_K_PGUP: u->row -= 16; if (u->row < 0) u->row = 0; return;
    case SQT_K_PGDN: u->row += 16; if (u->row >= rows) u->row = rows - 1; return;
    case SQT_K_HOME: u->row = 0; return;
    case SQT_K_END: u->row = rows - 1; return;
    case SQT_K_TAB: { int f = u->field; u->track = (u->track + (shift ? SQT_PLAYERS - 1 : 1)) % SQT_PLAYERS; u->field = f; if (!field_shown(u, u->track, u->field)) u->field = F_N0; return; }
    case SQT_K_ESC: if (u->sel) { u->sel = 0; return; } u->edit = !u->edit; say(u, "edit mode %s", u->edit ? "on" : "off"); return;
    case SQT_K_ENTER: if (shift) { if (u->edit) shift_rows(u, 1); } else toggle_play(u, SQT_PLAY_PATTERN, 0); return;
    case SQT_K_INSERT: if (u->edit) shift_rows(u, 1); return;
    case ' ': toggle_play(u, SQT_PLAY_SONG, shift); return;
    }
    if (key == '[' && !shift) { field_adjust(u, 6, -1, 0); return; }
    if (key == ']' && !shift) { field_adjust(u, 6, 1, 0); return; }
    if (ch == '{') { field_adjust(u, 7, -1, 0); return; }
    if (ch == '}') { field_adjust(u, 7, 1, 0); return; }
    if (u->sel && (key == SQT_K_DELETE || key == SQT_K_BACKSPACE) && u->edit) { copy(u, 1); u->sel = 0; return; }
    if (key == SQT_K_BACKSPACE && shift) { if (u->edit) shift_rows(u, 0); return; }
    int isnote = u->field <= F_N2;
    if (isnote && (mods & SQT_MOD_ALT) && key >= '0' && key <= '4' && u->edit) { set_strings(u, key - '0'); return; }
    if (isnote && !shift) {                                        /* the piano: audition always, write in edit mode */
        int k = piano(key);
        if (k >= 0) {
            int note = 12 * (u->octave + 1) + k; if (note > 127) return;
            if (u->h.audition && (!u->edit || !u->h.audition_row || u->st.playing)) u->h.audition(u->h.ctx, u->s, u->track, note, 80);
            if (u->edit) { snapshot(u); int v = u->field - F_N0; cur(u)->note[v] = (unsigned char)note; sqt_cell_set_spell(cur(u), v, 0);
                changed(u); if (u->h.audition_row && !u->st.playing) audition_row(u, 1); move_row(u, u->step); }
            return;
        }
    }
    if (!u->edit) { if (key == SQT_K_DELETE || key == SQT_K_BACKSPACE || (ch > 32 && ch < 127)) say(u, "edit mode is off: Esc to edit"); return; }
    if (key == SQT_K_DELETE) { clear_field(u); move_row(u, u->step); return; }
    if (key == SQT_K_BACKSPACE) { clear_field(u); return; }
    if (isnote && ((cur(u)->note[u->field - F_N0] && cur(u)->note[u->field - F_N0] != SQT_OFF) || u->sel)) {
        int acc = ch == 'N' ? 0 : ch == '#' ? 1 : ch == 'B' ? -1 : ch == 'X' ? 2 : ch == 'D' ? -2 : 9;
        if (acc != 9) { respell(u, acc); return; }
    }
    if (isnote && (key == 'a' || key == '1' || key == '`')) { snapshot(u); cur(u)->note[u->field - F_N0] = SQT_OFF; changed(u); move_row(u, u->step); return; }
    sqt_cell *x = cur(u);
    switch (u->field) {
    case F_BOW: {
        int b = ch == 'd' || ch == 'n' || ch == 'D' || ch == 'N' ? SQT_BOW_DOWN : ch == 'u' || ch == 'v' || ch == 'U' || ch == 'V' ? SQT_BOW_UP : ch == 's' || ch == '~' || ch == '-' || ch == 'S' ? SQT_BOW_SLUR : ch == '.' ? 0 : -1;
        if (b >= 0) { snapshot(u); x->bow = (unsigned char)b; changed(u); audition_row(u, 0); move_row(u, u->step); }
        return; }
    case F_DYN: if (ch) set_dyn(u, (char)ch); return;
    case F_ART: {
        int a1 = x->art & 15, a2 = x->art >> 4, hit = 1;
        if (ch == '>') a1 = a1 == SQT_A1_ACCENT ? 0 : SQT_A1_ACCENT; else if (ch == '^') a1 = a1 == SQT_A1_MARCATO ? 0 : SQT_A1_MARCATO;
        else if (ch == '_' || ch == '-') a1 = a1 == SQT_A1_TENUTO ? 0 : SQT_A1_TENUTO;
        else if (ch == '.' || ch == '*') a2 = a2 == SQT_A2_STACCATO ? 0 : SQT_A2_STACCATO; else if (ch == '\'' || ch == 'v') a2 = a2 == SQT_A2_WEDGE ? 0 : SQT_A2_WEDGE;
        else hit = 0;
        if (hit) { snapshot(u); x->art = (unsigned char)(a1 | a2 << 4); changed(u); audition_row(u, 0); }
        return; }
    case F_CMD: if (ch >= 'a' && ch <= 'z') set_cmd(u, (char)ch); else if (ch >= '0' && ch <= '9') { u->field = F_PAR; set_param(u, (char)ch); } return;
    case F_PAR:
        if (x->cmd == SQT_C_KEY && (ch == '#' || ch == 'b' || (ch >= '0' && ch <= '7'))) { set_param(u, (char)ch); return; }
        if (ch >= '0' && ch <= '9') set_param(u, (char)ch); else if (ch >= 'a' && ch <= 'z') { u->field = F_CMD; set_cmd(u, (char)ch); } return;
    }
}

void sqt_ui_wheel(sqt_ui *u, int dy)
{
    if (u->modal) return;
    if (u->view == V_HELP) u->help_top += dy * 3;
    else if (u->view == V_PLAYER) { u->prow += dy; if (u->prow < 0) u->prow = 0; }
    else move_row(u, dy);
}

static void enter_note(sqt_ui *u, int note)         /* a key of the diagram: sounds, and writes the note when the cursor is on a note column */
{
    if (note < 1 || note > 127) return;
    int isnote = u->field <= F_N2 && u->view == V_PATTERN;
    if (u->h.audition && (!u->edit || !isnote || !u->h.audition_row || u->st.playing)) u->h.audition(u->h.ctx, u->s, u->track, note, 80);
    if (u->edit && isnote) {
        snapshot(u); int v = u->field - F_N0; cur(u)->note[v] = (unsigned char)note; sqt_cell_set_spell(cur(u), v, 0);
        changed(u); if (u->h.audition_row && !u->st.playing) audition_row(u, 1); move_row(u, u->step);
    }
}
static void click(sqt_ui *u, int id, int arg, int shift)
{
    if (id == B_KEY) { enter_note(u, 12 * (u->octave + 1) + arg); return; }
    if (id == B_COUNT) { u->count = !u->count; return; }
    if (id == B_BROWSE) { if (arg == u->bsel || 1) { u->bsel = arg; u->view = V_PATTERN; if (u->h.pick) u->h.pick(u->h.ctx, arg); } return; }
    sqt_song *s = u->s;
    switch (id) {
    case B_PLAY_SONG: play(u, SQT_PLAY_SONG, 0, 0); break;
    case B_PLAY_PAT: play(u, SQT_PLAY_PATTERN, 0, 0); break;
    case B_STOP: stop(u); break;
    case B_EDIT: u->edit = !u->edit; break;
    case B_NEW: sqt_ui_key(u, 'n', 0, SQT_MOD_CTRL); break;
    case B_OPEN: if (u->h.open) u->h.open(u->h.ctx); break;
    case B_SAVE: if (u->h.save) u->h.save(u->h.ctx, s, shift); break;
    case B_RENDER: if (u->h.render && u->progress < 0) u->h.render(u->h.ctx, s); break;
    case B_FIELD_DEC: field_adjust(u, arg, -1, shift); break;
    case B_FIELD_INC: field_adjust(u, arg, 1, shift); break;
    case B_ORD: u->ord = arg; if (u->row >= pat(u)->rows) u->row = pat(u)->rows - 1; break;
    case B_ORD_INS: if (s->n_order < SQT_MAXORDER) { memmove(s->order + u->ord + 1, s->order + u->ord, (size_t)(s->n_order - u->ord)); s->n_order++; changed(u); } break;
    case B_ORD_DEL: if (s->n_order > 1) { memmove(s->order + u->ord, s->order + u->ord + 1, (size_t)(s->n_order - u->ord - 1)); s->n_order--; if (u->ord >= s->n_order) u->ord = s->n_order - 1; changed(u); } break;
    case B_FOLLOW: u->follow = !u->follow; break;
    case B_MUTE: s->player[arg].mute = !s->player[arg].mute; changed(u); break;
    case B_SOLO: s->player[arg].solo = !s->player[arg].solo; changed(u); break;
    case B_BODY: s->player[arg].body = !s->player[arg].body; changed(u); break;
    case B_VOL_DEC: s->player[arg].volume_db -= shift ? 3 : 1; changed(u); break;
    case B_VOL_INC: s->player[arg].volume_db += shift ? 3 : 1; changed(u); break;
    case B_PAN_DEC: s->player[arg].pan -= .1; if (s->player[arg].pan < -1) s->player[arg].pan = -1; changed(u); break;
    case B_PAN_INC: s->player[arg].pan += .1; if (s->player[arg].pan > 1) s->player[arg].pan = 1; changed(u); break;
    case B_MODAL_UP: u->mshift++; break; case B_MODAL_DOWN: u->mshift--; break; case B_MODAL_APPLY: modal_apply(u); break; case B_MODAL_KEEP: u->modal = 0; break;
    case B_INST: change_instrument(u, arg, (s->player[arg].instrument + 1) % SQT_NINST);
                 say(u, "%s plays the %s now", s->player[arg].name, SQT_INST_ID[s->player[arg].instrument]); break;
    case B_PLAYERVIEW: u->view = V_PLAYER; u->psel = arg; u->prow = 0; break;
    case B_TITLE: begin_text(u, s->title, sizeof s->title); break;
    }
}

void sqt_ui_mouse(sqt_ui *u, int x, int y, int button, int down)
{
    if (!button) return;
    if (!down) { u->pressed_id = 0; return; }
    if (u->modal) { for (int i = u->nhit - 1; i >= 0; i--) { const hit *h = &u->hits[i]; if (h->id >= B_MODAL_UP && h->id <= B_MODAL_KEEP && x >= h->x && x < h->x + h->w && y >= h->y && y < h->y + h->h) { click(u, h->id, 0, 0); return; } } return; }
    if (u->texting && !u->text_act) { snprintf(u->text_dst, (size_t)u->text_cap, "%s", u->text); u->texting = 0; changed(u); }
    if (u->insp) {                                   /* the inspector: a line selects (again: edits); elsewhere closes it */
        for (int i = u->nhit - 1; i >= 0; i--) { const hit *h = &u->hits[i]; if (h->id == B_ILINE && x >= h->x && x < h->x + h->w && y >= h->y && y < h->y + h->h) {
            if (h->arg == u->isel && !u->texting) insp_key(u, SQT_K_ENTER, 0, 0); else if (!u->texting) u->isel = h->arg; return; } }
        if (!u->texting) u->insp = 0; return;
    }
    for (int i = u->nhit - 1; i >= 0; i--) {
        const hit *h = &u->hits[i];
        if (x >= h->x && x < h->x + h->w && y >= h->y && y < h->y + h->h) { u->pressed_id = h->id; u->pressed_arg = h->arg; click(u, h->id, h->arg, button == 3); return; }
    }
    if (u->view == V_PATTERN && y >= ROWS_Y && y < ROWS_Y + PROWS * ROW_H && x >= TRACK_X0) {   /* a click in the pattern moves the cursor */
        int r = -1, t = (x - TRACK_X0) / TRACK_W; if (t >= SQT_PLAYERS) t = SQT_PLAYERS - 1;
        for (int k = 0; k < u->lay_n; k++) if (y >= u->lay_y[k] && y < u->lay_y[k] + u->lay_h[k]) r = u->lay_row[k];
        if (r < 0 || r >= pat(u)->rows) return;
        int best = F_N0; for (int f = 0; f < NF; f++) if (field_shown(u, t, f) && x >= fx(u, t, f) - 1) best = f;
        u->row = r; u->track = t; u->field = best; u->sel = 0;
        for (int k = 0; k < u->lay_n; k++) if (u->lay_row[k] == r) {      /* on the ensemble's marks, or a part's overflow corner: the inspector */
            int yy = y - u->lay_y[k];
            if (yy < BAND_H) { int any = 0; sqt_xcmd ec[16]; int ne = sqt_row_cmds(pat(u), r, SQT_ENS, ec, 16); for (int q = 0; q < ne; q++) if (ec[q].cmd != SQT_C_SUB && ec[q].cmd != SQT_C_LVL) any = 1; if (any) { insp_open(u, SQT_ENS); return; } }
            if (best == F_PAR && sqt_x_count(pat(u), r, t) && x >= fx(u, t, F_PAR) + FW[F_PAR] - 5) { insp_open(u, t); return; }
        }
    } else if (u->view == V_PLAYER && y >= ROWS_Y) { u->prow += (y - ROWS_Y) / 12 - (u->prow - (u->prow - 10 > 0 ? u->prow - 10 : 0)); }
}

void sqt_ui_tick(sqt_ui *u, double t)
{
    u->now = t;
    if (u->h.status) u->h.status(u->h.ctx, &u->st);
    if (u->st.playing && u->follow && u->st.row >= 0) {
        if (u->st.mode == SQT_PLAY_SONG && u->st.ord < u->s->n_order) u->ord = u->st.ord;
        if (u->st.mode == SQT_PLAY_SONG || u->st.pattern == curpat(u)) u->row = u->st.row < pat(u)->rows ? u->st.row : pat(u)->rows - 1;
    }
}

void sqt_ui_browse(sqt_ui *u, const char *title, const char *labels)
{
    free(u->blabels); free(u->bline);
    u->blabels = strdup(labels ? labels : ""); int n = 1; for (const char *p = u->blabels; *p; p++) n += *p == '\n';
    u->bline = calloc((size_t)n, sizeof(char *)); u->bn = 0;
    for (char *p = u->blabels, *e; p && *p; p = e ? e + 1 : 0) { e = strchr(p, '\n'); if (e) *e = 0; u->bline[u->bn++] = p; }
    snprintf(u->btitle, sizeof u->btitle, "%s", title ? title : "Open"); u->bsel = 0; u->btop = 0; u->btype[0] = 0; u->view = V_BROWSE; u->texting = u->prompting = 0;
}
void sqt_ui_message(sqt_ui *u, const char *m) { snprintf(u->msg, sizeof u->msg, "%s", m); u->msg_t = u->now; }
void sqt_ui_progress(sqt_ui *u, double p) { u->progress = p; }
void sqt_ui_set_file(sqt_ui *u, const char *name) { snprintf(u->file, sizeof u->file, "%s", name ? name : ""); }
void sqt_ui_song_loaded(sqt_ui *u) { u->ord = u->row = u->track = u->field = 0; u->undo_n = 0; u->sel = 0; u->dirty = 0; u->view = V_PATTERN; }
int sqt_ui_dirty(const sqt_ui *u) { return u->dirty; }
void sqt_ui_saved(sqt_ui *u) { u->dirty = 0; }

sqt_ui *sqt_ui_new(const sqt_host *host, sqt_song *song, int abgr)
{
    sqt_ui *u = calloc(1, sizeof *u); u->h = *host; u->s = song; u->octave = 4; u->step = 1; u->follow = 1; u->progress = -1; u->edit = 1; u->count = 1;
    u->undo = calloc(UNDO, sizeof(sqt_pattern)); u->clip = calloc((size_t)SQT_MAXROWS * SQT_PLAYERS, sizeof(sqt_cell)); u->clip_x = calloc(SQT_MAXX, sizeof(sqt_xcmd));
    for (int i = 0; i < NCOL; i++) u->pal[i] = pack(RGB[i], abgr);
    sqt_font_init(); say(u, "Welcome to SQTracker. {F1} help  {Space} play  {Esc} edit mode  {/} commands");
    return u;
}
