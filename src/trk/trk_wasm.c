/* PFTracker for the browser: the song goes in as its text, audio and a flat float status come out. */
#include "trk.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define X(n) __attribute__((export_name("trkw_" #n)))
static trk_song SG[2]; static int cur; static trk_engine E; static float buf[2*4096], st[9+TRK_CH*3+TRK_CH*TRK_SCOPE]; static char err[160], info[1<<15];
X(alloc) void *w_alloc(int n) { return malloc(n); }
X(free) void w_free(void *p) { free(p); }
X(init) void w_init(double sr) { trk_song_init(&SG[0]); trk_init(&E,sr); }
X(song) int w_song(const char *t) { if(trk_song_load(&SG[!cur],t,err,sizeof err)) return -1; cur=!cur; trk_setup(&E,&SG[cur]); if(SG[cur].bpm!=SG[!cur].bpm) E.bpm=SG[cur].bpm; if(!E.mode) { E.bpm=SG[cur].bpm; E.speed=SG[cur].speed; } if(E.ord>=SG[cur].n_ord) E.ord=0; return 0; }
X(sample) float *w_sample(int k, int n, double sr, int grid) {   /* room for a recording, left then right; filled in by the page before the next block. n 0: none */
    static float *mem[PF_NSAMPLES+1]; if(k<1||k>PF_NSAMPLES) return 0; pf_samples[k]=(pf_sample){0}; free(mem[k]); mem[k]=0; if(n<1||!(mem[k]=calloc(4*(size_t)n,sizeof(float)))) return 0; pf_samples[k]=(pf_sample){mem[k],mem[k]+n,n,sr,grid,mem[k]+2*n,mem[k]+3*n}; return mem[k];
}
X(cut) void w_cut(int k) { if(k>0&&k<=PF_NSAMPLES&&pf_samples[k].n) pf_turntable_cut(&pf_samples[k]); }   /* after filling it in */
X(error) const char *w_error(void) { return err; }
X(param) void w_param(int i, int p, float v) { if(i>0&&i<=TRK_INST&&SG[cur].inst[i].kind&&p>=0&&p<TRK_KINDS[SG[cur].inst[i].kind-1].npar) SG[cur].inst[i].p[p]=v; }
X(play) void w_play(int mode, int ord, int pat, int row, int once) { E.stop_at_end=once; trk_play(&E,&SG[cur],mode,ord,pat,row); }
X(stop) void w_stop(void) { trk_stop(&E,&SG[cur]); for(int i=0;i<TRK_KEYS;i++) if(E.key[i].on) trk_key(&E,&SG[cur],E.key[i].inst,E.keynote[i],0); }
X(key) void w_key(int i, int note, float vel) { trk_key(&E,&SG[cur],i,note,vel); }
X(hand) void w_hand(int i, int held, float speed) { trk_hand(&E,i,held,speed); }
X(row) void w_row(int pat, int row) { trk_row(&E,&SG[cur],pat,row); }
X(mute) void w_mute(int mask) { for(int c=0;c<TRK_CH;c++) E.ch[c].muted=mask>>c&1; }
X(render) float *w_render(int n) { if(n>4096) n=4096; trk_render(&E,&SG[cur],buf,n); return buf; }
X(status) float *w_status(void) {
    float h[9]={(float)E.st.playing,(float)E.st.order,(float)E.st.pattern,(float)E.st.row,(float)E.st.nch,(float)E.st.cpu_voices,E.st.peak[0],E.st.peak[1],(float)E.st.loops}, *p=st; memcpy(p,h,sizeof h); p+=9;
    for(int c=0;c<TRK_CH;c++) *p++=E.st.level[c]; for(int c=0;c<TRK_CH;c++) *p++=(float)E.st.inst[c]; for(int c=0;c<TRK_CH;c++) *p++=E.st.note[c]; for(int c=0;c<TRK_CH;c++) for(int i=0;i<TRK_SCOPE;i++) *p++=E.st.scope[c][(E.sp+i)%TRK_SCOPE]; return st;
}
X(kinds) const char *w_kinds(void) {   /* the instrument kinds and their controls, as JSON */
    char *o=info, *z=info+sizeof info; o+=snprintf(o,z-o,"["); for(int k=0;k<TRK_NKINDS;k++) { const trk_kind *K=&TRK_KINDS[k]; o+=snprintf(o,z-o,"%s{\"id\":\"%s\",\"label\":\"%s\",\"par\":[",k?",":"",K->id,K->label);
        for(int i=0;i<K->npar;i++) { const pf_param *p=&K->par[i]; o+=snprintf(o,z-o,"%s[\"%s\",\"%s\",%g,%g,%g,\"%s\",%d]",i?",":"",p->name,p->group,p->lo,p->hi,p->def,p->choices?p->choices:"",p->curve); } o+=snprintf(o,z-o,"]}"); } snprintf(o,z-o,"]"); return info;
}
