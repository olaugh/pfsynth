#!/usr/bin/env python3
"""PFTracker's sound bank and example songs -> src/trk/songs/*.pft. All original. `--clips DIR` also writes one short song a sound, for listening pages."""
import sys
from pathlib import Path
OUT=Path(__file__).resolve().parent.parent/'src/trk/songs'
NM='C- C# D- D# E- F- F# G- G# A- A# B-'.split()
nn=lambda m:m if isinstance(m,str) else NM[m%12]+str(m//12-1)
SY=lambda **k:('synth',k); D=lambda t,**k:('drum',{'Drum':t,**k})
P=lambda s:s.replace('_',' ')
# parameter names with spaces are written with _ here
BANK=[
 ('Glass sequence',*SY(Osc_1=1,Width_1=.25,Osc_2=1,Width_2=.3,Osc_2_level=.45,Osc_2_pitch=19,Osc_2_fine=3,Unison=4,Detune=26,Spread=1,Filter=1,Cutoff=.7,Resonance=.18,Envelope=1.2,Key_follow=.5,**{'High-pass':.4},F_decay=.12,Attack=.002,Decay=.16,Sustain=.25,Release=.05,Drift=.5,Drive=.25,Delay=.55,Reverb=.16,Level=-8.0)),
 ('Silver sequence',*SY(Osc_1=0,Osc_2=0,Osc_2_level=.8,Osc_2_pitch=12,Unison=3,Detune=18,Spread=.9,Filter=0,Cutoff=.5,Resonance=.35,Envelope=2.6,F_decay=.14,**{'High-pass':.34},Decay=.2,Sustain=.1,Release=.08,Delay=.45,Reverb=.15,Level=-4.0)),
 ('Slow pad',*SY(Osc_1=1,Width_1=.5,Osc_2=0,Osc_2_level=.7,Osc_2_fine=6,Unison=6,Detune=22,Spread=1,Filter=0,Cutoff=.46,Resonance=.08,Envelope=1.1,F_attack=1.6,F_decay=3,F_sustain=.5,F_release=1.5,Attack=.7,Decay=2,Sustain=.85,Release=1.6,LFO_rate=.23,LFO_to_width=.22,LFO_to_cutoff=.25,Chorus=.5,Reverb=.45,Level=-21.6)),
 ('String machine',*SY(Osc_1=0,Osc_2=0,Osc_2_level=.6,Osc_2_pitch=12,Unison=4,Detune=12,Spread=1,Filter=1,Cutoff=.66,Envelope=0,**{'High-pass':.38},Attack=.25,Decay=1,Sustain=.9,Release=.7,Chorus=.9,Reverb=.3,Level=-16.9)),
 ('Reed flute',*SY(Osc_1=2,Osc_2=1,Width_2=.35,Osc_2_level=.16,Osc_2_pitch=0,Osc_2_fine=4,Noise=.05,Unison=2,Detune=7,Spread=.6,Filter=0,Cutoff=.6,Resonance=.12,Envelope=.9,F_attack=.05,F_decay=.35,F_sustain=.35,Attack=.045,Decay=.4,Sustain=.8,Release=.22,LFO_rate=5.1,LFO_to_pitch=16,**{'LFO_fade-in':.5},Glide=.12,Drift=.6,Delay=.3,Reverb=.35,Level=-10.3)),
 ('Round bass',*SY(Osc_1=2,Osc_2=0,Osc_2_level=.28,Sub=.55,Filter=0,Cutoff=.36,Resonance=.12,Envelope=2.2,F_decay=.11,Key_follow=.4,Attack=.002,Decay=.35,Sustain=.45,Release=.07,Drive=.35,Vel_to_volume=.5,Level=-3.2)),
 ('Saw bass',*SY(Osc_1=0,Osc_2=1,Osc_2_level=.7,Osc_2_fine=8,Sub=.35,Unison=2,Detune=10,Spread=.35,Filter=0,Cutoff=.33,Resonance=.28,Envelope=3,F_decay=.18,Attack=.002,Decay=.3,Sustain=.6,Release=.06,Drive=.45,Level=-3.4)),
 ('Dark roller',*SY(Osc_1=0,Osc_2=0,Osc_2_level=1,Osc_2_fine=-14,Unison=3,Detune=34,Spread=.4,Sub=.5,Filter=0,Cutoff=.35,Resonance=.15,Envelope=.6,F_decay=.6,F_sustain=.4,LFO_rate=.4,LFO_to_cutoff=.7,Attack=.006,Decay=.5,Sustain=.9,Release=.12,Drive=.6,Level=-2.1)),
 ('Sync lead',*SY(Osc_1=1,Osc_2=0,Osc_2_level=1,Osc_2_pitch=7,Sync='on',Unison=2,Detune=9,Spread=.5,Filter=1,Cutoff=.78,Envelope=1,LFO_rate=5.5,LFO_to_pitch=12,**{'LFO_fade-in':.4},Attack=.004,Decay=.5,Sustain=.75,Release=.12,Glide=.07,Drive=.4,Delay=.3,Reverb=.18,Level=-11.7)),
 ('Super saw',*SY(Osc_1=0,Osc_2=0,Osc_2_level=.7,Osc_2_pitch=12,Unison=6,Detune=38,Spread=1,Filter=1,Cutoff=.8,Envelope=.5,**{'High-pass':.3},Attack=.004,Decay=.6,Sustain=.75,Release=.25,Reverb=.3,Delay=.2,Duck=.5,Level=-18.0)),
 ('House stab',*SY(Osc_1=0,Osc_2=1,Osc_2_level=.6,Osc_2_pitch=0,Osc_2_fine=7,Unison=3,Detune=16,Spread=.8,Filter=0,Cutoff=.42,Resonance=.25,Envelope=3.4,F_decay=.16,Attack=.002,Decay=.28,Sustain=0,Release=.12,Drive=.3,Reverb=.3,Delay=.2,Level=-10.1)),
 ('Metal bell',*SY(Osc_1=3,Osc_2=3,Osc_2_pitch=19,Osc_2_fine=11,Cross_mod=.42,Unison=2,Detune=6,Spread=.8,Filter=1,Cutoff=.85,Envelope=.6,F_decay=.8,Attack=.001,Decay=1.3,Sustain=0,Release=1.1,Reverb=.4,Delay=.25,Level=-12.8)),
 ('Acid 303','303',dict(Wave=0,Cutoff=.6,Resonance=.91,Env_mod=.65,Decay=1.2,Accent=.13,Slide_time=.06,Gate=.8,Delay=.18,Level=2.9)),
 ('Acid square','303',dict(Wave=1,Cutoff=.52,Resonance=.88,Env_mod=.55,Decay=.4,Accent=.5,Slide_time=.06,Gate=.6,Delay=.2,Level=4.2)),
 ('Acid driven','303',dict(Wave=0,Cutoff=.5,Resonance=.95,Env_mod=.75,Decay=.5,Accent=.6,Slide_time=.07,Gate=.62,Drive=.75,Delay=.15,Reverb=.08,Level=-0.3)),
 ('Kick',*D(0,Tone=.45,Snap=.5,Drive=.35,Level=-4)),('Snare',*D(1,Tone=.55,Snap=.6,Level=-9,Reverb=.12)),('Clap',*D(2,Tone=.5,Level=-9,Reverb=.2)),
 ('Closed hat',*D(3,Tone=.4,Snap=.4,Level=-15,Pan=.12)),('Open hat',*D(4,Tone=.4,Snap=.2,Level=-17,Pan=.12)),('Tom',*D(5,Level=-9,Reverb=.15)),('Rim',*D(6,Level=-11,Pan=-.25,Reverb=.12,Delay=.12)),('Cowbell',*D(7,Level=-15,Pan=.3)),('Crash',*D(8,Level=-15,Reverb=.2)),
]
# sampler parts: a few bars written for the rock band or the string players, recorded when the song opens
PARTS={
 'Break':('drums','''bpm 138
beat 4
steps 64
set snare 4
set hat 1
play kick X.x.......xx....X.x.......xx....X.x.......x.......xx......x.....
play snare ....X..o.o..X..o....X..o.o..X..o....X..o.o....X..o..X..o.o....X.
play ride X.x.X.x.X.x.X.x.X.x.X.x.X.x.X.x.X.x.X.x.X.x.X.x.X.x.X.x.X...X.x.
play crash2 ..........................................................X.....'''),
 'Violin line':('violin','''bpm 172
beat 4
steps 128
set room 1
notes 0:D-5v! 12:E-5~ 16:F-5v! 28:E-5~ 32:D-5! 40:C-5~ 48:A-4v! 63:===
notes 64:A#4v! 76:C-5~ 80:D-5! 88:F-5! 96:E-5v! 112:D-5! 116:C#5~v 127:===
'''),
 'Double stops':('violin','''bpm 172
beat 4
steps 128
set room 1
notes 0:D-4+A-4*! 3:D-4+A-4* 6:F-4+D-5*! 10:A-4+F-5*! 14:A-4+E-5* 16:D-4+A-4*! 19:D-4+A-4* 22:F-4+D-5*! 26:A-4+F-5! 30:===
notes 32:A#3+F-4*! 35:A#3+F-4* 38:F-4+D-5*! 42:A#4+F-5*! 46:F-4+D-5* 48:A#3+F-4*! 51:A#3+F-4* 54:F-4+D-5*! 58:A#4+G-5! 62:===
notes 64:G-3+D-4*! 67:G-3+D-4* 70:D-4+A#4*! 74:A#4+G-5*! 78:D-4+A#4* 80:G-3+D-4*! 83:G-3+D-4* 86:D-4+A#4*! 90:A#4+G-5! 94:===
notes 96:A-3+E-4*! 99:A-3+E-4* 102:E-4+C#5*! 106:A-4+E-5*! 110:G-4+E-5* 112:A-3+E-4*! 115:A-3+E-4* 118:G-4+E-5*! 122:A-4+G-5! 126:===
'''),
 'Tremolo':('violin','''bpm 172
beat 4
steps 128
set room 1
notes 0:A-4+D-5t 32:A#4+F-5t 64:D-5+G-5t 96:C#5+A-5t 126:===
'''),
 'Plucked':('violin','''bpm 172
beat 4
steps 128
set room 1
notes 0:D-4z! 3:A-4z 6:D-5z 8:F-5z 11:D-5z 14:E-5z 16:D-4z! 19:A-4z 22:D-5z 24:F-5z 27:D-5z 30:E-5z 32:A#3z! 35:F-4z 38:D-5z 40:F-5z 43:D-5z 46:C-5z 48:A#3z! 51:F-4z 54:D-5z 56:F-5z 59:D-5z 62:C-5z 64:G-3z! 67:D-4z 70:A#4z 72:G-5z 75:A#4z 78:F-5z 80:G-3z! 83:D-4z 86:A#4z 88:G-5z 91:A#4z 94:F-5z 96:A-3z! 99:E-4z 102:C#5z 104:G-5z 107:C#5z 110:E-5z 112:A-3z! 115:E-4z 118:C#5z 120:G-5z 123:C#5z 126:E-5z
'''),
 'Fresh':('voice','''bpm 100
beat 4
steps 4
set word 1
notes 0:D-3
'''),
 'Ahh':('voice','''bpm 100
beat 4
steps 6
set word 0
notes 0:D-3
'''),
 'Guitar stab':('guitar','''bpm 100
beat 4
steps 8
set amp 3
set hand 1
notes 0:D-3+A-3+F-4! 6:==='''),
}
BANK+=[
 ('Chopped break','sampler',dict(part='Break',Keys=0,Slices=32,Tune=4,Fine=-.187,At_the_end=1,Release=.006,Drive=.42,Level=5)),
 ('Crushed break','sampler',dict(part='Break',Keys=0,Slices=32,Tune=4,Fine=-.187,At_the_end=1,Release=.006,Rough=.45,Drive=.35,Filter=3,Cutoff=.42,Level=2)),
 ('Stretched break','sampler',dict(part='Break',Keys=0,Slices=32,Stretch=1,Time=2,Cycle=.032,Rough=.25,Drive=.3,Release=.01,Reverb=.1,Level=4)),
 ('Violin line','sampler',dict(part='Violin line',Keys=0,Slices=64,At_the_end=1,Attack=.004,Release=.09,Delay=.14,Reverb=.22,Level=-8)),
 ('Stretched violin','sampler',dict(part='Violin line',Keys=0,Slices=64,At_the_end=1,Stretch=1,Time=2,Cycle=.05,Tune=-12,Attack=.02,Release=.4,Rough=.3,Delay=.2,Reverb=.4,Level=-14)),
 ('Record player','turntable',dict(part='Violin line',Keys=1,Crackle=.5,Wow=.25,Wear=.4,Note_off=2,Brake=.6,Reverb=.14,Level=-7)),
 ('Scratch deck','turntable',dict(part='Ahh',Keys=1,Scratch=1,Stroke_rows=4,Reach=.2,Crackle=.15,Delay=.1,Reverb=.08,Level=-6)),
 ('Scratch: fresh','turntable',dict(part='Fresh',Keys=1,Scratch=1,Stroke_rows=4,Reach=.24,Crackle=.15,Delay=.1,Reverb=.08,Level=-6)),
 ('Double stops','sampler',dict(part='Double stops',Keys=0,Slices=64,At_the_end=1,Attack=.001,Release=.05,Drive=.2,Delay=.1,Reverb=.2,Level=-6)),
 ('Violin tremolo','sampler',dict(part='Tremolo',Keys=0,Slices=64,At_the_end=1,Attack=.02,Release=.2,Filter=1,Cutoff=.85,Reverb=.35,Level=-14)),
 ('Plucked violin','sampler',dict(part='Plucked',Keys=0,Slices=64,At_the_end=1,Release=.1,Delay=.22,Reverb=.25,Level=-5)),
 ('Ping-pong violin','sampler',dict(part='Violin line',Keys=1,Start=.03,Length=.03,At_the_end=3,Loop_from=.35,Attack=.01,Release=.1,Rough=.25,Delay=.3,Reverb=.3,Level=-13)),
 ('Growl bass','synth',dict(Osc_1=0,Osc_2=0,Osc_2_level=1,Osc_2_fine=-22,Unison=4,Detune=48,Spread=.5,Cross_mod=.12,Filter=0,Cutoff=.5,Resonance=.42,Envelope=1.6,F_decay=.16,F_sustain=.3,LFO_rate=5.73,LFO_to_cutoff=1.1,Attack=.002,Decay=.4,Sustain=.85,Release=.05,Drive=1,Vel_to_volume=.4,**{'High-pass':.28},Level=-2)),
 ('Noise riser','synth',dict(Osc_1=0,Osc_2_level=0,Noise=1,Unison=1,Filter=1,Cutoff=.45,Resonance=.45,Envelope=0,**{'High-pass':.35},Attack=1.5,Decay=1,Sustain=1,Release=.05,Reverb=.3,Level=-15)),
]
I={b[0]:i+1 for i,b in enumerate(BANK)}
class Song:
    def __init__(s,title,bpm,ch=8,**k): s.t,s.bpm,s.ch,s.k,s.p,s.o,s.use,s.ov=title,bpm,ch,k,{},[],set(),{}
    def put(s,p,r,c,n,i=0,v=None,*fx):
        if i: s.use.add(i)
        s.p[p][1].setdefault((r,c),(nn(n) if n is not None else '...',i,v,fx))
    def pat(s,p,rows=64): s.p[p]=(rows,{})
    def text(s,every=False):
        ps={}
        o=['PFTRACKER 1','title '+s.t,f'bpm {s.bpm}','speed 6','beat 4',f'channels {s.ch}']+[f'{k} {v}' for k,v in s.k.items()]+['order '+' '.join(map(str,s.o))]
        for i,(n,k,pr) in enumerate(BANK,1):
            if every or i in s.use:
                pr={**pr,**s.ov.get(i,{})}; q=pr.pop('part',None)
                if q: pr={'Sample':ps.setdefault(q,len(ps)+1),**pr}
                o.append(f'inst {i:02X} {k} {n}')
                o+=[f' {P(a)} {1 if b=="on" else b}' for a,b in pr.items()]
        for q,i in ps.items(): o+=[f'part {i} {PARTS[q][0]} {q}']+[' '+l for l in PARTS[q][1].strip().split('\n')]
        for p,(rows,c) in sorted(s.p.items()):
            o.append(f'pattern {p} {rows}')
            for (r,ch),(n,i,v,fx) in sorted(c.items()):
                f=[*fx,'...','...'][:2]; o.append(f'{r:02d} {ch} {n} {f"{i:02X}" if i else ".."} {f"{v:02X}" if v is not None else ".."} {f[0]} {f[1]}')
        return '\n'.join(o)+'\n'
def drums(s,p,rows,kick=1,hat=1,snare=1,fill=0,ch=(1,2,3)):
    K,C,H,O=I['Kick'],I['Clap'],I['Closed hat'],I['Open hat']
    for r in range(rows):
        if kick and r%4==0 and not(fill and r>=rows-4 and r%4==0 and fill>1): s.put(p,r,ch[0],60,K,0x3C)
        if snare and r%8==4: s.put(p,r,ch[1],60,C,0x34)
        if hat:
            if r%4==2: s.put(p,r,ch[2],60,O if hat>1 else H,0x34)
            elif hat>1 or r%2==0: s.put(p,r,ch[2],60,H,[0x2C,0x1C,0,0x22][r%4])
        if fill and r>=rows-8 and r%2 and snare: s.put(p,r,ch[1],60,I['Snare'],0x18+3*(r-rows+8))
def glasshouse():
    """a detuned pulse sequence over slow chords, a flute line and a 303: E minor, 128"""
    s=Song('Glasshouse',128,11,delay='3 0.5 0.62',reverb='0.78 0.35',chorus=.45,master=-1)
    SEQ=[[64,0,71,76,0,67,0,71,79,0,71,0,76,67,0,71],[62,0,69,74,0,66,0,69,78,0,69,0,74,66,0,69],[60,0,67,72,0,64,0,67,79,0,67,0,72,64,0,71],[62,0,69,74,0,67,0,69,78,0,71,0,74,66,0,69]]
    CH=[(52,59,67,74),(50,57,66,74),(48,55,64,71),(50,57,62,69)]; BS=[40,38,36,38]; g=I['Glass sequence']
    MEL=[(0,71,10),(10,74,2),(12,78,4),(16,76,14),(32,74,6),(38,71,2),(40,67,8),(48,69,6),(54,74,2),(56,73,7)]
    ACID=[(0,28,1),(2,40,0),(3,28,0),(5,31,1),(6,28,0),(8,28,0),(10,43,1),(11,40,0),(13,28,0),(14,38,0),(15,40,0)]
    def seq(p,cut=None):
        for r in range(64):
            n=SEQ[r//16][r%16]
            fx=[] if cut is None else [f'Z{int(cut(r)):02X}']
            if n: s.put(p,r,4,n,g,[0x36,0x24,0x2E,0x26][r%4],*fx)
            if r%4==2: s.put(p,r,5,SEQ[r//16][0]+24,g,0x18)
    def pad(p):
        for k in range(4):
            for j in range(4): s.put(p,16*k,(7,8,9,11)[j],CH[k][j],I['Slow pad'],0x2C)     # channel 10 is the flute's and the 303's
    def bass(p):
        for r in range(64):
            if r%4 and (r%16) not in (7,): s.put(p,r,6,BS[r//16]+(12 if r%16 in(6,14) else 0),I['Round bass'],[0,0x24,0x34,0x28][r%4])
            elif r%4==0: s.put(p,r,6,'===')
    def mel(p):
        for r,n,l in MEL: s.put(p,r,10,n,I['Reed flute'],0x34,*(['306'] if r in(10,12,38,54) else []))
        s.put(p,63,10,'===')
    def acid(p,ch,base):
        for k in range(4):
            for j,(q,n,a) in enumerate(ACID):
                r=16*k+q; s.put(p,r,ch,n+[0,-2,-4,-2][k],I['Acid 303'],0x40 if a else 0x2C,f'Z{int(base+60*r/64):02X}',*(['320'] if q in(3,11,15) else []))
    s.pat(0); seq(0,lambda r:80+.75*r); s.pat(1); seq(1); pad(1); drums(s,1,64,1,0,0)
    s.pat(2); seq(2); pad(2); bass(2); drums(s,2,64,1,1,1,1)
    s.pat(3); seq(3); pad(3); bass(3); mel(3); drums(s,3,64,1,2,1,1); s.put(3,0,2,60,I['Crash'],0x34)
    s.pat(4); seq(4,lambda r:128-.5*r); acid(4,10,70); drums(s,4,64,1,2,0); s.pat(5); seq(5); bass(5); acid(5,10,110); drums(s,5,64,1,2,1,2); s.put(5,0,2,60,I['Crash'],0x34)
    s.pat(6); seq(6,lambda r:128-1.1*r); pad(6)
    s.ov[I['Slow pad']]={'Duck':.45,'Attack':.35,'Release':.4,'F release':.4}; s.ov[g]={'Duck':.2}; s.ov[I['Round bass']]={'Duck':.5}; s.o=[0,1,2,3,3,4,5,3,6]
    for p in s.p:       # whoever rests in a pattern lets go of the last one's note
        for c in range(6,12): s.put(p,0,c,'===')
    return s
def acid():
    """two 303s and a drum machine, A minor, 134"""
    s=Song('Wet Pavement',134,7,delay='3 0.4 0.5',reverb='0.6 0.5',master=-1); A,B=I['Acid 303'],I['Acid square']
    L=[(0,33,1,0),(1,33,0,0),(2,45,0,1),(4,33,0,0),(6,36,1,0),(7,45,0,1),(8,43,0,1),(10,33,0,0),(11,33,1,0),(12,57,0,0),(14,40,0,0),(15,43,0,1)]
    M=[(0,45,1,0),(3,57,0,0),(4,55,0,1),(6,45,0,0),(8,48,1,0),(9,60,0,1),(11,45,0,0),(14,52,1,0),(15,57,0,1)]
    def line(p,ch,ins,pt,f):
        for k in range(4):
            for q,n,a,sl in pt: r=16*k+q; s.put(p,r,ch,n,ins,0x40 if a else 0x2E,f'Z{max(0,min(255,int(f(r)))):02X}',*(['330'] if sl else []))
    for p,(d,x,y) in enumerate([((1,0,0,0),lambda r:50+.6*r,None),((1,1,0,0),lambda r:88+.6*r,None),((1,2,1,1),lambda r:126-.5*r,lambda r:60+.8*r),((1,2,1,2),lambda r:100+40*(r%32)/32,lambda r:120),((0,1,0,0),lambda r:140-1.2*r,None),((1,2,1,1),lambda r:120+30*((r//8)%2),lambda r:150-.8*r)]):
        s.pat(p); drums(s,p,64,*d); line(p,4,A,L,x)
        if y: line(p,5,B,M,y)
        if d[2]:
            for r in (3,11,19,27,35,43,51,59): s.put(p,r,6,60,I['Rim'],0x2A)
        if p in(2,5): s.put(p,0,7,60,I['Crash'],0x34)
    s.o=[0,1,2,3,4,2,5,3]; return s
def catgut():
    """drum'n'bass, D minor, 172: a break and violin parts, all written here and chopped by the sampler, two records and a snarling bass"""
    s=Song('Catgut',172,15,delay='3 0.42 0.5',reverb='0.8 0.35',master=-1); B,V,DS,PZ,TR,GR=(I[k] for k in('Chopped break','Violin line','Double stops','Plucked violin','Violin tremolo','Growl bass'))
    # channels: 1 break, 2 bass growl, 3 kick, 4 bass, 5 violin, 6 violin chops, 7-10 pad, 11 deck, 12 crash, 13 second violin, 14 riser, 15 snare and extra break
    CH=[(50,57,64,65),(46,53,60,65),(43,58,62,69),(45,55,61,64)]; ROOT=[38,34,31,33]                                  # Dm9, Bbmaj9, Gm9, A7: two bars each
    # the break in 32 slices of two steps; a run of slices plays on by itself, so only the cuts are written: (row, slice, effects)
    A=[(0,0),(4,2),(8,0),(12,6),(16,0),(20,2),(22,3),(26,5),(28,6),(32,16),(36,18),(42,5),(44,6),(48,0),(52,2),(56,24),(60,26)]
    Bb=[(0,0),(4,2),(6,3),(10,1),(12,2),(16,16),(20,18),(26,21),(28,23),(32,0),(34,1),(36,2),(40,10),(44,2),(46,2),(48,24),(52,26),(58,29),(60,31)]
    C=[(0,0),(4,2),(8,5),(10,5),(12,6),(14,7),(16,0),(18,0),(20,2),(24,4),(28,2,'R03'),(32,16),(36,18),(40,20),(44,6),(48,2),(50,2),(52,2),(53,2),(54,2),(55,2),(56,2,'E01'),(60,6)]
    def brk(p,cuts,ins=B,ch=1,v=0x34,z=None,lo=0,hi=64):
        for r,k,*fx in cuts:
            if lo<=r<hi: s.put(p,r,ch,48+k,ins,v,*fx,*([f'Z{int(z(r)):02X}'] if z else []))
    def pad(p,half,z=None,v=0x2A):
        for k in (0,1):
            for j in range(4): s.put(p,32*k,7+j,CH[2*half+k][j],I['Slow pad'],v,*([f'Z{int(z(32*k)):02X}'] if z else []))
    def fx(p,r,ch,*f): s.put(p,r,ch,None,0,None,*f)
    def bass(p,half,busy):
        for k in (0,1):
            n=ROOT[2*half+k]; b=32*k; e=n+12
            L=[(0,n,0x3C),(6,n,0x30),(10,e,0x36),(14,n,0x38),(20,n+7,0x34,'308'),(24,n,0x3A)] if not busy else [(0,n,0x3C),(3,n,0x2E),(6,e,0x38,'310'),(10,n,0x3A),(14,n+3 if n in(38,31) else n+4,0x34,'308'),(16,n+7,0x38,'308'),(22,e,0x34),(24,n,0x3C),(28,n-2 if n==38 else n+2,0x34,'306')]
            for r,m,v,*f in L: s.put(p,b+r,4,m,I['Dark roller'],v,*f)
            # the growl answers above it: its filter opens a different way on every hit
            for r,m,v,z,*f in ([(0,e,0x38,0x68),(6,e,0x2E,0x90),(14,e,0x38,0xA8),(24,e+12,0x34,0x78),(28,e,0x30,0xA0,'306')] if not busy else [(0,e,0x3A,0x70),(3,e,0x30,0x98),(6,e+12,0x34,0xB0),(10,e,0x3A,0x60),(14,e+3 if n in(38,31) else e+4,0x34,0xA8),(16,e,0x3A,0x90),(18,e,0x34,0xB8),(22,e+12,0x34,0x80),(24,e,0x3C,0xC0),(28,e-2 if n==38 else e+2,0x36,0x90,'306')]): s.put(p,b+r,2,m,GR,v,f'Z{z:02X}',*f)
    def kick(p,rows,v=0x34):
        for r in rows: s.put(p,r,3,60,I['Kick'],v)
    line=lambda p,half,ins=V,v=0x34,ch=5,*f: s.put(p,0,ch,48+32*half,ins,v,*f)
    def chop(p,half):          # pieces of the line as a rhythm, each beginning where a note does and let go after a row and a half
        h=32*half
        for r,k,*f in ([(0,0),(3,0),(6,8),(10,8),(12,14),(16,24),(22,24),(26,16),(28,20),(32,16),(35,16),(38,24),(42,24),(44,20),(48,8),(54,8),(58,16,'E01'),(60,0)] if not half else [(0,0),(3,0),(6,8),(10,8),(12,12),(16,16),(22,16),(26,0),(28,6),(32,16),(35,16),(38,24),(42,24),(44,16),(48,24),(52,26),(54,26),(56,16),(60,16,'E01')]):
            s.put(p,r,6,48+h+k,V,0x30,'K09' if not f else f[0])
    def snares(p,rows,v0,v1,z0=0x60,z1=0x90):
        for j,r in enumerate(rows): u=j/max(1,len(rows)-1); s.put(p,r,15,50,B,int(v0+(v1-v0)*u),f'Z{int(z0+(z1-z0)*u):02X}')
    crash=lambda p: s.put(p,0,12,60,I['Crash'],0x40)
    def scratch(p,L,ins='Scratch deck'):
        for r,sc,n in L: s.put(p,r,11,n,I[ins],0x38,f'E{sc:02X}')
    def riser(p,a,b,v0,v1):
        s.put(p,0,14,60,I['Noise riser'],0x30,f'Z{a:02X}')
        for r in range(2,56,2): fx(p,r,14,f'Z{int(a+(b-a)*r/56):02X}')
        s.put(p,56,14,'===')
    # --- the build: a worn record alone, then plucked strings, the break far away, tremolo, and everything tightening until it is cut off
    s.pat(0); s.put(0,0,11,60,I['Record player'],0x36); pad(0,0,lambda r:80)
    s.pat(1); pad(1,1,lambda r:92+r/3)
    s.pat(2); pad(2,0,lambda r:104); line(2,0,PZ,0x34,13); brk(2,[(0,0),(32,16)],z=lambda r:0x34+r/3,v=0x26); s.put(2,0,4,38,I['Dark roller'],0x24,'Z48'); s.put(2,32,4,34,I['Dark roller'],0x26,'Z50')
    s.pat(3); pad(3,1,lambda r:112); line(3,1,PZ,0x38,13); brk(3,A,z=lambda r:0x48+.6*r,v=0x2C); s.put(3,0,4,31,I['Dark roller'],0x28,'Z58'); s.put(3,32,4,33,I['Dark roller'],0x2A,'Z60'); line(3,1,V,0x26)
    s.pat(4); pad(4,0,lambda r:120+r/4); line(4,0,TR,0x2A,5); line(4,0,PZ,0x34,13); brk(4,Bb,z=lambda r:0x70+.5*r,v=0x30); kick(4,range(0,64,8),0x1C); riser(4,0x30,0x68,0,0); s.put(4,0,4,38,I['Dark roller'],0x2A,'Z60'); s.put(4,32,4,34,I['Dark roller'],0x2C,'Z68'); snares(4,range(36,64,8),0x18,0x20)
    s.pat(5); pad(5,1,lambda r:134+r/4); line(5,1,TR,0x34,5); kick(5,[*range(0,32,4),*range(32,48,2)],0x1C); riser(5,0x68,0xC8,0,0); snares(5,[*range(0,16,4),*range(16,32,2),*range(32,56)],0x16,0x2E)
    s.put(5,0,4,31,I['Dark roller'],0x2C,'Z70','101')
    for r in range(1,56): fx(5,r,4,'101',f'Z{0x70+r:02X}')
    s.put(5,0,13,57,I['Ping-pong violin'],0x22,'102')
    for r in range(1,56): fx(5,r,13,'102','A10' if r%4==0 else '...')
    for r,g in((0,'G66'),(16,'G33'),(32,'G22'),(44,'G11')):          # the kill switch on the pads, faster and faster
        for c in range(7,11): s.put(5,r,c,None,0,None,g) if r%32 else s.put(5,r,c,CH[2+(r>0)][c-7],I['Slow pad'],0x30,g)
    for c in(4,5,7,8,9,10,13,15): s.put(5,56,c,'^^^' if c!=4 else '===')
    scratch(5,[(56,12,62),(60,4,62)],'Scratch: fresh')
    # --- the first drop
    s.pat(6); crash(6); brk(6,A); bass(6,0,0); kick(6,(0,10,32,42)); chop(6,0)
    s.pat(7); brk(7,Bb); bass(7,1,0); kick(7,(0,10,32,40)); chop(7,1); scratch(7,[(56,6,60),(60,8,60)])
    s.pat(8); crash(8); brk(8,A); bass(8,0,1); kick(8,(0,10,32,42)); line(8,0); pad(8,0,v=0x22); s.put(8,0,13,'===')
    s.pat(9); brk(9,C); bass(9,1,1); kick(9,(0,10,32,42)); line(9,1); pad(9,1,v=0x22); fx(9,48,5,'G33'); fx(9,56,5,'G22')
    # --- the breakdown: the line an octave down and twice as long, the old samplers' way, over plucked strings, then the break stretched to a crawl
    s.pat(10); s.put(10,0,5,48,I['Stretched violin'],0x34); pad(10,0,lambda r:96); line(10,0,PZ,0x26,13)
    s.pat(11); pad(11,1,lambda r:104+r); s.put(11,0,5,80,I['Stretched violin'],0x34); s.put(11,32,5,96,I['Stretched violin'],0x34); line(11,1,TR,0x20,13); s.put(11,0,1,48,I['Crushed break'],0x26); s.put(11,16,1,56,I['Crushed break'],0x2A)
    for j,r in enumerate(range(32,64,4)): s.put(11,r,1,50,I['Stretched break'],0x26+2*j,f'T{0x80+6*j:02X}')
    # --- the second drop, with double stops; it climbs to a line cut to pieces by the kill switch
    s.pat(12); crash(12); brk(12,Bb); brk(12,A,I['Crushed break'],15,0x24); bass(12,0,1); kick(12,(0,10,32,42)); line(12,0,DS,0x38,13)
    s.pat(13); brk(13,C); bass(13,1,1); kick(13,(0,10,32)); line(13,1,DS,0x38,13); scratch(13,[(48,1,60),(52,4,60),(56,7,62),(60,8,60)])
    s.pat(14); crash(14); brk(14,A); brk(14,Bb,I['Crushed break'],15,0x22); bass(14,0,1); kick(14,(0,10,32,42)); line(14,0); line(14,0,DS,0x2C,13); pad(14,0,v=0x24); fx(14,48,13,'G33')
    s.pat(15); brk(15,C); bass(15,1,1); kick(15,(0,10,32,42)); line(15,1,V,0x38); line(15,1,DS,0x2C,13); pad(15,1,v=0x26)
    for r,g in((16,'G33'),(24,'G00'),(40,'G33'),(48,'G22'),(56,'G11')): fx(15,r,5,g)
    for r,g in((32,'G24'),(48,'G12')):
        for c in range(7,11): s.put(15,r,c,CH[3][c-7],I['Slow pad'],0x28,g) if r==32 else fx(15,r,c,g)
    # --- out: the record again
    s.pat(16); crash(16); pad(16,0,lambda r:112-.5*r); s.put(16,0,11,60,I['Record player'],0x36); brk(16,A,z=lambda r:0x80-1.4*r,hi=32); s.put(16,32,1,'==='); s.put(16,0,4,26,I['Dark roller'],0x30); s.put(16,16,4,'===')
    s.pat(17); pad(17,1,lambda r:100-.3*r); line(17,1,PZ,0x20,13)
    s.pat(18); crash(18); s.put(18,0,4,26,I['Dark roller'],0x34); s.put(18,0,13,48,DS,0x38,'K10'); s.put(18,0,11,'===')
    for j in range(4): s.put(18,0,7+j,(50,57,65,69)[j],I['Slow pad'],0x2A); s.put(18,32,7+j,'===')
    s.put(18,16,4,'===')
    s.o=[0,1,2,3,4,5,6,7,8,9,10,11,5,12,13,14,15,16,17,18]
    for p in s.p:           # whoever rests lets go, except the record, which runs over two patterns, and no kill switch stays on
        for c in range(1,16):
            if not(p in(1,17) and c==11) and (0,c) not in s.p[p][1]: s.put(p,0,c,'===')
            q=s.p[p][1].get((0,c))
            if q and c in(5,7,8,9,10,13) and not any(str(f).startswith('G') for f in q[3]) and len(q[3])<2: s.p[p][1][(0,c)]=(*q[:3],(*q[3],'G00'))
    s.ov[B]={'Filter':1,'Cutoff':1,'Level':6}; s.ov[I['Crash']]={'Level':-6}; s.ov[I['Slow pad']]={'Attack':.3,'Release':.6,'Duck':.3}
    s.ov[I['Dark roller']]={'Duck':.35,'Drive':1,'Cutoff':.42,'Resonance':.3,'LFO to cutoff':.9,'LFO rate':2.87,'Level':0}; s.ov[GR]={'Duck':.45}; return s
def clips(d):
    d.mkdir(parents=True,exist_ok=True); w=lambda n,s:(d/f'{n}.pft').write_text(s.text())
    def one(n,bpm,rows,notes,ins,ch=4,**k):
        s=Song(n,bpm,ch,**{**dict(delay='3 0.5 0.6',reverb='0.75 0.4'),**k}); s.pat(0,rows); s.o=[0]
        for r,c,m,v,*f in notes: s.put(0,r,c,m,I[ins] if not isinstance(m,str) else 0,v,*f)
        w(n,s)
    a=[64,0,71,76,0,67,0,71,79,0,71,0,76,67,0,71]; b=[60,0,67,72,0,64,0,67,79,0,67,0,72,64,0,71]
    sq=[(r,1,(a if r//16%2==0 else b)[r%16],[0x38,0x24,0x2E,0x26][r%4]) for r in range(64) if (a if r//16%2==0 else b)[r%16]]
    one('glass',128,64,sq,'Glass sequence'); one('silver',128,64,sq,'Silver sequence')
    ch=[(52,59,67,74),(48,55,64,71),(45,52,60,67),(50,57,62,66)]; hold=[(32*k,j+1,ch[k%4][j],0x30) for k in range(4) for j in range(4)]
    one('pad',128,128,hold,'Slow pad'); one('strings',128,128,hold,'String machine')
    mel=[(0,1,71,0x34),(10,1,74,0x30,'306'),(12,1,78,0x34,'306'),(16,1,76,0x34),(32,1,74,0x32),(38,1,71,0x30,'306'),(40,1,67,0x32),(48,1,69,0x34),(54,1,74,0x34,'306'),(56,1,76,0x36),(76,1,'===',None)]
    one('flute',128,80,mel,'Reed flute'); one('synclead',128,80,[(r,c,m-12 if isinstance(m,int) else m,v,*f) for r,c,m,v,*f in mel],'Sync lead')
    ln=[(r,1,[40,0,40,43,0,40,52,0,40,0,40,38,0,38,50,0][r%16]-(4 if r//16%2 else 0),[0x38,0x24,0x34,0x28][r%4]) for r in range(64) if [40,0,40,43,0,40,52,0,40,0,40,38,0,38,50,0][r%16]]
    one('roundbass',128,64,ln,'Round bass'); one('sawbass',128,64,ln,'Saw bass'); one('roller',174,64,[(r,1,m,0x34,*f) for r,m,*f in((0,33),(12,36),(14,38,'308'),(16,31),(28,33),(32,33),(40,45),(44,43),(48,29),(56,31))],'Dark roller')
    st=[(r+16*k,j+1,n,0x34) for k in range(4) for r in(0,3,6,10,13) for j,n in enumerate([(57,60,64,67),(57,60,64,67),(53,57,60,64),(55,59,62,65)][k])]
    one('stab',124,64,st,'House stab'); one('supersaw',138,64,[(r+16*k,j+1,n,0x34) for k in range(4) for r in(0,6,12) for j,n in enumerate([(57,64,69,72),(53,60,69,72),(60,64,67,76),(55,62,67,71)][k])],'Super saw')
    one('bell',100,48,[(r,1+r//3%4,m,0x34) for r,m in zip(range(0,42,3),(76,71,79,83,78,74,71,86,83,79,74,76,71,64))],'Metal bell')
    L=[(0,33,1,0),(1,33,0,0),(2,45,0,1),(4,33,0,0),(6,36,1,0),(7,45,0,1),(8,43,0,1),(10,33,0,0),(11,33,1,0),(12,57,0,0),(14,40,0,0),(15,43,0,1)]
    for n,ins,lo,hi in(('acid','Acid 303',70,150),('acidsquare','Acid square',90,160),('aciddriven','Acid driven',90,165)):
        one(n,130,80,[(16*k+q,1,m,0x40 if ac else 0x2E,f'Z{int(lo+(hi-lo)*(16*k+q)/80):02X}',*(['330'] if sl else [])) for k in range(5) for q,m,ac,sl in L],ins)
    s=Song('drummachine',128,8,reverb='0.6 0.5',delay='3 0.4 0.5'); s.pat(0,80); s.o=[0]; drums(s,0,64,1,2,1,1)
    for r in(3,11,14,19,27,35,43,46,51,59): s.put(0,r,4,60,I['Rim'],0x2C)
    for r in range(32,64,3): s.put(0,r,5,60,I['Cowbell'],0x24)
    s.put(0,0,6,60,I['Crash'],0x34); s.put(0,64,6,60,I['Crash'],0x38); s.put(0,64,1,60,I['Kick'],0x40)
    for r,m in((57,67),(58,67),(59,64),(60,64),(61,60),(62,57),(63,55)): s.put(0,r,7,m,I['Tom'],0x34)
    w('drummachine',s)
if __name__=='__main__':
    OUT.mkdir(parents=True,exist_ok=True); bank=Song('Sound bank',130); bank.pat(0); bank.o=[0]; (OUT/'bank.pft').write_text(bank.text(True)); (OUT/'glasshouse.pft').write_text(glasshouse().text()); (OUT/'wet-pavement.pft').write_text(acid().text()); (OUT/'catgut.pft').write_text(catgut().text())
    if '--clips' in sys.argv: clips(Path(sys.argv[sys.argv.index('--clips')+1]))
