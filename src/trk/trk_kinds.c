#include "trk.h"
#include <string.h>
/* ---- synth */
static void s_start(trk_voice *v, const float *p, const trk_start *s) { pf_synth_start(&v->u.synth,p,s->sr,s->note,s->vel,s->seed,s->from); }
static void s_legato(trk_voice *v, const float *p, const trk_start *s) { (void)p; pf_synth_legato(&v->u.synth,s->note); }
static void s_release(trk_voice *v, const float *p) { (void)p; pf_synth_release(&v->u.synth); }
static void s_run(trk_voice *v, const float *p, float bend, float cut, float res, float *L, float *R, int n) { pf_synth_voice *u=&v->u.synth; u->bend=bend; u->cutmod=cut; u->res=res; pf_synth_run(u,p,L,R,n); v->on=u->on; }
/* ---- 303 */
static void a_start(trk_voice *v, const float *p, const trk_start *s) { pf_acid_start(&v->u.acid,p,s->sr,s->note,s->vel,p[PA_GATE]>=.995f?0:s->step*p[PA_GATE]); }
static void a_legato(trk_voice *v, const float *p, const trk_start *s) { pf_acid_legato(&v->u.acid,s->note,s->vel,p[PA_GATE]>=.995f?0:s->step*p[PA_GATE]); }
static void a_release(trk_voice *v, const float *p) { (void)p; pf_acid_release(&v->u.acid); }
static void a_run(trk_voice *v, const float *p, float bend, float cut, float res, float *L, float *R, int n) {
    float m[512]; memset(m,0,n*sizeof(float)); v->u.acid.bend=bend; v->u.acid.cutmod=cut; v->u.acid.res=res; pf_acid_run(&v->u.acid,p,m,n); for(int i=0;i<n;i++) { L[i]+=m[i]; R[i]+=m[i]; } v->on=v->u.acid.on;
}
/* ---- drum machine */
static void d_start(trk_voice *v, const float *p, const trk_start *s) { (void)p; pf_drum_start(&v->u.drum,s->sr,s->note,s->vel,s->seed); }
static void d_choke(trk_voice *v, const float *p, const float *q) { int a=(int)p[PD_TYPE], b=(int)q[PD_TYPE]; if(a==4&&(b==3||b==4)) v->u.drum.choke*=.999f; }
static void d_run(trk_voice *v, const float *p, float bend, float cut, float res, float *L, float *R, int n) {
    float m[512]; (void)bend; (void)cut; (void)res; memset(m,0,n*sizeof(float)); pf_drum_run(&v->u.drum,p,m,n); for(int i=0;i<n;i++) { L[i]+=m[i]; R[i]+=m[i]; } v->on=v->u.drum.on;
}
/* ---- sampler */
static void m_start(trk_voice *v, const float *p, const trk_start *s) { pf_sampler_start(&v->u.smp,p,s->sr,s->note,s->vel,s->off,s->back>0); }
static void m_release(trk_voice *v, const float *p) { (void)p; pf_sampler_release(&v->u.smp); }
static void m_run(trk_voice *v, const float *p, float bend, float cut, float res, float *L, float *R, int n) { pf_sampler_voice *u=&v->u.smp; u->bend=bend; u->cutmod=cut; u->res=res; u->time=v->time; pf_sampler_run(u,p,L,R,n); v->on=u->on; }
/* ---- turntable */
static void t_start(trk_voice *v, const float *p, const trk_start *s) { pf_turntable_start(&v->u.deck,p,s->sr,s->note,s->vel,s->row,s->seed); if(s->back>0&&s->back<=PF_SCRATCH_N) v->u.deck.scratch=s->back; if(s->off>0&&v->u.deck.on) v->u.deck.pos=v->u.deck.cue=s->off*pf_samples[v->u.deck.slot].n; }
static void t_release(trk_voice *v, const float *p) { pf_turntable_release(&v->u.deck,p); }
static void t_run(trk_voice *v, const float *p, float bend, float cut, float res, float *L, float *R, int n) { pf_turntable_voice *u=&v->u.deck; u->bend=bend; u->cutmod=cut; u->res=res; u->held=v->held; u->hand=v->hand; pf_turntable_run(u,p,L,R,n); v->on=u->on; }
const trk_kind TRK_KINDS[]={
    {"synth","Synth",PF_SYNTH_PARAMS,PF_SYNTH_NPARAM,0,0,s_start,s_legato,s_release,0,s_run},
    {"303","Acid 303",PF_ACID_PARAMS,PF_ACID_NPARAM,1,0,a_start,a_legato,a_release,0,a_run},
    {"drum","Drum machine",PF_DRUM_PARAMS,PF_DRUM_NPARAM,0,1,d_start,0,0,d_choke,d_run},
    {"sampler","Sampler",PF_SAMPLER_PARAMS,PF_SAMPLER_NPARAM,0,0,m_start,0,m_release,0,m_run},
    {"turntable","Turntable",PF_TURNTABLE_PARAMS,PF_TURNTABLE_NPARAM,1,0,t_start,0,t_release,0,t_run},
};
const int TRK_NKINDS=(int)(sizeof TRK_KINDS/sizeof *TRK_KINDS);
