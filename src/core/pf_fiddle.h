/* pf_fiddle.h - a bowed violin: four strings, each a travelling-wave string with the bow as a
 * friction contact (McIntyre, Schumacher & Woodhouse 1983), stopped by a finger. The bow grips
 * the string's surface, so it twists it too: torsional waves, faster and lossier than the
 * transverse ones, share the bow's force, and the bow sticks to the surface's combined speed
 * (Woodhouse & Galluzzo 2004: torsion damps stray slips and widens the range of clean attacks).
 *
 * Each string is two round-trip delay lines meeting at the bow (bow -> nut -> bow, bow ->
 * bridge -> bow) of velocity waves, with a lossy, low-passing reflection at each end. At the
 * bow the string either sticks to the hair (moves at the bow's speed) or slips against it,
 * the friction following the hyperbolic curve mu(dv) = mu_d + (mu_s - mu_d) v0 / (v0 + |dv|);
 * the force each sample is the intersection of that curve with the string's own response
 * (2 Z (v - v_h)), with hysteresis: a slipping string stays on the slip branch until it can
 * no longer, a sticking one until the force needed exceeds mu_s F. That alternation, once per
 * period, is Helmholtz motion - the violin's sawtooth.
 *
 * Controls per string: the finger (the stopped pitch, fractional: vibrato and slides), the bow
 * (speed m/s, signed: up / down; force N; contact point as a fraction of the stopped length
 * from the bridge). Controls are smoothed per sample. Output: the force on the bridge; the body
 * (a measured or fitted response) is the host's. No allocation. */
#ifndef PF_FIDDLE_H
#define PF_FIDDLE_H
#define PF_FIDDLE_DELAY 8192          /* a power of two: E1 (41 Hz) at 4x 44.1 kHz needs ~4300 samples on its long side */
typedef struct {
    float nut[PF_FIDDLE_DELAY], bridge[PF_FIDDLE_DELAY];   /* velocity waves, written after their end's reflection */
    float tnut[PF_FIDDLE_DELAY], tbridge[PF_FIDDLE_DELAY]; /* torsional waves (as the string surface's velocity), likewise */
    double tzn, tzb;                         /* their reflection filter states */
    double Z;                                /* wave impedance, kg/s */
    double hz, thz;                          /* stopped pitch: current, target */
    double v, F, beta, tv, tF, tbeta;        /* bow speed, force, contact: current, target */
    double zn, zb;                           /* reflection filter states */
    double dv; int stick;                    /* friction state: slip speed (bow - string), sticking */
    double seed, seed_phase;                 /* a clean start: samples left of driving ideal Helmholtz motion, its phase (periods) */
    double pF, tpF, pk;                      /* a finger (or the bow's stick) pushing the string at the contact: force now, target, smoothing per sample */
    double gno, ano, mu_k;                   /* the stopped end's reflection gain and low-pass (0, -1 = the instrument's), friction x (0 = 1) */
    double ra, vfn, vfb;                     /* the bow's width: the string's speed averaged under the hair (one-pole, 0 = a point contact) */
    double abo;                              /* the bridge end's low-pass for this string (-1 = the instrument's): its own material's damping */
    double Tp, Tb; int hold;                 /* thermal friction: the rosin's temperature above ambient (K), the contact patch's and the warmed
                                              * surroundings', and whether it is held at the crossing temperature (a stroke not yet slipped) */
    float m12[64], m21[64], tm12[64], tm21[64];   /* a wide bow: the string between its two edges, both ways (transverse, torsional) */
    double dv2, Tp2, Tb2; int stick2;        /* ... and the far edge's friction state */
    double disp_a, disp_d, ap[4]; int disp_m;  /* stiffness: a chain of first-order allpasses at the nut, their delay at the fundamental
                                              * (taken off the loop) (0 stages = a flexible string) */
#ifdef PF_FAST
    int idle;                                /* samples since the bow left this string */
#endif
    double tilt, ttilt;                      /* a wide bow tilted onto its fingerboard-side edge: the share of the bridge-side edge's force moved
                                              * to the other (0 = flat hair, both edges alike; 1 = one edge only), now and wanted */
} pf_fiddle_string;
typedef struct {
    double sr, mu_s, mu_d, v0;               /* friction curve */
    double an, ab, gn, gb;                   /* reflections: low-pass coefficient and gain, nut (finger) and bridge ends */
    double bridge_loss;                      /* energy into the body per bridge reflection, per unit of string impedance (a heavier string loses more) */
    double torsion, tspeed, tgain, ta;       /* torsional impedance at the surface (x the transverse; 0 = no torsion), wave speed (x the transverse),
                                              * reflection gain and low-pass: the twist the bow puts in the string, fast and lossy */
    double noise;                            /* rosin: the friction's sample-to-sample scatter, fraction */
    double couple;                           /* the bridge as one junction for all four strings: x its physical cross-coupling (0 = independent strings) */
    int nmodes; double y0;                   /* a resonant bridge (0 modes = off): its admittance, a resistance (y0, s/kg) plus body modes, */
    double mb0[12], mb2[12], ma1[12], ma2[12], ms1[12], ms2[12];   /* each a mass-spring-damper by the bilinear transform (passive) */
    double thermal;                          /* the friction law: 0 = the hyperbolic curve, 1 = rosin's temperature (Woodhouse 2025), between = a blend */
    double width;                            /* the bow's hair as two contacts this far apart, m (0 = a point) */
    int rock; double wm[12][4], wlo[4], whi[4], yl[4];   /* a rocking bridge: each body mode's drive at each string (lever arms),
                                              * and each string's radiation below / above ~1.5 kHz (with its crossover state) */
    unsigned rng; int cursor;
    double dc_x, dc_y;                       /* the output's DC blocker: a body radiates no steady force */
    double z0[4];                            /* the strings' own wave impedances (kg/s) before the impedance scale */
    pf_fiddle_string s[4];                   /* string 0 = E5 ... 3 = G3 */
} pf_fiddle;

void pf_fiddle_init(pf_fiddle *f, double sr);
void pf_fiddle_friction(pf_fiddle *f, double mu_s, double mu_d, double v0, double noise);
void pf_fiddle_brightness(pf_fiddle *f, double b);            /* 0 dark .. 1 bright: the reflections' low-pass */
void pf_fiddle_impedance(pf_fiddle *f, double scale);         /* x the strings' measured impedances */
void pf_fiddle_stiffness(pf_fiddle *f, int string, double a, int stages, double delay);   /* a stiff string: its upper partials
                                                                 * stretched sharp by `stages` (0-4) first-order allpasses of coefficient a
                                                                 * (-1 < a < 0) in the loop; `delay` (samples: their phase delay at the
                                                                 * fundamental; <= 0: at DC) taken off its length, so the pitch stays; 0 stages = off */
void pf_fiddle_strings(pf_fiddle *f, const double *z);       /* another instrument's strings: their wave impedances, kg/s, highest first
                                                                 * (init: a violin's); the impedance scale applies on top */
void pf_fiddle_bridge_loss(pf_fiddle *f, double per_impedance); /* the bridge reflection's gain is 1 - this x Z (default .04: A .993, G .986) */
void pf_fiddle_finger(pf_fiddle *f, int string, double midi);  /* stop the string at this pitch (open: its own) */
void pf_fiddle_bow(pf_fiddle *f, int string, double speed, double force, double contact);
void pf_fiddle_torsion(pf_fiddle *f, double impedance_ratio, double speed_ratio, double loss);   /* 0 = none */
void pf_fiddle_seed(pf_fiddle *f, int string, double periods);  /* a skilled start: for `periods` the bow drives the string
                                                                 * in ideal Helmholtz motion (stick 1-beta of a period, slip beta), then friction takes over */
void pf_fiddle_push(pf_fiddle *f, int string, double force, double tau); /* a finger's (or the stick's) force on the string at the contact
                                                                 * point, N, reached with time constant tau (s). Pizzicato: push slowly
                                                                 * (the string settles into its plucked shape), then let go fast */
void pf_fiddle_end(pf_fiddle *f, int string, double gain, double lowpass); /* the stopped end's reflection: gain (0 = the instrument's) and
                                                                 * low-pass (-1 = the instrument's): a hard nut, a fleshy finger, a light touch */
void pf_fiddle_grip(pf_fiddle *f, int string, double scale);   /* the friction x scale (0 or 1 = normal): the stick's wood grips less than rosined hair */
void pf_fiddle_width(pf_fiddle *f, int string, double a);      /* the hair's width, as a one-pole average of the string's speed under it (0 = a point,
                                                                 * .3-.6 = a flat, light bow over the fingerboard: the corner rounds, the tone darkens) */
void pf_fiddle_coupling(pf_fiddle *f, double amount);         /* the strings meet at one bridge: what one string loses into it moves it, and
                                                                 * its motion drives the others (sympathetic ringing). 1 = the coupling a
                                                                 * resistive bridge with this bridge_loss implies, 0 = none */
void pf_fiddle_bridge(pf_fiddle *f, int n, const double *hz, const double *q, const double *mass);
                                                                /* a resonant bridge shared by the strings: its admittance is the instrument's
                                                                 * resistance (bridge_loss) plus n body modes (Hz, Q, effective mass at the
                                                                 * bridge, kg). Each string's loss into it, and what reaches the others, then
                                                                 * peaks at the body's resonances (sympathetic ringing, wolf tendencies). n = 0: off */
void pf_fiddle_damping(pf_fiddle *f, int string, double lowpass); /* this string's own loss of highs at the bridge end (one-pole coefficient;
                                                                 * -1 = the instrument's): wound strings lose their upper partials faster */
void pf_fiddle_thermal(pf_fiddle *f, double amount);          /* the friction from the rosin's temperature (Smith & Woodhouse 2000, the enhanced
                                                                 * law of Woodhouse & Galluzzo 2025): sliding heats the contact, which softens
                                                                 * the rosin, so friction falls while the string slips and recovers as it
                                                                 * sticks. 0 = the friction curve, 1 = thermal */
void pf_fiddle_bow_width(pf_fiddle *f, double meters);         /* the bow's hair as two contacts, its edges, `meters` apart (each with half the
                                                                 * force and its own friction): waves cross between them, so the corner of the
                                                                 * Helmholtz motion forms over the width (Pitteroff; Woodhouse). 0 = a point */
void pf_fiddle_tilt(pf_fiddle *f, int string, double amount);  /* the wide bow tilted (the stick leaning to the fingerboard): the hair's bridge-side edge
                                                                 * presses with (1 - amount) / 2 of the force, the fingerboard-side edge with (1 + amount) / 2
                                                                 * (Schoonderwaldt, Guettler & Askenfelt 2003: tilted hair starts more freely than flat hair).
                                                                 * Needs a bow width; smoothed like the other controls. 0 = flat (the default) */
void pf_fiddle_rocking(pf_fiddle *f, int on, const double *low, const double *hill, const double *rad_low, const double *rad_high);
                                                                /* the resonant bridge rocks: the body modes are driven through each string's
                                                                 * lever arm (low[4], the bridge-hill mode hill[4], E A D G; 1 = alike), and each
                                                                 * string radiates by rad_low / rad_high below / above ~1.5 kHz. on = 0: off */
void pf_fiddle_process(pf_fiddle *f, float *out, int frames);  /* ADDITIVE: the bridge force */
extern const double PF_FIDDLE_OPEN[4];                        /* E5 A4 D4 G3 (MIDI) */
#endif
