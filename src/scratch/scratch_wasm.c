/* The scratching studio's deck for the browser: one pf_turntable whose hand and fader are given a value a sample. */
#include "core/pf_turntable.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define X(n) __attribute__((export_name("sw_" #n)))
#define N 512
static pf_turntable_voice V; static float P[PF_TURNTABLE_NPARAM], path[N], gate[N], L[N], R[N], *mem; static double SR; static int op; static char info[1<<13];
X(init) void w_init(double sr) { SR=sr; for(int i=0;i<PF_TURNTABLE_NPARAM;i++) P[i]=PF_TURNTABLE_PARAMS[i].def; P[PT_SCRATCH]=0; P[PT_CRACKLE]=.12f; }
X(sample) float *w_sample(int n, double sr) { V.on=0; pf_samples[1]=(pf_sample){0}; free(mem); mem=calloc(4*(size_t)n,sizeof(float)); if(!mem) return 0; pf_samples[1]=(pf_sample){mem,mem+n,n,sr,0,mem+2*n,mem+3*n}; return mem; }
X(cut) void w_cut(void) { pf_turntable_cut(&pf_samples[1]); }
X(set) void w_set(int i, float v) { if(i>=0&&i<PF_TURNTABLE_NPARAM) P[i]=v; }
X(place) void w_place(double pos) { double w=V.w, f=V.fade; int on=V.on; if(!on) { pf_turntable_start(&V,P,SR,60,.75f,.1,7); w=0; f=0; } V.pos=V.cue+pos*pf_samples[1].sr; V.w=w; V.fade=(float)f; V.prev=-1e9; }
X(pos) double w_pos(void) { return V.on&&pf_samples[1].n?(V.pos-V.cue)/pf_samples[1].sr:0; }
X(speed) double w_speed(void) { return V.w; }
X(path) float *w_path(void) { return path; }
X(gate) float *w_gate(void) { return gate; }
X(left) float *w_left(void) { return L; }
X(right) float *w_right(void) { return R; }
X(run) void w_run(int n) { memset(L,0,sizeof L); memset(R,0,sizeof R); if(!pf_samples[1].n) return; double at=w_pos(); if(!V.on) w_place(at); V.path=path; V.gate=gate; pf_turntable_run(&V,P,L,R,n); if(!V.on) { double p=(V.pos-V.cue)/pf_samples[1].sr; V.on=1; (void)p; } }
X(hand) double w_hand(int m, double f, double t) { return pf_scratch_hand(m,f,t,&op); }
X(open) int w_open(void) { return op; }
X(params) const char *w_params(void) { char *o=info, *z=info+sizeof info; o+=snprintf(o,z-o,"["); for(int i=0;i<PF_TURNTABLE_NPARAM;i++) { const pf_param *p=&PF_TURNTABLE_PARAMS[i]; o+=snprintf(o,z-o,"%s[\"%s\",%g,%g,%g,\"%s\"]",i?",":"",p->name,p->lo,p->hi,p->def,p->choices?p->choices:""); } snprintf(o,z-o,"]"); return info; }
