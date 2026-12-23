/* sqt_engine.h - SQTracker's player: four bowed-string instruments (pf_violin's family), each through its body
 * response, panned, in a room. One engine plays live (a block at a time, edits swapped in as it plays); the same
 * engine renders a song offline at high quality (sqt_render_*: a convolution hall instead of the live room, the
 * whole song, normalized). Plain C over malloc; no platform calls (the host does audio, files and locking). */
#ifndef SQT_ENGINE_H
#define SQT_ENGINE_H
#include "sqt_song.h"
#include "sqt_compile.h"

#define SQT_SCOPE 512

typedef struct sqt_engine sqt_engine;

typedef struct {
    int playing, mode, pattern;          /* mode: SQT_PLAY_SONG / SQT_PLAY_PATTERN */
    double t;                            /* seconds into the compiled song */
    int ord, row;                        /* the row playing (-1 before the first) */
    int n_snd[SQT_PLAYERS];
    struct { float pitch, level, touch, pitch_offset; int string, articulation; } snd[SQT_PLAYERS][4];   /* what each player's strings are sounding */
    float peak[SQT_PLAYERS];             /* each player's output peak since the last status (after the body) */
    float scope[SQT_PLAYERS][SQT_SCOPE]; /* the latest output of each player */
    int overflow;                        /* the song did not fit the score arrays */
} sqt_status;

sqt_engine *sqt_engine_new(double sample_rate);
void sqt_engine_free(sqt_engine *e);
/* a body response for an instrument (SQT_I_*): an impulse response at the engine's rate (normalized to unit energy
 * here); n = 0 removes it */
int  sqt_engine_body(sqt_engine *e, int instrument, const float *ir, int n);
void sqt_engine_song(sqt_engine *e, const sqt_song *s);      /* the song changed: recompiled, swapped in while playing */
void sqt_engine_play(sqt_engine *e, const sqt_song *s, int mode, int pattern, int ord, int row);
void sqt_engine_stop(sqt_engine *e);
void sqt_engine_render(sqt_engine *e, float *out, int frames); /* interleaved stereo */
void sqt_engine_status(sqt_engine *e, sqt_status *st);
void sqt_engine_audition(sqt_engine *e, const sqt_song *s, int player, int note, int velocity);   /* a note heard at once (typing) */
void sqt_engine_audition_row(sqt_engine *e, const sqt_song *s, int ord, int row, int player);   /* the player's notes on that row, as
                                                                   * they play there (technique, dynamic, marks, mute), heard at once */
/* the live limiter's record: the loudest frame going in and coming out, its deepest gain, frames it pulled down (by more
 * than 0.01 dB) out of frames seen, non-finite samples it caught (zeroed) */
typedef struct { float peak_in, peak_out, min_gain; long limited, frames, nonfinite; } sqt_limiter_stats;
void sqt_engine_limiter(sqt_engine *e, sqt_limiter_stats *st, int reset);
double sqt_engine_duration(const sqt_engine *e);              /* of the compiled song, with its ring-out */

/* offline: the whole song at high quality. begin, then call step until it returns 1 (done); the result is
 * sqt_render_buffer(): sqt_render_frames() interleaved stereo frames, normalized to -1 dBFS peak. */
typedef struct sqt_render sqt_render;
sqt_render *sqt_render_begin(const sqt_song *s, double sample_rate, sqt_engine *bodies_from);
long  sqt_render_frames(const sqt_render *r);
int   sqt_render_step(sqt_render *r, double *progress);   /* renders another second; 1 when done */
const float *sqt_render_buffer(const sqt_render *r);
float sqt_render_peak_db(const sqt_render *r);                        /* before normalizing */
void  sqt_render_free(sqt_render *r);

#endif
