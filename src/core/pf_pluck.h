/* Sample-free modal plucked string with Kirchhoff-Carrier tension modulation.
 * SAV/trapezoidal update, one rank-one inverse; portable C, no allocation.
 * Related to Ducceschi/Russo/Webb DAFx26; simpler than their geometric model. */
#ifndef PF_PLUCK_H
#define PF_PLUCK_H
#define PF_PLUCK_MODES 80
#define PF_PLUCK_FRETS 3
typedef struct {
    int count;
    double sr,h,kappa,r,c0,release;
    double q[PF_PLUCK_MODES],v[PF_PLUCK_MODES],k2[PF_PLUCK_MODES];
    double w2[PF_PLUCK_MODES],sigma[PF_PLUCK_MODES],rad[PF_PLUCK_MODES];
    int material;
    double body_loss[PF_PLUCK_MODES];
    double last_midi,last_damping;
    int last_string,pitch_ready;
    double touch[PF_PLUCK_MODES],touch_rho;   /* finger touch (harmonics); 0 = none */
    double touch_sigma[PF_PLUCK_MODES];       /* extra per-mode damping of a wide finger */
    double catch_progress;                    /* 0..1 contact ramp on bass repeats, 1 = fully engaged */
    double tension;                           /* x the tension that tunes the fretted note (bar, bends) */
    double gauge;                             /* steel: string diameter over the 10-46 (bass: 45-105) set's */
    int pickup; double pickup_x,pickup_d,pick[PF_PLUCK_MODES];   /* magnetic pickup output */
    double air,hf,release_s;                  /* steel losses x (0 = 1) and pluck release time, s */
    double soft_w2;                           /* soft pluck: the corner's angular frequency squared (0 = off) */
    double damper;                            /* damping once released (a hand stops the string), 1/s; 0 = 65 */
    double bass_sustain;                       /* 0 = steel loss, 1 = normalized bass fit */
    double dead_loss,dead_decay;              /* transient contact loss and decay per sample */
    int n_frets,impacts;
    double gap[PF_PLUCK_FRETS],inv_norm[PF_PLUCK_FRETS];
    double fret_shape[PF_PLUCK_FRETS][PF_PLUCK_MODES];
    /* classical strings on a real bridge (pf_pluck_real; all 0 = off): share of the fitted loss law, bridge
     * loading, and the second polarization: its radiated share, detune (ratio - 1) and state */
    double real_loss,real_bridge,real_cross,real_detune,preload,preload_decay;
    double q2[PF_PLUCK_MODES],v2[PF_PLUCK_MODES],w22[PF_PLUCK_MODES],sigma2[PF_PLUCK_MODES];
} pf_pluck;
/* Opt-in, nylon and wound classical strings (materials 1 and 2), right after the pluck (and pf_pluck_soft). loss blends in
 * a loss law fitted to recorded guitars; bridge x a modal bridge admittance: each partial loses energy, and is pulled in
 * pitch, by where it falls among the body's resonances. cross = radiated share of the vibration parallel to the top, which
 * the bridge hardly loads: the two beat, and the note decays in two stages; cents = its detuning. */
void pf_pluck_preload(pf_pluck *s,double seconds);   /* opt-in, last before the note sounds; see pf_pluck.c */
void pf_pluck_real(pf_pluck *s,double loss,double bridge,double cross,double cents);
/* Same-string, same-pitch bass repeats. Catch the outgoing ordinary note,
 * process through the contact interval, then pass that state as old after
 * preparing the next pluck (including softness and pick) in a separate s. */
void pf_pluck_bass_catch(pf_pluck *s,double position);
void pf_pluck_bass_repluck(pf_pluck *s,const pf_pluck *old);
/* For a freshly prepared bass note, after softness. mm = 0 disables contact. */
void pf_pluck_bass_strike(pf_pluck *s,double velocity,double position,int pop,double mm);
/* Opt-in experimental fret/string path; existing init stays unchanged. */
void pf_pluck_string(pf_pluck *s,double sr,double midi,double velocity,int string,double position);
void pf_pluck_material(pf_pluck *s,double sr,double midi,double velocity,int string,double position,int material);
/* Opt-in electric steel string (material 3); gauge = high-E diameter / 0.010". */
void pf_pluck_steel(pf_pluck *s,double sr,double midi,double velocity,int string,double position,double gauge);
/* Opt-in electric bass string (material 4): a roundwound 45-105 set on a 34" scale, strings
 * 1-4 = G2 D2 A1 E1; gauge = diameter / the 45-105 set's. Pickup, losses, release and pick
 * as for steel. */
void pf_pluck_bass(pf_pluck *s,double sr,double midi,double velocity,int string,double position,double gauge);
/* Opt-in magnetic pickup output (x m from the bridge, humbucker half-spacing d m; x = 0 off). */
void pf_pluck_pickup(pf_pluck *s,double x,double d);
/* Opt-in steel-string losses: air (frequency-independent) and high-frequency loss, x the
 * defaults. Call after pf_pluck_steel. */
void pf_pluck_steel_loss(pf_pluck *s,double air,double hf);
/* Opt-in pluck release time (s): the string slips off over ~t, so mode w is excited by
 * exp(-(w t)^2/2) of the instant pluck's amount (also the pick flick that follows). */
void pf_pluck_release_time(pf_pluck *s,double t);
/* Opt-in soft pluck: the excitation rolled off 12 dB / octave above `hz`; see pf_pluck.c. */
void pf_pluck_soft(pf_pluck *s,double hz);
/* Opt-in plectrum flick: a velocity impulse at the pick point (amount 0..1). */
void pf_pluck_pick(pf_pluck *s,double velocity,double position,double amount);
void pf_pluck_pitch(pf_pluck *s,double midi,int string,double damping);
/* Opt-in tension change at a fixed fretted length (tremolo bar); 1 = tuned. */
void pf_pluck_tension(pf_pluck *s,double ratio);
void pf_pluck_init(pf_pluck *s,double sr,double midi,double velocity,int nonlinear);
void pf_pluck_release(pf_pluck *s);
/* Opt-in hammer-on / pull-off to `midi` on a sounding string; see pf_pluck.c. */
void pf_pluck_legato(pf_pluck *s,double midi,int string,double amount,double contact);
/* Opt-in finger touch for harmonics (rho = 0 lifts); see pf_pluck.c. */
void pf_pluck_touch(pf_pluck *s,double position,double rho);
/* Opt-in finger of finite width (fraction of the speaking length); see pf_pluck.c. */
void pf_pluck_touch_width(pf_pluck *s,double position,double rho,double width);
/* Opt-in palm mute: the hand's edge lying on the string from the saddle over `width`
 * (fraction of the speaking length); see pf_pluck.c. */
void pf_pluck_palm(pf_pluck *s,double rho,double width);
/* Apply immediately after pf_pluck_palm. Corner in Hz; residual is the
 * high-frequency fraction of the distributed contact loss. */
void pf_pluck_palm_relax(pf_pluck *s,double corner,double residual);
void pf_pluck_process(pf_pluck *s,float *out,int frames);
double pf_pluck_energy(const pf_pluck *s);
#endif
