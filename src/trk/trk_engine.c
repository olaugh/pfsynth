/* The player: rows into ticks, effects, voices, and the shared chorus, ping-pong delay, reverb and ducking. */
#include "trk.h"
#include <math.h>
#include <string.h>
#define BLK 64
#define DLN (1<<18)
static float cl(float x, float a, float b) { return x<a?a:x>b?b:x; }
static float amp(float db) { return powf(10,db/20); }
static const trk_kind *kind_of(const trk_song *s, int i) { int k=i>0&&i<=TRK_INST?s->inst[i].kind:0; return k?&TRK_KINDS[k-1]:0; }
static const float *mix_of(const trk_song *s, int i) { return s->inst[i].p+TRK_KINDS[s->inst[i].kind-1].npar-PC_N; }
void trk_setup(trk_engine *e, const trk_song *s) { pf_reverb_set(&e->rv,s->rv_size,s->rv_damp,1); e->rv.dry=0; }
void trk_init(trk_engine *e, double sr) { memset(e,0,sizeof *e); e->sr=sr; e->rng=1; pf_reverb_init(&e->rv,sr); pf_reverb_set(&e->rv,.7,.4,1); e->rv.dry=0; e->bpm=130; e->speed=6; e->dlen=20000; }
static void chan_reset(trk_chan *c) { trk_voice v[TRK_TAILS]; int mute=c->muted; memcpy(v,c->v,sizeof v); memset(c,0,sizeof *c); c->muted=mute; memcpy(c->v,v,sizeof v); c->vol=c->v0=TRK_VOL; c->gz=1; c->res=-1; c->cur=-1; c->delay=c->cut=-1; c->send_d=c->send_r=-1; c->time=1; c->kill=1; }
static void let_go(const trk_song *s, trk_voice *v) { if(v->on) { const trk_kind *K=&TRK_KINDS[v->kind-1]; if(K->release) K->release(v,s->inst[v->inst].p); } }
static void all_off(trk_engine *e, const trk_song *s) { for(int c=0;c<TRK_CH;c++) for(int i=0;i<TRK_TAILS;i++) let_go(s,&e->ch[c].v[i]); }
void trk_stop(trk_engine *e, const trk_song *s) { e->mode=0; e->st.playing=0; all_off(e,s); }
void trk_play(trk_engine *e, const trk_song *s, int mode, int ord, int pat, int row) {
    all_off(e,s); for(int c=0;c<TRK_CH;c++) chan_reset(&e->ch[c]);
    e->mode=mode; e->ord=ord>=0&&ord<s->n_ord?ord:0; e->pat=mode==1?s->ord[e->ord]:pat; e->row=row<s->pat[e->pat].rows?row:0; e->tick=0; e->nord=e->nrow=-1; e->left=0; e->bpm=s->bpm; e->speed=s->speed; e->looped=0;
}
static double row_sec(const trk_engine *e, const trk_song *s) { return 60./(e->bpm*s->lpb); }
static double tick_len(const trk_engine *e, const trk_song *s) { double r=row_sec(e,s)*(e->row&1?1-s->swing*.5:1+s->swing*.5); return r*e->sr/e->speed; }
static void trigger(trk_engine *e, const trk_song *s, trk_voice *v, int inst, trk_start *st) {
    const trk_kind *K=kind_of(s,inst); if(!K) return; if(v->kind!=s->inst[inst].kind||!v->on||!K->mono) memset(v,0,sizeof *v);
    for(int c=0;c<TRK_CH&&K->choke;c++) for(int i=0;i<TRK_TAILS;i++) { trk_voice *w=&e->ch[c].v[i]; if(w->on&&w!=v&&w->kind==s->inst[inst].kind) K->choke(w,s->inst[w->inst].p,s->inst[inst].p); }
    v->held=0; v->time=1; st->sr=e->sr; st->seed=e->rng=e->rng*1664525u+1013904223u; v->kind=s->inst[inst].kind; v->inst=inst; v->serial=++e->serial; K->start(v,s->inst[inst].p,st); v->on=1;
    if(K->kick&&K->par==PF_DRUM_PARAMS&&s->inst[inst].p[PD_TYPE]==0) e->ducktgt=1;
}
static const trk_cell *next_cell(const trk_engine *e, const trk_song *s, int c) {
    int r=e->row+1, p=e->pat; if(r>=s->pat[p].rows) { r=0; if(e->mode==1) p=s->ord[e->ord+1<s->n_ord?e->ord+1:s->restart]; } return &s->pat[p].c[r][c];
}
static int has(const trk_cell *k, int f) { return k->fx[0]==f||k->fx[1]==f; }
static void strike(trk_engine *e, const trk_song *s, int ci, const trk_cell *k) {   /* the cell's note, now */
    trk_chan *c=&e->ch[ci]; if(k->inst) c->inst=k->inst;
    if(k->note==TRK_CUT) { for(int i=0;i<TRK_TAILS;i++) c->v[i].on=0; return; } if(k->note==TRK_OFF) { if(c->cur>=0) let_go(s,&c->v[c->cur]); return; }
    if(k->vol!=255) c->vol=k->vol/64.f; else if(k->note&&k->inst) c->vol=TRK_VOL;
    const trk_kind *K=kind_of(s,c->inst); if(!k->note||!K) return;
    float note=k->note-1, from=c->cur>=0?c->note:-1; const trk_cell *nx=next_cell(e,s,ci); int hold=nx->note&&nx->note<TRK_CUT&&has(nx,'3'), old=c->cur;
    trk_start st={note,c->vol,from,0,hold?0:row_sec(e,s),0,0,0}; for(int f=0;f<2;f++) { if(k->fx[f]=='O') st.off=k->par[f]/256.f; if(k->fx[f]=='E') st.back=k->par[f]; } st.row=row_sec(e,s); if(!has(k,'H')) c->held=0; c->note=c->target=note; c->bend=0; c->v0=c->vol>.01f?c->vol:.01f; c->gz=1; c->vph=0;
    if(has(k,'3')&&old>=0&&c->v[old].on&&c->v[old].inst==c->inst&&K->legato) { st.sr=e->sr; K->legato(&c->v[old],s->inst[c->inst].p,&st); return; }
    int i=old; if(!(K->mono&&old>=0&&c->v[old].inst==c->inst)) { if(old>=0) let_go(s,&c->v[old]); i=0; for(int j=0;j<TRK_TAILS;j++) { if(!c->v[j].on) { i=j; break; } if(c->v[j].serial<c->v[i].serial) i=j; } }
    c->cur=i; trigger(e,s,&c->v[i],c->inst,&st);
}
static void row_start(trk_engine *e, const trk_song *s, int only) {   /* tick 0 */
    const trk_pattern *P=&s->pat[e->pat];
    for(int ci=0;ci<s->nch;ci++) {
        if(only>=0&&only!=ci) continue; trk_chan *c=&e->ch[ci]; trk_cell k=P->c[e->row][ci]; int skip=0;
        c->arp1=c->arp2=0; c->slide=c->glide=c->vslide=c->cut_slide=0; c->vib_d=0; c->retrig=0; c->delay=c->cut=-1;
        for(int f=0;f<2;f++) {
            int x=k.fx[f], v=k.par[f], hi=v>>4, lo=v&15; if(!x) continue;
            if(strchr("1234AXR",x)) { if(v) c->mem[x]=(unsigned char)v; else v=c->mem[x]; hi=v>>4; lo=v&15; }
            switch(x) {
            case '0': c->arp1=(float)hi; c->arp2=(float)lo; break;
            case '1': c->slide=v/16.f; break; case '2': c->slide=-v/16.f; break; case '3': c->glide=v/16.f; break;
            case '4': c->vib_r=(float)hi; c->vib_d=lo/8.f; break;
            case '8': c->pan=(v-128)/128.f; break; case 'A': c->vslide=(hi-lo)/64.f; break;
            case 'B': if(only<0) { e->nord=v; if(e->nrow<0) e->nrow=0; } break; case 'D': if(only<0) { e->nrow=v; if(e->nord<0) e->nord=e->ord+1; } break;
            case 'F': if(v>0&&v<32) e->speed=v; else if(v>=32) e->bpm=(float)v; break;
            case 'Z': c->cut_oct=(v-128)/32.f; break; case 'X': c->cut_slide=(hi-lo)/32.f; break; case 'Y': c->res=v/255.f; break;
            case 'G': c->k_on=hi; c->k_off=lo; c->k_at=0; break;
            case 'H': c->held=v>0; c->hand=(v-128)/32.f; break; case 'T': c->time=powf(2,(v-128)/32.f); break;
            case 'W': c->send_d=v/255.f; break; case 'V': c->send_r=v/255.f; break;
            case 'S': c->delay=v; skip=v>0; break; case 'K': c->cut=v; break; case 'R': c->retrig=v; break;
            case 'P': { e->rng=e->rng*1664525u+1013904223u; if((e->rng>>24)>=(unsigned)v) { k.note=0; k.inst=0; } } break;
            }
        }
        if(skip) { c->pend=k; } else strike(e,s,ci,&k);
    }
}
static void tick_fx(trk_engine *e, const trk_song *s) {
    for(int ci=0;ci<s->nch;ci++) {
        trk_chan *c=&e->ch[ci]; int t=e->tick;
        if(t>0) {
            if(c->delay==t) strike(e,s,ci,&c->pend);
            c->bend+=c->slide; c->vol=cl(c->vol+c->vslide,0,1); c->cut_oct=cl(c->cut_oct+c->cut_slide,-5,5);
            if(c->retrig>0&&t%c->retrig==0&&c->cur>=0) { trk_cell k={(unsigned char)(c->note+1),0,255,{0,0},{0,0}}; strike(e,s,ci,&k); }
        }
        if(t>0||e->row>0) c->k_at++; if(c->cut==t&&c->cur>=0) let_go(s,&c->v[c->cur]);
    }
}
static void advance(trk_engine *e, const trk_song *s) {
    if(++e->tick<e->speed) return; e->tick=0; int next=e->row+1;
    if(e->nrow>=0) {
        if(e->mode==1) { int o=e->nord; if(o>=s->n_ord) { o=s->restart; e->looped++; } else if(o<=e->ord) e->looped++; e->ord=o; e->pat=s->ord[o]; } else e->looped++;
        next=e->nrow<s->pat[e->pat].rows?e->nrow:0; e->nrow=e->nord=-1;
    } else if(next>=s->pat[e->pat].rows) { next=0; if(e->mode==1) { if(++e->ord>=s->n_ord) { e->ord=s->restart; e->looped++; } e->pat=s->ord[e->ord]; } else e->looped++; }
    e->row=next;
}
void trk_key(trk_engine *e, const trk_song *s, int inst, int note, float vel) {
    if(vel<=0) { for(int i=0;i<TRK_KEYS;i++) if(e->key[i].on&&e->keynote[i]==note) let_go(s,&e->key[i]); return; }
    int b=0; const trk_kind *K=kind_of(s,inst); if(!K) return; for(int i=0;i<TRK_KEYS;i++) { if(!e->key[i].on) { b=i; break; } if(e->key[i].serial<e->key[b].serial) b=i; }
    trk_start st={(float)note,vel,-1,0,0,0,0,0,row_sec(e,s)}; if(K->mono) for(int i=0;i<TRK_KEYS;i++) if(e->key[i].on&&e->key[i].inst==inst) b=i;
    e->keynote[b]=note; trigger(e,s,&e->key[b],inst,&st);
}
void trk_row(trk_engine *e, const trk_song *s, int pat, int row) { if(e->mode) return; e->pat=pat; e->row=row; e->tick=0; e->bpm=s->bpm; e->speed=s->speed; row_start(e,s,-1); e->nord=e->nrow=-1; for(int c=0;c<TRK_CH;c++) if(e->ch[c].delay>0) strike(e,s,c,&e->ch[c].pend); }
void trk_hand(trk_engine *e, int inst, int held, float speed) { for(int i=0;i<TRK_KEYS;i++) if(e->key[i].on&&e->key[i].inst==inst) { e->key[i].held=held; e->key[i].hand=speed; } }
static float sat(float x) { float a=fabsf(x); return a<.7f?x:(x<0?-1:1)*(.7f+.29f*tanhf((a-.7f)/.29f)); }

static void block(trk_engine *e, const trk_song *s, float *out, int n) {
    float L[BLK]={0}, R[BLK]={0}, C[BLK]={0}, D[BLK]={0}, V[2][BLK]={{0}}, duck[BLK]; int voices=0;
    float up=1-expf(-1/(.0015f*(float)e->sr)), dn=1-expf(-1/(.13f*(float)e->sr)); for(int i=0;i<n;i++) { if(e->ducktgt>0) { e->duck+=(1.02f-e->duck)*up; if(e->duck>=1) { e->duck=1; e->ducktgt=0; } } else e->duck-=e->duck*dn; duck[i]=e->duck; }
    for(int ci=0;ci<TRK_CH+1;ci++) {
        trk_chan *c=ci<TRK_CH?&e->ch[ci]:0; float pk=0;
        float bend=0; if(c) {
            if(e->mode&&(c->arp1>0||c->arp2>0)) { int a=e->tick%3; bend+=a==1?c->arp1:a==2?c->arp2:0; }
            if(c->vib_d>0) { c->vph+=c->vib_r*.9*n/e->sr; bend+=c->vib_d*sinf(6.2831853f*(float)c->vph); }
            bend+=c->bend;
        }
        float sc[BLK], g0=c?c->gz:1, g1=c?c->vol/c->v0:1, kl=c?c->kill:1, kt=c&&e->mode&&c->k_off&&c->k_at%(c->k_on+c->k_off)>=c->k_on?0:1, ks=1-expf(-1/(.0007f*(float)e->sr)); memset(sc,0,sizeof sc); if(c) c->gz=g1;
        for(int i=0;i<(c?TRK_TAILS:TRK_KEYS);i++) {
            trk_voice *v=c?&c->v[i]:&e->key[i]; if(!v->on) continue; if(!kind_of(s,v->inst)||s->inst[v->inst].kind!=v->kind) { v->on=0; continue; }
            const float *p=s->inst[v->inst].p, *m=mix_of(s,v->inst); float a[BLK]={0}, b[BLK]={0}; int cur=c&&i==c->cur; voices++;
            if(c) { v->held=cur&&c->held; v->hand=c->hand; v->time=c->time; }
            TRK_KINDS[v->kind-1].run(v,p,cur?bend:0,c?c->cut_oct:0,cur?c->res:-1,a,b,n);
            int bad=0; for(int j=0;j<n;j++) if(!(fabsf(a[j])<1e4f&&fabsf(b[j])<1e4f)) bad=1;
            if(bad) { v->on=0; continue; }   /* one broken voice must not reach the shared delay and reverb */
            float g=amp(m[PC_LEVEL])*(c&&c->muted?0:1), pn=cl(m[PC_PAN]+(c?c->pan:0),-1,1), gl=g*(pn>0?1-pn:1), gr=g*(pn<0?1+pn:1);
            float sd=c&&c->send_d>=0?c->send_d:m[PC_DELAY], sr=c&&c->send_r>=0?c->send_r:m[PC_REVERB], dk=m[PC_DUCK];
            float kk=kl; for(int j=0;j<n;j++) { kk+=(kt-kk)*ks; float d=(1-dk*duck[j])*kk*(cur?g0+(g1-g0)*(j+1)/n:1), x=a[j]*gl*d, y=b[j]*gr*d; L[j]+=x; R[j]+=y; C[j]+=(x+y)*m[PC_CHORUS]; D[j]+=(x+y)*sd*.5f; V[0][j]+=x*sr; V[1][j]+=y*sr; sc[j]+=.5f*(x+y); }
        }
        if(c) { for(int j=0;j<n;j++) kl+=(kt-kl)*ks; c->kill=kl; for(int j=0;j<n;j++) { float q=fabsf(sc[j]); if(q>pk) pk=q; } e->st.level[ci]=pk>e->st.level[ci]?pk:e->st.level[ci]*.93f; for(int j=0;j<n;j+=8) e->st.scope[ci][(e->sp+j/8)%TRK_SCOPE]=sc[j]; e->st.inst[ci]=c->cur>=0&&c->v[c->cur].on?c->v[c->cur].inst:0; e->st.note[ci]=c->note+bend; }
    }
    e->sp=(e->sp+(n+7)/8)%TRK_SCOPE; e->st.cpu_voices=voices;
    float want=(float)(s->dl_rows*row_sec(e,s)*e->sr); if(want>DLN-4) want=DLN-4; float lpk=1-expf(-6.2831853f*(700*powf(2,4.3f*s->dl_tone))/(float)e->sr), hpk=1-expf(-6.2831853f*180/(float)e->sr), ma=amp(s->master);
    for(int i=0;i<n;i++) {
        e->dlen+=(want-e->dlen)*(fabsf(want-e->dlen)>2000?1:.0006f); float t[2]; float rd=e->dp-e->dlen; while(rd<0) rd+=DLN; int i0=(int)rd; float f=rd-i0; for(int k=0;k<2;k++) { float x=e->dl[k][i0&(DLN-1)]*(1-f)+e->dl[k][(i0+1)&(DLN-1)]*f; e->dz[k]+=(x-e->dz[k])*lpk; e->dh[k]+=(e->dz[k]-e->dh[k])*hpk; t[k]=e->dz[k]-e->dh[k]; }
        e->dl[0][e->dp]=D[i]+t[1]*s->dl_fb; e->dl[1][e->dp]=t[0]*(s->dl_fb>.05f?1:0); e->dp=(e->dp+1)&(DLN-1);   /* in on the left, then side to side */
        V[0][i]+=t[0]*.12f; V[1][i]+=t[1]*.12f;
        e->cb[0][e->cp]=C[i]; e->cph+=s->ch_rate/e->sr; if(e->cph>=1) e->cph-=1; float ch[2];
        for(int k=0;k<2;k++) { float dly=(float)e->sr*(.0095f+.0032f*sinf(6.2831853f*((float)e->cph+k*.5f))), q=e->cp-dly; while(q<0) q+=4096; int a=(int)q; float w=q-a; ch[k]=e->cb[0][a&4095]*(1-w)+e->cb[0][(a+1)&4095]*w; } e->cp=(e->cp+1)&4095;
        double rl=0, rr=0; pf_reverb_tick(&e->rv,V[0][i],V[1][i],&rl,&rr);
        float l=(L[i]+t[0]+.45f*ch[0]+(float)rl)*ma, r=(R[i]+t[1]+.45f*ch[1]+(float)rr)*ma; out[2*i]=l=sat(l); out[2*i+1]=r=sat(r);
        e->st.peak[0]=fmaxf(e->st.peak[0]*.99995f,fabsf(l)); e->st.peak[1]=fmaxf(e->st.peak[1]*.99995f,fabsf(r));
    }
}
void trk_render(trk_engine *e, const trk_song *s, float *out, int frames) {
    while(frames>0) {
        if(e->mode&&e->left<1) {
            if(e->tick==0) { if(e->stop_at_end&&e->looped) { trk_stop(e,s); continue; } if(e->pat>=TRK_PATS||e->row>=s->pat[e->pat].rows) e->row=0; row_start(e,s,-1); e->st.order=e->ord; e->st.pattern=e->pat; e->st.row=e->row; }
            tick_fx(e,s); e->left+=tick_len(e,s); advance(e,s);
        }
        int n=frames<BLK?frames:BLK; if(e->mode&&n>(int)e->left) n=(int)e->left; if(n<1) n=1; block(e,s,out,n); out+=2*n; frames-=n; if(e->mode) e->left-=n;
    }
    e->st.playing=e->mode; e->st.loops=e->looped; e->st.nch=s->nch;
}
