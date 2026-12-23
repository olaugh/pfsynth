/* sqt_demo.c - SQTracker's built-in example: "Rosin", a short original quartet in G that shows the techniques.
 *   0 Chorale   four-part chorale: slurs, a hairpin swell
 *   1 Dance     spiccato violin II, pizzicato walking cello, off-beat viola double stops, accented tune
 *   2 Shadows   tremolo sul ponticello violins, col legno viola, cello harmonics, a crescendo
 *   3 Cadence   ringing triple and quadruple-string chords, down-bow retakes, ritardando, a pizzicato ending
 * Rows are sixteenth notes (lpb 4), 16 to the bar. */
#include "sqt_song.h"
#include <string.h>
#include <stdlib.h>

static sqt_song *S;
static int pitch(const char *t)
{
    static const int step[7] = {9, 11, 0, 2, 4, 5, 7};
    int n = step[t[0] - 'A'], i = 1;
    if (t[i] == '#') { n++; i++; } else if (t[i] == 'b') { n--; i++; }
    return n + 12 * (t[i] - '0' + 1);
}
static sqt_cell *cell(int pat, int row, int pl) { return &S->pat[pat].cell[row][pl]; }
/* one note column: "D5:4 C5:4 B4:8 r:4 _:4" - pitch : rows (r = off, _ = held, no event); the length carries over */
static void line(int pat, int pl, int voice, int row, const char *seq)
{
    int len = 4; char tok[16];
    while (*seq) {
        while (*seq == ' ') seq++; if (!*seq) break;
        int k = 0; while (seq[k] && seq[k] != ' ' && k < 15) { tok[k] = seq[k]; k++; } tok[k] = 0; seq += k;
        char *c = strchr(tok, ':'); if (c) { len = atoi(c + 1); *c = 0; }
        if (row < S->pat[pat].rows) {
            if (tok[0] == 'r') cell(pat, row, pl)->note[voice] = SQT_OFF;
            else if (tok[0] != '_') cell(pat, row, pl)->note[voice] = (unsigned char)pitch(tok);
        }
        row += len;
    }
}
/* chords: "G3 D4 B4" at a row into the columns */
static void chord(int pat, int row, int pl, const char *notes)
{
    char tok[8]; int v = 0;
    while (*notes && v < SQT_VOICES) {
        while (*notes == ' ') notes++; int k = 0; while (notes[k] && notes[k] != ' ' && k < 7) { tok[k] = notes[k]; k++; } tok[k] = 0; notes += k;
        if (k) cell(pat, row, pl)->note[v++] = (unsigned char)pitch(tok);
    }
}
static void mark(int pat, int row, int pl, int bow, int dyn, int a1, int a2) { sqt_cell *c = cell(pat, row, pl); if (bow) c->bow = (unsigned char)bow; if (dyn) c->dyn = (unsigned char)dyn; if (a1 || a2) c->art = (unsigned char)(a1 | a2 << 4); }
static void cmd(int pat, int row, int pl, int cmd, int param) { sqt_part_add(&S->pat[pat], row, pl, cmd, param); }   /* the quartet's commands go to the ensemble */
static void bows(int pat, int pl, int voice, int from, int to, int first)  /* alternate down / up on each note of a column */
{
    int b = first;
    for (int r = from; r < to; r++) { sqt_cell *c = cell(pat, r, pl); if (c->note[voice] && c->note[voice] != SQT_OFF) { if (!c->bow) c->bow = (unsigned char)b; b = b == SQT_BOW_DOWN ? SQT_BOW_UP : SQT_BOW_DOWN; } }
}
enum { V1, V2, VA, VC };
enum { D = SQT_BOW_DOWN, U = SQT_BOW_UP, SL = SQT_BOW_SLUR };

void sqt_demo_song(sqt_song *s)
{
    S = s; sqt_song_init(s);
    strcpy(s->title, "Rosin (SQTracker demo)"); strcpy(s->author, "SQTracker"); s->bpm = 76; s->lpb = 4; s->reverb = .3;
    s->n_pat = 4; for (int p = 0; p < 4; p++) sqt_pattern_clear(&s->pat[p], 64);
    strcpy(s->pat[0].name, "Chorale"); strcpy(s->pat[1].name, "Dance"); strcpy(s->pat[2].name, "Shadows"); strcpy(s->pat[3].name, "Cadence");
    s->n_order = 4; for (int i = 0; i < 4; i++) s->order[i] = (unsigned char)i;

    /* 0 Chorale: | G Am G | C G/B D | Em C D D7 | G | */
    line(0, V1, 0, 0, "D5:4 C5:4 B4:8 C5:4 B4:4 A4:8 B4:4 G4:4 A4:4 F#4:4 G4:16");
    line(0, V2, 0, 0, "B4:4 A4:4 G4:8 G4:4 G4:4 F#4:8 G4:4 E4:4 F#4:4 D4:4 D4:16");
    line(0, VA, 0, 0, "G3:4 E4:4 D4:8 E4:4 D4:4 D4:8 E4:4 C4:4 D4:4 C4:4 B3:16");
    line(0, VC, 0, 0, "G2:4 A2:4 G2:8 C3:4 B2:4 D3:8 E3:4 C3:4 D3:4 D2:4 G2:16");
    for (int p = 0; p < 4; p++) { mark(0, 0, p, 0, SQT_DYN_P, 0, 0); mark(0, 16, p, 0, SQT_DYN_CRESC, 0, 0); mark(0, 32, p, 0, SQT_DYN_MF, 0, 0); mark(0, 40, p, 0, SQT_DYN_DIM, 0, 0); mark(0, 48, p, 0, SQT_DYN_P, 0, 0); }
    mark(0, 0, V1, D, 0, 0, 0); mark(0, 4, V1, SL, 0, 0, 0); mark(0, 8, V1, U, 0, 0, 0); mark(0, 16, V1, D, 0, 0, 0); mark(0, 20, V1, SL, 0, 0, 0); mark(0, 24, V1, U, 0, 0, 0);
    mark(0, 32, V1, D, 0, 0, 0); mark(0, 36, V1, SL, 0, 0, 0); mark(0, 40, V1, U, 0, 0, 0); mark(0, 44, V1, SL, 0, 0, 0); mark(0, 48, V1, D, 0, SQT_A1_TENUTO, 0);
    for (int p = V2; p <= VC; p++) bows(0, p, 0, 0, 64, D);
    cmd(0, 48, VC, SQT_C_MVIB, 0);

    /* 1 Dance (allegro): | G | C | D | G | */
    cmd(1, 0, V1, SQT_C_BPM, 112);
    line(1, V1, 0, 0, "D5:4 G5:4 F#5:2 E5:2 D5:4 E5:4 C5:4 E5:2 D5:2 C5:4 A4:4 D5:4 F#5:4 A5:4 G5:8 r:8");
    for (int r = 0; r < 64; r += 16) mark(1, r, V1, 0, 0, SQT_A1_ACCENT, 0);
    mark(1, 0, V1, D, SQT_DYN_F, SQT_A1_ACCENT, 0); bows(1, V1, 0, 0, 64, D); mark(1, 48, V1, D, 0, SQT_A1_MARCATO, 0); cmd(1, 48, V1, SQT_C_MVIB, 0);
    cmd(1, 56, V1, SQT_C_VIB, 100);
    line(1, V2, 0, 0, "G4:2 B4:2 D5:2 B4:2 G4:2 B4:2 D5:2 B4:2 E4:2 G4:2 C5:2 G4:2 E4:2 G4:2 C5:2 G4:2 "
                      "F#4:2 A4:2 D5:2 A4:2 F#4:2 A4:2 D5:2 A4:2 G4:2 B4:2 D5:2 G5:2 D5:2 B4:2 G4:2 r:2");
    cmd(1, 0, V2, SQT_C_SPIC, 0); mark(1, 0, V2, 0, SQT_DYN_MP, 0, 0); bows(1, V2, 0, 0, 64, D);
    for (int bar = 0; bar < 4; bar++) {
        static const char *ch[4][2] = {{"G3", "D4"}, {"G3", "E4"}, {"A3", "D4"}, {"G3", "D4"}};
        for (int b = 0; b < 4; b++) { int r = bar * 16 + b * 4 + 2; cell(1, r, VA)->note[0] = (unsigned char)pitch(ch[bar][0]); cell(1, r, VA)->note[1] = (unsigned char)pitch(ch[bar][1]);
            mark(1, r, VA, 0, 0, 0, SQT_A2_STACCATO); cell(1, r + 1, VA)->note[0] = cell(1, r + 1, VA)->note[1] = SQT_OFF; }
    }
    mark(1, 2, VA, 0, SQT_DYN_MP, 0, SQT_A2_STACCATO);
    line(1, VC, 0, 0, "G2:4 B2:4 D3:4 G3:4 C3:4 E3:4 G3:4 E3:4 D3:4 F#3:4 A3:4 D3:4 G2:4 D3:4 G2:8");
    cmd(1, 0, VC, SQT_C_PIZZ, 0); mark(1, 0, VC, 0, SQT_DYN_MF, 0, 0);

    /* 2 Shadows: tremolo sul ponticello over col legno and harmonics, then a crescendo */
    line(2, V1, 0, 0, "B5:32 A5:16 C6:16"); line(2, V2, 0, 0, "E5:32 D5:16 F#5:16");
    for (int p = V1; p <= V2; p++) { cmd(2, 0, p, SQT_C_TREM, 0); mark(2, 0, p, 0, SQT_DYN_PP, 0, 0); cmd(2, 1, p, SQT_C_PONT, 0); cmd(2, 48, p, SQT_C_ORD, 0); mark(2, 48, p, 0, SQT_DYN_CRESC, 0, 0); }
    for (int r = 0; r < 48; r += 4) cell(2, r, VA)->note[0] = (unsigned char)pitch(r % 8 ? "E4" : "B3");
    cmd(2, 0, VA, SQT_C_LEGN, 0); mark(2, 0, VA, 0, SQT_DYN_P, 0, 0);
    line(2, VA, 0, 48, "C4:4 D4:4 E4:4 F#4:4"); cmd(2, 48, VA, SQT_C_DET, 0); mark(2, 48, VA, D, SQT_DYN_CRESC, 0, 0); bows(2, VA, 0, 48, 64, D);
    line(2, VC, 0, 0, "D4:16 A4:16 D4:16"); for (int r = 0; r < 48; r += 16) cmd(2, r, VC, SQT_C_HARM, 0);
    mark(2, 0, VC, D, SQT_DYN_P, 0, 0); mark(2, 16, VC, U, 0, 0, 0); mark(2, 32, VC, D, 0, 0, 0);
    line(2, VC, 0, 48, "D2:16"); mark(2, 48, VC, U, SQT_DYN_CRESC, 0, 0);

    /* 3 Cadence: | G C | D D7 | G (rit.) | pizz. G | - three-string chords, each a down-bow (a retake) */
    static const char *chords[4][4] = {
        {"G3 D4 B4", "D4 B4 G5", "G3 D4 B4", "G2 D3 B3"},      /* G */
        {"G3 E4 C5", "E4 C5 G5", "C3 G3 E4", "C2 G2 E3"},      /* C */
        {"A3 F#4 D5", "D4 A4 F#5", "D3 A3 F#4", "D2 A2 F#3"},  /* D */
        {"C4 F#4 D5", "D4 C5 A5", "D3 A3 F#4", "D2 C3 F#3"}};  /* D7 */
    for (int k = 0; k < 4; k++) for (int p = 0; p < 4; p++) { chord(3, k * 8, p, chords[k][p]); mark(3, k * 8, p, D, k == 0 ? SQT_DYN_FF : 0, SQT_A1_ACCENT, 0); }
    static const char *fin[4] = {"G3 D4 B4", "D4 B4 G5", "G3 D4 B4", "G2 D3 B3"};
    for (int p = 0; p < 4; p++) {
        chord(3, 32, p, fin[p]); mark(3, 32, p, D, SQT_DYN_FFF, SQT_A1_MARCATO, 0);
        cell(3, 46, p)->note[0] = cell(3, 46, p)->note[1] = cell(3, 46, p)->note[2] = SQT_OFF;
        chord(3, 48, p, fin[p]); cmd(3, 48, p, SQT_C_PIZZ, 0); mark(3, 48, p, 0, SQT_DYN_F, 0, 0);
    }
    cmd(3, 32, V2, SQT_C_RIT, 60); cmd(3, 63, V1, SQT_C_FER, 4);
}
