/* Filter, envelope, accent and slide laws: C port of Open303 by Robin Schmidt (MIT, LICENSE-Open303.txt). */
#include "pf_acid.h"
#include <math.h>
#include <string.h>
const pf_param PF_ACID_PARAMS[PF_ACID_NPARAM]={
    {"Wave","303",0,1,0,"saw|square",0},{"Cutoff","303",.3f,.8f,.5f,0,0},{"Resonance","303",0,1,.9f,0,0},{"Env mod","303",0,1,.65f,0,0},{"Decay","303",.1f,3,1.2f,0,1},
    {"Accent","303",0,1,.3f,0,0},{"Slide time","303",.005f,.5f,.06f,0,1},{"Gate","303",.1f,1,.8f,0,0},{"Drive","303",0,1,0,0,0},
    {"Level","Mix",-40,12,0,0,0},{"Pan","Mix",-1,1,0,0,0},{"Chorus","Mix",0,1,0,0,0},{"Delay","Mix",0,1,0,0,0},{"Reverb","Mix",0,1,0,0,0},{"Duck","Mix",0,1,0,0,0}};
#define PI 3.14159265358979
#define OS 4
static double one(pf_1p *f, double x) { f->y1=f->b0*x+f->b1*f->x1+f->a1*f->y1; f->x1=x; return f->y1; }
static double two(pf_bq *f, double x) { double y=f->b0*x+f->b1*f->x1+f->b2*f->x2+f->a1*f->y1+f->a2*f->y2; f->x2=f->x1; f->x1=x; f->y2=f->y1; f->y1=y; return y; }
static void high(pf_1p *f, double hz, double sr) { double x=exp(-2*PI*hz/sr); f->b0=.5*(1+x); f->b1=-f->b0; f->a1=x; }
static double hzof(double note) { return 440*pow(2,(note-69)/12); }
static void setup(pf_acid_voice *v, double sr) {
    v->sr=sr; high(&v->hp1,44.486,OS*sr); high(&v->hp2,24.167,sr); high(&v->fh,150,OS*sr);
    double t=tan(PI*14.008/sr), x=(t-1)/(t+1); v->ap.b0=x; v->ap.b1=1; v->ap.a1=-x;
    double w=2*PI*200/sr, s=sin(w), c=cos(w), al=s/(2*sqrt(.5)), k=1/(1+al); v->dec.a1=2*c*k; v->dec.a2=(al-1)*k; v->dec.b1=(1-c)*k; v->dec.b0=v->dec.b2=.5*v->dec.b1;
    w=2*PI*7.5164/sr; s=sin(w); c=cos(w); al=s*sinh(.5*log(2.)*4.7*w/s); k=1/(1+al); v->notch.a1=2*c*k; v->notch.a2=(al-1)*k; v->notch.b0=v->notch.b2=k; v->notch.b1=-2*c*k;
}
void pf_acid_start(pf_acid_voice *v, const float *p, double sr, float note, float vel, double step) {
    (void)p; if(!v->on||v->sr!=sr) { memset(v,0,sizeof *v); setup(v,sr); v->res=-1; v->ph=0; }
    v->on=v->gate=1; v->accent=vel>=.8f; v->gain=vel<.75f?vel/.75:1; v->freq=v->target=hzof(note); v->menv=1; v->step=step; v->age=0; v->quiet=0;
}
void pf_acid_legato(pf_acid_voice *v, float note, float vel, double step) { v->target=hzof(note); v->accent=vel>=.8f; v->gain=vel<.75f?vel/.75:1; v->step=step; v->age=2/v->sr; v->gate=1; }   /* not 0: the volume envelope runs on */
void pf_acid_release(pf_acid_voice *v) { v->gate=0; }
static double wave(int sq, double ph) { double s=ph<.5?2*ph:2*ph-2; if(!sq) return s; ph+=.5; if(ph>=1) ph-=1; s=ph<.5?2*ph:2*ph-2; return -.5*tanh(69.984*s+4.37); }
void pf_acid_run(pf_acid_voice *v, const float *p, float *out, int n) {
    static const double A[12]={-9.1891604652189471,40.177553696870497,-110.11636661771178,210.18506612078195,-293.84744771903240,308.16345558359234,-244.06786780384243,144.81877911392738,-62.770692151724198,18.867762095902137,-3.5327094230551848,.31183189275203149};
    static const double B[13]={.00013671732099945628,-.00055538501265606384,.0013681887636296387,-.0022158566490711852,.0028320091007278322,-.0029776933151090413,.0030283628243514991,-.0029776933151090413,.0028320091007278331,-.0022158566490711861,.0013681887636296393,-.00055538501265606384,.00013671732099945636};
    double sr=v->sr, res=v->res>=0?v->res:p[PA_RES], ag=v->accent?p[PA_ACCENT]:0, mc=exp(-1/(sr*(v->accent?.2:p[PA_DECAY]))), sc=exp(-1/(sr*.2*p[PA_SLIDE])), r2=exp(-1/(sr*.015)), ac=1-exp(-1/(sr*1.23)), rc=1-exp(-1/(sr*(v->accent?.05:.001)));
    int sq=p[PA_WAVE]>.5f; if(res>.99) res=.99; double r=(1-exp(-3*res))/(1-exp(-3.)), e=p[PA_ENV], drv=1+9*p[PA_DRIVE]*p[PA_DRIVE];
    double cut=20*pow(2,10*p[PA_CUT]+v->cutmod); cut=cut<40?40:cut>5000?5000:cut;
    double cc=log(cut/313.8152786059267)/log(2394.411986817546/313.8152786059267), es=(1-cc)*(3.773996325111173*e+.736965594166206)+cc*(4.194548788411135*e+.864344900642434), eo=.048292930943553*cc+.294391201442418, bend=pow(2,v->bend/12);
    for(int i=0;i<n;i++) {
        if(v->gate&&v->step>0&&v->age>=v->step) v->gate=0;
        v->age+=1/sr; v->freq=v->target+(v->freq-v->target)*sc; v->rc2=(ag>0?v->menv:0)+(v->rc2-(ag>0?v->menv:0))*r2;
        double f=cut*pow(2,es*(v->menv-eo)+ag*v->rc2); f=f<200?200:f>20000?20000:f;
        double fx=2*PI*f/(OS*sr)*.70710678118654752/(2*PI), b0=(.00045522346+6.1922189*fx)/(1+12.358354*fx+4.4156345*fx*fx), k=fx*(fx*(fx*(fx*(fx*(fx+7198.6997)-5837.7917)-476.47308)+614.95611)+213.87126)+16.998792, g=((k/17-1)*r+1)*(1+r); k*=r;
        v->aenv+=v->gate?-v->aenv*ac+(v->age<=1.5/sr?1-v->aenv:0):-v->aenv*rc;
        double am=two(&v->dec,v->aenv+(v->gate?(.45+4*ag)*v->menv:0))*v->gain, inc=v->freq*bend/(OS*sr), y=0; v->menv*=mc;
        for(int o=0;o<OS;o++) {
            double ph=v->ph+inc, prev=v->prev+v->blep, add=0; if(ph>=1) { ph-=1; if(sq) { double d=ph/inc, h=wave(1,0)-wave(1,.9999999); prev+=h*d*d*.5; add=-h*(1-d)*(1-d)*.5; } }
            if(!sq&&v->ph<.5&&ph>=.5) { double d=(ph-.5)/inc; prev-=d*d; add=(1-d)*(1-d); }
            v->ph=ph; v->prev=wave(sq,ph); v->blep=add;
            double x=one(&v->hp1,-prev), y0=x-one(&v->fh,k*v->y4); v->y1+=2*b0*(y0-v->y1+v->y2); v->y2+=b0*(v->y1-2*v->y2+v->y3); v->y3+=b0*(v->y2-2*v->y3+v->y4); v->y4+=b0*(v->y3-2*v->y4);
            double t=2*g*v->y4; for(int j=0;j<12;j++) t-=A[j]*v->aa[j]; y=B[0]*t; for(int j=0;j<12;j++) y+=B[j+1]*v->aa[j]; memmove(v->aa+1,v->aa,11*sizeof(double)); v->aa[0]=t;
        }
        y=two(&v->notch,one(&v->hp2,one(&v->ap,y)))*am*.25118864315; if(drv>1) y=tanh(y*drv*1.5)/(1.5*pow(drv,.6)); out[i]+=(float)y;
        v->quiet=fabs(am)<1e-5?v->quiet+1:0;
    }
    if(!v->gate&&v->quiet>.1*sr) v->on=0;
}
