/* cc -O2 -std=c99 tools/test_guitar_fractional.c src/host/pf_guitar.c
 * src/core/pf_pluck.c src/core/pf_amp.c -lm -o build/test-guitar-fractional
 * No reference recordings required. */
#include "../src/host/pf_guitar.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static pf_guitar g;
static double contact(float fret,int exact)
{
    const pf_instrument *v=&pf_instrument_guitar;
    pf_note n={0};n.start=0;n.end=.5;n.pitch=70;n.velocity=100;
    n.string=6;n.fret=0;n.articulation=PF_ART_HARMONIC;n.art_param=fret;
    signed char tuning[6]={63,58,54,49,44,39};
    pf_score sc={0};sc.notes=&n;sc.n_notes=1;sc.tuning=tuning;sc.n_strings=6;sc.duration=.6;
    v->init(&g,44100);v->set(&g,PF_GUITAR_HARM_FRACTIONAL,exact);
    v->set(&g,PF_GUITAR_HARM_OFFSET,0);v->set(&g,PF_GUITAR_HARM_WIDTH,0);
    assert(v->load(&g,&sc)==0);float out[1];v->render(&g,out,0,1);
    assert(isfinite(out[0]));return g.str[5].touch[0];
}
int main(void)
{
    assert(contact(2.6f,0)==contact(3.f,0)); /* old rounded map */
    assert(fabs(contact(2.6f,1)-contact(3.f,1))>.01);
    assert(fabs(contact(12,0)-contact(12,1))<1e-12);
    for(int mode=2;mode<=9;mode++){
        float f=(float)(-12*log2(1-1./mode));
        double x=1-exp2(-f/12.);
        assert(fabs(contact(f,1)-sin(3.141592653589793*x))<1e-12);
        assert(fabs(g.str[5].touch[mode-1])<1e-6);
    }
    assert(contact(NAN,1)==contact(12,1));assert(contact(INFINITY,1)==contact(12,1));
    assert(contact(-1,1)==contact(12,1));assert(contact(1000,1)==contact(36,1));
    puts("PASS: fractional geometry, modes 2–9, legacy mapping, invalid inputs");
}
