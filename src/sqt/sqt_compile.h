/* sqt_compile.h - an SQTracker song as four pf_scores (one per player) and the time of every row played. */
#ifndef SQT_COMPILE_H
#define SQT_COMPILE_H
#include "sqt_song.h"
#include "../host/pf_score.h"

typedef struct {
    pf_note *notes; int max_notes, n_notes;
    pf_control *ctl; int max_ctl, n_ctl;
    pf_bend_point *bends; int max_bends, n_bends;
    pf_score score;                 /* filled by sqt_compile: points at the arrays above */
} sqt_part;

typedef struct {                    /* the rows in the order played */
    int n, max;
    double *t;                      /* each row's start, seconds */
    unsigned char *ord, *row;       /* its order-list position and its row in that pattern */
    double end, duration;           /* the last row's end; + the ring-out */
} sqt_timeline;

enum { SQT_PLAY_SONG, SQT_PLAY_PATTERN };
/* mode SQT_PLAY_PATTERN plays `pattern` over and over (ord = 0 throughout). Returns 0, or 1 if something
 * did not fit (the arrays' max_*): what fitted is still playable. */
int sqt_compile(const sqt_song *s, int mode, int pattern, sqt_part part[SQT_PLAYERS], sqt_timeline *tl);
int sqt_timeline_find(const sqt_timeline *tl, double t);   /* the row playing at t (-1 before the first) */
double sqt_timeline_time(const sqt_timeline *tl, int ord, int row);   /* when (ord, row) first plays; -1 if never */

#endif
