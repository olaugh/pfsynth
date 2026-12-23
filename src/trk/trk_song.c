/* The song's text format: one item a line, made to be read, compared and edited by hand. See README.md. */
#include "trk.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void trk_song_init(trk_song *s) {
    memset(s,0,sizeof *s); strcpy(s->title,"untitled"); s->bpm=130; s->speed=6; s->lpb=4; s->nch=8; s->dl_rows=3; s->dl_fb=.45f; s->dl_tone=.6f; s->rv_size=.7f; s->rv_damp=.4f; s->ch_rate=.5f; s->master=0; s->n_ord=1;
    for(int p=0;p<TRK_PATS;p++) { s->pat[p].rows=64; for(int r=0;r<TRK_ROWS;r++) for(int c=0;c<TRK_CH;c++) s->pat[p].c[r][c].vol=255; }
}
static int note_of(const char *t) {   /* "C-4" "F#3" "===" "^^^" "..." -> code, -1 bad */
    static const char L[]="C D EF G A B"; if(!strcmp(t,"===")) return TRK_OFF; if(!strcmp(t,"^^^")) return TRK_CUT; if(!strcmp(t,"...")) return 0;
    const char *p=*t&&*t!=' '?strchr(L,*t):0; if(!p||(t[1]!='-'&&t[1]!='#')||t[2]<'0'||t[2]>'9') return -1;
    int m=(int)(p-L)+(t[1]=='#')+12*(t[2]-'0'+1); return m>127?-1:m+1;
}
static float cl(double x, double a, double b) { return (float)(x!=x?a:x<a?a:x>b?b:x); }
int trk_song_load(trk_song *s, const char *text, char *err, int cap) {
    int line=0, inst=0, pat=-1, part=0; char b[256]; trk_song_init(s); s->n_ord=0;
#define BAD(m) do { snprintf(err,cap,"line %d: %s",line,m); return -1; } while(0)
    while(*text) {
        int n=0; while(*text&&*text!='\n') { if(n<255) b[n++]=*text; text++; } if(*text) text++; b[n]=0; while(n&&(b[n-1]=='\r'||b[n-1]==' ')) b[--n]=0; line++;
        if(line==1) { if(strncmp(b,"PFTRACKER 1",11)) BAD("not a PFTracker song"); continue; }
        if(!n||b[0]=='#') continue;
        char k[32]; int at=0; double x,y,z;
        if(part&&b[0]==' ') continue; part=0;           /* a sampler's written part: the editor plays it, the engine gets the recording */
        if(b[0]==' '&&inst) {   /* a parameter: the last word is its value */
            char *v=strrchr(b,' '), *q=b; while(*q==' ') q++; if(v<=q) BAD("a parameter needs a value"); *v++=0; const trk_kind *K=&TRK_KINDS[s->inst[inst].kind-1];
            for(int i=0;i<K->npar;i++) if(!strcmp(K->par[i].name,q)) s->inst[inst].p[i]=cl(atof(v),K->par[i].lo,K->par[i].hi);
            continue;           /* a name this version lacks is passed over */
        }
        if(b[0]>='0'&&b[0]<='9'&&pat>=0) {   /* row channel note inst vol fx fx */
            int r,c,iv; char no[8],in[8],vo[8],f1[8],f2[8]; if(sscanf(b,"%d %d %7s %7s %7s %7s %7s",&r,&c,no,in,vo,f1,f2)!=7) BAD("a cell is: row channel note instrument volume effect effect");
            if(r<0||r>=s->pat[pat].rows||c<1||c>TRK_CH) BAD("row or channel out of range"); trk_cell *C=&s->pat[pat].c[r][c-1];
            iv=note_of(no); if(iv<0) BAD("bad note"); C->note=(unsigned char)iv; iv=in[0]=='.'?0:(int)strtol(in,0,16); if(iv<0||iv>TRK_INST) BAD("bad instrument"); C->inst=(unsigned char)iv; iv=vo[0]=='.'?255:(int)strtol(vo,0,16); C->vol=(unsigned char)(iv==255?255:iv<0?0:iv>64?64:iv);
            for(int e=0;e<2;e++) { char *f=e?f2:f1; if(f[0]=='.') continue; C->fx[e]=(unsigned char)(f[0]&127); C->par[e]=(unsigned char)strtol(f+1,0,16); }
            continue;
        }
        if(sscanf(b,"%31s%n",k,&at)<1) continue; char *a=b+at; while(*a==' ') a++; inst=0;
        if(!strcmp(k,"title")) snprintf(s->title,sizeof s->title,"%s",a);
        else if(!strcmp(k,"bpm")) s->bpm=cl(atof(a),20,400); else if(!strcmp(k,"speed")) s->speed=(int)cl(atof(a),1,31); else if(!strcmp(k,"beat")) s->lpb=(int)cl(atof(a),1,32);
        else if(!strcmp(k,"channels")) s->nch=(int)cl(atof(a),1,TRK_CH); else if(!strcmp(k,"swing")) s->swing=cl(atof(a),0,.75); else if(!strcmp(k,"master")) s->master=cl(atof(a),-40,12); else if(!strcmp(k,"chorus")) s->ch_rate=cl(atof(a),.05,8);
        else if(!strcmp(k,"delay")) { if(sscanf(a,"%lf %lf %lf",&x,&y,&z)!=3) BAD("delay: rows feedback tone"); s->dl_rows=cl(x,.25,32); s->dl_fb=cl(y,0,.95); s->dl_tone=cl(z,0,1); }
        else if(!strcmp(k,"reverb")) { if(sscanf(a,"%lf %lf",&x,&y)!=2) BAD("reverb: size damping"); s->rv_size=cl(x,0,1); s->rv_damp=cl(y,0,1); }
        else if(!strcmp(k,"restart")) s->restart=(int)cl(atof(a),0,TRK_ORD-1);
        else if(!strcmp(k,"order")) { char *e; for(;;) { long v=strtol(a,&e,10); if(e==a) break; a=e; if(v<0||v>=TRK_PATS) BAD("no such pattern"); if(s->n_ord<TRK_ORD) s->ord[s->n_ord++]=(unsigned char)v; } }
        else if(!strcmp(k,"inst")) {
            char id[16]; int num; if(sscanf(a,"%x %15s%n",&num,id,&at)<2||num<1||num>TRK_INST) BAD("inst: number kind name"); int q=-1; for(int i=0;i<TRK_NKINDS;i++) if(!strcmp(TRK_KINDS[i].id,id)) q=i;
            if(q<0) BAD("this version has no such kind of instrument"); a+=at; while(*a==' ') a++; inst=num; trk_inst *I=&s->inst[num]; I->kind=q+1; snprintf(I->name,sizeof I->name,"%s",a); for(int i=0;i<TRK_KINDS[q].npar;i++) I->p[i]=TRK_KINDS[q].par[i].def;
        }
        else if(!strcmp(k,"pattern")) { int r; if(sscanf(a,"%d %d",&pat,&r)!=2||pat<0||pat>=TRK_PATS||r<1||r>TRK_ROWS) BAD("pattern: number rows"); s->pat[pat].rows=r; }
        else if(!strcmp(k,"part")) part=1;
        else BAD("unknown word");
    }
    if(!s->n_ord) s->n_ord=1; if(s->restart>=s->n_ord) s->restart=0; return 0;
#undef BAD
}
