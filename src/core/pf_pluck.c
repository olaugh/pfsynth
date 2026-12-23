#include "pf_pluck.h"
#include <math.h>
#include <string.h>
static double sq(double x){return x*x;}
#ifndef REAL_N0
#define REAL_N0 1.3
#define REAL_N1 3e-4
#define REAL_N2 1.2e-7
#define REAL_W0 .9
#define REAL_W1 1e-4
#define REAL_W2 1.2e-7
#define REAL_B .5
#endif
static const double opens[6]={64,59,55,50,45,40};
static const double masses[6]={.00042,.00065,.0011,.0022,.0038,.0062};
/* Kodama et al. AST 44 (2023), tables 1/2: NY1 and FC1 trebles.
 * Wound basses use the 2026 Ducceschi et al. geometry for both sets;
 * their effective bending stiffness/loss are designed, not solid-wire EI. */
/* Steel (material 3): an electric set scaled from 10-46 by `gauge` (the high E's diameter
 * over 0.010"). Plain trebles from their diameter (steel, 7850 kg/m^3, 200 GPa); wound
 * basses from the 10-46 set's tensions at pitch on a 648 mm scale (EXL110: 18.4, 19.5,
 * 17.5 lb), stiff only in their hex core (~0.42 of the diameter); the wrap adds loss. */
static void steel_values(int string,double gauge,double *mu,double *EI,double *loss,double *EA)
{
    static const double inch[6]={.010,.013,.017,.026,.036,.046},wound_mu[3]={2.26e-3,4.27e-3,6.82e-3};
    const double pi=3.141592653589793,E=2e11;
    double d=inch[string-1]*.0254*gauge,core=string<=3?d:.42*d;
    *mu=string<=3?7850*pi*d*d/4:wound_mu[string-4]*gauge*gauge;
    *EI=E*pi*pow(core,4)/64;*EA=E*pi*core*core/4;*loss=string<=3?3e-4:2e-3;
}
/* Steel bass (material 4): a roundwound 45-105 set on a 34" (864 mm) scale, G2 D2 A1 E1,
 * from the set's tensions at pitch (EXL170-class: 40, 46, 47, 45 lb), scaled by `gauge`
 * (diameter over the 45-105 set's: mass and tension go as its square). Stiff only in the hex
 * core (~0.36 of the diameter; about B = 5e-4 on the low E); the wraps add loss. */
static const double bass_opens[5]={43,38,33,28,23};
static void bass_values(int string,double gauge,double *mu,double *EI,double *loss,double *EA)
{
    static const double inch[5]={.045,.065,.085,.105,.130},lb[5]={40,46,47,45,35};
    const double pi=3.141592653589793,E=2e11;int b=string<1?0:string>5?4:string-1;
    double d=inch[b]*.0254*gauge,core=.36*d,f=440*pow(2,(bass_opens[b]-69)/12);
    *mu=lb[b]*4.448*gauge*gauge/sq(2*.864*f);*EI=E*pi*pow(core,4)/64;*EA=E*pi*core*core/4;*loss=2e-3;
}
/* The string's open pitch and the scale it is fretted on: a guitar's (648 mm nominal, the
 * modal length's .65 m) or, for the steel bass, 864 mm. */
static double open_of(const pf_pluck *s,int string){return s->material==4?bass_opens[string<1?0:string>5?4:string-1]:opens[string-1];}
static double scale_of(const pf_pluck *s){return s->material==4?.864:.65;}
static void material_values(int material,int string,double *mu,double *EI,double *loss,double *EA)
{
    static const double d[2][3]={{.718,.839,1.038},{.615,.690,.835}};
    static const double mass[2][3]={{.438,.588,.915},{.549,.682,.999}};
    static const double young[2][3]={{3.74,3.13,2.86},{3.08,3.04,3.00}};
    static const double imag[2][3]={{.09,.07,.08},{.09,.09,.08}};
    int a=material==2,b=string-1;
    if(string<=3){double diameter=d[a][b]*.001,E=young[a][b]*1e9;
        *mu=mass[a][b]*.001;*EI=E*3.141592653589793*pow(diameter,4)/64;
        *loss=imag[a][b]/young[a][b];*EA=E*3.141592653589793*diameter*diameter/4;
    }else{static const double bass_mu[3]={.002206,.003843,.006129};
        *mu=bass_mu[string-4];*EI=2e-5;*loss=.006;*EA=1600;}
}
/* A guitar's bridge as the strings see it: the air and top modes near 100 and 200 Hz, then one about every 110 Hz (Q 30),
 * unevenly spaced and driven. *re = resistive part (mean about 1), *im = reactive part, which pulls the partial's pitch. */
static void bridge_load(double hz,double *re,double *im)
{
    double f=103;unsigned r=77;*re=*im=0;
    for(int m=0;m<48;m++){
        double x=30*(hz/f-f/hz),g=(m<3?4.5:2+6*(r>>16&255)/255.)/(1+x*x);
        *re+=g;*im-=g*x;
        r=r*1664525u+1013904223u;f=m==0?196:f+60+100*(r>>24)/255.;
    }
}
/* Modal frequencies, damping and radiation for the string fretted at `midi`, at
 * s->tension times the tension that tunes it there. */
static void modes(pf_pluck *s,double midi,int string,double damping)
{
    double f0=440*pow(2,(midi-69)/12),base=440*pow(2,(open_of(s,string)-69)/12);
    double L=scale_of(s)*base/f0,mu=masses[string-1],T=mu*sq(1.3*base)*s->tension,f=f0*sqrt(s->tension);
    double stiff=string<=3?3e-5:1.2e-5;
    double EI=0,loss=0,EA=0;
    if(s->material==3)steel_values(string,s->gauge,&mu,&EI,&loss,&EA);
    else if(s->material==4)bass_values(string,s->gauge,&mu,&EI,&loss,&EA);
    else if(s->material)material_values(s->material,string,&mu,&EI,&loss,&EA);
    if(s->material)T=(mu*sq(2*L*f0)-EI*sq(3.141592653589793/L))*s->tension;
    for(int j=0;j<s->count;j++){
        double k=(j+1)*3.141592653589793/L,Hz=f*(j+1)*sqrt(1+stiff*sq(.65/L)*sq(j+1));
        if(s->material)Hz=sqrt((T*k*k+EI*pow(k,4))/mu)/(2*3.141592653589793);
        double physical_omega=2*3.141592653589793*Hz,physical=Hz;
        double band=Hz<s->sr*.30?1:Hz<s->sr*.35?(s->sr*.35-Hz)/(s->sr*.05):0;
        if(Hz>s->sr*.35)Hz=s->sr*.35;
        double om=2*s->sr*tan(3.141592653589793*Hz/s->sr);
        s->w2[j]=om*om;s->k2[j]=k*k;
        s->sigma[j]=1.3+.000012*Hz*Hz+damping;
        if(s->material)s->sigma[j]=1.4+loss*EI*pow(k,4)/(2*mu*physical_omega)+damping+s->body_loss[j];
        /* steel on a solid body: no body loss, slow air damping, highs fade in a second or two */
        if(s->material>=3){double air=s->air>0?s->air:1,hf=s->hf>0?s->hf:1;
            s->sigma[j]=.3*air+3e-7*hf*Hz*Hz+hf*loss*EI*pow(k,4)/(2*mu*physical_omega)+damping;}
        /* Optional bass loss fit. Normalized damping is linear in fret
         * per string, fitted to unclipped IDMT Fame finger/pick notes.
         * Blend only intrinsic loss. Never change the hand's damping. */
        if(s->material==4&&s->bass_sustain>0){
            static const double intercept[4]={2.362764,2.091731,3.603501,5.580549};
            static const double slope[4]={1.412320,2.131831,3.106809,2.043736};
            int b=string>4?3:string-1;
            double f=fmax(0,fmin(1,(midi-bass_opens[b])/12));
            double loss_fit=1e-4*(intercept[b]+f*slope[b])*physical_omega;
            s->sigma[j]+=s->bass_sustain*(loss_fit+damping-s->sigma[j]);
        }
        s->rad[j]=T*k*(j%2?1:-1)*exp(-Hz/9000)*band;
        /* magnetic pickup: string velocity at x from the bridge; a humbucker's two coils
         * 2d apart average to cos(k d) */
        if(s->material&&s->material<3&&(s->real_loss>0||s->real_bridge>0||s->real_cross>0)){
            double fit=string<=3?REAL_N0+REAL_N1*physical+REAL_N2*sq(physical):REAL_W0+REAL_W1*physical+REAL_W2*sq(physical),re,im;
            double in=s->sigma[j]-damping+s->real_loss*(fit-(s->sigma[j]-damping));
            bridge_load(physical,&re,&im);
            double y=s->real_bridge*.65/L*REAL_B;
            s->sigma[j]=in+damping+y*re;s->sigma2[j]=in+damping+.12*y*re;
            double dw=(1+y*im/physical_omega),w=s->w2[j];
            s->w2[j]=w*sq(dw);s->w22[j]=w*sq(1+s->real_detune);
        }
        if(s->pickup)s->pick[j]=sin(k*s->pickup_x)*cos(k*s->pickup_d)*band;
    }
}
void pf_pluck_pitch(pf_pluck *s,double midi,int string,double damping)
{
    if(string<1)string=1;if(string>6)string=6;
    /* Static material notes should not re-anchor SAV energy every host block. */
    if(s->material&&s->pitch_ready&&s->last_midi==midi&&s->last_string==string&&s->last_damping==damping)return;
    s->last_midi=midi;s->last_string=string;s->last_damping=damping;s->pitch_ready=1;
    modes(s,midi,string,damping);
    /* Moving boundaries do work; re-anchor the auxiliary potential without
     * clearing displacement or velocity. This is an approximation to contact. */
    double S=0;for(int j=0;j<s->count;j++)S+=s->k2[j]*sq(s->q[j]);
    s->r=sqrt(.25*s->kappa*S*S+s->c0);
}
/* A tension change (tremolo bar, bend) at a fixed fretted length: the mode shapes and
 * wavenumbers stay, so the modal state carries over as is and only the frequencies,
 * losses and bridge force move. The energy changes by the work the bar does
 * (1/2 q' dK q), and the Kirchhoff-Carrier potential depends on EA/L, not on the
 * static tension, so the auxiliary variable is not re-anchored
 * (van Walstijn, Chatziioannou & Bhanuprakash, DAFx-23). */
void pf_pluck_tension(pf_pluck *s,double ratio)
{
    if(!(ratio>0)||ratio==s->tension)return;
    s->tension=ratio;
    if(s->pitch_ready)modes(s,s->last_midi,s->last_string,s->last_damping);
}
void pf_pluck_material(pf_pluck *s,double sr,double midi,double velocity,int string,double position,int material)
{
    pf_pluck_string(s,sr,midi,velocity,string,position);s->material=material==2?2:1;s->pitch_ready=0;
    double mu,EI,loss,EA;material_values(s->material,string,&mu,&EI,&loss,&EA);
    s->kappa=EA/(4*mu);pf_pluck_pitch(s,midi,string,0);
}
void pf_pluck_steel(pf_pluck *s,double sr,double midi,double velocity,int string,double position,double gauge)
{
    pf_pluck_string(s,sr,midi,velocity,string,position);s->material=3;s->gauge=gauge>0?gauge:1;s->pitch_ready=0;
    double mu,EI,loss,EA;steel_values(string<1?1:string>6?6:string,s->gauge,&mu,&EI,&loss,&EA);
    s->kappa=EA/(4*mu);pf_pluck_pitch(s,midi,string,0);
}
void pf_pluck_bass(pf_pluck *s,double sr,double midi,double velocity,int string,double position,double gauge)
{
    if(string<1)string=1;if(string>5)string=5;
    pf_pluck_string(s,sr,midi,velocity,string,position);s->material=4;s->gauge=gauge>0?gauge:1;s->pitch_ready=0;
    double mu,EI,loss,EA;bass_values(string,s->gauge,&mu,&EI,&loss,&EA);
    s->kappa=EA/(4*mu);pf_pluck_pitch(s,midi,string,0);
}
void pf_pluck_steel_loss(pf_pluck *s,double air,double hf)
{
    s->air=air;s->hf=hf;s->pitch_ready=0;pf_pluck_pitch(s,s->last_midi,s->last_string,s->last_damping);
}
/* A real pick or fingertip lets go over a fraction of a millisecond, not instantly: the
 * modes it excites roll off as a Gaussian in frequency (w2 = the mode's angular
 * frequency squared). Re-anchors the tension-modulation energy to the softened shape. */
void pf_pluck_release_time(pf_pluck *s,double t)
{
    if(t<=0)return;
    s->release_s=t;for(int j=0;j<s->count;j++)s->q[j]*=exp(-.5*s->w2[j]*t*t);
    s->pitch_ready=0;pf_pluck_pitch(s,s->last_midi,s->last_string,s->last_damping);
}
/* Recorded electric-guitar notes (direct, un-muted, two guitars and players: research/electric/DISTORTION_2026-11-10.md)
 * carry far less above ~500 Hz than an ideal sharp pluck, from the first milliseconds: the string leaves the pick over a
 * finite time and round a finite radius. Each mode's share of the pluck (and of the pick's flick) is scaled by
 * 1 / (1 + (w / wc)^2): two poles at `hz`, a gentler law than the Gaussian of pf_pluck_release_time. */
void pf_pluck_soft(pf_pluck *s,double hz)
{
    if(hz<=0)return;
    double wc=2*3.141592653589793*hz;s->soft_w2=wc*wc;
    for(int j=0;j<s->count;j++)s->q[j]/=1+s->w2[j]/s->soft_w2;
    s->pitch_ready=0;pf_pluck_pitch(s,s->last_midi,s->last_string,s->last_damping);
}
/* A plectrum also flicks the string as it slips off its edge: a velocity impulse at the
 * pick point, flat across modes (a point impulse), `amount` x the fundamental's peak
 * velocity. It brightens the attack only - the high modes it feeds decay fast. */
void pf_pluck_pick(pf_pluck *s,double velocity,double position,double amount)
{
    if(amount<=0)return;
    if(position<.04)position=.04;if(position>.45)position=.45;
    double a=.0015*pow(velocity,1.25),v0=sqrt(s->w2[0])*a;
    for(int j=0;j<s->count;j++)s->v[j]+=amount*v0*sin((j+1)*3.141592653589793*position)*(s->release_s>0?exp(-.5*s->w2[j]*sq(s->release_s)):1)/(s->soft_w2>0?1+s->w2[j]/s->soft_w2:1);
}
/* Output the string's velocity under a magnetic pickup instead of the bridge force:
 * x = distance from the bridge (m), d = half the coil spacing of a humbucker (0 = single). */
void pf_pluck_pickup(pf_pluck *s,double x,double d)
{
    s->pickup=x>0;s->pickup_x=x;s->pickup_d=d;
    if(s->pitch_ready)modes(s,s->last_midi,s->last_string,s->last_damping);
}
void pf_pluck_string(pf_pluck *s,double sr,double midi,double velocity,int string,double position)
{
    if(string<1)string=1;if(string>6)string=6;
    if(position<.04)position=.04;if(position>.45)position=.45;
    memset(s,0,sizeof *s);s->sr=sr;s->h=1/sr;s->count=PF_PLUCK_MODES;s->tension=1;
    s->kappa=2800/(4*masses[string-1]);s->c0=1e-12;s->release=1;
    double a=.0015*pow(velocity,1.25);
    for(int j=0;j<s->count;j++)s->q[j]=2*a*sin((j+1)*3.141592653589793*position)/(sq(3.141592653589793*(j+1))*position*(1-position));
    pf_pluck_pitch(s,midi,string,0);
}
/* A finger draws the string aside slowly: the bridge already carries the string's sideways pull when it lets go. The model
 * starts at that pull, which the body hears as a step, a click at every pluck. Take the pull off and let it go over
 * `seconds`, too slowly to hear. */
void pf_pluck_preload(pf_pluck *s,double seconds)
{
    s->preload=0;s->preload_decay=exp(-s->h/seconds);
    for(int j=0;j<s->count;j++)s->preload+=s->rad[j]*(s->q[j]+s->real_cross*s->q2[j]);
}
void pf_pluck_real(pf_pluck *s,double loss,double bridge,double cross,double cents)
{
    if(!s->material||s->material>2)return;
    s->real_loss=loss;s->real_bridge=bridge;s->real_cross=cross;s->real_detune=cents*5.7779e-4;
    for(int j=0;j<s->count;j++){s->q2[j]=cross>0?s->q[j]:0;s->v2[j]=0;}
    s->pitch_ready=0;pf_pluck_pitch(s,s->last_midi,s->last_string,s->last_damping);
}
static double slope_energy(const pf_pluck *s){double z=0;for(int j=0;j<s->count;j++)z+=s->k2[j]*sq(s->q[j]);return z;}
double pf_pluck_energy(const pf_pluck *s){double e=0;for(int j=0;j<s->count;j++)e+=.5*(sq(s->v[j])+s->w2[j]*sq(s->q[j]));return e+s->r*s->r-s->c0;}
void pf_pluck_init(pf_pluck *s,double sr,double midi,double velocity,int nonlinear)
{
    memset(s,0,sizeof *s);s->sr=sr;s->h=1/sr;s->tension=1;
    double f=440*pow(2,(midi-69)/12),L=.65,pi=3.141592653589793;
    /* Nylon-like string: fixed length, pitch-dependent tension. A triangular
     * initial displacement at 19% of the length excites measured-form modes. */
    double mu=.0012,EA=2800,T=mu*sq(2*L*f),a=.0032*pow(velocity,1.4),pos=.19;
    s->kappa=nonlinear?EA/(4*mu):0;s->c0=1e-12;s->release=1;
    for(int j=0;j<PF_PLUCK_MODES;j++){
        double n=j+1,k=n*pi/L,Hz=f*n*sqrt(1+2e-5*n*n);
        if(Hz>sr*.35)break;s->count=j+1;s->k2[j]=k*k;
        /* Trapezoidal frequency prewarp prevents audible high-mode flattening. */
        double om=2*sr*tan(pi*Hz/sr);s->w2[j]=om*om;
        s->sigma[j]=1.5+.000015*Hz*Hz;
        s->q[j]=2*a*sin(n*pi*pos)/(pi*pi*n*n*pos*(1-pos));
        s->rad[j]=T*k*(j%2?1:-1)*exp(-Hz/9500);
    }
    double S=slope_energy(s);s->r=sqrt(.25*s->kappa*S*S+s->c0);
}
void pf_pluck_release(pf_pluck *s){s->release=0;}
/* Finger lightly touching the sounding string at `position` (fraction of the speaking
 * length from either end) with normalized damping `rho` = 2R/(mu L) in 1/s, R the
 * finger's mechanical resistance; rho = 0 lifts it. Natural harmonics: modes with a
 * node under the finger ring on, the others are drained within milliseconds. */
void pf_pluck_touch(pf_pluck *s,double position,double rho)
{
    s->catch_progress=1;
    s->touch_rho=rho>0?rho:0;
    for(int j=0;j<PF_PLUCK_MODES;j++){s->touch[j]=sin((j+1)*3.141592653589793*position);s->touch_sigma[j]=0;}
}
/* A real fingertip touches a few millimetres of string, not a point. Its damping is
 * rho times the mode shape squared averaged over the contact; the point dashpot above
 * keeps the part a point would see (and the coupling between low modes), and the rest
 * goes on the diagonal: per mode, rho/2 * [mean over the width of sin^2 - sin^2 at the
 * centre] = rho/4 * cos(2 pi k x0) * (1 - sinc(pi k w)). It grows with k^2 w^2 for
 * modes with a node under the finger, so the harmonic's own upper partials and the
 * pluck's high-frequency transient drain, as on a real string; low partials do not
 * see the width. Exact for modes much longer or much shorter than the finger. */
void pf_pluck_touch_width(pf_pluck *s,double position,double rho,double width)
{
    pf_pluck_touch(s,position,rho);
    for(int j=0;j<PF_PLUCK_MODES&&width>0;j++){
        double x=3.141592653589793*(j+1)*width,d=.25*s->touch_rho*cos(2*3.141592653589793*(j+1)*position)*(1-sin(x)/x);
        s->touch_sigma[j]=d>0?d:0;
    }
}
/* A fingertip or pick catches a moving string before release. Local
 * damping depends on where the string meets the hand. A smaller broadband
 * loss models the rest of the hand settling against the string. The next
 * pf_pluck_bass() removes both constraints. */
void pf_pluck_bass_catch(pf_pluck *s,double position)
{
    if(s->material!=4)return;
    pf_pluck_touch_width(s,fmax(.04,fmin(.45,position)),240,.025);
    s->catch_progress=0;
    for(int j=0;j<s->count;j++)s->touch_sigma[j]+=34;
}

/* The fresh, softened pluck specifies the deflection imposed by the
 * player. Replace just that component of the old shape (projection in
 * the string's elastic energy metric). Keep the remaining displacement
 * and motion, including their phase, in the ONE vibrating string.
 * Soft-limit residual amplitude relative to the incoming strike so a
 * loud note cannot swamp a ghost note or build up on a repeated pulse. */
void pf_pluck_bass_repluck(pf_pluck *s,const pf_pluck *old)
{
    if(s==old||s->material!=4||old->material!=4||s->count!=old->count||
       s->last_string!=old->last_string||s->last_midi!=old->last_midi||s->sr!=old->sr)return;
    double qq=0,cross=0,fresh=0,remaining=0;
    for(int j=0;j<s->count;j++){
        qq+=s->w2[j]*sq(s->q[j]);
        cross+=s->w2[j]*s->q[j]*old->q[j];
        fresh+=sq(s->v[j]);
    }
    if(qq<=0)return;
    fresh+=qq;
    double projection=cross/qq;
    for(int j=0;j<s->count;j++)
        remaining+=s->w2[j]*sq(old->q[j]-projection*s->q[j])+sq(old->v[j]);
    double gain=1/sqrt(1+remaining/(sq(.40)*fresh));
    for(int j=0;j<s->count;j++){
        s->q[j]+=gain*(old->q[j]-projection*s->q[j]);
        s->v[j]+=gain*old->v[j];
    }
    double S=slope_energy(s);
    s->r=sqrt(.25*s->kappa*S*S+s->c0);
}

/* A palm mute: the edge of the hand lies on the string from the saddle over a width w.
 * Flesh that wide is a distributed damper, not a point: mode k loses rho/2 times its
 * shape squared averaged over the contact, rho/4 * (1 - sinc(2 pi k w)) - about
 * rho pi^2 k^2 w^2 / 6 for the low modes (the thump keeps ringing) and rho/4 for every
 * mode shorter than the hand (the pick's click and the upper partials die in
 * milliseconds). A point dashpot of the same strength instead pins the string where it
 * touches and leaves the highs ringing. Diagonal: no coupling between modes. */
void pf_pluck_palm(pf_pluck *s,double rho,double width)
{
    s->catch_progress=1;
    s->touch_rho=rho>0&&width>0?rho:0;
    for(int j=0;j<PF_PLUCK_MODES;j++){
        double x=2*3.141592653589793*(j+1)*width;
        s->touch[j]=0;s->touch_sigma[j]=x>0?.25*s->touch_rho*(1-sin(x)/x):0;
    }
}
/* Approximate the dissipative part of a relaxing contact at each mode.
 * A parallel viscous path remains at high frequency. This only modifies
 * the palm loss, leaving the free string and its stiffness unchanged.
 * Undo the integrator's frequency prewarp before evaluating the loss. */
void pf_pluck_palm_relax(pf_pluck *s,double corner,double residual)
{
    if(!(corner>0)||!(s->touch_rho>0))return;
    residual=fmax(0,fmin(1,residual));
    for(int j=0;j<s->count;j++){
        double hz=s->sr*atan(.5*sqrt(s->w2[j])/s->sr)/3.141592653589793;
        s->touch_sigma[j]*=residual+(1-residual)/(1+sq(hz/corner));
    }
}
/* Left-hand legato on a sounding string: the fretting point moves to `midi` with no
 * right-hand pluck. The bridge end stays put, so the vibration is re-expanded on the
 * new speaking length (x from the bridge; DST on a midpoint grid). Hammer-on (shorter
 * string): the finger drives the string onto the fret, so its end jumps by whatever it
 * held there plus the clearance `amount` (m); `contact` (s) is the fingertip's contact
 * time, which low-passes that jump. Pull-off (longer): the old segment is joined by a
 * still one, and the leaving finger plucks the string sideways by `amount` at its fret.
 * Designed approximation: no fret/finger collision, single polarization. */
void pf_pluck_legato(pf_pluck *s,double midi,int string,double amount,double contact)
{
    enum{N=512};
    const double pi=3.141592653589793;
    double u[N],w[N],q[PF_PLUCK_MODES]={0},v[PF_PLUCK_MODES]={0},slam[PF_PLUCK_MODES]={0},ue=0,ve=0;
    if(string<1)string=1;if(string>6)string=6;
    double base=440*pow(2,(open_of(s,string)-69)/12),f0=440*pow(2,(midi-69)/12);
    double Lo=scale_of(s)*base/(440*pow(2,(s->last_midi-69)/12)),Ln=scale_of(s)*base/f0;
    if(Ln<Lo)for(int j=0;j<s->count;j++){double m=sin((j+1)*pi*Ln/Lo);ue+=s->q[j]*m;ve+=s->v[j]*m;}
    for(int i=0;i<N;i++){
        double x=(i+.5)*Ln/N;u[i]=w[i]=0;
        if(x<Lo)for(int j=0;j<s->count;j++){double m=sin((j+1)*pi*x/Lo);u[i]+=s->q[j]*m;w[i]+=s->v[j]*m;}
        if(Ln>Lo)u[i]+=amount*(x<Lo?x/Lo:(Ln-x)/(Ln-Lo));
        u[i]-=ue*x/Ln;w[i]-=ve*x/Ln;   /* smooth part: zero at the new fret */
    }
    for(int k=0;k<s->count;k++){
        for(int i=0;i<N;i++){double m=sin((k+1)*pi*(i+.5)/N);q[k]+=2*u[i]*m/N;v[k]+=2*w[i]*m/N;}
        if(Ln<Lo){double g=exp(-.5*sq(pi*(k+1)*f0*contact)),r=2*(k&1?-1:1)/((k+1)*pi);
            q[k]+=ue*r*g;v[k]+=ve*r*g;slam[k]=amount*r*g;}
    }
    /* the second polarization follows the first through the finger's contact: same change of shape, mode by mode */
    if(s->real_cross>0)for(int k=0;k<s->count;k++){s->q2[k]=q[k];s->v2[k]=v[k];}
    for(int k=0;k<s->count;k++){s->q[k]=q[k];s->v[k]=v[k];}
    /* The new left-hand boundary invalidates the old fret geometry. */
    s->n_frets=0;s->dead_loss=0;
    s->release=1;s->pitch_ready=0;pf_pluck_pitch(s,midi,string,0);
    if(Ln<Lo){
        /* The slam drives the string toward the fretboard, roughly orthogonal to the
         * carried (plucked) motion. One polarization cannot hold both, and adding them
         * in-plane cancels or doubles by chance (7-13 dB here), so scale the slam so
         * their energies add as two orthogonal polarizations would. */
        double X=0,S=0,c;
        for(int k=0;k<s->count;k++){X+=s->w2[k]*q[k]*slam[k];S+=s->w2[k]*slam[k]*slam[k];}
        c=S>0?(sqrt(X*X+S*S)-X)/S:0;
        for(int k=0;k<s->count;k++)s->q[k]+=c*slam[k];
        s->pitch_ready=0;pf_pluck_pitch(s,midi,string,0);
    }
}
/* An excitation and a constraint are different things. A thumb delivers
 * momentum towards the fingerboard. A pop releases displacement away from
 * it. The string can reach the frets on the return swing in either case.
 * Apply after release/softness filters and before the pickup is installed. */
void pf_pluck_bass_strike(pf_pluck *s,double velocity,double position,int pop,double mm)
{
    if(s->material!=4)return;
    for(int j=0;j<s->count;j++){
        s->q[j]*=pop?-1.65:0;
        s->v[j]=0;
    }
    if(!pop)pf_pluck_pick(s,velocity,position,1.35);
    s->pitch_ready=0;
    pf_pluck_pitch(s,s->last_midi,s->last_string,s->last_damping);
    s->n_frets=s->impacts=0;
    if(!(mm>0))return;
    /* Three representative downstream frets on a 24-fret neck. Linear
     * action plus a small relief term. mm sets the base octave action. */
    static const int step[PF_PLUCK_FRETS]={2,6,12};
    double fret=fmax(0,s->last_midi-open_of(s,s->last_string));
    for(int i=0;i<PF_PLUCK_FRETS&&fret+step[i]<=24.01;i++){
        double x=exp2(-step[i]/12.),norm=0;
        s->gap[i]=.001*mm*(2*(1-x)+.10)*exp2(-fret/12.);
        for(int j=0;j<s->count;j++){
            /* Smooth the footprint to limit projections into the top modes. */
            double g=sin((j+1)*3.141592653589793*x)*exp(-.5*sq((j+1)/30.));
            s->fret_shape[i][j]=g;norm+=g*g;
        }
        s->inv_norm[i]=1/norm;
        s->n_frets++;
    }
}

/* Unilateral inelastic impact after the free step. With equal modal masses,
 * v -= (1+e) g (g.v)/(g.g) removes (1-e^2)(g.v)^2/(2 g.g) of kinetic
 * energy and leaves displacement and SAV potential alone. This resolves
 * velocity at sample boundaries, allowing a small finite penetration. */
static double bass_contacts(pf_pluck *s,double y)
{
    for(int i=0;i<s->n_frets;i++){
        const double *g=s->fret_shape[i];
        double q=0,v=0;
        for(int j=0;j<s->count;j++)q+=g[j]*s->q[j];
        if(q<=s->gap[i])continue;
        for(int j=0;j<s->count;j++)v+=g[j]*s->v[j];
        if(v<=0)continue;
        double impulse=1.25*v*s->inv_norm[i];
        for(int j=0;j<s->count;j++){
            double dv=impulse*g[j];
            s->v[j]-=dv;
            if(s->pickup)y-=3*s->pick[j]*dv;
        }
        s->impacts++;
    }
    return y;
}

void pf_pluck_process(pf_pluck *s,float *out,int frames)
{
    const double h=s->h;
    for(int i=0;i<frames;i++){
        double S=0,qstar[PF_PLUCK_MODES],b[PF_PLUCK_MODES],dinv[PF_PLUCK_MODES],z[PF_PLUCK_MODES];
        for(int j=0;j<s->count;j++){qstar[j]=s->q[j]+.5*h*s->v[j];S+=s->k2[j]*sq(qstar[j]);}
        double rstar=sqrt(.25*s->kappa*S*S+s->c0),bz=0,bb=0;
        /* Ease into the catch over 2 ms to avoid a second sharp attack.
         * Scale the coupled and distributed losses together. */
        double pressure=1;
        if(s->touch_rho>0&&s->catch_progress<1){
            s->catch_progress=fmin(1,s->catch_progress+h/.002);
            double u=s->catch_progress;
            pressure=u*u*(3-2*u);
        }
        for(int j=0;j<s->count;j++){
            b[j]=s->kappa*S*s->k2[j]*qstar[j]/rstar;
            double sigma=s->sigma[j]+(s->release?0:s->damper>0?s->damper:65)+(s->touch_rho>0?pressure*s->touch_sigma[j]:0);
            sigma+=s->dead_loss;
            dinv[j]=1/(2/(h*h)+2*sigma/h+.5*s->w2[j]);
            z[j]=dinv[j]*(2*s->v[j]/h-s->w2[j]*s->q[j]-b[j]*s->r);
            bz+=b[j]*z[j];bb+=b[j]*b[j]*dinv[j];
        }
        double corr,bd=0,y=0,yb[PF_PLUCK_MODES];
        if(s->touch_rho>0){
            /* A finger lightly touching the string (harmonics): a point dashpot at the
             * touch point, coupling every mode through its shape there. Solved
             * implicitly together with the SAV term (Sherman-Morrison, rank one each). */
            const double *g=s->touch;double a=pressure*s->touch_rho/h,gz=0,gy=0,gg=0;
            for(int j=0;j<s->count;j++){gz+=g[j]*z[j];gy+=g[j]*dinv[j]*b[j];gg+=g[j]*g[j]*dinv[j];}
            double k=a/(1+a*gg);bz=bb=0;
            for(int j=0;j<s->count;j++){double dg=dinv[j]*g[j];z[j]-=k*dg*gz;yb[j]=dinv[j]*b[j]-k*dg*gy;bz+=b[j]*z[j];bb+=b[j]*yb[j];}
        }else for(int j=0;j<s->count;j++)yb[j]=dinv[j]*b[j];
        corr=.25*bz/(1+.25*bb);
        for(int j=0;j<s->count;j++){
            double d=z[j]-yb[j]*corr;
            s->q[j]+=d;s->v[j]=2*d/h-s->v[j];bd+=b[j]*d;y+=s->pickup?s->pick[j]*s->v[j]*3:s->rad[j]*s->q[j];
        }
        s->r+=.5*bd;
        if(s->real_cross>0)for(int j=0;j<s->count;j++){      /* linear, uncoupled, trapezoidal like the first */
            double sg=s->sigma2[j]+(s->release?0:s->damper>0?s->damper:65)+(s->touch_rho>0?s->touch_sigma[j]+.5*s->touch_rho*sq(s->touch[j]):0);
            double d=(2*s->v2[j]/h-s->w22[j]*s->q2[j])/(2/(h*h)+2*sg/h+.5*s->w22[j]);
            s->q2[j]+=d;s->v2[j]=2*d/h-s->v2[j];y+=s->real_cross*s->rad[j]*s->q2[j];
        }
        if(s->preload!=0){y-=s->preload;s->preload*=s->preload_decay;if(fabs(s->preload)<1e-9)s->preload=0;}
        if(s->dead_loss>0)s->dead_loss=s->dead_loss<1e-8?0:s->dead_loss*s->dead_decay;
        if(s->n_frets)y=bass_contacts(s,y);
        out[i]+=(float)(y*.045);
    }
}
