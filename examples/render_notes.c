/* The smallest complete pfsynth host: four notes on any instrument, optionally through a body, to a stereo WAV file.
 *   make example && ./build/render_notes guitar out.wav docs/guitar/bodies/g05.wav
 *   instruments: piano, guitar, violin, viola, cello, doublebass
 * The strings come out as they pull on the bridge; an acoustic instrument also needs its body (an impulse response). */
#include "../src/host/pf_instrument.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SR 44100
#define BLOCK 512

/* a mono 32-bit float or 16-bit WAV file: samples, or NULL */
static float *read_wav(const char *path, int *n)
{
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    unsigned char h[12], c[8], fmt[16] = {0}; float *x = NULL; *n = 0;
    if (fread(h, 1, 12, f) == 12 && !memcmp(h, "RIFF", 4)) while (fread(c, 1, 8, f) == 8) {
        unsigned size = c[4] | c[5] << 8 | c[6] << 16 | (unsigned)c[7] << 24;
        if (!memcmp(c, "fmt ", 4) && size >= 16) { if (fread(fmt, 1, 16, f) != 16) break; fseek(f, (long)(size - 16 + (size & 1)), SEEK_CUR); }
        else if (!memcmp(c, "data", 4)) {
            int bytes = (fmt[14] | fmt[15] << 8) / 8, kind = fmt[0] | fmt[1] << 8, ch = fmt[2]; *n = (int)(size / 4) * 4 / (bytes ? bytes : 1);
            if (ch != 1 || (bytes != 4 && bytes != 2) || (bytes == 4 && kind != 3)) break;
            x = malloc(sizeof(float) * (size_t)*n); if (!x) break;
            for (int i = 0; i < *n; i++) { short s; if (bytes == 4) { if (fread(&x[i], 4, 1, f) != 1) x[i] = 0; } else x[i] = fread(&s, 2, 1, f) == 1 ? s / 32768.f : 0; }
            break;
        } else fseek(f, (long)(size + (size & 1)), SEEK_CUR);
    }
    fclose(f); return x;
}
static void put(FILE *f, unsigned v, int bytes) { while (bytes--) { fputc((int)(v & 255), f); v >>= 8; } }

int main(int argc, char **argv)
{
    const char *id = argc > 1 ? argv[1] : "guitar", *out = argc > 2 ? argv[2] : "out.wav";
    const pf_instrument *in = pf_instrument_find(id); if (!in) { fprintf(stderr, "no instrument called %s\n", id); return 1; }

    /* 1. The caller owns the memory: the library never allocates. */
    void *self = calloc(1, in->size()); if (!self) return 1;
    in->init(self, SR);

    /* 2. Parameters go by name; pf_param_find returns -1 if this instrument has no such parameter. */
    int p = pf_param_find(in, "Let strings ring"); if (p >= 0) in->set(self, p, 1);

    /* 3. The score: times in seconds, MIDI pitch and velocity. -1 lets the instrument choose string, fret and finger. */
    int low = !strcmp(id, "doublebass") ? 28 : !strcmp(id, "violin") ? 55 : !strcmp(id, "viola") ? 48 : !strcmp(id, "cello") ? 36 : 40;
    static const int step[4] = {0, 7, 12, 16}; pf_note notes[4]; memset(notes, 0, sizeof notes);
    for (int i = 0; i < 4; i++) { notes[i].start = .5 * i; notes[i].end = .5 * i + (i == 3 ? 1.5 : .5); notes[i].pitch = (float)(low + step[i]); notes[i].velocity = (float)(70 + 10 * i); notes[i].string = notes[i].fret = notes[i].finger = -1; }
    pf_score score; memset(&score, 0, sizeof score); score.notes = notes; score.n_notes = 4; score.duration = 4;
    if (in->load(self, &score)) { fprintf(stderr, "the score did not load\n"); return 1; }

    /* 4. Render, block by block. The score must stay in memory until the end. */
    int n = (int)(score.duration * SR), nb = 0; float *L = calloc((size_t)n + BLOCK, sizeof(float)), *R = calloc((size_t)n + BLOCK, sizeof(float)); if (!L || !R) return 1;
    for (int i = 0; i < n; i += BLOCK) in->render(self, L + i, R + i, BLOCK);

    /* 5. The body, if given: a plain convolution. */
    float *body = argc > 3 ? read_wav(argv[3], &nb) : NULL; if (argc > 3 && !body) { fprintf(stderr, "cannot read %s (mono WAV, 32-bit float or 16-bit)\n", argv[3]); return 1; }
    for (int c = 0; body && c < 2; c++) { float *x = c ? R : L; for (int i = n - 1; i >= 0; i--) { double y = 0; int m = i + 1 < nb ? i + 1 : nb; for (int k = 0; k < m; k++) y += (double)body[k] * x[i - k]; x[i] = (float)y; } }

    /* 6. Any level is possible here, so bring the loudest sample to 0.9 and write the file. */
    double peak = 1e-9; for (int i = 0; i < n; i++) peak = fmax(peak, fmax(fabs(L[i]), fabs(R[i])));
    FILE *f = fopen(out, "wb"); if (!f) return 1;
    unsigned bytes = (unsigned)n * 4; fwrite("RIFF", 1, 4, f); put(f, 36 + bytes, 4); fwrite("WAVEfmt ", 1, 8, f); put(f, 16, 4); put(f, 1, 2); put(f, 2, 2); put(f, SR, 4); put(f, SR * 4, 4); put(f, 4, 2); put(f, 16, 2); fwrite("data", 1, 4, f); put(f, bytes, 4);
    for (int i = 0; i < n; i++) { put(f, (unsigned)(int)lrint(L[i] / peak * .9 * 32767), 2); put(f, (unsigned)(int)lrint(R[i] / peak * .9 * 32767), 2); }
    fclose(f); printf("%s: %d notes, %.1f s, peak %.3g before scaling -> %s\n", id, score.n_notes, score.duration, peak, out);
    free(L); free(R); free(body); free(self); return 0;
}
