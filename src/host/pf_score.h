/* pf_score.h - one performance format for every pfsynth instrument (see API.md).
 *
 * Portable C, no allocation: the arrays belong to the host and must stay valid while an
 * instrument uses them. A performance is notes (start + end, so techniques and ringing
 * can see both ends of a note), controls (pedals) and optional pitch curves. An
 * instrument reads what it understands and ignores the rest. */
#ifndef PF_SCORE_H
#define PF_SCORE_H

enum {                    /* pf_note.articulation */
    PF_ART_NORMAL=0,      /* struck / plucked */
    PF_ART_HAMMER_ON=1,   /* left-hand slur up: no pluck; art_param = finger clearance (m), 0 = default */
    PF_ART_PULL_OFF=2,    /* left-hand slur down: no pluck; art_param = pull distance (m), 0 = default */
    PF_ART_SLIDE=3,       /* arrived by sliding from the previous note on the string: no pluck */
    PF_ART_HARMONIC=4,    /* natural harmonic; art_param = touched fret (fractional with guitar's opt-in Fractional harmonic touch); pitch = sounding pitch */
    PF_ART_MUTED=5,       /* palm-muted */
    PF_ART_TIE=6,         /* continues the previous note on the string: no new attack */
    PF_ART_DEAD=7,        /* dead strike (tab "x"): the fretting hand mutes the string, the pick only clicks */
    /* bowed strings (the violin); a note under the same bow as the previous one carries PF_FLAG_SAME_BOW */
    PF_ART_PIZZ=8,        /* pizzicato, plucked by the right hand; art_param = pluck point, fraction of the stopped length from the bridge (0 = over the fingerboard's end) */
    PF_ART_SNAP_PIZZ=9,   /* Bartok pizzicato: pulled up and let snap against the fingerboard */
    PF_ART_LH_PIZZ=10,    /* left-hand pizzicato: plucked by a finger of the stopping hand */
    PF_ART_MARTELE=11,    /* martele: the bow bites, travels fast, stops on the string */
    PF_ART_STACCATO=12,   /* staccato: short, stopped on the string (in one bow with PF_FLAG_SAME_BOW) */
    PF_ART_SPICCATO=13,   /* spiccato / sautille: the bow drops onto the string and bounces off */
    PF_ART_RICOCHET=14,   /* ricochet (jete): one thrown bounce per note; the following notes in the bow carry PF_FLAG_SAME_BOW */
    PF_ART_PORTATO=15,    /* portato (loure): each note pressed out in the same bow */
    PF_ART_TREMOLO=16,    /* bowed tremolo; art_param = strokes per second (0 = unmeasured, as fast as the hand goes) */
    PF_ART_COL_LEGNO=17,  /* col legno battuto: the string struck with the bow's stick */
    PF_ART_COL_LEGNO_TRATTO=18, /* col legno tratto: drawn with the stick */
    PF_ART_CHOP=19,       /* the fiddler's chop: the frog dropped hard on the string, a percussive scrape */
    PF_ART_TRILL=20,      /* trill with the note above; art_param = its interval in semitones (0 = a whole tone) */
    PF_ART_ART_HARMONIC=21, /* artificial harmonic; pitch = sounding pitch; art_param = the touched interval above the stopped note (4, 5, 7, 12) */
    PF_ART_BASS_SLAP=22,  /* thumb strike towards frets */
    PF_ART_BASS_POP=23    /* pulled-string release away from frets */
};
enum {                    /* pf_note.flags, any combination */
    PF_FLAG_ACCENT=1,     /* accented (sforzando): the stroke bites harder */
    PF_FLAG_SUL_PONT=2,   /* sul ponticello: bowed at the bridge (glassy) */
    PF_FLAG_SUL_TASTO=4,  /* sul tasto / flautando: bowed over the fingerboard, light and fast (airy) */
    PF_FLAG_SENZA_VIB=8,  /* no vibrato */
    PF_FLAG_DOWN_BOW=16,  /* down-bow (a down-bow after a down-bow is a retake: the bow lifts and returns) */
    PF_FLAG_UP_BOW=32,    /* up-bow */
    PF_FLAG_SAME_BOW=64,  /* continues the previous note's bow stroke (a slur) with this note's own articulation */
    PF_FLAG_MOLTO_VIB=128, /* wide, intense vibrato */
    PF_FLAG_BASS_DEAD=256 /* fretting hand mutes a slap or pop */
};

/* 48 bytes, laid out for writing from JavaScript (offsets in API.md). */
typedef struct {
    double start, end;       /* seconds. `end` = when the player stops the sound (key up, string
                                damped); an instrument may ring past it only through its own
                                physics (pedals) or an explicit option (guitar "let ring") */
    float  pitch;            /* MIDI note number; fractions are cents (60.5 = C4 + 50 cents) */
    float  velocity;         /* MIDI scale, 1..127 nominal; > 127 where the model has headroom */
    float  art_param;        /* see PF_ART_* */
    float  slide_to;         /* > 0: the note slides fret by fret to this pitch over its last 28% */
    int    bend_first, bend_count;   /* this note's points in pf_score.bends */
    signed char string, fret, finger;/* -1 = not given (the instrument chooses) */
    unsigned char articulation;      /* PF_ART_* */
    int    flags;                    /* PF_FLAG_* (0 = none) */
} pf_note;

enum { PF_CTL_SUSTAIN=0, PF_CTL_SOSTENUTO=1, PF_CTL_SOFT=2,       /* pedals: value 0..1 */
       PF_CTL_BAR=3,          /* tremolo bar, hand on it: value = the 1st string's pitch change in
                                 semitones (negative = dive); consecutive points are joined linearly */
       PF_CTL_BAR_RELEASE=4,  /* the hand lets go of the bar (the bridge springs back; value unused) */
       PF_CTL_EXPRESSION=5,   /* dynamics inside notes (bowed): x the written intensity, 1 = as written; points joined linearly (swells, hairpins) */
       PF_CTL_MUTE=6,         /* con sordino: the mute on the bridge, 0..1 */
       PF_CTL_VIBRATO=7,      /* vibrato depth x, 1 = the instrument's; points joined linearly */
       PF_CTL_WAH=8,          /* guitar: the wah pedal's position, 0 heel .. 1 toe; points joined linearly (needs the guitar's Wah = 1) */
       PF_CTL_KILL=9          /* guitar: the kill switch, value >= .5 pressed (signal cut) from this point until the next one; steps, not joined (needs the guitar's Kill switch = 1) */
};                                                                  /* pf_control.kind */
typedef struct { double t; float value; int kind; } pf_control;

typedef struct { double t; float semitones; int reserved; } pf_bend_point; /* t: seconds after the note's start */

typedef struct {
    const pf_note *notes; int n_notes;            /* sorted by start */
    const pf_control *controls; int n_controls;   /* sorted by t */
    const pf_bend_point *bends; int n_bends;
    const signed char *tuning; int n_strings;     /* open strings as MIDI notes, string 1 first; NULL = instrument default */
    double duration;                              /* seconds, including any ring-out */
} pf_score;

#endif
