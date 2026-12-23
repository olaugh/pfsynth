/* sqt_song.h - SQTracker's song: a string quartet written as tracker patterns.
 *
 * Four players (one channel each: violin I, violin II, viola, cello by default). A row of a
 * player's channel holds up to three notes (double and triple stops; each note column holds a
 * line, a note sounding until the next note or an "off" in its column), a bow mark, a dynamic,
 * an articulation and a named command with a parameter. Patterns are played in the order list's
 * sequence. Plain C, no allocation: the song is one fixed-size struct.
 *
 * Text file format (.sqt): see sqt_song_save(); a grid like the pattern editor's, in ASCII. */
#ifndef SQT_SONG_H
#define SQT_SONG_H

#define SQT_PLAYERS 4
#define SQT_VOICES 3          /* note columns per player */
#define SQT_MAXPAT 255
#define SQT_MAXROWS 256
#define SQT_MAXORDER 1024
#define SQT_MAXOVR 16         /* instrument parameter overrides per player */
#define SQT_OFF 255           /* a note column's "off": the bow leaves / the finger damps */

enum { SQT_BOW_NONE, SQT_BOW_DOWN, SQT_BOW_UP, SQT_BOW_SLUR };       /* down-bow, up-bow, slurred (same bow) */
enum { SQT_DYN_NONE, SQT_DYN_PPP, SQT_DYN_PP, SQT_DYN_P, SQT_DYN_MP, SQT_DYN_MF, SQT_DYN_F, SQT_DYN_FF, SQT_DYN_FFF,
       SQT_DYN_SFZ, SQT_DYN_SF, SQT_DYN_RFZ, SQT_DYN_FP, SQT_DYN_SFP, SQT_DYN_CRESC, SQT_DYN_DIM, SQT_NDYN };
/* articulation: two marks, as written above a note: the first (accent, marcato, tenuto) and the second (staccato
 * dot, wedge). Tenuto + dot = portato. Stored as art = first | second << 4. */
enum { SQT_A1_NONE, SQT_A1_ACCENT, SQT_A1_MARCATO, SQT_A1_TENUTO, SQT_NA1 };
enum { SQT_A2_NONE, SQT_A2_STACCATO, SQT_A2_WEDGE, SQT_NA2 };

/* commands: MODE ones last until changed (pizz ... arco), NOTE ones apply to the row's notes, SONG ones to everyone */
enum { SQT_K_MODE, SQT_K_NOTE, SQT_K_SONG };
enum { SQT_C_NONE, SQT_C_ARCO, SQT_C_PIZZ, SQT_C_BART, SQT_C_LHPZ, SQT_C_DET, SQT_C_SPIC, SQT_C_RIC, SQT_C_TREM,
       SQT_C_MART, SQT_C_LEGN, SQT_C_LTRA, SQT_C_CHOP, SQT_C_TR, SQT_C_HARM, SQT_C_AHAR, SQT_C_GLIS, SQT_C_PORT,
       SQT_C_PONT, SQT_C_TAST, SQT_C_ORD, SQT_C_SORD, SQT_C_SENZ, SQT_C_VIB, SQT_C_NVIB, SQT_C_MVIB, SQT_C_SUL,
       SQT_C_BPM, SQT_C_RIT, SQT_C_FER, SQT_C_KEY, SQT_C_SUB, SQT_C_METER,
       SQT_C_APP, SQT_C_ACC, SQT_C_BAL, SQT_C_LVL, SQT_C_RUB, SQT_C_FST, SQT_C_ROL, SQT_C_BEAT, SQT_NCMD };
typedef struct {
    const char *name;     /* as typed and shown: at most 4 letters (an ensemble command, never in a cell, at most 5) */
    const char *title;    /* "col legno battuto" */
    const char *help;     /* one line */
    int kind;             /* SQT_K_* */
    int pmin, pmax, pdef; /* parameter range; pmax = 0: none */
} sqt_cmd_info;
extern const sqt_cmd_info SQT_CMDS[SQT_NCMD];
extern const char *const SQT_DYN_NAMES[SQT_NDYN];    /* "", "ppp", ... "<", ">" */
extern const float SQT_DYN_VEL[SQT_NDYN];             /* the velocity (MIDI scale) a level mark plays at */
int sqt_cmd_find(const char *name);                   /* exact name -> SQT_C_*, 0 if unknown */
static inline int sqt_is_ensemble(int cmd) { return cmd > 0 && cmd < SQT_NCMD && SQT_CMDS[cmd].kind == SQT_K_SONG; }
void sqt_cmd_param_text(int cmd, int param, char *out, int cap);   /* as written: "2#", "3/4", "3:2", "IV", "96"; "" if none */
int sqt_cmd_param_parse(int cmd, const char *text);                /* the inverse (raw numbers too); -1 if unreadable */

typedef struct { unsigned char note[SQT_VOICES], bow, dyn, art, cmd; unsigned short spell, param, strs; } sqt_cell;
/* strs: 3 bits per note column (column v at bits 3v..3v+2): the string it is played on, 1 = I (the highest) .. 4 = IV, 0 = the player's choice */
/* spell: 4 bits per note column (column v at bits 4v..4v+3): 0 = the song's default spelling, else 1 + the written letter
 * (C D E F G A B = 0..6): C4 can be written C, B#3 or Dbb4; the accidental follows from the letter (up to a double one) */

/* commands beyond each cell's own one: a part's second, third ... at a row (who = the player), and the ensemble's (who = SQT_ENS):
 * tempo, ritardando, fermata, key, meter and subdivision changes (SQT_K_SONG), which are never in a cell. Kept in (row, who) order. */
#define SQT_ENS SQT_PLAYERS
#define SQT_MAXX 512
typedef struct { unsigned char row, who, cmd, pad; unsigned short param; } sqt_xcmd;
typedef struct { unsigned short rows; signed char key; unsigned char lpb, meter, mden; char name[24]; sqt_cell cell[SQT_MAXROWS][SQT_PLAYERS];
                 unsigned short n_x; sqt_xcmd x[SQT_MAXX]; } sqt_pattern;   /* key: the signature its
                                                                                          * default spellings assume at row 0 (kept in the file); lpb: its own lines per beat (0 = the song's);
                                                                                          * meter / mden: its time signature (0 = 4/4); compound
                                                                                          * meters (6/8, 9/8, 12/8) count in dotted quarters */

enum { SQT_I_VIOLIN, SQT_I_VIOLA, SQT_I_CELLO, SQT_I_BASS, SQT_NINST };
extern const char *const SQT_INST_ID[SQT_NINST];      /* pf_instrument ids: "violin", "viola", "cello", "doublebass" */
extern const char *const SQT_INST_NAME[SQT_NINST];    /* "Violin", ... */

typedef struct { char name[40]; double value; } sqt_override;
typedef struct {
    char name[24];
    int instrument;                 /* SQT_I_* */
    double volume_db, pan;          /* pan -1 (left) .. 1 */
    double humanize;                /* 0..1: timing / velocity scatter */
    int voices_shown;               /* note columns shown in the editor, 1..3 */
    int mute, solo, body;           /* body: the fitted body response on (1) */
    double tune[4];                 /* each open string's tuning against equal temperament, in cents (string I first) */
    int n_ovr; sqt_override ovr[SQT_MAXOVR];   /* instrument parameters by name */
} sqt_player;

typedef struct {
    char title[96], author[64];
    double bpm; int lpb;            /* tempo (quarter notes a minute); lines (rows) per quarter note, 1..48 */
    int key;                        /* the key signature: sharps (1..7) or flats (-1..-7); the "key" command changes it at a row */
    int flats;                      /* in C (no sharps or flats): black keys written as flats (1) or sharps (0) */
    double reverb;                  /* room: wet 0..1 */
    double a4;                      /* concert pitch, Hz (440) */
    double dynk;                    /* loudness a velocity unit adds, dB (0 = the instrument's own law; recorded quartets ~0.2-0.25: see dyn_ex in sqt_compile.c) */
    sqt_player player[SQT_PLAYERS];
    int n_order, restart; unsigned char order[SQT_MAXORDER];
    int n_pat;                      /* patterns in use: 0 .. n_pat-1 */
    sqt_pattern pat[SQT_MAXPAT];
} sqt_song;

void sqt_song_init(sqt_song *s);                      /* an empty quartet: one 64-row pattern */
void sqt_pattern_clear(sqt_pattern *p, int rows);
/* a row's commands: a part's (its cell's own, then the rest) or the ensemble's (who = SQT_ENS); returns how many */
int sqt_row_cmds(const sqt_pattern *P, int row, int who, sqt_xcmd *out, int max);
int sqt_x_count(const sqt_pattern *P, int row, int who);                  /* commands beyond the cell's own (for a part) */
int sqt_x_find(const sqt_pattern *P, int row, int who, int cmd);          /* index in P->x, or -1 */
int sqt_x_add(sqt_pattern *P, int row, int who, int cmd, int param);      /* after who's others at the row; -1 if full */
int sqt_x_set(sqt_pattern *P, int row, int who, int cmd, int param);      /* replaces who's cmd at the row, else adds */
void sqt_x_del(sqt_pattern *P, int i);
int sqt_part_add(sqt_pattern *P, int row, int who, int cmd, int param);   /* a part's command: its cell's slot if free, else after the rest;
                                                                           * an ensemble command goes to the ensemble */
void sqt_part_clear_cmd(sqt_pattern *P, int row, int who);                /* the cell's own command off: its next one moves up */
void sqt_x_shift(sqt_pattern *P, int row, int delta, int who);            /* rows inserted (delta 1) or deleted (-1) at row for who
                                                                           * (a player, SQT_ENS, or -1 for everyone) */
int sqt_meter_at(const sqt_pattern *P, int row, int *den);                /* the time signature in force at a row */
int  sqt_song_save(const sqt_song *s, char *buf, int cap);   /* text; returns the length (or the needed length if > cap) */
int  sqt_song_load(sqt_song *s, const char *text, char *err, int errcap);   /* 0 or -1 (err says where) */
void sqt_note_name(int note, char out[4]);           /* "C#4", "...", "===" */
int  sqt_spell_letter(int note, int spell, int key, int flats); /* the written letter (0..6): its spelling, else as the key writes it
                                                     * (the scale's own letters; other black keys sharp in sharp keys, flat in flat) */
int  sqt_spell_for(int note, int accidental);        /* the spelling (1 + letter) that writes note with accidental -2..2, 0 if none */
void sqt_note_text(int note, int spell, int key, int flats, char out[4]);   /* "C#4", "Db4", "Cx4" (double sharp), "Ed4" (double flat);
                                                                  * the octave is the written letter's (B#3 sounds as C4) */
int  sqt_cell_spell(const sqt_cell *c, int v);        /* column v's spelling nibble */
void sqt_cell_set_spell(sqt_cell *c, int v, int spell);
static inline int sqt_cell_string(const sqt_cell *c, int v) { return c->strs >> (3 * v) & 7; }
static inline void sqt_cell_set_string(sqt_cell *c, int v, int s) { c->strs = (unsigned short)((c->strs & ~(7u << (3 * v))) | (unsigned)(s & 7) << (3 * v)); }
void sqt_demo_song(sqt_song *s);                      /* the built-in example */
static inline int sqt_lpb(const sqt_song *s, const sqt_pattern *p) { return p->lpb ? p->lpb : s->lpb; }   /* a pattern's lines per beat */
int  sqt_key_entering(const sqt_song *s, int ord);     /* the key signature in force as order position ord begins */
/* realistic tuning: every player's strings in pure fifths (fourths on the bass) from their A, then scatter (cents, normal):
 * SQT_TUNE_EQUAL all zero; PURE the fifths only; GOOD a professional quartet just after tuning (A within 1 cent, strings 1.5);
 * TYPICAL a few minutes in (3, 3); LOOSE cold hall or long movement, or a student group (6, 6). seed picks the draw. */
enum { SQT_TUNE_EQUAL, SQT_TUNE_PURE, SQT_TUNE_GOOD, SQT_TUNE_TYPICAL, SQT_TUNE_LOOSE };
void sqt_tuning_preset(sqt_song *s, int kind, unsigned seed);
extern const int SQT_OPEN[SQT_NINST][4];                  /* the open strings, MIDI, string I first */
int  sqt_key_at(const sqt_song *s, int ord, int row);  /* ... at a row (a key command on that row already counts) */
int  sqt_key_parse(const char *text);                  /* "D", "Bb", "f#", "Am", "c minor", "2#", "3b", "-3", "0": the signature, or 99 */
void sqt_key_name(int key, char out[16]);             /* "C", "D 2#", "Eb 3b" (#, b: the font's sharp and flat) */
double sqt_override_get(const sqt_player *p, const char *name, double dflt);
void sqt_override_set(sqt_player *p, const char *name, double value);

#endif
