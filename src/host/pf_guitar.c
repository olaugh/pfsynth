/* pf_guitar.c - the classical guitar instrument (see pf_guitar.h). */
#include "pf_guitar.h"
#include <math.h>
#include <string.h>

static const signed char STANDARD[6]={64,59,55,50,45,40};

static const pf_param_info PARAMS[PF_GUITAR_NPARAM]={
    {"Output gain","dB","Output",-60,60,0,0},
    {"Treble strings","1 nylon, 2 carbon, 3 steel (electric set)","Strings",1,3,1,1},
    {"Pluck position","fraction of the vibrating length","Right hand",.04,.45,.19,0},
    {"Hand stays put","1 = pluck point fixed on the string (high notes rounder)","Right hand",0,1,0,1},
    {"Let strings ring","1 = until a hand would stop them; 0 = at each note's end","Left hand",0,1,1,1},
    {"Velocity headroom","x MIDI 127","Right hand",1,4,4,0},
    {"Slur contact time","ms","Left hand",.1,3,.5,0},
    {"Hammer-on clearance","mm","Left hand",0,3,.7,0},
    {"Pull-off distance","mm","Left hand",0,3,.6,0},
    {"Harmonic touch width","mm","Harmonics",0,60,29.25,0},
    {"Harmonic touch damping","1/s","Harmonics",0,2000,424,0},
    {"Harmonic touch time","ms","Harmonics",5,300,60,0},
    {"Harmonic touch offset","mm from the node","Harmonics",0,8,2,0},
    {"Harmonic pluck position","fraction","Harmonics",.04,.45,.12,0},
    {"Palm-mute damping","1/s","Right hand",0,200,25,0},
    {"Tremolo","0 fixed bridge, 1 floating (Strat), 2 locking nut (Floyd Rose)","Tremolo",0,2,0,1},
    {"Bridge resonance","Hz (bridge on its springs and strings)","Tremolo",10,150,47,0},
    {"Bridge damping","fraction of critical","Tremolo",.005,1,.04,0},
    {"Spring share","fraction of the bridge's stiffness in its springs","Tremolo",.05,.95,.5,0},
    {"Bar hand stiffness","x the bridge's","Tremolo",.5,50,4,0},
    {"String gauge","high E, thousandths of an inch (steel set scaled from 10-46)","Strings",8,14,10,0},
    {"Pickup","0 none (acoustic), 1 neck, 2 middle, 3 bridge single coil, 4 neck, 5 bridge humbucker, 6 bridge active humbucker, 7 neck + bridge (Tele middle); bass: 1 Precision split coil, 2 Jazz neck, 3 Jazz bridge, 4 Jazz both, 5 Music Man humbucker","Electric",0,7,0,1},
    {"Amp","0 none, 1 clean (Fender), 2 crunch (Marshall), 3 high gain, 4 Mark (Mesa)","Amp",0,4,0,1},
    {"Amp gain","0..1","Amp",0,1,.5,0},
    {"Bass","0..1","Amp",0,1,.5,0},
    {"Middle","0..1","Amp",0,1,.5,0},
    {"Treble","0..1","Amp",0,1,.5,0},
    {"Master","0..1","Amp",0,1,.5,0},
    {"Cabinet","0 none, 1 1x12 open back, 2 4x12 closed, 3 Twin Reverb 2x12, 4 Deluxe Reverb 1x12, 5 Super Reverb 4x10, 6 AC30 2x12, 7 4x12 fitted to a measured response (the default)","Amp",0,7,7,1},
    {"Distortion pedal","1 = on","Pedal",0,1,0,1},
    {"Pedal drive","0..1","Pedal",0,1,.5,0},
    {"Pedal tone","0..1","Pedal",0,1,.5,0},
    {"Pedal level","0..1","Pedal",0,1,.5,0},
    {"Pick attack","plectrum flick, x the fundamental's velocity (steel strings)","Right hand",0,1,0,0},
    {"EQ 80 Hz","dB","Graphic EQ",-12,12,0,0},
    {"EQ 240 Hz","dB","Graphic EQ",-12,12,0,0},
    {"EQ 750 Hz","dB","Graphic EQ",-12,12,0,0},
    {"EQ 2200 Hz","dB","Graphic EQ",-12,12,0,0},
    {"EQ 6600 Hz","dB","Graphic EQ",-12,12,0,0},
    {"Sag","0..1 power-supply sag (tube compression)","Amp",0,1,0,0},
    {"Compressor","0..1 studio compressor after the cabinet","Output",0,1,0,0},
    {"Air damping","x the steel string's frequency-independent loss (sustain)","Strings",.1,10,1,0},
    {"High-frequency damping","x the steel string's high-partial loss","Strings",.1,20,1,0},
    {"Pluck release","ms the pick or finger takes to let go (softens the attack's highs)","Right hand",0,2,0,0},
    {"Restrike fade","ms over which the pick stops a still-ringing string (0 = at once)","Right hand",0,20,0,0},
    {"Pickup output","dB into the amp (a vintage single coil is quieter than the default)","Electric",-40,12,0,0},
    {"EQ position","0 in the amp (before the power stage), 1 after the cabinet (a console EQ)","Graphic EQ",0,1,0,1},
    {"Instrument","0 guitar, 1 electric bass (4 strings G D A E, 34-inch scale, roundwound 45-105 scaled by String gauge / 10; steel)","Strings",0,1,0,1},
    {"Tone knob","the guitar's tone control, 1 open .. 0 rolled off (the pickup's resonance falls and flattens)","Electric",0,1,1,0},
    {"Damper","1/s: how fast the hand stops a string at a note's end (65 = a firm mute; lower lets it die away)","Left hand",5,200,65,0},
    {"Palm width","mm of the hand's edge lying on the strings from the saddles in a palm mute (steel strings; 0 = the old point contact 16 mm from the saddles, which leaves the upper partials ringing): flesh this wide drains the highs in milliseconds and lets the low thump ring","Right hand",0,60,10,0},
    {"Palm weight","1/s: with a Palm width, how hard the hand presses (the decay rate of the partials shorter than the hand; the fundamental's follows from the width)","Right hand",50,20000,1500,0},
    {"Pluck softness","Hz: the pluck and the pick's flick rolled off 12 dB / octave above this (steel strings; 0 = the ideal sharp pluck). Real direct-recorded notes have far weaker upper partials than a sharp pluck gives, from the first milliseconds","Right hand",0,8000,0,0},
    {"Softness tracking","the Pluck softness corner x (note's frequency / 196 Hz) ^ this: 0 = the same corner for every note, 1 = the same harmonic number","Right hand",0,1,0,0},
    {"Wah","wah pedal before the amp (a CryBaby-style resonance, 450 Hz heel .. 2.2 kHz toe): 0 off, 1 at Wah position - or following the score's wah lane (PF_CTL_WAH) when it has one, 2 swept by itself at Wah rate, 3 opened by each pick (touch wah: driven or even playing), 4 opened by how hard you play (auto-wah: clean, dynamic strumming)","Wah",0,4,0,1},
    {"Wah position","0 heel (dark, sharp) .. 1 toe (bright, broad); the centre of the sweep in mode 2, the resting position in modes 3 and 4","Wah",0,1,.5,0},
    {"Wah rate","sweeps per second (mode 2)","Wah",.1,12,2,0},
    {"Wah range","how far the pedal moves in modes 2, 3 and 4 (1 = the whole travel)","Wah",0,1,.8,0},
    {"Kill switch","a momentary switch on the guitar that shorts the pickup signal to ground while pressed (the strings keep ringing; needs a Pickup): 0 off, 1 following the score's kill lane (PF_CTL_KILL), 2 stuttering by itself at Kill rate, 3 pressed for Kill gap just before every new note (each note is cut off sharply before the next, as in hammered-on kill-switch riffs)","Kill switch",0,3,0,1},
    {"Kill gap","ms of silence: before each note (mode 3), or in each cycle (mode 2)","Kill switch",1,500,40,0},
    {"Kill rate","presses per second (mode 2)","Kill switch",.5,40,8,0},
    {"Strike variation","how much one strike differs from the next, as a player's do (steel strings and bass): at 1, each strike's level varies by about 1 dB, its pluck point by 10 %, the pick's flick and the pluck's softness by a third / a fifth, and a palm mute's pressure by a quarter (standard deviations; fitted to consecutive identical muted notes in real direct-recorded metal rhythm tracks). The same score always gives the same strikes. 0 = every strike identical","Right hand",0,3,0,0},
    {"Pick contact","the pick landing on a string that is still moving, just before it plucks: a rising rattle of highs in the pickup signal over Pick contact time before each strike that follows another within a third of a second (steel strings and bass, needs a Pickup). Real direct-recorded fast picking has its highs only 3-6 dB down in the 40 ms before a strike; through a high-gain amp that takes the hard edge off each note. 1 = about that much; 0 = off","Right hand",0,4,0,0},
    {"Pick contact time","ms before the strike that the pick is on the string","Right hand",2,80,30,0},
    {"String rattle","the string chattering against the palm, the pick and the frets while it moves: hiss in the pickup signal that follows the string's own level (steel strings and bass, needs a Pickup). A modeled string is perfectly periodic, so through a high-gain amp its treble is a clean harmonic buzz; real muted notes carry noise there. 1 = fitted to real direct-recorded muted notes re-amped; 0 = off","Right hand",0,8,0,0},
    {"Rattle fade","how much faster than the note the String rattle dies away: 0 = it follows the string's level; 1 = it falls twice as fast in dB (the rattle is strongest just after each strike and the tail of a muted note clears), 2 = three times","Right hand",0,4,0,0},
    {"Fractional harmonic touch","0 = legacy rounded fret/node; 1 = art_param is the exact touched fret coordinate, including fractions (not the sounding pitch)","Harmonics",0,1,0,1},
    {"Bass dead touch","1/s, damping at the fretting hand","Bass",0,8000,8000,0},
    {"Bass dead damping","1/s, distributed loss on dead strikes","Bass",0,160,120,0},
    {"Bass fret clearance","mm at octave, 0 disables impacts on slap/pop","Bass",0,4,1.6,0},
    {"Bass sustain fit","0 = steel losses, 1 = fitted frequency and fret loss","Bass",0,1,0,0},
    {"Bass dead attack","0..1, accent and brief extra loss at contact","Bass",0,1,0,0},
    {"Bass repluck","ms of contact before a repeated bass note, 0 off. Set before loading","Bass",0,35,0,0},
    {"Palm corner","Hz, relaxation of wide palm contact on steel guitar; 0 disables","Right hand",0,16000,0,0},
    {"Palm residual","Fraction of palm loss remaining at high frequencies with Palm corner","Right hand",0,1,0,0},
    {"Fretted palm","Relative pressure on muted fretted guitar notes with Palm corner","Right hand",0,1,1,0},
    {"String loss fit","nylon and wound classical strings: 0 = the original losses, 1 = fitted to recorded guitars (upper partials die sooner)","Strings",0,1,0,0},
    {"Bridge loading","how much the body's resonances drain and pull each partial (0 = off, 1 = as fitted)","Strings",0,3,0,0},
    {"Second polarization","radiated share of the vibration along the top: beating and a two-stage decay (0 = off)","Strings",0,1,0,0},
    {"Polarization detune","cents between the two polarizations","Strings",0,10,1.7,0},
    {"Finger softness","Hz: a fingertip's pluck rolled off 12 dB / octave above this (nylon and wound; 0 = the ideal sharp pluck)","Right hand",0,20000,0,0},
    {"Finger dynamics","how much a stronger pluck is also a brighter one: the Finger softness corner x (velocity / 100) ^ this","Right hand",0,2,0,0},
    {"Finger preload","ms: the string's sideways pull before the pluck, let go this slowly instead of as a click (0 = off, 30 is typical)","Right hand",0,200,0,0},
};

static double hz(double m){return 440*pow(2,(m-69)/12);}
/* the electric bass: strings 1-5 G2 D2 A1 E1 (B0) on a 34-inch scale (pf_pluck_bass) */
static const signed char BASS_OPEN[5]={43,38,33,28,23};
/* per-strike variation: a repeatable, roughly normal number (sd 1) for note i, stream k */
static double strike_jit(int i,int k)
{
    double a=0;unsigned h=(unsigned)i*2654435761u+(unsigned)k*40503u+12345u;
    for(int r=0;r<3;r++){h^=h>>15;h*=2246822519u;h^=h>>13;h*=3266489917u;h^=h>>16;a+=h/4294967296.-.5;}
    return 2*a;
}
#define RATTLE_K 1.5
static int is_bass(const pf_guitar *g){return g->p[PF_GUITAR_INSTRUMENT]>.5;}
static int bass_percussive(int art){return art==PF_ART_BASS_SLAP||art==PF_ART_BASS_POP;}
static int dead_strike(const pf_guitar *g,const pf_note *n)
{
    return n->articulation==PF_ART_DEAD||
        (is_bass(g)&&bass_percussive(n->articulation)&&(n->flags&PF_FLAG_BASS_DEAD));
}
static double open_std(const pf_guitar *g,int s){return is_bass(g)?(g->n_strings == 6 ? (s == 1 ? 48 : BASS_OPEN[s-2]) : BASS_OPEN[s>5?4:s-1]):STANDARD[s-1];}
static double scale_m(const pf_guitar *g){return is_bass(g)?.864:.65;}
static void bridge_setup(pf_guitar *g);
static double bar_target(pf_guitar *g,double t);
static void bridge_run(pf_guitar *g,double t,int n);
static int iabs(int x){return x<0?-x:x;}

/* ---------- string choice when the score gives none ---------- */
/* Notes starting within 30 ms form a group; each group's candidate assignments use
 * distinct strings and frets 0..19, scored on hand span and position; a Viterbi pass
 * over groups penalises hand movement and cutting off a string that is still sounding. */
#define K 32
typedef struct { signed char s[6]; float cost, pos; } cand;
static void assign(pf_guitar *g)
{
    const pf_note *N=g->score->notes;int n=g->n,need=0;
    for(int i=0;i<n;i++){
        if(N[i].string>=1&&N[i].string<=6){g->string[i]=N[i].string;
            int base=N[i].articulation==PF_ART_HARMONIC?g->tuning[N[i].string-1]:(int)lrintf(N[i].pitch);
            g->fret[i]=N[i].fret>=0?N[i].fret:(signed char)(base-g->tuning[N[i].string-1]);}
        else{g->string[i]=-1;need=1;}
    }
    if(!need)return;
    /* group starts */
    static int gs[PF_GUITAR_MAX_NOTES+1];int G=0;
    for(int i=0;i<n;i++)if(i==0||N[i].start-N[gs[G-1]].start>.03)gs[G++]=i;
    gs[G]=n;
    static cand C[PF_GUITAR_MAX_NOTES][K];static int nc[PF_GUITAR_MAX_NOTES];static short back[PF_GUITAR_MAX_NOTES][K];static float acc[2][K];
    for(int k=0;k<G;k++){
        int a=gs[k],b=gs[k+1],m=b-a;if(m>6)m=6;
        cand best[K];int nb=0;
        /* depth-first over this group's notes */
        int choice[6]={0},used=0;signed char cur[6];
        int idx=0;cur[0]=0;
        for(;;){
            if(idx==m){
                int lo=99,hi=0,open=0;
                for(int q=0;q<m;q++){int f=(int)lrintf(N[a+q].pitch)-g->tuning[cur[q]-1];if(f>0){if(f<lo)lo=f;if(f>hi)hi=f;}else open++;}
                float cost=lo==99?0:(hi-lo>4?20.f*(hi-lo-4):0)+.15f*lo+(hi>12?.3f*(hi-12):0);
                cost-=.05f*open;
                if(nb<K||cost<best[nb-1].cost){
                    int at=nb<K?nb++:K-1;while(at>0&&best[at-1].cost>cost){best[at]=best[at-1];at--;}
                    for(int q=0;q<6;q++)best[at].s[q]=q<m?cur[q]:0;best[at].cost=cost;best[at].pos=lo==99?-1:lo;
                }
                idx--;if(idx<0)break;used&=~(1<<(cur[idx]-1));
            }
            /* next candidate string for note idx */
            int s=cur[idx]+1,p=(int)lrintf(N[a+idx].pitch);
            while(s<=6&&((used>>(s-1))&1||p-g->tuning[s-1]<0||p-g->tuning[s-1]>19))s++;
            if(s>6){cur[idx]=0;idx--;if(idx<0)break;used&=~(1<<(cur[idx]-1));continue;}
            cur[idx]=(signed char)s;used|=1<<(s-1);idx++;if(idx<m)cur[idx]=0;
        }
        (void)choice;
        if(nb==0){best[0].cost=1e9f;best[0].pos=-1;for(int q=0;q<6;q++)best[0].s[q]=q<m?(signed char)(q+1):0;nb=1;}
        memcpy(C[k],best,sizeof(cand)*nb);nc[k]=nb;
    }
    /* Viterbi */
    for(int j=0;j<nc[0];j++)acc[0][j]=C[0][j].cost;
    for(int k=1;k<G;k++){
        float *pa=acc[(k-1)&1],*na=acc[k&1];
        for(int j=0;j<nc[k];j++){
            float bestv=1e30f;int bj=0;
            for(int i=0;i<nc[k-1];i++){
                float c=pa[i];cand *A=&C[k-1][i],*B=&C[k][j];
                if(A->pos>=0&&B->pos>=0)c+=.6f*fabsf(A->pos-B->pos);
                int a0=gs[k-1],m0=gs[k]-a0;if(m0>6)m0=6;int a1=gs[k],m1=gs[k+1]-a1;if(m1>6)m1=6;
                for(int q=0;q<m1;q++)for(int r=0;r<m0;r++)if(B->s[q]==A->s[r]&&N[a0+r].end>N[a1].start+.02)c+=3;
                if(c<bestv){bestv=c;bj=i;}
            }
            na[j]=bestv+C[k][j].cost;back[k][j]=(short)bj;
        }
    }
    int j=0;float *last=acc[(G-1)&1];for(int i=1;i<nc[G-1];i++)if(last[i]<last[j])j=i;
    for(int k=G-1;k>=0;k--){
        int a=gs[k],m=gs[k+1]-a;
        for(int q=0;q<m;q++)if(g->string[a+q]<0){int s=q<6?C[k][j].s[q]:1;g->string[a+q]=(signed char)s;g->fret[a+q]=(signed char)((int)lrintf(N[a+q].pitch)-g->tuning[s-1]);}
        if(k>0)j=back[k][j];
    }
}
#undef K

/* ---------- strings ring until a hand would stop them (tools/guitar_sustain.py) ---------- */
static void let_ring(pf_guitar *g)
{
    const pf_note *N=g->score->notes;int n=g->n;double duration=g->score->duration;
    for(int k=0;k<n;k++){
        double written=N[k].end,stop=duration;int harmonic=N[k].articulation==PF_ART_HARMONIC;
        for(int j=k+1;j<n;j++){
            if(N[j].start-N[k].start<1e-4)continue;
            if(N[j].start>=stop)break;
            if(g->string[j]==g->string[k]){stop=N[j].start;break;}
            int fretted=g->fret[k]>0&&!harmonic,mf=g->fret[j]>0&&N[j].articulation!=PF_ART_HARMONIC;
            if(fretted&&mf){
                int fn=N[k].finger,fm=N[j].finger,out;
                if(fn>=1&&fn<=4&&fn==fm&&(g->fret[j]!=g->fret[k]||g->string[j]!=g->string[k])){stop=N[j].start;break;}
                if(fn>=1&&fn<=4){int p=g->fret[k]-fn+1;out=!(p-1<=g->fret[j]&&g->fret[j]<=p+4);}
                else out=iabs(g->fret[j]-g->fret[k])>=4;
                if(out){stop=N[j].start;break;}
            }
            if(N[j].start>=written){
                int pc=iabs((int)lrintf(N[j].pitch)-(int)lrintf(N[k].pitch))%12;
                if(pc==1||pc==11||(g->string[k]>=4&&(pc==2||pc==10))){stop=N[j].start;break;}
            }
        }
        g->end[k]=written>stop?written:stop;
    }
}

/* ---------- events ---------- */
static int ev_cmp(const pf_guitar_event *a,const pf_guitar_event *b)
{
    if(a->frame!=b->frame)return a->frame<b->frame?-1:1;
    if(a->kind!=b->kind)return a->kind-b->kind;
    return a->note-b->note;
}
static void sort_events(pf_guitar_event *e,int n)      /* insertion sort on nearly sorted input */
{
    for(int i=1;i<n;i++){pf_guitar_event x=e[i];int j=i-1;while(j>=0&&ev_cmp(&e[j],&x)>0){e[j+1]=e[j];j--;}e[j+1]=x;}
}
static long frame_of(const pf_guitar *g,double t){return lrint(t*g->sr);}

static size_t gsize(void){return sizeof(pf_guitar);}
static void ginit(void *self,double sr)
{
    pf_guitar *g=self;memset(g,0,sizeof *g);g->sr=sr;
    for(int i=0;i<PF_GUITAR_NPARAM;i++)g->p[i]=PARAMS[i].def;
    for(int s=0;s<6;s++){g->owner[s]=-1;g->tuning[s]=STANDARD[s];}
}
static int gpcount(void){return PF_GUITAR_NPARAM;}
static const pf_param_info *gpinfo(int i){return i>=0&&i<PF_GUITAR_NPARAM?&PARAMS[i]:0;}
static double gget(const void *self,int i){const pf_guitar *g=self;return i>=0&&i<PF_GUITAR_NPARAM?g->p[i]:0;}
static void gset(void *self,int i,double v)
{
    pf_guitar *g=self;if(i<0||i>=PF_GUITAR_NPARAM)return;
    if(v<PARAMS[i].min)v=PARAMS[i].min;if(v>PARAMS[i].max)v=PARAMS[i].max;
    if(PARAMS[i].integer)v=floor(v+.5);
    g->p[i]=v;g->amp_dirty=1;
}
static void reset_strings(pf_guitar *g)
{
    for(int s=0;s<6;s++){g->owner[s]=-1;g->caught_for[s]=-1;memset(&g->str[s],0,sizeof g->str[s]);g->tail_g[s]=0;g->tone_active[s]=0;}
    g->n_order=0;
}
static int gload(void *self,const pf_score *sc)
{
    pf_guitar *g=self;g->score=sc;g->n=sc->n_notes;
    if(g->n>PF_GUITAR_MAX_NOTES)return 1;
    g->n_strings = sc->n_strings; for(int s=0;s<6;s++)g->tuning[s]=sc->tuning&&sc->n_strings>s?sc->tuning[s]:STANDARD[s];
    assign(g);
    if(g->p[PF_GUITAR_RING]>.5)let_ring(g);else for(int i=0;i<g->n;i++)g->end[i]=sc->notes[i].end;
    int e=0,previous[6]={-1,-1,-1,-1,-1,-1};
    long contact=is_bass(g)?frame_of(g,g->p[PF_GUITAR_BASS_REPLUCK]*.001):0;
    for(int i=0;i<g->n;i++){
        const pf_note *N=&sc->notes[i];
        g->ev[e++]=(pf_guitar_event){frame_of(g,N->start),1,i};
        g->ev[e++]=(pf_guitar_event){frame_of(g,g->end[i]),0,i};
        if(N->articulation==PF_ART_HARMONIC)g->ev[e++]=(pf_guitar_event){frame_of(g,N->start+g->p[PF_GUITAR_HARM_TIME]/1000),2,i};
        /* At most one extra event per note. The old modal coordinates
         * are compatible only at the same speaking length. */
        int s=g->string[i]-1;
        if(contact>0&&s>=0&&s<5){
            int j=previous[s];previous[s]=i;
            if(j<0||N->articulation!=PF_ART_NORMAL||N->bend_count||N->slide_to>0)continue;
            const pf_note *P=&sc->notes[j];
            if(P->articulation!=PF_ART_NORMAL||P->bend_count||P->slide_to>0||
               N->pitch!=P->pitch||g->fret[i]!=g->fret[j]||N->start-g->end[j]>.025)continue;
            long on=frame_of(g,N->start),span=on-frame_of(g,P->start);
            if(span>=2)g->ev[e++]=(pf_guitar_event){on-(contact<span/2?contact:span/2),3,i};
        }
    }
    g->nev=e;sort_events(g->ev,e);
    g->total=lrint(sc->duration*g->sr);g->pos=0;g->cursor=0;reset_strings(g);bridge_setup(g);g->amp_dirty=1;g->amp.sr=0;
    return 0;
}
static void gseek(void *self,double t)
{
    pf_guitar *g=self;long f=frame_of(g,t);if(f<0)f=0;
    reset_strings(g);g->pos=f;g->cursor=0;bridge_setup(g);g->amp_dirty=1;g->amp.sr=0;
    if(g->p[PF_GUITAR_TREMOLO]>.5){g->theta=bar_target(g,f/g->sr);bridge_run(g,f/g->sr,0);}   /* start where the hand holds it */
    while(g->cursor<g->nev&&g->ev[g->cursor].frame<f)g->cursor++;
}
static int connected_art(int a){return a==PF_ART_HAMMER_ON||a==PF_ART_PULL_OFF||a==PF_ART_SLIDE||a==PF_ART_TIE;}

static double bend_at(const pf_guitar *g,int i,double t)
{
    const pf_note *N=&g->score->notes[i];
    if(N->bend_count<=0||!g->score->bends)return 0;
    const pf_bend_point *B=g->score->bends+N->bend_first;int m=N->bend_count;double x=t-N->start;
    if(x<=B[0].t)return B[0].semitones;
    if(x>=B[m-1].t)return B[m-1].semitones;
    int k=1;while(B[k].t<x)k++;
    return B[k-1].semitones+(B[k].semitones-B[k-1].semitones)*(x-B[k-1].t)/(B[k].t-B[k-1].t);
}
static double note_pitch(const pf_guitar *g,int i,double t)
{
    const pf_note *N=&g->score->notes[i];
    int s=g->string[i];
    double pitch=N->articulation==PF_ART_HARMONIC?g->tuning[s-1]:N->pitch;
    double length=g->end[i]-N->start,phase=length>0?(t-N->start)/length:1;
    if(phase<0)phase=0;if(phase>1)phase=1;
    pitch+=bend_at(g,i,t);
    /* A slide passes the frets in between evenly over the note's last 28% and reaches the
     * target fret as the note ends, i.e. on the beat of the PF_ART_SLIDE note it becomes. */
    if(N->slide_to>0&&phase>.72){
        double amount=(phase-.72)/.28,delta=N->slide_to-N->pitch,step=floor(fabs(delta)*amount);
        if(step>fabs(delta))step=fabs(delta);
        pitch=N->pitch+(delta>0?step:delta<0?-step:0);
    }
    return pitch;
}

/* ---------- tremolo bridge ---------- */
/* Tension sensitivity d(T/T0)/d(theta) per string, from Kemp's measured full pull-up
 * (PLOS ONE 12(9) e0184803, EXL120 9-42 set on a Strat, theta = 0.085 rad: E4 105,
 * B3 185, G3 300, D3 222, A2 285, E2 356 cents): (2^(cents/600)-1)/0.085. It is the
 * saddle lever over the string's tuning stretch, so plain G and the low E respond most
 * and slacken first. Tuned tensions (N) from the same set's published tension chart. */
static const double KEMP_A[6]={1.517,2.803,4.873,3.439,4.587,5.985};
static const double SET_T[6]={58.3,48.9,65.4,70.3,70.3,64.1};
static void bridge_setup(pf_guitar *g)
{
    int lock=g->p[PF_GUITAR_TREMOLO]>1.5;g->bar_sum=0;
    for(int s=0;s<6;s++){
        double r=pow(2,2*(g->tuning[s]-STANDARD[s])/12.);   /* retuning changes tension, not stiffness */
        g->bar_T[s]=SET_T[s]*r;g->bar_a[s]=KEMP_A[s]/r*(lock?1.21:1);   /* locked nut: no stretch behind it (Kemp: 113 -> 137 cents) */
        g->bar_sum+=g->bar_a[s]*g->bar_T[s];g->ratio[s]=1;
    }
    g->theta=g->omega=0;g->bar_prev=-1;g->bar_hold=0;
}
static int is_bar(const pf_control *C){return C->kind==PF_CTL_BAR||C->kind==PF_CTL_BAR_RELEASE;}
static int next_bar(const pf_guitar *g,int from)
{
    for(int k=from+1;k<g->score->n_controls;k++)if(is_bar(&g->score->controls[k]))return k;
    return -1;
}
/* Bar angle the hand holds at time t (and whether it holds the bar at all). */
static double bar_target(pf_guitar *g,double t)
{
    const pf_control *C=g->score->controls;int k;
    if(!C)return 0;
    while((k=next_bar(g,g->bar_prev))>=0&&C[k].t<=t)g->bar_prev=k;
    if(g->bar_prev<0||C[g->bar_prev].kind==PF_CTL_BAR_RELEASE){g->bar_hold=0;return 0;}
    g->bar_hold=1;
    double v=C[g->bar_prev].value;k=next_bar(g,g->bar_prev);
    if(k>=0&&C[k].kind==PF_CTL_BAR&&C[k].t>C[g->bar_prev].t)v+=(C[k].value-v)*(t-C[g->bar_prev].t)/(C[k].t-C[g->bar_prev].t);
    return (pow(2,v/6)-1)/g->bar_a[0];        /* the 1st string's tension ratio for that pitch */
}
/* Advance the bridge by n samples. It rotates under the springs, the strings' extra
 * tension from bends (which pulls it forward: the other strings go flat), damping, and
 * the hand: a stiff, critically damped grip that carries the bar to the target and also
 * supplies the force that holds it there. Released, it rings at the bridge resonance. */
static void bridge_run(pf_guitar *g,double t,int n)
{
    double target=bar_target(g,t),bend=0,wb=2*3.141592653589793*g->p[PF_GUITAR_BRIDGE_HZ],zb=g->p[PF_GUITAR_BRIDGE_DAMP];
    double H=g->p[PF_GUITAR_BAR_HAND],dt=1/g->sr,lock=g->p[PF_GUITAR_TREMOLO]>1.5;
    for(int s=0;s<6;s++){int i=g->owner[s];if(i>=0){double b=bend_at(g,i,t);if(b!=0)bend+=g->bar_T[s]*(pow(2,b/6)-1);}}
    double rest=-(1-g->p[PF_GUITAR_SPRING_SHARE])*bend/g->bar_sum;   /* where the bends alone would hold it */
    for(int k=0;k<n;k++){
        double acc=-wb*wb*(g->theta-rest)-2*zb*wb*g->omega;
        if(g->bar_hold)acc+=wb*wb*(target-rest)+H*wb*wb*(target-g->theta)-2*sqrt(H)*wb*g->omega;
        g->omega+=acc*dt;g->theta+=g->omega*dt;
        /* stops: the bar meets the body (dive), the block meets the cavity (pull-up) */
        if(g->theta<-.3){g->theta=-.3;g->omega=0;}
        if(g->theta>(lock?.15:.085)){g->theta=lock?.15:.085;g->omega=0;}
    }
    for(int s=0;s<6;s++){double r=1+g->bar_a[s]*g->theta;g->ratio[s]=r<.02?.02:r;}
}

/* ---------- electric ---------- */
/* Pickup positions (m from the bridge, at the strings) and the loaded coil's resonance:
 * a Strat's neck/middle/bridge single coils and a Les Paul's humbuckers (coils 18 mm
 * apart); single coils peak near 5 kHz into a cable, humbuckers near 3 kHz. */
static const double PU_X[8]={0,.159,.102,.045,.155,.04,.04,.102},PU_D[8]={0,0,0,0,.009,.009,.009,.057};
/* Bass pickups on the 34-inch scale (approximate, m from the bridge): 1 a Precision's split
 * coil (its halves sit side by side across the strings, not along them), 2 a Jazz's neck and
 * 3 bridge single coils, 4 both in parallel (two coils at 123 +- 37 mm), 5 a Music Man
 * humbucker (coils 18 mm apart, with its preamp); heavy bass coils peak lower than a guitar's. */
static const double BPU_X[6]={0,.146,.160,.086,.123,.100},BPU_D[6]={0,0,0,0,.037,.009},BPU_F[6]={0,2600,4500,4500,6000,3500},BPU_Q[6]={1,1.5,1.8,1.8,1.2,.9};
static int bass_pickup(const pf_guitar *g){int pu=(int)g->p[PF_GUITAR_PICKUP];return pu>5?5:pu;}
/* 7: a Telecaster's middle switch position - neck (159 mm) and bridge (45 mm) single coils in
 * parallel, i.e. two coils at 102 +- 57 mm (the humbucker formula); in parallel the coils'
 * resonance moves up and flattens. */
static void electric_setup(pf_guitar *g)
{
    int pu=(int)g->p[PF_GUITAR_PICKUP];
    /* an active pickup (low-impedance coil + preamp, EMG-style) has no coil peak in band and
     * a hotter output */
    double f=pu==6?9000:pu==7?6500:pu>=4?3000:4800,q=pu==6?.7:pu==7?1.2:pu>=4?1.8:2;
    if(is_bass(g)){pu=bass_pickup(g);f=BPU_F[pu];q=BPU_Q[pu];}
    /* the tone control: its 22 nF capacitor comes in through the pot as it turns down, adding to
     * the cable's ~500 pF across the coil, so the resonance falls (sqrt(22.5/.5) = 6.7x fully
     * down) and the pot's shrinking resistance damps it - approximated as the peak moving down
     * geometrically and its Q falling to half */
    if(g->p[PF_GUITAR_TONE]<1){double k=1-g->p[PF_GUITAR_TONE];f*=pow(1/6.7,pow(k,1.5));q*=1-.5*k;}
    double w=2*3.141592653589793*f/g->sr,c=cos(w),al=sin(w)/(2*q),a0=1+al;
    g->pu_gain=!is_bass(g)&&pu==6?2.5:1;g->pu_trim=pow(10,g->p[PF_GUITAR_PU_OUT]/20);
    g->pu_b[0]=g->pu_b[2]=(1-c)/2/a0;g->pu_b[1]=(1-c)/a0;g->pu_a[1]=-2*c/a0;g->pu_a[2]=(1-al)/a0;
    if(g->amp.sr!=g->sr){pf_amp_init(&g->amp,g->sr);g->pu_z[0]=g->pu_z[1]=0;}
    g->amp.model=(int)g->p[PF_GUITAR_AMP];g->amp.gain=g->p[PF_GUITAR_AMP_GAIN];g->amp.bass=g->p[PF_GUITAR_BASS];
    g->amp.mid=g->p[PF_GUITAR_MIDDLE];g->amp.treble=g->p[PF_GUITAR_TREBLE];g->amp.master=g->p[PF_GUITAR_MASTER];
    g->amp.cab=(int)g->p[PF_GUITAR_CAB];g->amp.pedal=g->p[PF_GUITAR_PEDAL]>.5;g->amp.drive=g->p[PF_GUITAR_DRIVE];
    g->amp.tone=g->p[PF_GUITAR_PEDAL_TONE];g->amp.level=g->p[PF_GUITAR_PEDAL_LEVEL];
    for(int k=0;k<5;k++)g->amp.eq[k]=g->p[PF_GUITAR_EQ80+k];
    g->amp.wah=(int)g->p[PF_GUITAR_WAH];g->amp.wah_pos=g->p[PF_GUITAR_WAH_POS];g->amp.wah_rate=g->p[PF_GUITAR_WAH_RATE];g->amp.wah_range=g->p[PF_GUITAR_WAH_RANGE];
    g->amp.sag=g->p[PF_GUITAR_SAG];g->amp.comp=g->p[PF_GUITAR_COMP];g->amp.eq_post=g->p[PF_GUITAR_EQ_POST]>.5;
    pf_amp_update(&g->amp);g->amp_dirty=0;
}
static int electric(const pf_guitar *g){return g->p[PF_GUITAR_PICKUP]>.5||g->p[PF_GUITAR_AMP]>.5||g->p[PF_GUITAR_PEDAL]>.5||g->p[PF_GUITAR_WAH]>.5;}
/* the score's wah lane at time t (points joined linearly; before the first / after the last: that point); -1 = no lane */
static double wah_lane(const pf_guitar *g,double t)
{
    const pf_control *C=g->score?g->score->controls:0;int n=g->score?g->score->n_controls:0,a=-1,b=-1;
    for(int k=0;k<n;k++)if(C[k].kind==PF_CTL_WAH){if(C[k].t<=t)a=k;else{b=k;break;}}
    if(a<0&&b<0)return -1;if(a<0)return C[b].value;if(b<0)return C[a].value;
    return C[a].value+(C[b].value-C[a].value)*(t-C[a].t)/(C[b].t-C[a].t);
}

static void pluck_tone(pf_guitar *g,int s,double tilt)
{
    /* The accepted broad cycle-position spectral slope, evaluated at the actual
     * partial frequencies. This streaming port has no FIR startup transient.
     * Normalize predicted radiated modal energy, so tone is not a gain vote.
     * It is not an anatomical model of finger size/angle. */
    pf_pluck *st=&g->str[s];g->tone_active[s]=tilt!=0;
    if(!tilt)return;
    double before=0,after=0,f0=sqrt(st->w2[0]);
    for(int j=0;j<st->count;j++){
        double db=tilt*log2(fmax(1,sqrt(st->w2[j])/f0));
        if(db>2)db=2;if(db< -2)db=-2;
        double gain=pow(10,db/20),energy=st->rad[j]*st->rad[j]*(st->q[j]*st->q[j]+st->v[j]*st->v[j]/st->w2[j]);
        before+=energy;after+=energy*gain*gain;g->tone_gain[s][j]=gain;
    }
    double norm=after>0?sqrt(before/after):1;
    for(int j=0;j<st->count;j++){g->tone_gain[s][j]*=norm;st->rad[j]*=g->tone_gain[s][j];}
}

static double pluck_position(const pf_guitar *g,int i)
{
    int harmonic=g->score->notes[i].articulation==PF_ART_HARMONIC;
    double pos=harmonic?g->p[PF_GUITAR_HARM_PLUCK]:g->p[PF_GUITAR_PLUCK];
    const pf_guitar_note_input *input=g->note_inputs?&g->note_inputs[i]:0;
    if(input&&isfinite(input->position)&&input->position>=.04&&input->position<=.45)pos=input->position;
    if(!harmonic&&g->p[PF_GUITAR_HAND_FIXED]>.5){pos*=pow(2,g->fret[i]/12.);if(pos>.45)pos=.45;}
    double sv=g->p[PF_GUITAR_STRIKE_VAR];
    if(sv>0){pos*=exp(.10*sv*strike_jit(i,1));if(pos>.45)pos=.45;if(pos<.04)pos=.04;}
    return pos;
}

static void apply_event(pf_guitar *g,const pf_guitar_event *e)
{
    const pf_note *N=&g->score->notes[e->note];int i=e->note,s=g->string[i];
    if(s<1||s>6)return;
    pf_pluck *st=&g->str[s-1];
    if(e->kind==2){if(g->owner[s-1]==i)pf_pluck_touch(st,0,0);return;}
    if(e->kind==3){
        if(g->owner[s-1]>=0&&is_bass(g)&&st->material==4){
            pf_pluck_bass_catch(st,pluck_position(g,i));
            g->caught_for[s-1]=i;
        }
        return;
    }
    if(e->kind==1){
        int repluck=g->caught_for[s-1]==i&&is_bass(g);
        g->caught_for[s-1]=-1;
        int used=0;for(int k=0;k<g->n_order;k++)if(g->order[k]==s)used=1;
        int art=N->articulation;
        if(!(connected_art(art)&&used)){
            int harmonic=art==PF_ART_HARMONIC;
            double open=g->tuning[s-1],midi=harmonic?open:N->pitch,vel=N->velocity/127.;
            if(vel>g->p[PF_GUITAR_HEADROOM])vel=g->p[PF_GUITAR_HEADROOM];
            double pos=pluck_position(g,i);
            const pf_guitar_note_input *input=g->note_inputs?&g->note_inputs[i]:0;
            double sv=g->p[PF_GUITAR_STRIKE_VAR],pickv=g->p[PF_GUITAR_PICK],softv=1,palmv=1;
            if(sv>0){vel*=pow(10,.6*sv*strike_jit(i,0)/20);if(vel>g->p[PF_GUITAR_HEADROOM])vel=g->p[PF_GUITAR_HEADROOM];
                pickv*=exp(.35*sv*strike_jit(i,2));softv=exp(.2*sv*strike_jit(i,3));palmv=exp(.25*sv*strike_jit(i,4));}
            /* Reuse the tail buffer for a one-time transfer. Never also
             * mix a fading copy of the same motion. */
            if(repluck){g->tail[s-1]=*st;g->tail_g[s-1]=0;}
            else if(g->p[PF_GUITAR_RESTRIKE_MS]>0&&used&&g->owner[s-1]>=0){g->tail[s-1]=*st;g->tail_g[s-1]=1;}
            if(is_bass(g)||g->p[PF_GUITAR_TREBLES]>2.5){
                if(is_bass(g)){
                    /* A harder muted strike loses much of its initial energy
                     * as the hand settles (8 ms time constant). */
                    double contact=dead_strike(g,N)?g->p[PF_GUITAR_DEAD_ATTACK]:0;
                    if(contact>0)vel=fmin(vel*(1+.65*contact),g->p[PF_GUITAR_HEADROOM]);
                    pf_pluck_bass(st,g->sr,midi,vel,s,pos,g->p[PF_GUITAR_GAUGE]/10);
                    if(contact>0){
                        st->dead_loss=100*contact;
                        st->dead_decay=exp(-1/(.008*g->sr));
                    }
                    if(g->p[PF_GUITAR_BASS_SUSTAIN]>0){
                        st->bass_sustain=g->p[PF_GUITAR_BASS_SUSTAIN];
                        st->pitch_ready=0;pf_pluck_pitch(st,midi,s,0);
                    }
                }
                else pf_pluck_steel(st,g->sr,midi,vel,s,pos,g->p[PF_GUITAR_GAUGE]/10);
                if(g->p[PF_GUITAR_AIR_DAMP]!=1||g->p[PF_GUITAR_HF_DAMP]!=1)pf_pluck_steel_loss(st,g->p[PF_GUITAR_AIR_DAMP],g->p[PF_GUITAR_HF_DAMP]);
                pf_pluck_release_time(st,g->p[PF_GUITAR_RELEASE_MS]*.001);
                if(g->p[PF_GUITAR_SOFT_HZ]>0)pf_pluck_soft(st,softv*g->p[PF_GUITAR_SOFT_HZ]*pow(hz(midi)/196,g->p[PF_GUITAR_SOFT_TRACK]));
                if(is_bass(g)&&bass_percussive(art))
                    pf_pluck_bass_strike(st,vel,pos,art==PF_ART_BASS_POP,g->p[PF_GUITAR_FRET_GAP]);
                else pf_pluck_pick(st,vel,pos,pickv);
                if(repluck)pf_pluck_bass_repluck(st,&g->tail[s-1]);
                /* palm mute on steel: the palm rests on the strings 16 mm from the saddles, a
                 * dashpot there (damping ~ n^2 for low modes): the thump stays, the ring goes */
                if(art==PF_ART_MUTED&&g->p[PF_GUITAR_PALM_MM]>0){
                    double corner=is_bass(g)?0:g->p[PF_GUITAR_PALM_CORNER];
                    double rho=4*palmv*g->p[PF_GUITAR_PALM_RHO];
                    if(corner>0&&g->fret[i]>0)rho*=g->p[PF_GUITAR_FRETTED_PALM];
                    pf_pluck_palm(st,rho,.001*g->p[PF_GUITAR_PALM_MM]/(scale_m(g)*hz(open_std(g,s))/hz(midi)));
                    if(corner>0)pf_pluck_palm_relax(st,corner,g->p[PF_GUITAR_PALM_RESIDUAL]);
                }
                else if(art==PF_ART_MUTED)pf_pluck_touch(st,.016/(scale_m(g)*hz(open_std(g,s))/hz(midi)),100*g->p[PF_GUITAR_MUTE_DAMP]);
            }
            else{
                pf_pluck_material(st,g->sr,midi,vel,s,pos,(int)g->p[PF_GUITAR_TREBLES]);
                if(g->p[PF_GUITAR_FINGER_HZ]>0)pf_pluck_soft(st,g->p[PF_GUITAR_FINGER_HZ]*pow(fmax(.5,fmin(1.8,vel*1.27)),g->p[PF_GUITAR_FINGER_DYN]));
                if(g->p[PF_GUITAR_REAL_LOSS]>0||g->p[PF_GUITAR_REAL_BRIDGE]>0||g->p[PF_GUITAR_REAL_CROSS]>0)
                    pf_pluck_real(st,g->p[PF_GUITAR_REAL_LOSS],g->p[PF_GUITAR_REAL_BRIDGE],g->p[PF_GUITAR_REAL_CROSS],g->p[PF_GUITAR_REAL_DETUNE]);
            }
            if(input&&g->loading&&input->loading>0&&input->loading<=g->loading_count){
                for(int j=0;j<PF_PLUCK_MODES;j++){
                    double loss=g->loading[input->loading-1][j];st->body_loss[j]=isfinite(loss)?fmax(0,fmin(10,loss)):0;
                }
                st->pitch_ready=0;pf_pluck_pitch(st,midi,s,0);
            }
            pluck_tone(g,s-1,input&&isfinite(input->tilt_db_octave)?fmax(-2,fmin(2,input->tilt_db_octave)):0);
            if(g->p[PF_GUITAR_PRELOAD]>0&&g->p[PF_GUITAR_TREBLES]<2.5&&!is_bass(g))pf_pluck_preload(st,.001*g->p[PF_GUITAR_PRELOAD]);
            /* A wide fretting-hand damper near a third of the speaking length. */
            if(dead_strike(g,N))pf_pluck_touch_width(st,.3,is_bass(g)?g->p[PF_GUITAR_DEAD_TOUCH]:8000,.25);
            {int pu=(int)g->p[PF_GUITAR_PICKUP];if(is_bass(g)){pu=bass_pickup(g);if(pu>0)pf_pluck_pickup(st,BPU_X[pu],BPU_D[pu]);}else if(pu>0)pf_pluck_pickup(st,PU_X[pu],PU_D[pu]);}
            if(harmonic){
                double length=scale_m(g)*hz(open_std(g,s))/hz(open);
                double position,width=g->p[PF_GUITAR_HARM_WIDTH]/650.;
                /* Exact geometry, opt-in: damping at x/L, not a rounded node.
                 * Off-node touches therefore damp rather than retune the modes.
                 * Keep the legacy branch untouched for existing performances. */
                if(g->p[PF_GUITAR_HARM_FRACTIONAL]>.5){
                    double f=isfinite(N->art_param)&&N->art_param>0?N->art_param:12;
                    if(f>36)f=36;
                    position=1-exp2(-f/12)+g->p[PF_GUITAR_HARM_OFFSET]*1e-3/length;
                    if(position<0)position=0;if(position>1)position=1;
                }else{
                    int fret=N->art_param>0?(int)lrintf(N->art_param):12;
                    int node=fret==12?2:fret==7?3:fret==5?4:fret==4?5:(int)lrint(1/(1-pow(2,-fret/12.)));
                    position=1./node+g->p[PF_GUITAR_HARM_OFFSET]*1e-3/length;
                }
                if(width>0)pf_pluck_touch_width(st,position,g->p[PF_GUITAR_HARM_RHO],width);
                else pf_pluck_touch(st,position,g->p[PF_GUITAR_HARM_RHO]);
            }
        }else if(is_bass(g)&&art==PF_ART_SLIDE){
            st->n_frets=0;st->dead_loss=0;
        }else if(art==PF_ART_HAMMER_ON||art==PF_ART_PULL_OFF){
            double amount=N->art_param>0?N->art_param:(art==PF_ART_HAMMER_ON?g->p[PF_GUITAR_HAMMER_MM]:g->p[PF_GUITAR_PULL_MM])/1000;
            pf_pluck_legato(st,N->pitch,s,amount,g->p[PF_GUITAR_SLUR_CONTACT]/1000);
            if(g->tone_active[s-1])for(int j=0;j<st->count;j++)st->rad[j]*=g->tone_gain[s-1][j];
        }
        if(!used)g->order[g->n_order++]=s;
        st->damper=g->p[PF_GUITAR_DAMPER];
        g->owner[s-1]=i;return;
    }
    if(g->owner[s-1]!=i)return;
    /* A slurred or tied successor at this frame keeps the string fretted, as does a slur,
     * slide or tie that starts within 150 ms of this note's end (aligned MIDI, or a take's
     * timing jitter, may leave a gap). */
    for(int k=g->cursor;k<g->nev&&g->ev[k].frame==e->frame;k++){
        const pf_guitar_event *x=&g->ev[k];
        if(x->kind==1&&g->string[x->note]==s){if(g->score->notes[x->note].articulation!=PF_ART_NORMAL&&g->score->notes[x->note].articulation!=PF_ART_HARMONIC&&g->score->notes[x->note].articulation!=PF_ART_MUTED)return;break;}
    }
    for(int k=i+1;k<g->n;k++){
        const pf_note *M=&g->score->notes[k];double gap=M->start-g->end[i];
        if(g->string[k]==s&&connected_art(M->articulation)&&gap>=0&&gap<.15)return;
    }
    pf_pluck_release(st);
}

static int grender(void *self,float *left,float *right,int frames)
{
    pf_guitar *g=self;int done=0;
    while(done<frames){
        int trem=g->p[PF_GUITAR_TREMOLO]>.5,B=trem?16:PF_GUITAR_BLOCK;   /* the bridge needs a finer control rate */
        long block_end=(g->pos/B+1)*B,stop=g->pos+(frames-done);
        if(block_end<stop)stop=block_end;
        /* events at this frame, then the segment up to the next event */
        int k=g->cursor;
        while(k<g->nev&&g->ev[k].frame<=g->pos){
            if(g->ev[k].frame==g->pos){int c=g->cursor;g->cursor=k;apply_event(g,&g->ev[k]);g->cursor=c;}
            k++;
        }
        g->cursor=k;
        if(g->cursor<g->nev&&g->ev[g->cursor].frame<stop)stop=g->ev[g->cursor].frame;
        int len=(int)(stop-g->pos);
        float *m=g->mono;memset(m,0,sizeof(float)*(size_t)len);
        double t=g->pos/g->sr;
        for(int q=0;q<g->n_order;q++){
            int s=g->order[q],i=g->owner[s-1];if(i<0)continue;
            const pf_note *N=&g->score->notes[i];
            double pitch=note_pitch(g,i,t),damping=N->articulation==PF_ART_MUTED&&g->p[PF_GUITAR_TREBLES]<2.5?g->p[PF_GUITAR_MUTE_DAMP]:
                dead_strike(g,N)?(is_bass(g)?g->p[PF_GUITAR_DEAD_DAMP]:120):0;
            int changed=!g->str[s-1].pitch_ready||g->str[s-1].last_midi!=pitch||g->str[s-1].last_damping!=damping||g->str[s-1].last_string!=s;
            pf_pluck_pitch(&g->str[s-1],pitch,s,damping);
            if(changed&&g->tone_active[s-1])for(int j=0;j<g->str[s-1].count;j++)g->str[s-1].rad[j]*=g->tone_gain[s-1][j];
            if(trem)pf_pluck_tension(&g->str[s-1],g->ratio[s-1]);
            pf_pluck_process(&g->str[s-1],m,len);
        }
        for(int s=0;s<6;s++)if(g->tail_g[s]>0){      /* restrike tails: a raised-cosine fade */
            float *b=g->tail_buf;memset(b,0,sizeof(float)*(size_t)len);pf_pluck_process(&g->tail[s],b,len);
            double step=1/(g->p[PF_GUITAR_RESTRIKE_MS]*.001*g->sr+1);
            for(int q=0;q<len;q++){m[q]+=(float)(b[q]*.5*(1-cos(3.141592653589793*g->tail_g[s])));g->tail_g[s]-=step;if(g->tail_g[s]<=0){g->tail_g[s]=0;break;}}
        }
        if(electric(g)){
            if(g->amp_dirty)electric_setup(g);
            if(g->p[PF_GUITAR_PICK_CONTACT]>0&&g->p[PF_GUITAR_PICKUP]>.5){      /* pick contact before a strike, in the string signal (ahead of the coil) */
                int nn=g->n;const pf_note *N=g->score->notes;double T=g->p[PF_GUITAR_PICK_CONTACT_MS]*.001,lev=g->p[PF_GUITAR_PICK_CONTACT];
                if(g->pc_k>nn||(g->pc_k>0&&N[g->pc_k-1].start>t))g->pc_k=0;
                for(int q=0;q<len;q++){
                    double tq=t+q/g->sr;
                    while(g->pc_k<nn&&N[g->pc_k].start<=tq)g->pc_k++;
                    int k=g->pc_k;g->pc_seed=g->pc_seed*1664525u+1013904223u;double w=g->pc_seed/4294967296.-.5,hpn=w-g->pc_x1;g->pc_x1=w;
                    if(k>0&&k<nn){double d=N[k].start-tq,since=N[k].start-N[k-1].start;
                        if(d<T&&since<.33&&since>.03){double r=1-d/T,v=N[k].velocity/127.;m[q]+=(float)(lev*.005*v*sqrt(r)*hpn);}}
                }
            }
            if(g->p[PF_GUITAR_RATTLE]>0&&g->p[PF_GUITAR_PICKUP]>.5){      /* string rattle: high-passed noise riding on the string signal's own envelope */
                double lev=g->p[PF_GUITAR_RATTLE],au=1-exp(-1/(.001*g->sr)),ad=1-exp(-1/(.012*g->sr)),an=1-exp(-2*3.141592653589793*500/g->sr),apk=exp(-1/(.3*g->sr)),fade=g->p[PF_GUITAR_RATTLE_FADE];
                for(int q=0;q<len;q++){
                    double x=fabs(m[q]);g->rt_env+=(x>g->rt_env?au:ad)*(x-g->rt_env);
                    g->rt_seed=g->rt_seed*1664525u+1013904223u;double w=g->rt_seed/4294967296.-.5;g->rt_x1+=an*(w-g->rt_x1);g->rt_x2+=an*(g->rt_x1-g->rt_x2);   /* mid-heavy: real muted notes carry it mostly at 0.4-2.5 kHz */
                    if(g->rt_env>g->rt_pk)g->rt_pk=g->rt_env;else g->rt_pk*=apk;
                    m[q]+=(float)(lev*RATTLE_K*g->rt_env*(fade>0&&g->rt_pk>0?pow(g->rt_env/g->rt_pk,fade):1)*g->rt_x2);
                }
            }
            if(g->p[PF_GUITAR_PICKUP]>.5)for(int q=0;q<len;q++){      /* coil + cable resonance */
                double x=m[q],y=g->pu_b[0]*x+g->pu_z[0];
                g->pu_z[0]=g->pu_b[1]*x-g->pu_a[1]*y+g->pu_z[1];g->pu_z[1]=g->pu_b[2]*x-g->pu_a[2]*y;m[q]=(float)(y*g->pu_gain*g->pu_trim);
            }
            if(g->p[PF_GUITAR_KILL]>.5&&g->p[PF_GUITAR_PICKUP]>.5){      /* kill switch, at the guitar's output: the contact closes in a fraction of a millisecond */
                int mode=(int)(g->p[PF_GUITAR_KILL]+.5),nn=g->n,nc=g->score?g->score->n_controls:0;const pf_note *N=g->score->notes;const pf_control *C=g->score?g->score->controls:0;
                double gap=g->p[PF_GUITAR_KILL_GAP]*.001,rate=g->p[PF_GUITAR_KILL_RATE],a=1-exp(-1/(.00025*g->sr));
                if(g->kill_k>nn||(g->kill_k>0&&N[g->kill_k-1].start>t))g->kill_k=0;
                for(int q=0;q<len;q++){
                    double tq=t+q/g->sr;int on=0;
                    if(mode==1){for(int k=0;k<nc&&C[k].t<=tq;k++)if(C[k].kind==PF_CTL_KILL)on=C[k].value>=.5f;}
                    else if(mode==2){double ph=tq*rate;ph-=floor(ph);on=ph>=1-gap*rate;}
                    else{      /* the next strike: a note starting more than 30 ms after the one before it (not another string of the same strum); the gap is at most half the time since that one */
                        while(g->kill_k<nn&&N[g->kill_k].start<=tq)g->kill_k++;
                        int k=g->kill_k;while(k>0&&k<nn&&N[k].start-N[k-1].start<=.03)k++;
                        if(k>0&&k<nn){double d=N[k].start-N[k-1].start,ge=gap<.5*d?gap:.5*d;on=N[k].start-tq<=ge;}}
                    g->kill_c+=a*(on-g->kill_c);m[q]=(float)(m[q]*(1-g->kill_c));
                }
            }
            if(g->p[PF_GUITAR_WAH]>.5&&g->p[PF_GUITAR_WAH]<1.5){double w=wah_lane(g,t);if(w>=0)g->amp.wah_pos=w<0?0:w>1?1:w;}
            if(g->p[PF_GUITAR_AMP]>.5||g->p[PF_GUITAR_PEDAL]>.5||g->p[PF_GUITAR_WAH]>.5)pf_amp_process(&g->amp,m,len);
        }
        float gain=g->p[PF_GUITAR_GAIN_DB]==0?1.f:(float)pow(10,g->p[PF_GUITAR_GAIN_DB]/20);
        for(int q=0;q<len;q++){float y=m[q]*gain;left[done+q]=y;if(right)right[done+q]=y;}
        if(trem)bridge_run(g,t,len);
        done+=len;g->pos+=len;
    }
    int active=0;for(int s=0;s<6;s++)if(g->owner[s]>=0)active++;
    return active;
}
static double gtime(const void *self){const pf_guitar *g=self;return g->pos/g->sr;}
static int gsounding(const void *self,pf_sounding *out,int max)
{
    const pf_guitar *g=self;int c=0;
    for(int s=0;s<6&&c<max;s++){
        int i=g->owner[s];if(i<0)continue;
        double e=pf_pluck_energy(&g->str[s]);if(!(e>1e-12))continue;
        double level=sqrt(e)*30;if(level>1)level=1;
        double bar=g->p[PF_GUITAR_TREMOLO]>.5?6*log2(g->ratio[s]):0;
        out[c++]=(pf_sounding){i,(float)(note_pitch(g,i,g->pos/g->sr)+bar),(float)level,(signed char)(s+1),g->fret[i]};
    }
    return c;
}

const pf_instrument pf_instrument_guitar={"guitar",gsize,ginit,gpcount,gpinfo,gget,gset,gload,gseek,grender,gtime,gsounding};
