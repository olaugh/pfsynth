/* sqt_song.c - SQTracker's song: tables, the text file format, helpers. */
#include "sqt_song.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>

const sqt_cmd_info SQT_CMDS[SQT_NCMD] = {
    {"", "", "", 0, 0, 0, 0},
    [SQT_C_ARCO] = {"arco", "arco", "bowed again after pizzicato", SQT_K_MODE, 0, 0, 0},
    [SQT_C_PIZZ] = {"pizz", "pizzicato", "plucked, until arco. Number: where along the string, in % from the bridge (0 = the usual place)", SQT_K_MODE, 0, 45, 0},
    [SQT_C_BART] = {"bart", "Bartok pizzicato", "this row's notes snapped against the fingerboard", SQT_K_NOTE, 0, 0, 0},
    [SQT_C_LHPZ] = {"lhpz", "left-hand pizzicato", "this row's notes plucked by the stopping hand", SQT_K_NOTE, 0, 0, 0},
    [SQT_C_DET] = {"det", "detache", "plain separate bows: ends spic, ric, trem, mart, legn, ltra", SQT_K_MODE, 0, 0, 0},
    [SQT_C_SPIC] = {"spic", "spiccato", "the bow bounces off the string, until det", SQT_K_MODE, 0, 0, 0},
    [SQT_C_RIC] = {"ric", "ricochet", "thrown bouncing strokes, until det (slur the notes of one throw)", SQT_K_MODE, 0, 0, 0},
    [SQT_C_TREM] = {"trem", "tremolo", "bowed tremolo, until det. Number: strokes per second (0 = as fast as possible)", SQT_K_MODE, 0, 40, 0},
    [SQT_C_MART] = {"mart", "martele", "biting, stopped strokes, until det", SQT_K_MODE, 0, 0, 0},
    [SQT_C_LEGN] = {"legn", "col legno battuto", "struck with the stick, until det", SQT_K_MODE, 0, 0, 0},
    [SQT_C_LTRA] = {"ltra", "col legno tratto", "drawn with the stick, until det", SQT_K_MODE, 0, 0, 0},
    [SQT_C_CHOP] = {"chop", "chop", "this row: the frog dropped on the string, a percussive scrape", SQT_K_NOTE, 0, 0, 0},
    [SQT_C_TR] = {"tr", "trill", "this row's notes trilled. Number: how many semitones up (0 = a whole tone)", SQT_K_NOTE, 0, 4, 0},
    [SQT_C_HARM] = {"harm", "natural harmonic", "this row's notes are harmonics (write the sounding pitch)", SQT_K_NOTE, 0, 0, 0},
    [SQT_C_AHAR] = {"ahar", "artificial harmonic", "this row's notes are harmonics made with two fingers (write the sounding pitch). Number: how far above the stopped finger the string is touched, in semitones (4, 5, 7 or 12)", SQT_K_NOTE, 0, 12, 5},
    [SQT_C_GLIS] = {"glis", "glissando", "this row's notes slide all the way to the column's next note", SQT_K_NOTE, 0, 0, 0},
    [SQT_C_PORT] = {"port", "portamento", "this row's notes slide into the column's next note. Number: the slide's length in ms (0 = 150)", SQT_K_NOTE, 0, 999, 0},
    [SQT_C_PONT] = {"pont", "sul ponticello", "bowed at the bridge, glassy, until ord", SQT_K_MODE, 0, 0, 0},
    [SQT_C_TAST] = {"tast", "sul tasto", "bowed over the fingerboard, airy, until ord", SQT_K_MODE, 0, 0, 0},
    [SQT_C_ORD] = {"ord", "ordinario", "normal contact point (ends pont, tast) and string choice (ends sul)", SQT_K_MODE, 0, 0, 0},
    [SQT_C_SORD] = {"sord", "con sordino", "the mute on, until senz", SQT_K_MODE, 0, 0, 0},
    [SQT_C_SENZ] = {"senz", "senza sordino", "the mute off", SQT_K_MODE, 0, 0, 0},
    [SQT_C_VIB] = {"vib", "vibrato", "vibrato depth, % of normal (100); ends nvib, mvib", SQT_K_MODE, 0, 300, 100},
    [SQT_C_NVIB] = {"nvib", "senza vibrato", "no vibrato, until vib", SQT_K_MODE, 0, 0, 0},
    [SQT_C_MVIB] = {"mvib", "molto vibrato", "wide intense vibrato, until vib", SQT_K_MODE, 0, 0, 0},
    [SQT_C_SUL] = {"sul", "sul (string)", "stay on one string, until ord or sul 0. Number: 1 = the highest string ... 4 = the lowest", SQT_K_MODE, 0, 4, 4},
    [SQT_C_BPM] = {"bpm", "tempo", "beats per minute from this row", SQT_K_SONG, 20, 400, 120},
    [SQT_C_RIT] = {"rit", "ritardando / accelerando", "the tempo glides to this many beats per minute by the end of the pattern", SQT_K_SONG, 20, 400, 80},
    [SQT_C_FER] = {"fer", "fermata", "this row is held this many extra beats (0 = 2)", SQT_K_SONG, 0, 16, 2},
    [SQT_C_KEY] = {"key", "key signature", "a new key from this row: key D, key Bb, key f# or key 2#. It changes how notes are spelled, not how they sound", SQT_K_SONG, 0, 14, 7},
    [SQT_C_SUB] = {"sub", "subdivision", "the next N rows take the time of M usual rows: N:M (3:2 triplets, 6:4 a beat of sextuplets, 5:4 a quintuplet)", SQT_K_SONG, 11, 99, 32},
    [SQT_C_METER] = {"meter", "time signature", "from this row: meter 3/4, meter 6/8. It changes bars and counting, not the sound", SQT_K_SONG, 101, 3216, 404},
    [SQT_C_APP] = {"app", "appoggiatura", "a grace note on the beat, before the row's top note, taking about half its time. Number: 50 + semitones above that note (52 = a whole tone above, 49 = a semitone below); several play in order", SQT_K_NOTE, 1, 99, 52},
    [SQT_C_ACC] = {"acc", "acciaccatura", "a quick grace note just before the beat. Number: 50 + semitones above the row's top note (49 = a semitone below); several play in order", SQT_K_NOTE, 1, 99, 49},
    [SQT_C_BAL] = {"bal", "balance", "this player is louder or softer than written, until changed. Number: 50 = as written, 46 = a little under the others", SQT_K_MODE, 1, 99, 46},
    [SQT_C_LVL] = {"lvl", "ensemble level", "everyone is louder or softer than written from this row, until changed. Number: 50 = as written, 55 = about 1 dB louder", SQT_K_SONG, 1, 99, 50},
    [SQT_C_RUB] = {"rub", "rubato", "from this row: tempo shaped as players shape it, 0-100 % (an arch in the bar, slowing into thin texture and fermatas, a ritardando before a jump and into the end)", SQT_K_SONG, 0, 100, 40},
    [SQT_C_FST] = {"fst", "fast ornament note", "a quick note on the beat, before the row's top note (for turns and mordents). Number: 50 + semitones above that note; several play in order, 65 ms each", SQT_K_NOTE, 1, 99, 52},
    [SQT_C_BEAT] = {"beat", "beat position", "this row starts at beat 1, 2.5, etc.; counting only, no added time (compound meters count dotted beats)", SQT_K_SONG, 100, 3299, 100},
    [SQT_C_ROL] = {"rol", "rolled chord", "a fourth note for a chord of three. Number: 50 + its distance from the row's top note, so 38 = an octave below; it starts 35 ms early", SQT_K_NOTE, 1, 99, 38},
};
const char *const SQT_DYN_NAMES[SQT_NDYN] = {"", "ppp", "pp", "p", "mp", "mf", "f", "ff", "fff", "sfz", "sf", "rfz", "fp", "sfp", "<", ">"};
const float SQT_DYN_VEL[SQT_NDYN] = {0, 20, 32, 46, 60, 74, 90, 106, 120, 0, 0, 0, 0, 0, 0, 0};
const char *const SQT_INST_ID[SQT_NINST] = {"violin", "viola", "cello", "doublebass"};
const char *const SQT_INST_NAME[SQT_NINST] = {"Violin", "Viola", "Cello", "Double bass"};

int sqt_cmd_find(const char *name)
{
    for (int i = 1; i < SQT_NCMD; i++) if (!strcmp(SQT_CMDS[i].name, name)) return i;
    return 0;
}

const int SQT_OPEN[SQT_NINST][4] = {{76, 69, 62, 55}, {69, 62, 55, 48}, {57, 50, 43, 36}, {43, 38, 33, 28}};

static double tgauss(unsigned *st)                 /* a normal draw, deterministic */
{
    unsigned a = (*st = *st * 1664525u + 1013904223u) >> 8, b = (*st = *st * 1664525u + 1013904223u) >> 8;
    return sqrt(-2 * log((a + .5) / 16777216.0)) * cos(2 * 3.14159265358979 * ((b + .5) / 16777216.0));
}
void sqt_tuning_preset(sqt_song *s, int kind, unsigned seed)
{
    /* Players tune the A to the reference, then the others by listening to pure fifths (702 cents: 2 cents wide of equal
     * temperament; fourths on the bass), so against equal temperament the strings sit at A +1.955 (the E string, a fifth up),
     * -1.955 (D), -3.910 (G), -5.865 (C). The scatter models how closely they manage it and how far the strings drift. */
    static const double SA[5] = {0, 0, 1, 3, 6}, SS[5] = {0, 0, 1.5, 3, 6};       /* the A against the reference, the other strings against their fifth */
    unsigned st = seed * 2654435761u + 12345u; if (kind < 0 || kind > SQT_TUNE_LOOSE) kind = 0;
    for (int p = 0; p < SQT_PLAYERS; p++) {
        sqt_player *pl = &s->player[p]; int ins = pl->instrument;
        /* the A string's index: violin 1, viola 0, cello 0, bass 2; each string's distance from it in fifths (bass: fourths) */
        static const int AIDX[SQT_NINST] = {1, 0, 0, 2};
        double da = kind >= 2 ? SA[kind] * tgauss(&st) : 0;
        for (int k = 0; k < 4; k++) {
            int steps = AIDX[ins] - k;                 /* strings above the A are positive: the violin's E is one fifth up */
            double base = kind >= 1 ? (ins == SQT_I_BASS ? -steps : steps) * 1.955 : 0;   /* the bass is in fourths, I highest: G D A E */
            double c = kind == 0 ? 0 : base + da + (steps == 0 ? 0 : SS[kind] * tgauss(&st));
            pl->tune[k] = floor(c * 2 + .5) / 2;      /* half cents are as fine as anyone can hear or set */
            if (pl->tune[k] > 30) pl->tune[k] = 30; if (pl->tune[k] < -30) pl->tune[k] = -30;
        }
    }
}

void sqt_pattern_clear(sqt_pattern *p, int rows)
{
    memset(p, 0, sizeof *p); p->rows = (unsigned short)(rows < 1 ? 1 : rows > SQT_MAXROWS ? SQT_MAXROWS : rows);
}

/* ---- the commands beyond each cell's own (P->x, in (row, who) order) ---- */
static int x_lower(const sqt_pattern *P, int row, int who)     /* the first entry at or after (row, who) */
{
    int lo = 0, hi = P->n_x, k = row * 8 + who;
    while (lo < hi) { int m = (lo + hi) / 2; if (P->x[m].row * 8 + P->x[m].who < k) lo = m + 1; else hi = m; }
    return lo;
}
int sqt_x_count(const sqt_pattern *P, int row, int who)
{
    int n = 0; for (int i = x_lower(P, row, who); i < P->n_x && P->x[i].row == row && P->x[i].who == who; i++) n++;
    return n;
}
int sqt_row_cmds(const sqt_pattern *P, int row, int who, sqt_xcmd *out, int max)
{
    int n = 0;
    if (who < SQT_PLAYERS && P->cell[row][who].cmd && n < max) out[n++] = (sqt_xcmd){(unsigned char)row, (unsigned char)who, P->cell[row][who].cmd, 0, P->cell[row][who].param};
    for (int i = x_lower(P, row, who); i < P->n_x && P->x[i].row == row && P->x[i].who == who && n < max; i++) out[n++] = P->x[i];
    return n;
}
int sqt_x_find(const sqt_pattern *P, int row, int who, int cmd)
{
    for (int i = x_lower(P, row, who); i < P->n_x && P->x[i].row == row && P->x[i].who == who; i++) if (P->x[i].cmd == cmd) return i;
    return -1;
}
int sqt_x_add(sqt_pattern *P, int row, int who, int cmd, int param)
{
    if (P->n_x >= SQT_MAXX || row < 0 || row >= SQT_MAXROWS || who < 0 || who > SQT_ENS) return -1;
    int i = x_lower(P, row, who + 1);
    memmove(&P->x[i + 1], &P->x[i], (size_t)(P->n_x - i) * sizeof P->x[0]); P->n_x++;
    P->x[i] = (sqt_xcmd){(unsigned char)row, (unsigned char)who, (unsigned char)cmd, 0, (unsigned short)param};
    return i;
}
int sqt_x_set(sqt_pattern *P, int row, int who, int cmd, int param)
{
    int i = sqt_x_find(P, row, who, cmd); if (i >= 0) { P->x[i].param = (unsigned short)param; return i; }
    return sqt_x_add(P, row, who, cmd, param);
}
void sqt_x_del(sqt_pattern *P, int i)
{
    if (i < 0 || i >= P->n_x) return;
    memmove(&P->x[i], &P->x[i + 1], (size_t)(P->n_x - i - 1) * sizeof P->x[0]); P->n_x--;
}
int sqt_part_add(sqt_pattern *P, int row, int who, int cmd, int param)
{
    if (sqt_is_ensemble(cmd)) return sqt_x_set(P, row, SQT_ENS, cmd, param) < 0 ? -1 : 0;
    sqt_cell *c = &P->cell[row][who];
    if (!c->cmd) { c->cmd = (unsigned char)cmd; c->param = (unsigned short)param; return 0; }
    return sqt_x_add(P, row, who, cmd, param) < 0 ? -1 : 0;
}
void sqt_part_clear_cmd(sqt_pattern *P, int row, int who)
{
    sqt_cell *c = &P->cell[row][who]; c->cmd = 0; c->param = 0;
    int i = x_lower(P, row, who);
    if (i < P->n_x && P->x[i].row == row && P->x[i].who == who) { c->cmd = P->x[i].cmd; c->param = P->x[i].param; sqt_x_del(P, i); }
}
void sqt_x_shift(sqt_pattern *P, int row, int delta, int who)
{
    int n = 0;
    for (int i = 0; i < P->n_x; i++) {
        sqt_xcmd x = P->x[i];
        if ((who < 0 || x.who == who) && x.row >= row) {
            if (delta < 0 && x.row == row) continue;               /* the deleted row's */
            int r = x.row + delta; if (r >= P->rows) continue;      /* pushed off the end */
            x.row = (unsigned char)r;
        }
        P->x[n++] = x;
    }
    P->n_x = (unsigned short)n;
    for (int a = 1; a < n; a++) { sqt_xcmd x = P->x[a]; int b = a - 1; while (b >= 0 && P->x[b].row * 8 + P->x[b].who > x.row * 8 + x.who) { P->x[b + 1] = P->x[b]; b--; } P->x[b + 1] = x; }
}
int sqt_meter_at(const sqt_pattern *P, int row, int *den)
{
    int m = P->meter ? P->meter : 4, d = P->meter && P->mden ? P->mden : 4;
    for (int i = 0; i < P->n_x && P->x[i].row <= row; i++) if (P->x[i].who == SQT_ENS && P->x[i].cmd == SQT_C_METER) { m = P->x[i].param / 100; d = P->x[i].param % 100; }
    if (den) *den = d; return m;
}
static int pkey_at(const sqt_pattern *P, int row)               /* the pattern's key, then its changes up to the row */
{
    int key = P->key;
    for (int i = 0; i < P->n_x && P->x[i].row <= row; i++) if (P->x[i].who == SQT_ENS && P->x[i].cmd == SQT_C_KEY && P->x[i].param <= 14) key = P->x[i].param - 7;
    return key;
}
void sqt_cmd_param_text(int cmd, int param, char *out, int cap)
{
    if (cap <= 0) return; out[0] = 0;
    if (cmd <= 0 || cmd >= SQT_NCMD || SQT_CMDS[cmd].pmax <= 0) return;
    if (cmd == SQT_C_KEY) { int k = param - 7; if (!k) snprintf(out, (size_t)cap, "0"); else snprintf(out, (size_t)cap, "%d%c", k > 0 ? k : -k, k > 0 ? '#' : 'b'); }
    else if (cmd == SQT_C_METER) snprintf(out, (size_t)cap, "%d/%d", param / 100, param % 100);
    else if (cmd == SQT_C_BEAT) snprintf(out, (size_t)cap, "%g", param / 100.0);
    else if (cmd == SQT_C_SUB) snprintf(out, (size_t)cap, "%d:%d", param / 10 % 10, param % 10);
    else if (cmd == SQT_C_SUL) { static const char *R[5] = {"0", "I", "II", "III", "IV"}; snprintf(out, (size_t)cap, "%s", param <= 4 ? R[param] : "0"); }
    else if (cmd == SQT_C_APP || cmd == SQT_C_ACC) snprintf(out, (size_t)cap, "%d", param);
    else snprintf(out, (size_t)cap, "%d", param);
}
int sqt_cmd_param_parse(int cmd, const char *t)
{
    while (*t == ' ') t++;
    if (cmd <= 0 || cmd >= SQT_NCMD) return -1;
    if (SQT_CMDS[cmd].pmax <= 0) return *t ? -1 : 0;
    if (!*t) return SQT_CMDS[cmd].pdef;
    int a, b;
    if (cmd == SQT_C_BEAT) { char *e; double v = strtod(t, &e); while (*e == ' ') e++; return e != t && !*e && isfinite(v) && v >= 1 && v <= 32.99 ? (int)lround(v * 100) : -1; }
    if (cmd == SQT_C_KEY) { int k = sqt_key_parse(t); return k == 99 ? -1 : 7 + k; }
    if (cmd == SQT_C_METER) return sscanf(t, "%d/%d", &a, &b) == 2 && a >= 1 && a <= 32 && (b == 2 || b == 4 || b == 8 || b == 16) ? a * 100 + b : -1;
    if (cmd == SQT_C_SUB && strchr(t, ':')) return sscanf(t, "%d:%d", &a, &b) == 2 && a >= 1 && a <= 9 && b >= 1 && b <= 9 ? a * 10 + b : -1;
    if (cmd == SQT_C_SUL) { static const char *R[5] = {"0", "I", "II", "III", "IV"}; for (int k = 0; k < 5; k++) if (!strcmp(t, R[k])) return k; }
    char *e; long v = strtol(t, &e, 10); if (e == t) return -1; while (*e == ' ') e++;
    if (*e || v < SQT_CMDS[cmd].pmin || v > SQT_CMDS[cmd].pmax) return -1;
    return (int)v;
}

void sqt_song_init(sqt_song *s)
{
    static const char *names[SQT_PLAYERS] = {"Violin I", "Violin II", "Viola", "Cello"};
    static const int inst[SQT_PLAYERS] = {SQT_I_VIOLIN, SQT_I_VIOLIN, SQT_I_VIOLA, SQT_I_CELLO};
    static const double pan[SQT_PLAYERS] = {-.55, -.2, .2, .55};     /* seated left to right: violins, viola, cello */
    memset(s, 0, sizeof *s);
    strcpy(s->title, "Untitled quartet"); s->bpm = 96; s->lpb = 4; s->reverb = .25; s->a4 = 440;
    for (int i = 0; i < SQT_PLAYERS; i++) {
        sqt_player *p = &s->player[i]; strcpy(p->name, names[i]); p->instrument = inst[i]; p->pan = pan[i];
        p->volume_db = inst[i] == SQT_I_VIOLA ? -9 : 0;
        p->humanize = .5; p->voices_shown = 3; p->body = 1;
    }
    s->n_pat = 1; sqt_pattern_clear(&s->pat[0], 64); s->n_order = 1; s->order[0] = 0;
}

int sqt_key_at(const sqt_song *s, int ord, int row)
{
    return pkey_at(&s->pat[s->order[ord >= 0 && ord < s->n_order ? ord : 0]], row);
}
int sqt_key_parse(const char *text)
{
    char w[24]; int n = 0; while (*text == ' ') text++;
    for (; *text && n < 23; text++) if (*text != ' ') w[n++] = *text; w[n] = 0;
    if (!n) return 99;
    if ((isdigit((unsigned char)w[0]) || w[0] == '-' || w[0] == '+') && n <= 3) {                    /* a count: 2# 3b -3 0 */
        int k = atoi(w); if (strchr(w, 'b')) k = -abs(k); if (k < -7 || k > 7) return 99; return k;
    }
    static const char *MAJ[15] = {"Cb", "Gb", "Db", "Ab", "Eb", "Bb", "F", "C", "G", "D", "A", "E", "B", "F#", "C#"};
    int minor = 0; char *m = strstr(w, "minor"); if (m) { *m = 0; minor = 1; } else if ((m = strstr(w, "min"))) { *m = 0; minor = 1; } else if (n > 1 && w[n - 1] == 'm') { w[n - 1] = 0; minor = 1; }
    static const int PC[7] = {9, 11, 0, 2, 4, 5, 7}; int c = toupper((unsigned char)w[0]); if (c < 'A' || c > 'G') return 99;
    int pc = PC[c - 'A'] + (w[1] == '#' ? 1 : w[1] == 'b' ? -1 : 0); if (w[1] && w[1] != '#' && w[1] != 'b') return 99; pc = (pc + 12) % 12;
    if (minor) pc = (pc + 3) % 12;                                                                    /* the relative major */
    for (int k = 0; k < 15; k++) { int q = PC[MAJ[k][0] - 'A'] + (MAJ[k][1] == '#' ? 1 : MAJ[k][1] == 'b' ? -1 : 0); if ((q + 12) % 12 == pc) { if (k - 7 >= -7 && k - 7 <= 7) return k - 7; } }
    return 99;
}
int sqt_key_entering(const sqt_song *s, int ord)      /* explicit: the pattern's own key (its header), however it is reached */
{
    return s->pat[s->order[ord >= 0 && ord < s->n_order ? ord : 0]].key;
}
void sqt_key_name(int key, char out[16])
{
    static const char *MAJ[15] = {"Cb", "Gb", "Db", "Ab", "Eb", "Bb", "F", "C", "G", "D", "A", "E", "B", "F#", "C#"};
    if (key < -7 || key > 7) key = 0;
    if (!key) { strcpy(out, "C"); return; }
    snprintf(out, 16, "%s %d%c", MAJ[key + 7], key > 0 ? key : -key, key > 0 ? '#' : 'b');
}
double sqt_override_get(const sqt_player *p, const char *name, double dflt)
{
    for (int i = 0; i < p->n_ovr; i++) if (!strcmp(p->ovr[i].name, name)) return p->ovr[i].value;
    return dflt;
}
void sqt_override_set(sqt_player *p, const char *name, double value)
{
    for (int i = 0; i < p->n_ovr; i++) if (!strcmp(p->ovr[i].name, name)) { p->ovr[i].value = value; return; }
    if (p->n_ovr < SQT_MAXOVR) { snprintf(p->ovr[p->n_ovr].name, sizeof p->ovr[0].name, "%s", name); p->ovr[p->n_ovr++].value = value; }
}

static const int LETTER_PC[7] = {0, 2, 4, 5, 7, 9, 11};
static int acc_of(int note, int letter) { int a = ((note % 12 - LETTER_PC[letter]) % 12 + 18) % 12 - 6; return a; }   /* -6..5 */
int sqt_cell_spell(const sqt_cell *c, int v) { return c->spell >> (4 * v) & 15; }
void sqt_cell_set_spell(sqt_cell *c, int v, int spell) { c->spell = (unsigned short)((c->spell & ~(15u << (4 * v))) | (unsigned)(spell & 15) << (4 * v)); }
int sqt_spell_letter(int note, int spell, int key, int flats)
{
    if (spell >= 1 && spell <= 7) { int a = acc_of(note, spell - 1); if (a >= -2 && a <= 2) return spell - 1; }
    static const int SHARP_ORDER[7] = {3, 0, 4, 1, 5, 2, 6}, FLAT_ORDER[7] = {6, 2, 5, 1, 4, 0, 3};   /* F C G D A E B / B E A D G C F */
    int acc[7] = {0}; for (int k = 0; k < (key > 0 ? key : -key) && k < 7; k++) acc[key > 0 ? SHARP_ORDER[k] : FLAT_ORDER[k]] = key > 0 ? 1 : -1;
    for (int L = 0; L < 7; L++) if (((LETTER_PC[L] + acc[L]) % 12 + 12) % 12 == note % 12) return L;   /* the scale's own letter */
    static const int SH[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6}, FL[12] = {0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
    return (key > 0 || (key == 0 && !flats) ? SH : FL)[note % 12];
}
int sqt_spell_for(int note, int acc)
{
    for (int L = 0; L < 7; L++) if (acc_of(note, L) == acc) return L + 1;
    return 0;
}
void sqt_note_text(int note, int spell, int key, int flats, char out[4])
{
    if (note == 0 || note == SQT_OFF) { sqt_note_name(note, out); return; }
    int L = sqt_spell_letter(note, spell, key, flats), a = acc_of(note, L), o = (note - a) / 12 - 1;
    out[0] = "CDEFGAB"[L]; out[1] = a == 1 ? '#' : a == -1 ? 'b' : a == 2 ? 'x' : a == -2 ? 'd' : '-';
    out[2] = (char)(o < 0 ? '-' : '0' + (o > 9 ? 9 : o)); out[3] = 0;
}
void sqt_note_name(int note, char out[4])
{
    static const char *N = "C-C#D-D#E-F-F#G-G#A-A#B-";
    if (note == 0) { strcpy(out, "..."); return; }
    if (note == SQT_OFF) { strcpy(out, "==="); return; }
    int o = note / 12 - 1; out[0] = N[2 * (note % 12)]; out[1] = N[2 * (note % 12) + 1]; out[2] = (char)(o < 0 ? '-' : '0' + (o > 9 ? 9 : o)); out[3] = 0;
}
/* a note as text (version 2): the letter, the accidental in two characters, the octave: "C--4" "C#-4" "Db-4" "C##4"
 * "Ebb4", "...." empty, "====" off. Version 1 wrote three characters: "C-4" "C#4" "Db4", x double sharp,
 * d double flat */
static int parse_note(const char *t, int width, int *letter)
{
    static const int step[7] = {9, 11, 0, 2, 4, 5, 7};      /* A B C D E F G */
    *letter = -1;
    if (!strncmp(t, "...", 3) || !strncmp(t, "---", 3)) return 0;
    if (!strncmp(t, "===", 3)) return SQT_OFF;
    int c = toupper((unsigned char)t[0]); if (c < 'A' || c > 'G') return -1;
    *letter = (c - 'A' + 5) % 7;                             /* A..G -> 5, 6, 0, 1, 2, 3, 4 (C = 0) */
    int n = step[c - 'A'], oct;
    if (width == 4) {
        if (!isdigit((unsigned char)t[3])) return -1;
        oct = t[3] - '0';
        if (t[1] == '#' && t[2] == '#') n += 2; else if (t[1] == 'b' && t[2] == 'b') n -= 2; else if (t[1] == 'x') n += 2;
        else if (t[1] == '#') n++; else if (t[1] == 'b') n--; else if (t[1] != '-' && t[1] != ' ') return -1;
    } else {
        if (t[1] == '#') n++; else if (t[1] == 'b') n--; else if (t[1] == 'x') n += 2; else if (t[1] == 'd') n -= 2; else if (t[1] != '-') return -1;
        if (!isdigit((unsigned char)t[2])) return -1;
        oct = t[2] - '0';
    }
    n += 12 * (oct + 1); return n >= 1 && n <= 127 ? n : -1;
}
static void note_word(const sqt_cell *c, int v, int key, int flats, char out[5])
{
    int n = c->note[v];
    if (!n) { strcpy(out, "...."); return; }
    if (n == SQT_OFF) { strcpy(out, "===="); return; }
    char t[4]; sqt_note_text(n, sqt_cell_spell(c, v), key, flats, t);
    const char *acc = t[1] == '#' ? "# " : t[1] == 'b' ? "b " : t[1] == 'x' ? "##" : t[1] == 'd' ? "bb" : "  ";
    out[0] = t[0]; out[1] = acc[0] == ' ' ? '-' : acc[0]; out[2] = acc[1] == ' ' ? '-' : acc[1]; out[3] = t[2]; out[4] = 0;
}

/* the cell as text: "NNNN NNNN NNNN SSS B DDD AA CCCCPPP" (35 characters): the notes, each one's string (. or 1-4), the bow ...;
 * version 2 had no strings field (31), version 1 three-character notes (28) */
static const char BOW_CH[4] = {'.', 'D', 'U', '~'}, A1_CH[SQT_NA1] = {'.', '>', '^', '_'}, A2_CH[SQT_NA2] = {'.', '*', 'v'};
static void cell_text(const sqt_cell *c, int key, int flats, char *o)
{
    for (int v = 0; v < SQT_VOICES; v++) { char nn[5]; note_word(c, v, key, flats, nn); memcpy(o + 5 * v, nn, 4); o[5 * v + 4] = ' '; }
    for (int v = 0; v < SQT_VOICES; v++) { int st = sqt_cell_string(c, v); o[15 + v] = st >= 1 && st <= 4 ? (char)('0' + st) : '.'; }
    o[18] = ' ';
    char *q = o + 19;
    q[0] = BOW_CH[c->bow & 3]; q[1] = ' ';
    const char *d = c->dyn < SQT_NDYN ? SQT_DYN_NAMES[c->dyn] : ""; for (int i = 0; i < 3; i++) q[2 + i] = i < (int)strlen(d) ? d[i] : '.';
    q[5] = ' '; q[6] = A1_CH[(c->art & 15) % SQT_NA1]; q[7] = A2_CH[(c->art >> 4) % SQT_NA2]; q[8] = ' ';
    const char *cn = c->cmd < SQT_NCMD && !sqt_is_ensemble(c->cmd) ? SQT_CMDS[c->cmd].name : ""; for (int i = 0; i < 4; i++) q[9 + i] = i < (int)strlen(cn) ? cn[i] : '.';
    if (c->cmd && !sqt_is_ensemble(c->cmd) && SQT_CMDS[c->cmd].pmax > 0) { q[13] = (char)('0' + c->param / 100 % 10); q[14] = (char)('0' + c->param / 10 % 10); q[15] = (char)('0' + c->param % 10); }
    else q[13] = q[14] = q[15] = '.';
    q[16] = 0;
}
static int cell_parse(const char *t, int key, int flats, int width, int strings, sqt_cell *c)
{
    int base = 3 * (width + 1) + (strings ? 4 : 0);
    memset(c, 0, sizeof *c); if ((int)strlen(t) < base + 16) return -1;
    for (int v = 0; v < SQT_VOICES; v++) { int L, n = parse_note(t + (width + 1) * v, width, &L); if (n < 0) return -1; c->note[v] = (unsigned char)n;
        if (n && n != SQT_OFF && L != sqt_spell_letter(n, 0, key, flats)) sqt_cell_set_spell(c, v, L + 1); }   /* the default spelling stays 0 */
    if (strings) for (int v = 0; v < SQT_VOICES; v++) { char ch = t[3 * (width + 1) + v]; if (ch >= '1' && ch <= '4') sqt_cell_set_string(c, v, ch - '0'); else if (ch != '.') return -1; }
    const char *q = t + base;
    const char *b = memchr(BOW_CH, q[0], sizeof BOW_CH); if (!b || !q[0]) return -1; c->bow = (unsigned char)(b - BOW_CH);
    char d[4] = {0}; for (int i = 0; i < 3 && q[2 + i] != '.'; i++) d[i] = q[2 + i];
    c->dyn = 0; if (d[0]) { int k; for (k = 1; k < SQT_NDYN && strcmp(SQT_DYN_NAMES[k], d); k++) {} if (k == SQT_NDYN) return -1; c->dyn = (unsigned char)k; }
    const char *a1 = memchr(A1_CH, q[6], SQT_NA1), *a2 = memchr(A2_CH, q[7], SQT_NA2); if (!a1 || !a2) return -1;
    c->art = (unsigned char)((a1 - A1_CH) | (a2 - A2_CH) << 4);
    char cn[5] = {0}; for (int i = 0; i < 4 && q[9 + i] != '.'; i++) cn[i] = q[9 + i];
    if (cn[0]) { c->cmd = (unsigned char)sqt_cmd_find(cn); if (!c->cmd) return -1; }
    if (q[13] != '.') { if (!isdigit((unsigned char)q[13]) || !isdigit((unsigned char)q[14]) || !isdigit((unsigned char)q[15])) return -1;
        c->param = (unsigned short)((q[13] - '0') * 100 + (q[14] - '0') * 10 + (q[15] - '0')); }
    return 0;
}

typedef struct { char *buf; int cap, len; } sbuf;
static void put(sbuf *b, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#include <stdarg.h>
static void put(sbuf *b, const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt); int room = b->cap - b->len; if (room < 0) room = 0;
    int n = vsnprintf(b->buf ? b->buf + b->len : 0, (size_t)room, fmt, ap); va_end(ap); b->len += n;
}

int sqt_song_save(const sqt_song *s, char *buf, int cap)
{
    sbuf b = {buf, buf ? cap : 0, 0};
    put(&b, "SQTracker 4\n");
    put(&b, "# A string quartet in rows. Each player's cell: three note columns (the pitch name, then the accidental: C4, C4#,\n"
            "# D4b, C4##, E4bb; .... empty, ==== off), each note's string (1 = I ... 4 = IV, . the player's choice), the bow (D down,\n"
            "# U up, ~ slurred, . none), the dynamic (ppp..fff, sfz sf rfz fp sfp, < cresc, > dim), two articulation marks\n"
            "# (> accent ^ marcato _ tenuto; * staccato v wedge) and a command with its parameter (see the help screen).\n"
            "# A row's other commands come before it: \"012 + ensemble: bpm 96, key 2#, meter 3/4\" (tempo, rit, fer, key, meter\n"
            "# and sub are the whole quartet's) and \"012 + player 3: sord, vib 50\" (a part's second, third ... command).\n");
    put(&b, "title %s\nauthor %s\nbpm %g\nlpb %d\nreverb %g\nrestart %d\n", s->title, s->author, s->bpm, s->lpb, s->reverb, s->restart);
    if (s->flats) put(&b, "spelling flats\n");
    if (s->a4 > 0 && s->a4 != 440) put(&b, "a4 %g\n", s->a4);
    if (s->dynk > 0) put(&b, "dynrange %g\n", s->dynk);
    if (s->key) put(&b, "key %d\n", s->key);
    for (int i = 0; i < SQT_PLAYERS; i++) {
        const sqt_player *p = &s->player[i];
        put(&b, "player %d %s vol %g pan %g hum %g show %d body %d mute %d solo %d name %s\n", i + 1, SQT_INST_ID[p->instrument],
            p->volume_db, p->pan, p->humanize, p->voices_shown, p->body, p->mute, p->solo, p->name);
        for (int k = 0; k < p->n_ovr; k++) put(&b, "set %d %s = %.9g\n", i + 1, p->ovr[k].name, p->ovr[k].value);
        if (p->tune[0] != 0 || p->tune[1] != 0 || p->tune[2] != 0 || p->tune[3] != 0) put(&b, "tune %d %g %g %g %g\n", i + 1, p->tune[0], p->tune[1], p->tune[2], p->tune[3]);   /* cents, string I first */
    }
    put(&b, "order"); for (int i = 0; i < s->n_order; i++) put(&b, " %d", s->order[i]); put(&b, "\n");
    for (int pi = 0; pi < s->n_pat; pi++) {
        const sqt_pattern *P = &s->pat[pi];
        put(&b, "pattern %d %d key %d", pi, P->rows, P->key); if (P->lpb) put(&b, " lpb %d", P->lpb); if (P->meter) put(&b, " meter %d/%d", P->meter, P->mden ? P->mden : 4); put(&b, " %s\n", P->name);
        for (int r = 0; r < P->rows; r++) {
            static const int WHO[SQT_PLAYERS + 1] = {SQT_ENS, 0, 1, 2, 3};
            for (int wi = 0; wi <= SQT_PLAYERS; wi++) {        /* the ensemble's, then each part's beyond its cell's own */
                int who = WHO[wi], n = 0;
                for (int i = 0; i < P->n_x; i++) if (P->x[i].row == r && P->x[i].who == who) {
                    char pt[16]; sqt_cmd_param_text(P->x[i].cmd, P->x[i].param, pt, sizeof pt);
                    if (!n++) { if (who == SQT_ENS) put(&b, "%03d + ensemble:", r); else put(&b, "%03d + player %d:", r, who + 1); }
                    put(&b, "%s %s%s%s", n > 1 ? "," : "", SQT_CMDS[P->x[i].cmd].name, pt[0] ? " " : "", pt);
                }
                if (n) put(&b, "\n");
            }
            int key = pkey_at(P, r);
            put(&b, "%03d", r);
            for (int c = 0; c < SQT_PLAYERS; c++) { char t[40]; cell_text(&P->cell[r][c], key, s->flats, t); put(&b, " | %s", t); }
            put(&b, "\n");
        }
    }
    return b.len;
}

static void rest_of(const char *p, char *out, int cap)       /* the rest of a line, trimmed */
{
    while (*p == ' ') p++;
    int n = 0; while (p[n] && p[n] != '\n' && p[n] != '\r') n++;
    while (n > 0 && p[n - 1] == ' ') n--;
    if (n >= cap) n = cap - 1; memcpy(out, p, (size_t)n); out[n] = 0;
}

static double num(const char *p, double lo, double hi, double def) { double v = atof(p); return v != v ? def : v < lo ? lo : v > hi ? hi : v; }   /* a damaged file may say nan */
int sqt_song_load(sqt_song *s, const char *text, char *err, int errcap)
{
    static sqt_song tmp; sqt_song *t = &tmp; sqt_song_init(t); t->n_pat = 0; t->n_order = 0;
    for (int i = 0; i < SQT_PLAYERS; i++) t->player[i].n_ovr = 0;
    const char *p = text; int line = 0, pat = -1, prow = 0, pkey = 0;
    int ver = text[9] == ' ' && text[10] >= '1' && text[10] <= '9' ? text[10] - '0' : 1;
    int width = ver == 1 ? 3 : 4, strings = ver >= 3;      /* version 1: 3-character notes; 3: strings; 4: a row's other commands */
    if (strncmp(p, "SQTracker", 9)) { snprintf(err, (size_t)errcap, "not an SQTracker song"); return -1; }
    while (*p) {
        const char *e = strchr(p, '\n'); int len = e ? (int)(e - p) : (int)strlen(p); line++;
        char L[1024]; if (len >= (int)sizeof L) len = sizeof L - 1; memcpy(L, p, (size_t)len); L[len] = 0;
        if (len && L[len - 1] == '\r') L[--len] = 0;
        p = e ? e + 1 : p + len;
        if (!L[0] || L[0] == '#' || !strncmp(L, "SQTracker", 9)) continue;
        char w[16] = {0}; sscanf(L, "%15s", w);
        if (isdigit((unsigned char)L[0])) {                      /* a pattern row, or its other commands ("012 + ...") */
            const char *q0 = L; while (isdigit((unsigned char)*q0)) q0++; while (*q0 == ' ') q0++;
            if (*q0 == '+') {
                int r = atoi(L), who; const char *q = q0 + 1; while (*q == ' ') q++;
                if (pat < 0 || r >= t->pat[pat].rows) { snprintf(err, (size_t)errcap, "line %d: commands outside a pattern", line); return -1; }
                if (!strncmp(q, "ensemble", 8)) { who = SQT_ENS; q += 8; }
                else if (!strncmp(q, "player", 6)) { who = atoi(q + 6) - 1; q += 6; while (*q == ' ' || isdigit((unsigned char)*q)) q++; }
                else who = -1;
                if (who < 0 || who > SQT_ENS) { snprintf(err, (size_t)errcap, "line %d: whose commands? (ensemble or player 1-4)", line); return -1; }
                while (*q == ' ') q++; if (*q == ':') q++;
                while (*q) {
                    while (*q == ' ' || *q == ',') q++; if (!*q) break;
                    char item[48], nm[8] = {0}; int n = 0, k = 0;
                    while (*q && *q != ',' && n < 47) item[n++] = *q++; item[n] = 0; while (n > 0 && item[n - 1] == ' ') item[--n] = 0;
                    const char *a = item; while (*a && *a != ' ' && k < 7) nm[k++] = *a++;
                    int cmd = sqt_cmd_find(nm), par = cmd ? sqt_cmd_param_parse(cmd, a) : -1;
                    if (!cmd || par < 0) { snprintf(err, (size_t)errcap, "line %d: %s %s", line, cmd ? "a bad parameter:" : "no such command:", item); return -1; }
                    if (sqt_is_ensemble(cmd) || who == SQT_ENS) sqt_x_set(&t->pat[pat], r, SQT_ENS, cmd, par); else sqt_x_add(&t->pat[pat], r, who, cmd, par);
                    if (cmd == SQT_C_KEY && r == prow) pkey = par - 7;   /* it comes before its row: the row's notes are written in it */
                }
                continue;
            }
            if (pat < 0 || prow >= t->pat[pat].rows) { snprintf(err, (size_t)errcap, "line %d: a row outside a pattern", line); return -1; }
            for (int pass = 0; pass < 2; pass++) {              /* a key command on the row applies to the row's own notes: read again */
                const char *q = strchr(L, '|'); int changed = 0;
                for (int c = 0; c < SQT_PLAYERS; c++) {
                    if (!q) { snprintf(err, (size_t)errcap, "line %d: %d players' cells expected", line, SQT_PLAYERS); return -1; }
                    q++; while (*q == ' ') q++;
                    sqt_cell *cell = &t->pat[pat].cell[prow][c];
                    if (cell_parse(q, pkey, t->flats, width, strings, cell)) { snprintf(err, (size_t)errcap, "line %d: player %d's cell unreadable", line, c + 1); return -1; }
                    if (cell->cmd == SQT_C_KEY && cell->param <= 14 && cell->param - 7 != pkey) { pkey = cell->param - 7; changed = 1; }
                    q = strchr(q, '|');
                }
                if (!changed) break;
            }
            for (int c = 0; c < SQT_PLAYERS; c++) {             /* the quartet's commands (in a cell before version 4) go to the ensemble */
                sqt_cell *cell = &t->pat[pat].cell[prow][c];
                if (sqt_is_ensemble(cell->cmd)) { sqt_x_set(&t->pat[pat], prow, SQT_ENS, cell->cmd, cell->param); cell->cmd = 0; cell->param = 0; }
                if (!cell->cmd) sqt_part_clear_cmd(&t->pat[pat], prow, c);   /* a part's next command moves up into an empty slot */
            }
            prow++; continue;
        }
        if (!strcmp(w, "title")) rest_of(L + 5, t->title, sizeof t->title);
        else if (!strcmp(w, "author")) rest_of(L + 6, t->author, sizeof t->author);
        else if (!strcmp(w, "bpm")) t->bpm = num(L + 3, 0, 1000, 96);
        else if (!strcmp(w, "lpb")) t->lpb = atoi(L + 3);
        else if (!strcmp(w, "reverb")) t->reverb = num(L + 6, 0, 1, .3);
        else if (!strcmp(w, "dynrange")) { t->dynk = num(L + 8, 0, .5, 0); if (t->dynk < 0 || t->dynk > .5) t->dynk = 0; }
        else if (!strcmp(w, "a4")) { t->a4 = num(L + 2, 400, 480, 440); if (t->a4 < 400 || t->a4 > 480) t->a4 = 440; }
        else if (!strcmp(w, "tune")) {
            int i = 0; double c[4] = {0, 0, 0, 0}; if (sscanf(L, "tune %d %lf %lf %lf %lf", &i, c, c + 1, c + 2, c + 3) >= 2 && i >= 1 && i <= SQT_PLAYERS)
                for (int k = 0; k < 4; k++) t->player[i - 1].tune[k] = c[k] != c[k] ? 0 : c[k] < -50 ? -50 : c[k] > 50 ? 50 : c[k];
        }
        else if (!strcmp(w, "restart")) t->restart = atoi(L + 7);
        else if (!strcmp(w, "spelling")) t->flats = strstr(L, "flat") != 0;
        else if (!strcmp(w, "key")) { t->key = atoi(L + 3); if (t->key < -7 || t->key > 7) t->key = 0; }
        else if (!strcmp(w, "player")) {
            int i = 0; char id[24] = {0}; int off = 0;
            if (sscanf(L, "player %d %23s%n", &i, id, &off) < 2 || i < 1 || i > SQT_PLAYERS) { snprintf(err, (size_t)errcap, "line %d: bad player", line); return -1; }
            sqt_player *pl = &t->player[i - 1]; int k;
            for (k = 0; k < SQT_NINST && strcmp(SQT_INST_ID[k], id); k++) {}
            if (k == SQT_NINST) { snprintf(err, (size_t)errcap, "line %d: unknown instrument %s", line, id); return -1; }
            pl->instrument = k; pl->volume_db = k == SQT_I_VIOLA ? -9 : 0; const char *q = L + off; char key[16]; int n;
            while (sscanf(q, " %15s%n", key, &n) == 1) {
                q += n;
                if (!strcmp(key, "name")) { rest_of(q, pl->name, sizeof pl->name); break; }
                double v; if (sscanf(q, " %lf%n", &v, &n) != 1) break; q += n; if (!(v > -1e6 && v < 1e6)) continue;
                if (!strcmp(key, "vol")) pl->volume_db = v < -60 ? -60 : v > 24 ? 24 : v; else if (!strcmp(key, "pan")) pl->pan = v; else if (!strcmp(key, "hum")) pl->humanize = v;
                else if (!strcmp(key, "show")) pl->voices_shown = (int)v; else if (!strcmp(key, "body")) pl->body = (int)v;
                else if (!strcmp(key, "mute")) pl->mute = (int)v; else if (!strcmp(key, "solo")) pl->solo = (int)v;
            }
            if (pl->voices_shown < 1 || pl->voices_shown > SQT_VOICES) pl->voices_shown = SQT_VOICES;
        }
        else if (!strcmp(w, "set")) {
            int i = 0, off = 0; if (sscanf(L, "set %d%n", &i, &off) < 1 || i < 1 || i > SQT_PLAYERS) continue;
            const char *eq = strrchr(L, '='); if (!eq) continue;
            char nm[40]; const char *a = L + off; while (*a == ' ') a++; int n = (int)(eq - a); while (n > 0 && a[n - 1] == ' ') n--;
            if (n >= (int)sizeof nm) n = sizeof nm - 1; memcpy(nm, a, (size_t)n); nm[n] = 0; double v = atof(eq + 1); if (v > -1e6 && v < 1e6) sqt_override_set(&t->player[i - 1], nm, v);
        }
        else if (!strcmp(w, "order")) {
            const char *q = L + 5; int v, n; t->n_order = 0;
            while (t->n_order < SQT_MAXORDER && sscanf(q, " %d%n", &v, &n) == 1) { t->order[t->n_order++] = (unsigned char)(v < 0 ? 0 : v); q += n; }
        }
        else if (!strcmp(w, "pattern")) {
            int i = 0, rows = 0, off = 0, k = t->key, off2 = 0;
            if (sscanf(L, "pattern %d %d%n", &i, &rows, &off) < 2 || i < 0 || i >= SQT_MAXPAT) { snprintf(err, (size_t)errcap, "line %d: bad pattern", line); return -1; }
            int plpb = 0, pmeter = 0, pden = 4; k = t->key;
            for (;;) {                                            /* optional: key K, lpb L */
                int v; if (sscanf(L + off, " key %d%n", &v, &off2) == 1) { k = v; off += off2; } else if (sscanf(L + off, " lpb %d%n", &v, &off2) == 1) { plpb = v; off += off2; }
                else if (sscanf(L + off, " meter %d/%d%n", &v, &pden, &off2) == 2) { pmeter = v; off += off2; }
                else if (sscanf(L + off, " meter %d%n", &v, &off2) == 1) { pmeter = v; pden = 4; off += off2; } else break;
            }
            if (k < -7 || k > 7) k = 0; if (plpb < 0 || plpb > 48) plpb = 0; pkey = k;
            sqt_pattern_clear(&t->pat[i], rows < 1 ? 1 : rows); t->pat[i].key = (signed char)k; t->pat[i].lpb = (unsigned char)plpb; t->pat[i].meter = (unsigned char)(pmeter > 0 && pmeter <= 32 ? pmeter : 0); t->pat[i].mden = (unsigned char)(pden == 2 || pden == 8 || pden == 16 ? pden : 4); rest_of(L + off, t->pat[i].name, sizeof t->pat[i].name);
            if (i + 1 > t->n_pat) t->n_pat = i + 1; pat = i; prow = 0;
        }
    }
    if (!t->n_pat) { t->n_pat = 1; sqt_pattern_clear(&t->pat[0], 64); }
    if (!t->n_order) { t->n_order = 1; t->order[0] = 0; }
    for (int i = 0; i < t->n_order; i++) if (t->order[i] >= t->n_pat) t->order[i] = 0;
    if (t->bpm < 20 || t->bpm > 400) t->bpm = 96;
    if (t->lpb < 1 || t->lpb > 48) t->lpb = 4;
    if (t->restart < 0 || t->restart >= t->n_order) t->restart = 0;
    memcpy(s, t, sizeof *s); return 0;
}
