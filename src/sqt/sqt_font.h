/* sqt_font.h - SQTracker's 6x12 bitmap font: ASCII from Spleen, codes 0x80.. are music symbols. */
#ifndef SQT_FONT_H
#define SQT_FONT_H
#include <stdint.h>

#define SQT_FW 6
#define SQT_FH 12
enum {
    G_DOWNBOW = 0x80, G_UPBOW, G_SLUR, G_STAC, G_WEDGE, G_TENUTO, G_ACCENT, G_MARCATO, G_SHARP, G_FLAT, G_OFF, G_EMPTY,
    G_DP, G_DM, G_DF, G_DS, G_DZ, G_DR,                          /* bold italic dynamic letters */
    G_CRESC0, G_CRESC1, G_CRESC2, G_DIM0, G_DIM1, G_DIM2,        /* hairpins over three cells */
    G_FERMATA, G_TREM, G_HARM, G_SNAP, G_LHPIZZ, G_PLAY, G_STOP, G_REC, G_LOOP, G_UP, G_DOWN, G_LEFT, G_RIGHT,
    G_CHECK, G_DOT3, G_NOTE, G_BAR, G_SPEAKER, G_DSHARP, G_DFLAT, G_END
};
extern unsigned char SQT_GLYPH[256][SQT_FH];     /* bit 5 = the leftmost pixel */
void sqt_font_init(void);

/* the pattern editor's face: Scientifica 11 (5 x 11; italic 6 x 11 for dynamics), with the music symbols drawn at that size. Its notes
 * are a hand-drawn wide letter (8 x 7 capitals in a 10-pixel cell), a wide accidental (10 x 11) and the octave: "Ｅ♭♭4" */
#define SQT_SW 5
#define SQT_SH 11
extern unsigned char SQT_SMALL[256][SQT_SH];     /* bit 4 = the leftmost pixel */
extern unsigned char SQT_ITALIC[256][SQT_SH];    /* bit 5 = the leftmost pixel (6 wide) */
enum { W_SHARP, W_FLAT, W_DSHARP, W_DFLAT, W_N };
extern unsigned short SQT_WIDE[W_N][SQT_SH];     /* bit 9 = the leftmost pixel */
extern unsigned short SQT_WLETTER[7][SQT_SH];    /* A..G, bit 9 = the leftmost pixel */

/* the clefs, 12 x 24 */
extern const char *const SQT_CLEF_TREBLE[24], *const SQT_CLEF_ALTO[24], *const SQT_CLEF_BASS[24];

#endif
