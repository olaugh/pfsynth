/* sqt_hostio.c - see sqt_hostio.h. */
#include "sqt_hostio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const SQT_BODY_FILE[SQT_NINST] = {"violin", "viola", "cello", "doublebass"};   /* src/sqt/bodies/CREDITS.md */

char *sqt_read_file(const char *path, long *len)
{
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1); if (!b) { fclose(f); return 0; }
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(b); return 0; }
    fclose(f); b[n] = 0; if (len) *len = n; return b;
}

int sqt_write_file(const char *path, const char *data, long len)
{
    FILE *f = fopen(path, "wb"); if (!f) return -1;
    int ok = fwrite(data, 1, (size_t)len, f) == (size_t)len; return fclose(f) == 0 && ok ? 0 : -1;
}

static unsigned u16(const unsigned char *p) { return p[0] | p[1] << 8; }
static unsigned u32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }

float *sqt_wav_read_mono(const char *path, int *n, int *sr)
{
    long len; unsigned char *b = (unsigned char *)sqt_read_file(path, &len); if (!b) return 0;
    if (len < 12 || memcmp(b, "RIFF", 4) || memcmp(b + 8, "WAVE", 4)) { free(b); return 0; }
    int fmt = 0, ch = 0, bits = 0; const unsigned char *data = 0; long dlen = 0;
    for (long p = 12; p + 8 <= len;) {
        long sz = u32(b + p + 4);
        if (!memcmp(b + p, "fmt ", 4)) { fmt = (int)u16(b + p + 8); ch = (int)u16(b + p + 10); *sr = (int)u32(b + p + 12); bits = (int)u16(b + p + 22);
            if (fmt == 0xFFFE && sz >= 26) fmt = (int)u16(b + p + 32); }
        else if (!memcmp(b + p, "data", 4)) { data = b + p + 8; dlen = sz < len - p - 8 ? sz : len - p - 8; }
        p += 8 + sz + (sz & 1);
    }
    if (!data || ch < 1 || (fmt != 1 && fmt != 3)) { free(b); return 0; }
    int bps = bits / 8, frame = bps * ch; *n = (int)(dlen / frame); float *out = malloc(sizeof(float) * (*n > 0 ? *n : 1));
    for (int i = 0; i < *n; i++) {
        const unsigned char *q = data + (long)i * frame; float v = 0;
        if (fmt == 3 && bits == 32) memcpy(&v, q, 4);
        else if (bits == 16) v = (short)u16(q) / 32768.0f;
        else if (bits == 24) v = (float)((int)(q[0] << 8 | q[1] << 16 | (unsigned)q[2] << 24) >> 8) / 8388608.0f;
        else if (bits == 32) v = (float)((int)u32(q) / 2147483648.0);
        out[i] = v;
    }
    free(b); return out;
}

int sqt_wav_write24(const char *path, const float *x, long frames, int sr)
{
    FILE *f = fopen(path, "wb"); if (!f) return -1;
    unsigned long data = (unsigned long)frames * 6; unsigned char h[44];
    memcpy(h, "RIFF", 4); unsigned long riff = 36 + data; for (int i = 0; i < 4; i++) h[4 + i] = (unsigned char)(riff >> 8 * i);
    memcpy(h + 8, "WAVEfmt ", 8); h[16] = 16; h[17] = h[18] = h[19] = 0; h[20] = 1; h[21] = 0; h[22] = 2; h[23] = 0;
    for (int i = 0; i < 4; i++) { h[24 + i] = (unsigned char)((unsigned)sr >> 8 * i); h[28 + i] = (unsigned char)((unsigned)sr * 6 >> 8 * i); }
    h[32] = 6; h[33] = 0; h[34] = 24; h[35] = 0; memcpy(h + 36, "data", 4); for (int i = 0; i < 4; i++) h[40 + i] = (unsigned char)(data >> 8 * i);
    fwrite(h, 1, 44, f);
    unsigned char buf[6 * 1024]; long k = 0;
    for (long i = 0; i < 2 * frames; i++) {
        double v = x[i] * 8388607.0; if (v > 8388607) v = 8388607; if (v < -8388608) v = -8388608;
        int s = (int)(v < 0 ? v - .5 : v + .5); buf[k++] = (unsigned char)s; buf[k++] = (unsigned char)(s >> 8); buf[k++] = (unsigned char)(s >> 16);
        if (k == sizeof buf) { fwrite(buf, 1, (size_t)k, f); k = 0; }
    }
    fwrite(buf, 1, (size_t)k, f); return fclose(f);
}

int sqt_load_bodies(sqt_engine *e, const char *dir, char *msg, int msgcap)
{
    if (!dir && getenv("SQT_BODIES") && *getenv("SQT_BODIES")) dir = getenv("SQT_BODIES");   /* another set of body responses (A/B renders) */
    static const char *cands[] = {"src/sqt/bodies", "../src/sqt/bodies", "../../src/sqt/bodies", "bodies"};
    int found = 0; char path[1024]; msg[0] = 0;
    for (int i = 0; i < SQT_NINST; i++) {
        float *ir = 0; int n = 0, sr = 0;
        for (int c = 0; c < (dir ? 1 : 4) && !ir; c++) { snprintf(path, sizeof path, "%s/%s.wav", dir ? dir : cands[c], SQT_BODY_FILE[i]); ir = sqt_wav_read_mono(path, &n, &sr); }
        if (!ir) continue;
        sqt_engine_body(e, i, ir, n); free(ir); found++;
    }
    snprintf(msg, (size_t)msgcap, found ? "%d body responses loaded" : "no body responses found (src/sqt/bodies): bare strings", found);
    return found;
}
