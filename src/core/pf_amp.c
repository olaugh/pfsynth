/* pf_amp.c - a basic guitar rig (see pf_amp.h). */
#include "pf_amp.h"
#include <math.h>
#include <string.h>

static const double PI=3.141592653589793;

/* ---------- filters (transposed direct form II) ---------- */
static double bq(pf_amp_biquad *f,double x)
{
    double y=f->b0*x+f->z1;f->z1=f->b1*x-f->a1*y+f->z2;f->z2=f->b2*x-f->a2*y;return y;
}
static void set(pf_amp_biquad *f,double b0,double b1,double b2,double a0,double a1,double a2)
{
    f->b0=b0/a0;f->b1=b1/a0;f->b2=b2/a0;f->a1=a1/a0;f->a2=a2/a0;
}
static void lp1(pf_amp_biquad *f,double fc,double fs){double K=tan(PI*fc/fs);set(f,K,K,0,K+1,K-1,0);}
static void hp1(pf_amp_biquad *f,double fc,double fs){double K=tan(PI*fc/fs);set(f,1,-1,0,K+1,K-1,0);}
/* RBJ cookbook biquads */
static void lp2(pf_amp_biquad *f,double fc,double q,double fs)
{double w=2*PI*fc/fs,c=cos(w),al=sin(w)/(2*q);set(f,(1-c)/2,1-c,(1-c)/2,1+al,-2*c,1-al);}
static void hp2(pf_amp_biquad *f,double fc,double q,double fs)
{double w=2*PI*fc/fs,c=cos(w),al=sin(w)/(2*q);set(f,(1+c)/2,-(1+c),(1+c)/2,1+al,-2*c,1-al);}
static void peak(pf_amp_biquad *f,double fc,double q,double db,double fs)
{double A=pow(10,db/40),w=2*PI*fc/fs,c=cos(w),al=sin(w)/(2*q);set(f,1+al*A,-2*c,1-al*A,1+al/A,-2*c,1-al/A);}
static void shelf(pf_amp_biquad *f,double fc,double db,double fs)   /* high shelf, slope 1 */
{
    double A=pow(10,db/40),w=2*PI*fc/fs,c=cos(w),al=sin(w)/2*sqrt(2),s=2*sqrt(A)*al;
    set(f,A*((A+1)+(A-1)*c+s),-2*A*((A-1)+(A+1)*c),A*((A+1)+(A-1)*c-s),(A+1)-(A-1)*c+s,2*((A-1)-(A+1)*c),(A+1)-(A-1)*c-s);
}
static double cubic(pf_amp_cubic *f,double x)
{
    double y=f->b[0]*x+f->z[0];
    f->z[0]=f->b[1]*x-f->a[1]*y+f->z[1];f->z[1]=f->b[2]*x-f->a[2]*y+f->z[2];f->z[2]=f->b[3]*x-f->a[3]*y;
    return y;
}

/* ---------- tone stack ---------- */
/* The passive Fender/Marshall tone stack (Yeh & Smith, "Discretization of the '59 Fender
 * Bassman tone stack", DAFx-06): H(s) = (b1 s + b2 s^2 + b3 s^3)/(1 + a1 s + a2 s^2 +
 * a3 s^3), coefficients closed-form in treble t, middle m and bass l (pot fractions);
 * checked against a nodal analysis of the network to 0.05 dB. Bilinear at 4x rate. */
static void tonestack(pf_amp_cubic *f,int marshall,double t,double m,double l,double fs)
{
    double R1=marshall?220e3:250e3,R2=1e6,R3=marshall?22e3:25e3,R4=marshall?33e3:56e3;
    double C1=marshall?470e-12:250e-12,C2=marshall?22e-9:20e-9,C3=marshall?22e-9:20e-9;
    if(m<.01)m=.01;
    double b[4],a[4];b[0]=0;a[0]=1;
    b[1]=t*C1*R1+m*C3*R3+l*(C1*R2+C2*R2)+(C1*R3+C2*R3);
    b[2]=t*(C1*C2*R1*R4+C1*C3*R1*R4)-m*m*(C1*C3*R3*R3+C2*C3*R3*R3)+m*(C1*C3*R1*R3+C1*C3*R3*R3+C2*C3*R3*R3)
        +l*(C1*C2*R1*R2+C1*C2*R2*R4+C1*C3*R2*R4)+l*m*(C1*C3*R2*R3+C2*C3*R2*R3)+(C1*C2*R1*R3+C1*C2*R3*R4+C1*C3*R3*R4);
    b[3]=l*m*(C1*C2*C3*R1*R2*R3+C1*C2*C3*R2*R3*R4)-m*m*(C1*C2*C3*R1*R3*R3+C1*C2*C3*R3*R3*R4)
        +m*(C1*C2*C3*R1*R3*R3+C1*C2*C3*R3*R3*R4)+t*C1*C2*C3*R1*R3*R4-t*m*C1*C2*C3*R1*R3*R4+t*l*C1*C2*C3*R1*R2*R4;
    a[1]=(C1*R1+C1*R3+C2*R3+C2*R4+C3*R4)+m*C3*R3+l*(C1*R2+C2*R2);
    a[2]=m*(C1*C3*R1*R3-C2*C3*R3*R4+C1*C3*R3*R3+C2*C3*R3*R3)+l*m*(C1*C3*R2*R3+C2*C3*R2*R3)-m*m*(C1*C3*R3*R3+C2*C3*R3*R3)
        +l*(C1*C2*R2*R4+C1*C2*R1*R2+C1*C3*R2*R4+C2*C3*R2*R4)+(C1*C2*R1*R4+C1*C3*R1*R4+C1*C2*R3*R4+C1*C2*R1*R3+C1*C3*R3*R4+C2*C3*R3*R4);
    a[3]=l*m*(C1*C2*C3*R1*R2*R3+C1*C2*C3*R2*R3*R4)-m*m*(C1*C2*C3*R1*R3*R3+C1*C2*C3*R3*R3*R4)
        +m*(C1*C2*C3*R3*R3*R4+C1*C2*C3*R1*R3*R3-C1*C2*C3*R1*R3*R4)+l*C1*C2*C3*R1*R2*R4+C1*C2*C3*R1*R3*R4;
    /* s = c (1 - z^-1)/(1 + z^-1): s^k contributes c^k (1 - z^-1)^k (1 + z^-1)^(3-k) */
    static const double P[4][4]={{1,3,3,1},{1,1,-1,-1},{1,-1,-1,1},{1,-3,3,-1}};
    double c=2*fs,ck=1,B[4]={0},A[4]={0};
    for(int k=0;k<4;k++){for(int i=0;i<4;i++){B[i]+=b[k]*ck*P[k][i];A[i]+=a[k]*ck*P[k][i];}ck*=c;}
    for(int i=0;i<4;i++){f->b[i]=B[i]/A[0];f->a[i]=A[i]/A[0];}
}

/* ---------- nonlinearities ---------- */
/* Triode-like stage: soft, asymmetric (grid conduction clips one side first), unit slope
 * at rest, inverting. */
static double triode(double u,double bias)
{
    double tb=tanh(bias);return -(tanh(u+bias)-tb)/(1-tb*tb);
}
/* Silicon diode pair to ground behind a resistor: a hard knee near 0.6 V. */
static double diodes(double x){double v=.6,p=2.5;return x/pow(1+pow(fabs(x)/v,p),1/p);}
static double taper(double k){return (exp(3.5*k)-1)/(exp(3.5)-1);}   /* audio-taper pot */

void pf_amp_update(pf_amp *a)
{
    double fs=a->sr*PF_AMP_OS,fb=a->sr;
    /* pedal: coupling high-pass; a gain leg that only amplifies above ~150 Hz; the op-amp's
     * bandwidth (gain-bandwidth 1.5 MHz) darkening it as the gain rises; tone low-pass */
    a->pg=pow(10,.3+3*a->drive);
    hp1(&a->ped[0],20,fs);hp1(&a->ped[1],150,fs);
    double gbw=1.5e6/a->pg;lp1(&a->ped[2],gbw<1200?1200:gbw>20000?20000:gbw,fs);
    lp1(&a->ped[3],400*pow(20,a->tone),fs);
    /* amp voice */
    int m=a->model,marshall=m==2||m==3;
    a->stages=m>=3?3:2;
    a->g1=m==1?1+7*a->gain*a->gain:m==2?2+38*a->gain*a->gain:m==3?4+76*a->gain*a->gain:6+90*a->gain*a->gain;
    a->g2=m==1?2.5:m==2?6:m==3?12:14;a->g3=m==4?10:8;
    a->b1=.2;a->b2=.35;a->b3=.25;
    hp1(&a->pre[0],30,fs);
    shelf(&a->pre[1],2000,m==1?3:6*(1-a->gain)+2,fs);       /* bright cap: most audible at low gain */
    lp1(&a->pre[2],14000,fs);hp1(&a->pre[3],m==1?30:110,fs);   /* a tighter crunch: less bass into stage 2 */
    lp1(&a->pre[4],10000,fs);hp1(&a->pre[5],160,fs);lp1(&a->pre[6],7000,fs);
    tonestack(&a->stack,marshall,taper(a->treble),a->mid,taper(a->bass),fs);
    /* five-band graphic EQ (the Mark series' sliders), broad peaking bands */
    {static const double F[5]={80,240,750,2200,6600};for(int k=0;k<5;k++)peak(&a->geq[k],F[k],.9,a->eq[k],a->eq_post?fb:fs);}
    /* power amp: push-pull soft clip, presence, output transformer */
    a->pp=m==1?.6+2*a->master:1+3*a->master;
    /* sag: the supply's reservoir drains in ~10 ms of hard playing and recovers in ~150 ms */
    a->sag_a=1-exp(-1/(.010*fs));a->sag_r=1-exp(-1/(.150*fs));
    /* compressor, set like a guitar-bus compressor that evens out notes without pumping
     * inside them: 30 ms RMS detector, 20 ms attack (lets the pick through), 250 ms
     * release, 4:1 above a threshold the knob lowers from 0 to -30 dB, soft 6 dB knee,
     * makeup gain half the static reduction */
    a->comp_a=1-exp(-1/(.020*fb));a->comp_r=1-exp(-1/(.250*fb));a->comp_k=1-exp(-1/(.030*fb));
    shelf(&a->pwr[0],3500,3,fs);hp1(&a->pwr[1],45,fs);
    /* cabinet at the base rate */
    a->ncab=a->cab>=7?6:a->cab?5:0;
    /* voiced against amp demos (research/electric/rock/refs): a 4x12 has little below its
     * ~100 Hz resonance and a broad 1.5-3 kHz presence region before the cone breaks up */
    if(a->cab==1){hp2(&a->cabf[0],80,.8,fb);peak(&a->cabf[1],120,1,2,fb);peak(&a->cabf[2],2500,.9,5,fb);lp2(&a->cabf[3],6500,.7,fb);lp2(&a->cabf[4],9000,.6,fb);}
    if(a->cab==2){hp2(&a->cabf[0],100,1.1,fb);peak(&a->cabf[1],450,.8,-2,fb);peak(&a->cabf[2],2000,.8,6,fb);lp2(&a->cabf[3],5500,.8,fb);lp2(&a->cabf[4],7000,.6,fb);}
    /* open-backed combos, close-miked on axis (generic shapes from published speaker and
     * cabinet responses, not measured impulse responses): the open back cancels the lows
     * below the cone's resonance; 3 Fender Twin Reverb 2x12 (JBL-type, extended and bright),
     * 4 Deluxe Reverb 1x12 (warmer, rolls off by 5 kHz), 5 Super Reverb 4x10 (tighter
     * bass, forward mids), 6 Vox AC30 2x12 (Alnico Blue: low-mid dip, chime near 3.5 kHz) */
    if(a->cab==3){hp2(&a->cabf[0],90,.75,fb);peak(&a->cabf[1],110,1.2,2,fb);peak(&a->cabf[2],500,.9,-2,fb);peak(&a->cabf[3],3000,1.2,4,fb);lp2(&a->cabf[4],7000,.7,fb);}
    if(a->cab==4){hp2(&a->cabf[0],90,.8,fb);peak(&a->cabf[1],130,1,2.5,fb);peak(&a->cabf[2],1800,.9,3,fb);lp2(&a->cabf[3],5000,.8,fb);lp2(&a->cabf[4],7000,.6,fb);}
    if(a->cab==5){hp2(&a->cabf[0],110,.8,fb);peak(&a->cabf[1],200,1,1.5,fb);peak(&a->cabf[2],1200,.8,3,fb);peak(&a->cabf[3],2800,1.2,3,fb);lp2(&a->cabf[4],4800,.8,fb);}
    /* 7: a closed 4x12 fitted to a measured impulse response's magnitude (1/6 octave, 60 Hz - 12 kHz: 1.25 dB rms; cab 2
     * is 3.9 dB from the same measurement, 6-8 dB short of body at 100-450 Hz and 4-7 dB of presence at 3.3-4.6 kHz):
     * the box resonance near 100 Hz, a dip around 850 Hz, the cone's break-up peak near 5.3 kHz and the fall above it */
    if(a->cab==7){hp2(&a->cabf[0],160,.808,fb);peak(&a->cabf[1],95.1,.879,11.09,fb);peak(&a->cabf[2],863,.648,-5.29,fb);
        peak(&a->cabf[3],5342.8,2.919,10.13,fb);lp2(&a->cabf[4],7239.6,.5,fb);lp2(&a->cabf[5],3500,1.435,fb);}
    if(a->cab==6){hp2(&a->cabf[0],85,.7,fb);peak(&a->cabf[1],400,.9,-2.5,fb);peak(&a->cabf[2],3500,1.3,6,fb);lp2(&a->cabf[3],6500,.8,fb);lp2(&a->cabf[4],9000,.6,fb);}
}
void pf_amp_reset(pf_amp *a)
{
    memset(a->up,0,sizeof a->up);memset(a->dn,0,sizeof a->dn);a->upos=a->dpos=0;
    pf_amp_biquad *all[]={a->ped,a->pre,a->pwr,a->cabf,a->geq};int n[]={4,8,3,6,5};
    for(int k=0;k<5;k++)for(int i=0;i<n[k];i++)all[k][i].z1=all[k][i].z2=0;
    memset(a->stack.z,0,sizeof a->stack.z);a->sag_env=a->comp_env=a->comp_rms=0;a->wah_p=a->wah_pos;a->wah_ph=a->wah_env=a->wah_slow=a->wah_q=a->wah_xp=a->wah_z1=a->wah_z2=0;
}
void pf_amp_init(pf_amp *a,double sr)
{
    memset(a,0,sizeof *a);a->sr=sr;
    a->model=2;a->gain=a->bass=a->mid=a->treble=a->master=.5;a->drive=a->tone=a->level=.5;a->cab=2;a->wah_pos=.5;a->wah_rate=2;a->wah_range=.8;
    /* oversampling filter: windowed sinc (Blackman), cutoff 0.45 of the base rate */
    double fc=.45/PF_AMP_OS,c=(PF_AMP_TAPS-1)/2.,sum=0;
    for(int i=0;i<PF_AMP_TAPS;i++){
        double x=i-c,s=x==0?2*fc:sin(2*PI*fc*x)/(PI*x),w=.42-.5*cos(2*PI*i/(PF_AMP_TAPS-1))+.08*cos(4*PI*i/(PF_AMP_TAPS-1));
        a->fir[i]=s*w;sum+=a->fir[i];
    }
    for(int i=0;i<PF_AMP_TAPS;i++)a->fir[i]/=sum;
    pf_amp_update(a);
}

/* A wah pedal (base rate, before everything else): a two-pole resonator with a zero at DC whose frequency, Q and gain
 * follow the pedal as in J. O. Smith's fit to a Dunlop CryBaby (Faust crybaby; Smith, LAC 2008): 450 Hz .. 2.2 kHz
 * (450 x 2^(2.3 p)), Q 8 .. 2 (2^(2 (1 - p) + 1)), gain 0.1 x 4^p. The position is smoothed over ~15 ms (a foot is not
 * instant, and a stepped coefficient clicks). */
static double wah(pf_amp *a,double x)
{
    double p=a->wah_pos;
    if(a->wah==2){a->wah_ph+=a->wah_rate/a->sr;a->wah_ph-=floor(a->wah_ph);p+=.5*a->wah_range*sin(2*PI*a->wah_ph);}
    else if(a->wah==4){double e=fabs(x);a->wah_env+=(e>a->wah_env?1-exp(-1/(.004*a->sr)):1-exp(-1/(.12*a->sr)))*(e-a->wah_env);p+=a->wah_range*(1-exp(-6*a->wah_env));}   /* follows the playing level */
    else if(a->wah==3){   /* touch: each pick opens it, whatever the level. The pick is found in the signal's slope (its click is
                           * mostly highs): a fast follower of |dx| against its half-second average; a pick is several times the
                           * running value, a ringing note falls back under it. The opening then closes over ~0.2 s */
        double e=fabs(x-a->wah_xp);a->wah_xp=x;
        a->wah_env+=(e>a->wah_env?1-exp(-1/(.0005*a->sr)):1-exp(-1/(.03*a->sr)))*(e-a->wah_env);
        a->wah_slow+=(1-exp(-1/(.5*a->sr)))*(e-a->wah_slow);
        double r=a->wah_env/(2.5*a->wah_slow+1e-7)-1;r=r<0?0:r>1?1:r;
        a->wah_q+=(r>a->wah_q?1-exp(-1/(.004*a->sr)):1-exp(-1/(.2*a->sr)))*(r-a->wah_q);p+=a->wah_range*a->wah_q;}
    p=p<0?0:p>1?1:p;a->wah_p+=(1-exp(-1/(.015*a->sr)))*(p-a->wah_p);p=a->wah_p;
    double fr=450*pow(2,2.3*p),Q=pow(2,2*(1-p)+1),g=.1*pow(4,p),R=1-PI*fr/(Q*a->sr),th=2*PI*fr/a->sr;
    double y=g*x+2*R*cos(th)*a->wah_z1-R*R*a->wah_z2,o=y-a->wah_z1;   /* poles, then the zero at DC */
    a->wah_z2=a->wah_z1;a->wah_z1=y;
    return .8*o;                                   /* a strummed guitar leaves about as loud as it entered (heel +5 dB, toe -2 dB) */
}
/* One sample at the oversampled rate through the pedal and the amp. */
static double chain(pf_amp *a,double x)
{
    if(a->pedal){
        x=bq(&a->ped[0],x);x=x+(a->pg-1)*bq(&a->ped[1],x);x=bq(&a->ped[2],x);
        x=diodes(x);x=bq(&a->ped[3],x)*(.25+1.75*a->level);
    }
    if(!a->model)return x;
    x=bq(&a->pre[0],x);x=bq(&a->pre[1],x);
    x=triode(a->g1*x,a->b1);x=bq(&a->pre[2],x);x=bq(&a->pre[3],x);
    x=triode(a->g2*x,a->b2);x=bq(&a->pre[4],x);
    if(a->stages==3){x=bq(&a->pre[5],x);x=triode(a->g3*x,a->b3);x=bq(&a->pre[6],x);}
    x=cubic(&a->stack,x)*4;                       /* make up the stack's insertion loss */
    if(!a->eq_post)for(int k=0;k<5;k++)if(a->eq[k]!=0)x=bq(&a->geq[k],x);
    {double g=a->pp/(1+3*a->sag*a->sag_env);x=tanh(g*x);
     double e=fabs(x);a->sag_env+=(e>a->sag_env?a->sag_a:a->sag_r)*(e-a->sag_env);}
    x=bq(&a->pwr[0],x);x=bq(&a->pwr[1],x);
    return .5*x;
}

void pf_amp_process(pf_amp *a,float *buf,int n)
{
    const int P=PF_AMP_OS,M=PF_AMP_TAPS/PF_AMP_OS;
    for(int i=0;i<n;i++){
        a->up[a->upos]=a->wah?wah(a,buf[i]):buf[i];
        for(int p=0;p<P;p++){
            double u=0;for(int m=0;m<M;m++)u+=a->fir[p+P*m]*a->up[(a->upos-m+M)%M];
            a->dn[a->dpos]=chain(a,P*u);a->dpos=(a->dpos+1)%PF_AMP_TAPS;
        }
        a->upos=(a->upos+1)%M;
        double y=0;for(int k=0;k<PF_AMP_TAPS;k++)y+=a->fir[k]*a->dn[(a->dpos-1-k+PF_AMP_TAPS)%PF_AMP_TAPS];
        for(int k=0;k<a->ncab;k++)y=bq(&a->cabf[k],y);
        if(a->eq_post)for(int k=0;k<5;k++)if(a->eq[k]!=0)y=bq(&a->geq[k],y);   /* console EQ, after the mic */
        if(a->comp>0){
            a->comp_rms+=a->comp_k*(y*y-a->comp_rms);
            double lv=10*log10(a->comp_rms+1e-12),th=-30*a->comp,over=lv-th,gr;
            gr=over<=-3?0:over>=3?over*(1-1./4):(1-1./4)*(over+3)*(over+3)/12;   /* soft knee */
            a->comp_env+=(gr>a->comp_env?a->comp_a:a->comp_r)*(gr-a->comp_env);
            y*=pow(10,(.5*30*a->comp*(1-1./4)-a->comp_env)/20);
        }
        buf[i]=(float)y;
    }
}
