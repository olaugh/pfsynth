/* pftracker-render song.pft out.wav [--loops N] [--tail S] [--solo CH] : a song to 24-bit WAV */
#include "trk.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static trk_song S; static trk_engine E;
static void le(FILE *f, unsigned v, int n) { while(n--) { fputc(v&255,f); v>>=8; } }
int main(int argc, char **argv) {
    double sr=44100, tail=4, maxs=1200; int solo=0; if(argc<3) { fprintf(stderr,"usage: %s song.pft out.wav [--tail seconds] [--solo channel] [--max seconds]\n",argv[0]); return 2; }
    for(int i=3;i+1<argc;i+=2) { if(!strcmp(argv[i],"--tail")) tail=atof(argv[i+1]); else if(!strcmp(argv[i],"--solo")) solo=atoi(argv[i+1]); else if(!strcmp(argv[i],"--max")) maxs=atof(argv[i+1]); else { fprintf(stderr,"unknown option %s\n",argv[i]); return 2; } }
    FILE *f=fopen(argv[1],"rb"); if(!f) { perror(argv[1]); return 1; } static char t[1<<22]; size_t n=fread(t,1,sizeof t-1,f); fclose(f); t[n]=0; char err[128];
    if(trk_song_load(&S,t,err,sizeof err)) { fprintf(stderr,"%s: %s\n",argv[1],err); return 1; }
    if(strstr(t,"\npart ")) fprintf(stderr,"samplers and turntables are silent here: use node tools/trk_render.mjs\n");
    trk_init(&E,sr); trk_setup(&E,&S); E.stop_at_end=1; trk_play(&E,&S,1,0,0,0); if(solo) for(int c=0;c<TRK_CH;c++) E.ch[c].muted=c!=solo-1;
    long cap=(long)((maxs+tail)*sr), at=0, end=-1; float *b=malloc(cap*2*sizeof(float)); double pk=0, ss=0; int mv=0;
    while(at+512<cap) { trk_render(&E,&S,b+2*at,512); at+=512; if(E.st.cpu_voices>mv) mv=E.st.cpu_voices; if(!E.mode&&end<0) end=at+(long)(tail*sr); if(end>=0&&at>=end) break; }
    if(end<0) fprintf(stderr,"stopped at %g s\n",maxs);
    for(long i=0;i<2*at;i++) { if(!isfinite(b[i])) { fprintf(stderr,"not finite at %ld\n",i); return 1; } double a=fabs(b[i]); if(a>pk) pk=a; ss+=a*a; }
    f=fopen(argv[2],"wb"); if(!f) { perror(argv[2]); return 1; } unsigned bytes=(unsigned)(at*6);
    fwrite("RIFF",1,4,f); le(f,36+bytes,4); fwrite("WAVEfmt ",1,8,f); le(f,16,4); le(f,1,2); le(f,2,2); le(f,44100,4); le(f,44100*6,4); le(f,6,2); le(f,24,2); fwrite("data",1,4,f); le(f,bytes,4); for(long i=0;i<2*at;i++) le(f,(unsigned)(int)lrintf(b[i]*8388607),3); fclose(f);
    printf("%s: %.1f s, peak %.1f dBFS, rms %.1f dBFS, up to %d voices\n",S.title,at/sr,20*log10(pk+1e-9),10*log10(ss/(2*at)+1e-12),mv); return 0;
}
