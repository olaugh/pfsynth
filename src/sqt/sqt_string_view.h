/* Schematic standing-wave geometry; no synthesis state is modified. */
#ifndef SQT_STRING_VIEW_H
#define SQT_STRING_VIEW_H
#include <math.h>
#include "../host/pf_score.h"
typedef struct { double stop, touch; int partial; } sqt_string_shape;
static inline sqt_string_shape sqt_string_geometry(double pitch, double open, int art, double touch)
{
    sqt_string_shape s = {0, 0, 1};
    if (art == PF_ART_HARMONIC) {
        /* The sounding pitch and selected open string determine the mode.
         * Choose the first node when no particular touch point was supplied. */
        s.partial = (int)lrint(pow(2, (pitch - open) / 12));
        if (s.partial < 2) s.partial = 2;
    } else if (art == PF_ART_ART_HARMONIC) {
        if (touch <= 0) touch = 5;
        double x = 1 - pow(2, -touch / 12);
        s.partial = (int)lrint(x <= .5 ? 1 / x : 1 / (1 - x));
        if (s.partial < 2) s.partial = 2;
        pitch -= 12 * log2(s.partial);
    }
    if (art != PF_ART_HARMONIC) {
        s.stop = 1 - pow(2, -(pitch - open) / 12);
        /* Keep the ordinary-note display's existing position exaggeration. */
        if (s.partial == 1) s.stop /= .75;
        if (s.stop < 0) s.stop = 0;
        if (s.stop > .96) s.stop = .96;
    }
    if (s.partial > 1) {
        int node = touch > 0 ? (int)lrint((1 - pow(2, -touch / 12)) * s.partial) : 1;
        if (node < 1) node = 1;
        if (node >= s.partial) node = s.partial - 1;
        s.touch = (double)node / s.partial;
    }
    return s;
}
#endif
