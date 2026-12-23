/* pf_hand.c - see pf_hand.h. */
#include "pf_hand.h"
#include <math.h>
#include <string.h>
#define PI 3.141592653589793
static double sq(double x){return x*x;}
static const double opens[7]={64,59,55,50,45,40,35},inch[7]={.010,.013,.017,.026,.036,.046,.062},wmu[4]={2.26e-3,4.27e-3,6.82e-3,1.26e-2};
static double sinc(double x){return fabs(x)<1e-9?1:sin(x)/x;}
static void losses(pf_hand_string*s,const double*p,double h,double palm,double extra,double press)
{
 /* press 0..1: the hand closes on the string after the stroke. Squeezed flesh stops relaxing, so it takes the
  * upper partials (contact loss grows as k^2 w^2) and leaves the first two or three ringing: the chug's thump. */
 for(int j=0;j<s->n;j++){
  double w=(j+1)*PI,hz=s->w[j]/(2*PI),x=2*w*p[PF_HAND_WIDTH]/s->L;
  double pal=.25*p[PF_HAND_RHO]*palm*(1-sinc(x))*(p[PF_HAND_RESID]+(1-p[PF_HAND_RESID])/(1+sq(hz/p[PF_HAND_CORNER])))+.25*p[PF_HAND_RHO]*palm*p[PF_HAND_CLAMP]*press*(1-sinc(x));
  double hx=s->harm>1&&(j+1)%s->harm?260:0;double sg=hx+.3*p[PF_HAND_AIR]+3e-7*p[PF_HAND_HF]*hz*hz+pal+extra;
  s->loss[j]=sg;double e=exp(-sg*h),wd=sqrt(fmax(sq(s->w[j])-sg*sg,1));
  s->c[j]=e*(cos(wd*h)+sg/wd*sin(wd*h));s->s1[j]=e*sin(wd*h)/wd;s->s2[j]=e*(cos(wd*h)-sg/wd*sin(wd*h));}
 s->damp=extra;s->palm=palm;
}
static void fretting(pf_hand_string*s,int str,double open,double midi,const double*p,int stable)
{
 double L0=.648,f0=440*pow(2,(midi-69)/12),fo=440*pow(2,(open-69)/12),low=opens[str-1]-open-2,thick=low>0?exp2(low/12):1,d=inch[str-1]*.0254*thick,core=str<=3?d:.42*d;
 s->mu=str<=3?7850*PI*d*d/4:wmu[str-4]*thick*thick;s->L=L0*fo/f0;s->EI=2e11*PI*sq(sq(core))/64;s->EA=2e11*PI*core*core/4;
 s->T=s->mu*sq(2*s->L*f0)-s->EI*sq(PI/s->L);s->kc=p[PF_HAND_KC]*s->EA/(4*s->mu);s->midi=midi;s->n=0;
 for(int j=0;j<PF_HAND_MODES;j++){double k=(j+1)*PI/s->L,w=sqrt((s->T*k*k+s->EI*k*k*k*k)/s->mu);if(w>2*PI*11500)break;s->n++;
  s->k[j]=k;s->w[j]=s->w0[j]=w;s->gp[j]=sin(k*p[PF_HAND_POS])*sinc(.5*k*p[PF_HAND_PKW]);s->gu[j]=sin(k*p[PF_HAND_PUX])*cos(k*p[PF_HAND_PUD]);}
 for(int j=s->n;j<PF_HAND_MODES;j++)s->qx[j]=s->qy[j]=s->vx[j]=s->vy[j]=0;
 double fr=12*log2(L0/s->L);s->nf=0;static const int st[PF_HAND_FRETS]={1,2,3,5,7,9,12,15,19};
 for(int i=0;i<PF_HAND_FRETS&&p[PF_HAND_ACTION]>0;i++){if(fr+st[i]>22.2)break;double x=s->L*exp2(-st[i]/12.);
  /* clearance above the next frets: action is measured at the 12th fret, plus slight relief */
  s->gap[s->nf]=p[PF_HAND_ACTION]*(s->L-x)/(.5*L0)*(fr<.5?1:.86)+.00006;for(int j=0;j<s->n;j++)s->gf[s->nf][j]=sin(s->k[j]*x)*exp(-.5*sq(s->k[j]*.0011));
  s->g2[s->nf]=0;if(str<=3||stable)for(int j=0;j<s->n;j++)s->g2[s->nf]+=sq(s->gf[s->nf][j]);s->nf++;}
}
static double tick(pf_hand*H)
{
 const double*p=H->p,sr=H->sr,h=1/sr;const pf_hand_note*N=H->notes;const int nn=H->nn;int*next=H->next,*has=H->has;pf_hand_note*cur=H->cur;
 double t=H->i*h,y=0;const long i=H->i;H->rng=H->rng*1664525u+1013904223u;
  double r=(H->rng>>8)/8388608.-1;H->nz+=.35*(r-H->nz);H->nz2+=.03*(H->nz-H->nz2);double noise=H->nz-H->nz2,rnoise=noise;
  for(int s=0;s<7;s++){pf_hand_string*u=&H->s[s];
   /* next note of this string: the pick arrives before the slip so that the release lands on N.t */
   while(next[s]<nn&&N[next[s]].string!=s+1)next[s]++;
   if(next[s]<nn){const pf_hand_note*m=&N[next[s]];double T0=u->T>0?u->T:78,pos=m->pos>0?m->pos:p[PF_HAND_POS],a=pos/.6;
    double lead=m->force*p[PF_HAND_SLIP]*(pos*(1-a)/T0+1/p[PF_HAND_PKK])/p[PF_HAND_SPEED];
    if(m->legato)lead=0;
    if(t>=m->t-lead){
     if(!has[s]||fabs(u->midi-m->midi)>1e-6)fretting(u,s+1,H->open[s],m->midi,p,m->legato||p[PF_HAND_ACTION]>.003);
     u->harm=m->harm;u->cp=0;if(u->b!=0){u->b=0;memcpy(u->w,u->w0,sizeof u->w);}cur[s]=*m;has[s]=1;losses(u,p,h,m->palm,0,0);u->press=0;u->tick=0;u->phase=!m->legato;
     if(m->legato)for(int j=0;j<u->n;j++)u->vy[j]+=2/(u->mu*u->L)*.0035*m->force*sin(u->k[j]*(u->L-.012))*exp(-sq(u->k[j]*.004));   /* the finger lands */
     u->pd=0;u->rel=1;
     double ang=m->ang>0?m->ang:p[PF_HAND_ANGLE],c=0;for(int j=0;j<u->n;j++){u->gp[j]=sin(u->k[j]*pos)*sinc(.5*u->k[j]*p[PF_HAND_PKW]);c+=u->gp[j]*(u->qx[j]*cos(ang)+u->qy[j]*sin(ang));}u->pd=c;next[s]++;}
   }
   if(!has[s])continue;
   if(cur[s].cn&&!(i&31)){const double*c=H->curve+2*cur[s].c0;double x=t-cur[s].t;while(u->cp<cur[s].cn-2&&c[2*u->cp+2]<x)u->cp++;c+=2*u->cp;
    double f=fmax(0,fmin(1,(x-c[0])/(c[2]-c[0]+1e-9))),b=c[1]+f*(c[3]-c[1]);if(fabs(b-u->b)>.002){double r=exp2(b/12);u->b=b;for(int j=0;j<u->n;j++)u->w[j]=u->w0[j]*r;double dm=u->damp;losses(u,p,h,cur[s].palm,dm+(b<0&&cur[s].palm<.6?-b*cur[s].hold:0),u->press*u->press*(3-2*u->press));u->damp=dm;}}
   if(t>cur[s].end&&u->damp==0)losses(u,p,h,cur[s].palm,p[PF_HAND_STOP],u->press);
   if(p[PF_HAND_CLAMP]>0&&cur[s].palm>.6&&u->press<1&&t>cur[s].t+p[PF_HAND_CTIME]+cur[s].hold&&++u->tick>=48){u->tick=0;u->press=fmin(1,(t-cur[s].t-p[PF_HAND_CTIME]-cur[s].hold)/p[PF_HAND_CRAMP]);losses(u,p,h,cur[s].palm,u->damp,u->press*u->press*(3-2*u->press));}
   int n=u->n;double S2=0;for(int j=0;j<n;j++)S2+=sq(u->k[j])*(sq(u->qx[j])+sq(u->qy[j]));
   if(u->damp>0&&!u->phase&&S2<1e-13){has[s]=0;memset(u->qx,0,sizeof u->qx);memset(u->qy,0,sizeof u->qy);memset(u->vx,0,sizeof u->vx);memset(u->vy,0,sizeof u->vy);u->env=u->lpv=0;continue;}
   if(!(S2<4)){memset(u->qx,0,sizeof u->qx);memset(u->qy,0,sizeof u->qy);memset(u->vx,0,sizeof u->vx);memset(u->vy,0,sizeof u->vy);u->env=u->lpv=0;u->phase=0;S2=0;}   /* safety net: no real string is ever this steep */
   double kt=-u->kc*S2*h;double im=2*h/(u->mu*u->L);
   double fpx=0,fpy=0;
   if(u->phase){double ang=cur[s].ang>0?cur[s].ang:p[PF_HAND_ANGLE],ca=cos(ang),sa=sin(ang),qx=0,qy=0,vx=0,vy=0;
    for(int j=0;j<n;j++){qx+=u->gp[j]*u->qx[j];qy+=u->gp[j]*u->qy[j];vx+=u->gp[j]*u->vx[j];vy+=u->gp[j]*u->vy[j];}
    double sp=p[PF_HAND_SPEED]*(.55+.45*cur[s].force);
    u->pd+=sp*h;double F=p[PF_HAND_PKK]*(u->pd-(qx*ca+qy*sa))+p[PF_HAND_PKR]*(sp-(vx*ca+vy*sa));if(F<0)F=0;
    /* the tip rides over the windings: a force texture that grows with load and sliding */
    if(s>=3)F*=1+p[PF_HAND_SCRAPE]*noise;
    double Fm=p[PF_HAND_SLIP]*cur[s].force;
    if(u->phase==1&&F>Fm){u->phase=2;u->F0=Fm;}
    if(u->phase==2){u->rel-=h/p[PF_HAND_TREL];if(u->rel<=0){u->phase=0;F=0;}else F=u->F0*u->rel*u->rel*(3-2*u->rel)*(1+p[PF_HAND_SCRAPE]*noise);}
    double Fn=-p[PF_HAND_PKR]*.5*(-vx*sa+vy*ca)*(u->phase?u->rel:0);
    fpx=F*ca-Fn*sa;fpy=F*sa+Fn*ca;
   }
   double ff[PF_HAND_FRETS];int any=0;
   for(int k=0;k<u->nf;k++){double q=0;const double*g=u->gf[k];for(int j=0;j<n;j++)q+=g[j]*u->qy[j];ff[k]=0;double d=q-u->gap[k];
    if(d>0){double v=0;for(int j=0;j<n;j++)v+=g[j]*u->vy[j];double ks=p[PF_HAND_FRK]*sqrt(d/1e-4),F=ks*d*(1+p[PF_HAND_FRR]*v)/(1+3*ks*(h+p[PF_HAND_FRR]*d)*im*u->g2[k]);   /* thin strings: semi-implicit */
     if(F>0){ff[k]=F;any=1;}}}
      for(int j=0;j<n;j++){double k2=sq(u->k[j]);
    u->vx[j]+=im*fpx*u->gp[j]+kt*k2*u->qx[j];u->vy[j]+=im*fpy*u->gp[j]+kt*k2*u->qy[j];}
   if(any)for(int k=0;k<u->nf;k++)if(ff[k]>0)for(int j=0;j<n;j++)u->vy[j]-=im*ff[k]*u->gf[k][j];
   double pq=0,pv=0,xv=0,xq=0;
   for(int j=0;j<n;j++){double w2=sq(u->w[j]);double q=u->qx[j],v=u->vx[j];u->qx[j]=u->c[j]*q+u->s1[j]*v;u->vx[j]=u->s2[j]*v-w2*u->s1[j]*q;
    q=u->qy[j];v=u->vy[j];u->qy[j]=u->c[j]*q+u->s1[j]*v;u->vy[j]=u->s2[j]*v-w2*u->s1[j]*q;
    pq+=u->gu[j]*u->qy[j];pv+=u->gu[j]*u->vy[j];xq+=u->gu[j]*u->qx[j];xv+=u->gu[j]*u->vx[j];}
   /* magnetic pickup: flux grows faster than linearly as the string approaches (away from the frets = -y) */
   double b=p[PF_HAND_PUNL];double g=1/sq(sq(1+fmax(-.7,fmin(3,b*pq*.5))));
   double o=pv*g+p[PF_HAND_PUXP]*xv+b*.35*2*xq*xv;
   if(p[PF_HAND_RATTLE]>0){u->lpv+=.026*(pv-u->lpv);double hv=fabs(pv-u->lpv);u->env+=(hv-u->env)*(hv>u->env?.02:.0012);o+=p[PF_HAND_RATTLE]*(u->palm>0?1:p[PF_HAND_LIFTNOISE])*rnoise*pow(u->env/.6,p[PF_HAND_RTAU])*.6;}
   y+=o;}
  H->i++;return y;
}
void pf_hand_defaults(double p[PF_HAND_NPAR])
{
 static const float d[PF_HAND_NPAR]={2751,0.007297,958.7,0.2385,0.0813,0.05,0.004805,3881,0.1307,0.7403,10.4,5.28e-05,0.4,0.2597,0.002394,2.357e+04,0.8467,0.03,1,4.035,45,0.05311,0.009,6.716,0.03908,3.979,1.4,4.629,0.03,0.01,0.2};
 for(int i=0;i<PF_HAND_NPAR;i++)p[i]=d[i];
}
void pf_hand_init(pf_hand*H,double sr_out,unsigned seed)
{
 memset(H,0,sizeof*H);H->sr=2*sr_out;H->rng=seed*7919u+13;pf_hand_defaults(H->p);memcpy(H->open,opens,sizeof opens);
 double sum=0;for(int i=0;i<PF_HAND_TAPS;i++){double x=(i-PF_HAND_TAPS/2+.5)*.46,u=(i+.5)/PF_HAND_TAPS;sum+=H->fir[i]=sinc(PI*x)*(.42-.5*cos(2*PI*u)+.08*cos(4*PI*u));}
 for(int i=0;i<PF_HAND_TAPS;i++)H->fir[i]/=sum;
}
void pf_hand_load(pf_hand*H,const pf_hand_note*n,int nn,const double*curve)
{
 H->notes=n;H->nn=nn;H->curve=curve;H->i=0;memset(H->next,0,sizeof H->next);memset(H->has,0,sizeof H->has);memset(H->s,0,sizeof H->s);memset(H->z,0,sizeof H->z);H->zi=0;
}
void pf_hand_render(pf_hand*H,float*out,int n)
{
 for(int i=0;i<n;i++){
  for(int k=0;k<2;k++){H->zi=H->zi?H->zi-1:PF_HAND_TAPS-1;H->z[H->zi]=H->z[H->zi+PF_HAND_TAPS]=tick(H);}
  double y=0;const double*z=H->z+H->zi;for(int j=0;j<PF_HAND_TAPS;j++)y+=H->fir[j]*z[j];
  y*=.404;double a=fabs(y);if(a>16)y=copysign(16+8*tanh((a-16)/8),y);   /* a string about to touch the pickup; riffs stay under 14 */
  out[i]=(float)y;}
}
