#include "pf_synth.h"
#include <math.h>
#include <string.h>
#define COMMON_PARAMS(level) \
    {"Level","Mix",-40,12,level,0,0},{"Pan","Mix",-1,1,0,0,0},{"Chorus","Mix",0,1,0,0,0},{"Delay","Mix",0,1,0,0,0},{"Reverb","Mix",0,1,0,0,0},{"Duck","Mix",0,1,0,0,0}
const pf_param PF_SYNTH_PARAMS[PF_SYNTH_NPARAM]={
    {"Osc 1","Oscillators",0,3,0,"saw|pulse|triangle|sine",0},{"Width 1","Oscillators",.03f,.97f,.5f,0,0},
    {"Osc 2","Oscillators",0,3,0,"saw|pulse|triangle|sine",0},{"Width 2","Oscillators",.03f,.97f,.5f,0,0},
    {"Osc 2 level","Oscillators",0,1,0,0,0},{"Osc 2 pitch","Oscillators",-24,36,0,0,0},{"Osc 2 fine","Oscillators",-50,50,0,0,0},
    {"Sync","Oscillators",0,1,0,"off|on",0},{"Cross mod","Oscillators",0,1,0,0,0},{"Sub","Oscillators",0,1,0,0,0},{"Noise","Oscillators",0,1,0,0,0},
    {"Unison","Unison",1,6,1,0,0},{"Detune","Unison",0,60,12,0,0},{"Spread","Unison",0,1,.7f,0,0},
    {"Filter","Filter",0,3,0,"low 24|low 12|band|high",0},{"Cutoff","Filter",0,1,.7f,0,0},{"Resonance","Filter",0,1,.1f,0,0},{"Envelope","Filter",-4,8,0,0,0},
    {"Key follow","Filter",0,1,.3f,0,0},{"Velocity","Filter",0,4,.5f,0,0},{"High-pass","Filter",0,1,0,0,0},{"Drive","Filter",0,1,.1f,0,0},
    {"F attack","Filter envelope",.001f,8,.002f,0,1},{"F decay","Filter envelope",.005f,8,.25f,0,1},{"F sustain","Filter envelope",0,1,0,0,0},{"F release","Filter envelope",.005f,8,.2f,0,1},
    {"Attack","Volume envelope",.001f,8,.003f,0,1},{"Decay","Volume envelope",.005f,8,.3f,0,1},{"Sustain","Volume envelope",0,1,.7f,0,0},{"Release","Volume envelope",.003f,10,.12f,0,1},{"Vel to volume","Volume envelope",0,1,.7f,0,0},
    {"LFO rate","LFO",.03f,20,5,0,1},{"LFO shape","LFO",0,3,0,"sine|triangle|square|random",0},{"LFO to pitch","LFO",0,200,0,0,0},{"LFO to cutoff","LFO",0,4,0,0,0},{"LFO to width","LFO",0,.45f,0,0,0},{"LFO fade-in","LFO",0,4,0,0,0},
    {"Glide","Feel",0,1,0,0,0},{"Drift","Feel",0,1,.3f,0,0},COMMON_PARAMS(-9)};
const pf_param PF_DRUM_PARAMS[PF_DRUM_NPARAM]={
    {"Drum","Drum",0,8,0,"kick|snare|clap|closed hat|open hat|tom|rim|cowbell|crash",0},{"Tune","Drum",-24,24,0,0,0},{"Length","Drum",.1f,4,1,0,1},
    {"Tone","Drum",0,1,.5f,0,0},{"Snap","Drum",0,1,.5f,0,0},{"Drive","Drum",0,1,.2f,0,0},COMMON_PARAMS(-6)};

#define TAU 6.283185307179586
static unsigned nx(unsigned *r) { unsigned x=*r; x^=x<<13; x^=x>>17; x^=x<<5; return *r=x; }
static float rnd(unsigned *r) { return (float)(nx(r)*(2./4294967296.)-1.); }
static float sat(float x) { if(x>3) return 1; if(x<-3) return -1; return x*(27+x*x)/(27+9*x*x); }
static float hz(float cut) { return 20.f*powf(2.f,10.f*cut); }

static float envstep(pf_env *e, float a, float d, float s, float r, float dt) {   /* one control step */
    if(e->stage==0) { e->v+=(1.35f-e->v)*(1-expf(-dt/(a*.74f))); if(e->v>=1) { e->v=1; e->stage=1; } }
    else if(e->stage==1) e->v+=(s-e->v)*(1-expf(-dt/(d*.45f)));
    else e->v*=expf(-dt/(r*.4f));
    return e->v;
}
void pf_synth_start(pf_synth_voice *v, const float *p, double sr, float note, float vel, unsigned seed, float from) {
    memset(v,0,sizeof *v); v->sr=sr; v->rng=seed*2654435761u|1; v->on=v->gate=1; v->vel=vel; v->target=note; v->pitch=from>=0&&p[PS_GLIDE]>0?from:note; v->res=-1; v->cutz=-1;
    for(int i=0;i<8;i++) nx(&v->rng);
    for(int i=0;i<PF_UNI;i++) { v->a[i].ph=.5+.5*rnd(&v->rng); v->b[i].ph=.5+.5*rnd(&v->rng); v->drift[i]=rnd(&v->rng); v->dtgt[i]=rnd(&v->rng); }   /* oscillators never stop, so every note meets them somewhere else */
    v->lfo=p[PS_LSHAPE]==3?0:.5+.5*rnd(&v->rng); v->lhold=rnd(&v->rng); if(p[PS_LPITCH]>0) v->lfo=0;
}
void pf_synth_legato(pf_synth_voice *v, float note) { v->target=note; }
void pf_synth_release(pf_synth_voice *v) { v->gate=0; v->fe.stage=v->ae.stage=2; }

static float shape(int w, double ph, float pw) {
    switch(w) { case 0: return (float)(1-2*ph); case 1: return ph<pw?1.f:-1.f; case 2: return (float)(ph<.5?4*ph-1:3-4*ph); default: return (float)sin(TAU*ph); }
}
/* One step of an oscillator, one sample late so a jump inside the step can be rounded on both sides (two-point polynomial step).
 * reset >= 0: a hard-sync reset that long ago (fraction of a sample). *wrapped: how long ago this one wrapped, or -1. */
static float osc(pf_osc *o, int w, double inc, float pw, float reset, float *wrapped) {
    double ph=o->ph; float now=0, add=0, prev=(float)o->prev+o->blep; *wrapped=-1;
#define JUMP(h,d) do { float d_=(d), h_=(h); prev+=h_*d_*d_*.5f; add-=h_*(1-d_)*(1-d_)*.5f; } while(0)
    double q=ph+inc;
    if(reset>=0) {
        double at=ph+inc*(1-reset); if(at>=1) at-=1;
        if(w<2) JUMP(shape(w,0,pw)-shape(w,at,pw),reset);
        q=inc*reset;
    } else {
        if(w==1&&ph<pw&&q>=pw) JUMP(-2,(float)((q-pw)/inc));
        if(q>=1) { q-=1; float d=(float)(q/inc); *wrapped=d; if(w<2) JUMP(2,d); if(w==1&&q>=pw) JUMP(-2,(float)((q-pw)/inc)); }
    }
    if(q>=1) q-=floor(q);
    now=shape(w,q,pw); o->ph=q; o->prev=now; o->blep=add; return prev;
#undef JUMP
}
/* half-band decimator: two short allpass chains (polyphase) */
static float half(float z[2][3], float x0, float x1) {
    static const float A[2][3]={{.07986642623635751f,.5453536510711322f,0},{.28382934487410993f,.8344118914807379f,0}}; float y[2]={x1,x0};
    for(int k=0;k<2;k++) { float x=y[k], prev=z[k][0]; z[k][0]=x; for(int i=0;i<2;i++) { float t=z[k][i+1]; float out=prev+A[k][i]*(x-t); prev=t; z[k][i+1]=out; x=out; } y[k]=x; }
    return .5f*(y[0]+y[1]);
}
#define CTL 16
void pf_synth_run(pf_synth_voice *v, const float *p, float *L, float *R, int n) {
    int uni=(int)(p[PS_UNISON]+.5f), w1=(int)p[PS_W1], w2=(int)p[PS_W2], ft=(int)p[PS_FTYPE], sync=p[PS_SYNC]>.5f; double fs2=2*v->sr; float inv2=(float)(1/fs2);
    if(uni<1) uni=1; if(uni>PF_UNI) uni=PF_UNI;
    float norm=1.f/sqrtf((float)uni), nz=p[PS_NOISE]*.6f, sb=p[PS_SUB], l2=p[PS_LEV2], xm=p[PS_XMOD]*p[PS_XMOD]*4, amp0=1-p[PS_AVEL]+p[PS_AVEL]*v->vel*v->vel;
    float gl[PF_UNI], gr[PF_UNI];
    for(int u=0;u<uni;u++) { float c=uni>1?(2.f*u/(uni-1)-1)*(u&1?-1:1)*p[PS_SPREAD]:0; gl[u]=norm*cosf((c+1)*.785398f)*1.41421f; gr[u]=norm*sinf((c+1)*.785398f)*1.41421f; }
    for(int at=0;at<n;at+=CTL) {
        int m=n-at<CTL?n-at:CTL; float dt=(float)(m/v->sr); v->age+=dt;
        float fe=envstep(&v->fe,p[PS_FA],p[PS_FD],p[PS_FS],p[PS_FR],dt), ae=envstep(&v->ae,p[PS_AA],p[PS_AD],p[PS_AS],p[PS_AR],dt);
        v->lfo+=p[PS_LRATE]*dt; if(v->lfo>=1) { v->lfo-=floor(v->lfo); v->lhold=rnd(&v->rng); }
        float l; switch((int)p[PS_LSHAPE]) { case 0: l=(float)sin(TAU*v->lfo); break; case 1: l=(float)(v->lfo<.5?4*v->lfo-1:3-4*v->lfo); break; case 2: l=v->lfo<.5?1.f:-1.f; break; default: l=v->lhold; }
        if(p[PS_LDELAY]>0) l*=fminf(1,v->age/p[PS_LDELAY]);
        if(p[PS_GLIDE]>0) v->pitch+=(v->target-v->pitch)*(1-expf(-dt/(p[PS_GLIDE]*.3f))); else v->pitch=v->target;
        float note=v->pitch+v->bend+l*p[PS_LPITCH]*.01f;
        double i1[PF_UNI], i2[PF_UNI];
        for(int u=0;u<uni;u++) {
            v->drift[u]+=(v->dtgt[u]-v->drift[u])*dt*2.5f; if((nx(&v->rng)&1023)<(unsigned)(dt*1500)) v->dtgt[u]=rnd(&v->rng);
            float c=(uni>1?(2.f*u/(uni-1)-1)*p[PS_DETUNE]*.5f:0)+v->drift[u]*p[PS_DRIFT]*6;
            i1[u]=440*pow(2,(note+c*.01-69)/12)*inv2; i2[u]=440*pow(2,(note+c*.013+p[PS_SEMI2]+p[PS_FINE2]*.01-69)/12)*inv2; if(i1[u]>.45) i1[u]=.45; if(i2[u]>.45) i2[u]=.45;
        }
        float pw1=p[PS_PW1]+l*p[PS_LPW], pw2=p[PS_PW2]+l*p[PS_LPW]; pw1=pw1<.03f?.03f:pw1>.97f?.97f:pw1; pw2=pw2<.03f?.03f:pw2>.97f?.97f:pw2;
        float dc=(w1==1?2*pw1-1:0)+(w2==1?l2*(2*pw2-1):0);   /* a narrow pulse sits off centre */
        float oct=p[PS_CUT]*10+fe*p[PS_FENV]+p[PS_KEY]*(note-60)/12+p[PS_FVEL]*(v->vel-.7f)+l*p[PS_LCUT]+v->cutmod, fc=20*powf(2,oct<-1?-1:oct>10?10:oct); if(fc>.42f*v->sr) fc=.42f*(float)v->sr;
        if(v->cutz<0) v->cutz=fc;
        float res=v->res>=0?v->res:p[PS_RES], k=4.3f*res, q2=2-1.92f*res, drv=1+7*p[PS_DRIVE]*p[PS_DRIVE], idr=1/powf(drv,.7f);
        float hpf=fmaxf(16,p[PS_HP]>.001f?hz(p[PS_HP]):0), hg=hpf>0?tanf(3.14159265f*fminf(hpf,.4f*(float)v->sr)*inv2):0; hg/=1+hg;
        float g1=ae*amp0, g0=v->gz, f0=v->cutz, fst=(fc-f0)/m;
        for(int j=0;j<m;j++) {
            float o2[2][2]; f0+=fst; float g=tanf(3.14159265f*f0*inv2), G=g/(1+g), G2=G*G, den=1/(1+k*G2*G2), h=1/(1+g*(g+q2));
            for(int os=0;os<2;os++) {
                float xl=0,xr=0,wr,w2r;
                for(int u=0;u<uni;u++) {
                    float b=0, a;
                    if(l2>0||xm>0) {
                        double in1=i1[u];
                        if(xm>0) { in1*=1+xm*v->b[u].prev; if(in1<0) in1=0; if(in1>.45) in1=.45; }
                        a=osc(&v->a[u],w1,in1,pw1,-1,&wr); b=osc(&v->b[u],w2,i2[u],pw2,sync?wr:-1,&w2r); a+=l2*b;
                    } else a=osc(&v->a[u],w1,i1[u],pw1,-1,&wr);
                    a-=dc; xl+=a*gl[u]; xr+=a*gr[u];
                }
                if(sb>0) { v->sub+=i1[uni/2]*.5; if(v->sub>=1) v->sub-=1; float s=sat(2.2f*(float)sin(TAU*v->sub))*sb; xl+=s; xr+=s; }
                if(nz>0) { xl+=nz*rnd(&v->rng); xr+=nz*rnd(&v->rng); }
                for(int c=0;c<2;c++) {
                    float x=(c?xr:xl)*.5f, *s=v->s[c], y;
                    if(hg>0) for(int z=0;z<2;z++) { float d=(x-v->hp[c][z])*hg, lp=d+v->hp[c][z]; v->hp[c][z]=lp+d; x-=lp; }
                    x=sat(x*drv)*idr;
                    if(ft==0) {
                        float S=(G2*G*s[0]+G2*s[1]+G*s[2]+s[3])*(1-G), u=sat((x*(1+.55f*k)-k*S)*den*.8f)*1.25f;
                        for(int z=0;z<4;z++) { float d=(u-s[z])*G; u=d+s[z]; s[z]=u+d; }
                        y=u;
                    } else {
                        float hi=(x-(q2+g)*s[0]-s[1])*h, bd=g*hi+s[0], lo=g*bd+s[1]; s[0]=sat((g*hi+bd)*.25f)*4; s[1]=g*bd+lo; y=ft==1?lo:ft==2?bd*(.4f+q2*.6f):hi;
                    }
                    o2[c][os]=y;
                }
            }
            float ga=g0+(g1-g0)*(j+1)/m; L[at+j]+=half(v->dec[0],o2[0][0],o2[0][1])*ga; R[at+j]+=half(v->dec[1],o2[1][0],o2[1][1])*ga;
        }
        v->gz=g1; v->cutz=fc;
        if((!v->gate&&ae<3e-5f)||(v->ae.stage==1&&p[PS_AS]<1e-4f&&ae<3e-5f)) { v->on=0; return; }
    }
}

void pf_drum_start(pf_drum_voice *v, double sr, float note, float vel, unsigned seed) {
    memset(v,0,sizeof *v); v->sr=sr; v->note=note; v->vel=vel; v->rng=seed*2654435761u|1; v->on=1; v->choke=1; for(int i=0;i<8;i++) nx(&v->rng);
    for(int i=0;i<6;i++) v->ph[i]=.5+.5*rnd(&v->rng);
}
static float hp1(float *z, float x, float a) { *z+=(x-*z)*a; return x-*z; }
void pf_drum_run(pf_drum_voice *v, const float *p, float *out, int n) {
    int ty=(int)p[PD_TYPE]; float sr=(float)v->sr, dt=1/sr, len=p[PD_DECAY], tone=p[PD_TONE], snap=p[PD_SNAP], tune=powf(2,(p[PD_TUNE]+v->note-60)/12), vel=v->vel*v->vel, drv=1+6*p[PD_DRIVE]*p[PD_DRIVE], norm=1/powf(drv,.6f), end=0;
    static const float M[6]={205.3f,304.4f,369.6f,522.7f,540.f,800.f};
#define A1(f) (1-expf(-6.2831853f*(f)*dt))
    float a7=A1(7000), a5=A1(5200), aL=A1(4000+9000*tone), aM=A1(1100), aB=A1(1900+1500*tone);
    for(int i=0;i<n;i++) {
        float t=v->t, y=0, nz=rnd(&v->rng); v->t+=dt;
#define SINE(k,f) (v->ph[k]+=(f)*dt, v->ph[k]-=floor(v->ph[k]), (float)sin(TAU*v->ph[k]))
        switch(ty) {
        case 0: { if(t==0) v->ph[0]=0; float f=(47+9*tone)*tune*(1+3.6f*expf(-t/.011f)+1.1f*expf(-t/.045f)), D=.17f*len; end=D*9;
            y=1.05f*SINE(0,f)*(t<.04f*len?1:expf(-(t-.04f*len)/D))+snap*(.35f*hp1(&v->f[0],nz,aM)*expf(-t/.0035f)+.5f*expf(-t/.0012f)); break; }
        case 1: { float D=.085f*len; end=.9f*len; y=.55f*SINE(0,186*tune*(1+.5f*expf(-t/.012f)))*expf(-t/(.075f*len))+.3f*SINE(1,331*tune*(1+.3f*expf(-t/.01f)))*expf(-t/(.045f*len));
            v->f[1]+=(nz-v->f[1])*aL; y+=(.25f+.75f*snap)*hp1(&v->f[0],v->f[1],aB)*(expf(-t/D)+.6f*expf(-t/.012f)); break; }
        case 2: { float e=0, c=1000*tune*(.8f+.7f*tone), g=fminf(.9f,6.2831853f*c*dt); end=1.2f*len; for(int b=0;b<4;b++) { float u=t-b*.0105f; if(u>=0) e+=(b<3?expf(-u/.0034f):.75f*expf(-u/(.085f*len))); }
            float h=nz-v->f[0]-.75f*v->f[1]; v->f[1]+=g*h; v->f[0]+=g*v->f[1]; y=1.3f*v->f[1]*e*(.7f+.6f*snap); break; }
        case 3: case 4: case 8: { float s=0; for(int k=0;k<6;k++) { v->ph[k]+=M[k]*2.02f*tune*dt; v->ph[k]-=floor(v->ph[k]); s+=v->ph[k]<.5?1.f:-1.f; }
            float D=ty==3?.028f*len:ty==4?.19f*len:.75f*len; end=D*9; float x=s*(.32f-.2f*tone)*(ty==8?.55f:1)+nz*(.25f+.55f*tone); x=hp1(&v->f[0],x,a7); x=hp1(&v->f[1],x,ty==8?a5:a7);
            y=1.2f*x*(expf(-t/D)+snap*.6f*expf(-t/.004f))*fminf(1,t/.0004f); break; }
        case 5: { if(t==0) v->ph[0]=0; float D=.19f*len; end=D*9; y=.95f*SINE(0,118*tune*(1+.55f*expf(-t/.03f)))*expf(-t/D)+.12f*SINE(1,205*tune)*expf(-t/(D*.4f))+snap*.25f*hp1(&v->f[0],nz,aM)*expf(-t/.006f); break; }
        case 6: { end=.25f*len; y=.6f*SINE(0,(1500+500*tone)*tune)*expf(-t/(.011f*len))+.5f*SINE(1,480*tune)*expf(-t/(.016f*len))+snap*.5f*hp1(&v->f[0],nz,aB)*expf(-t/.003f); break; }
        default: { float s=0; for(int k=0;k<2;k++) { v->ph[k]+=(k?808:542)*tune*dt; v->ph[k]-=floor(v->ph[k]); s+=v->ph[k]<.5?.5f:-.5f; } float g=fminf(.9f,6.2831853f*(900+900*tone)*dt); end=1.6f*len;
            float h=s-v->f[0]-.6f*v->f[1]; v->f[1]+=g*h; v->f[0]+=g*v->f[1]; y=.9f*v->f[1]*(.6f*expf(-t/(.02f+.03f*(1-snap)))+.4f*expf(-t/(.2f*len))); } }
        if(v->choke<1) v->choke*=expf(-dt/.006f);
        out[i]+=sat(y*drv)*norm*vel*v->choke;
    }
    if(v->t>end||v->choke<1e-4f) v->on=0;
}
