/* sqt_hostio.h - SQTracker's file chores on a desktop (not the web build): bodies, WAV, text files. */
#ifndef SQT_HOSTIO_H
#define SQT_HOSTIO_H
#include "sqt_engine.h"

char *sqt_read_file(const char *path, long *len);              /* malloc'd, NUL-terminated; NULL on failure */
int   sqt_write_file(const char *path, const char *data, long len);
float *sqt_wav_read_mono(const char *path, int *n, int *sr);   /* PCM 16/24/32-bit or float; the first channel */
int   sqt_wav_write24(const char *path, const float *stereo, long frames, int sr);
/* the fitted body responses (src/sqt/bodies/<name>.wav) for the instruments that have one; returns how
 * many were found. dir NULL: found from the executable's or the working directory. */
int   sqt_load_bodies(sqt_engine *e, const char *dir, char *msg, int msgcap);
extern const char *const SQT_BODY_FILE[SQT_NINST];

#endif
