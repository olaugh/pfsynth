/* sqt_compile.c - an SQTracker song as four pf_scores.
 *
 * Time: each row lasts 60 / (bpm x lpb) seconds; "bpm" changes the tempo, "rit" glides it to a target by the end
 * of its pattern, "fer" holds its row longer. A note sounds from its row until the next note or "off" in its
 * column (its string then rings on, as the instrument's physics allows). Dynamics: level marks set the velocity;
 * a hairpin (< or >) moves the level to the next level mark (or 16 velocity steps by the end of its pattern) and
 * swells the held notes through the expression control (the level over the level at the last onset); sfz / sf /
 * rfz are accents that settle back, fp / sfp attack loud and drop to piano. Humanize scatters each row's onsets
 * (a chord stays together) and each note's velocity a little, the same on every compile. */
#include "sqt_compile.h"
#include <math.h>
#include <string.h>

static int pat_of(const sqt_song *s, int mode, int pattern, int ord) { return mode == SQT_PLAY_PATTERN ? pattern : s->order[ord]; }

static double urand(unsigned a, unsigned b, unsigned c)          /* deterministic, -1..1 */
{
    unsigned h = a * 73856093u ^ b * 19349663u ^ c * 83492791u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return (h & 0xffff) / 32767.5 - 1;
}

/* ---- rubato: the fitted tempo laws (research/quartets/RUBATO.md; tools/quartet_*.py) ----
 * The `rub` ensemble command (0-100 %, from its row on) gives the tempo the shape players give it, measured on 495 recordings of 117
 * movements (19 000 bars with 4 or more performers each): an arch inside the bar, a slowing into thinner texture, a ritardando into and a recovery out of
 * a fermata, a slight one before a repeat or jump, and a large one into the end of the song. Each row gets a factor on the tempo; 100 % is the
 * measured size, 0 (or no `rub`) changes nothing. */
/* the arch inside a bar, log tempo per beat (quarter): the first and last beats a little longer, the middle ones shorter (74 % of 3/4 bars: 20 755 beats) */
static const double RUB_ARCH3[3] = {-.015, .040, -.021}, RUB_ARCH4[4] = {-.010, .020, .013, -.022};
#define RUB_DENS_NEXT .040       /* log tempo per unit of log density of the next bar (thinner ahead: slower) ... */
#define RUB_DENS_THIS .030       /* ... and minus this per unit of this bar's */
#define RUB_SECTION .05          /* ramp to -5 % (x^2) over the last 2 bars before a repeat sign / jump in the order */
#define RUB_FINAL .26            /* ramp to -26 % (x^2) over the last 1.5 bars of the song: -13 % on average over the last bar */
#define RUB_PICKUP .03           /* a bar shorter than the meter (an anacrusis): -3 % */

/* Metric coordinates may skip the absent part of a partial bar; elapsed time never does. */
static double metric_position(const sqt_pattern *P, int row, double q, double barq)
{
    sqt_xcmd ec[16]; int ne = sqt_row_cmds(P, row, SQT_ENS, ec, 16);
    for (int k = 0; k < ne; k++) if (ec[k].cmd == SQT_C_BEAT) {
        int den, num = sqt_meter_at(P, row, &den);
        double unit = den == 8 && num % 3 == 0 ? 1.5 : 4.0 / den;
        double at = fmod((ec[k].param / 100.0 - 1) * unit, barq);
        double base = floor((q + 1e-6) / barq) * barq;
        if (base + at < q - 1e-6) base += barq;
        q = base + at;
    }
    return q;
}

static double rub_bar_dens(const sqt_song *s, const sqt_pattern *P, double *dens, double *barq_out, double *med_out)   /* onsets a quarter in each bar of a pattern; the number of bars */
{
    int num, den; num = sqt_meter_at(P, 0, &den); double barq = num * 4.0 / den; if (barq <= 0) barq = 4;
    double q = 0; int sub_left = 0; double sub_scale = 1, lpb = sqt_lpb(s, P) > 0 ? sqt_lpb(s, P) : 4; int nb = 0; int cnt[257] = {0};
    for (int r = 0; r < P->rows; r++) {
        sqt_xcmd ec[16]; int ne = sqt_row_cmds(P, r, SQT_ENS, ec, 16);
        for (int k = 0; k < ne; k++) if (ec[k].cmd == SQT_C_SUB && ec[k].param / 10 >= 1 && ec[k].param % 10 >= 1) { sub_left = ec[k].param / 10; sub_scale = (double)(ec[k].param % 10) / (ec[k].param / 10); }
        double sc = 1; if (sub_left > 0) { sc = sub_scale; sub_left--; }
        int on = 0; for (int p = 0; p < SQT_PLAYERS; p++) for (int v = 0; v < SQT_VOICES; v++) { int nt = P->cell[r][p].note[v]; if (nt && nt != SQT_OFF) on = 1; }
        q = metric_position(P, r, q, barq);
        int bar = (int)(q / barq + 1e-6); if (bar > 255) bar = 255; if (bar + 1 > nb) nb = bar + 1; cnt[bar] += on; q += sc / lpb;
    }
    for (int k = 0; k < nb; k++) dens[k] = cnt[k] / barq;
    double sorted[257]; int m = 0; for (int k = 0; k < nb; k++) if (dens[k] > 0) sorted[m++] = dens[k];
    for (int x = 1; x < m; x++) { double v = sorted[x]; int y = x - 1; while (y >= 0 && sorted[y] > v) { sorted[y + 1] = sorted[y]; y--; } sorted[y + 1] = v; }
    *barq_out = barq; *med_out = m ? sorted[m / 2] : 0; return nb;
}

static void rubato_mult(const sqt_song *s, int mode, int pattern, const sqt_timeline *tl, double *mult)
{
    int n = tl->n; double amt = 0;
    for (int i = 0; i < n; i++) {                                    /* the amount in force at each row */
        const sqt_pattern *P = &s->pat[pat_of(s, mode, pattern, tl->ord[i])]; sqt_xcmd ec[16]; int ne = sqt_row_cmds(P, tl->row[i], SQT_ENS, ec, 16);
        for (int k = 0; k < ne; k++) if (ec[k].cmd == SQT_C_RUB) amt = ec[k].param / 100.0;
        mult[i] = amt;
    }
    int any = 0; for (int i = 0; i < n; i++) if (mult[i] > 0) { any = 1; break; }
    if (!any) { for (int i = 0; i < n; i++) mult[i] = 1; return; }
    for (int a = 0, b; a < n; a = b) {                               /* each occurrence of a pattern in the played order */
        b = a + 1; while (b < n && tl->row[b] != 0) b++;
        int o = tl->ord[a]; const sqt_pattern *P = &s->pat[pat_of(s, mode, pattern, o)]; int rows = b - a; if (rows > SQT_MAXROWS) rows = SQT_MAXROWS;
        double q[SQT_MAXROWS + 1], len[SQT_MAXROWS], barq, med, dens[257], dens_n[257], barq_n, med_n;
        int num, den; num = sqt_meter_at(P, 0, &den);
        int nbar = (int)rub_bar_dens(s, P, dens, &barq, &med);
        int arch_n = (den == 4 && (num == 3 || num == 4)) || (den == 2 && num == 2) ? (num == 3 ? 3 : 4) : 0;
        int sub_left = 0; double sub_scale = 1, lpb = sqt_lpb(s, P) > 0 ? sqt_lpb(s, P) : 4; q[0] = 0;
        for (int r = 0; r < rows; r++) {                             /* where each row starts, in quarters (a subdivision's rows are shorter) */
            sqt_xcmd ec[16]; int ne = sqt_row_cmds(P, r, SQT_ENS, ec, 16);
            for (int k = 0; k < ne; k++) if (ec[k].cmd == SQT_C_SUB && ec[k].param / 10 >= 1 && ec[k].param % 10 >= 1) { sub_left = ec[k].param / 10; sub_scale = (double)(ec[k].param % 10) / (ec[k].param / 10); }
            double sc = 1; if (sub_left > 0) { sc = sub_scale; sub_left--; }
            q[r] = metric_position(P, r, q[r], barq);
            len[r] = sc / lpb; q[r + 1] = q[r] + len[r];
        }
        double Q = q[rows]; nbar = (int)(Q / barq + .999); if (nbar < 1) nbar = 1; if (nbar > 256) nbar = 256;
        double fq[64]; int nf = 0;                                   /* fermatas in this occurrence */
        for (int r = 0; r < rows && nf < 64; r++) { sqt_xcmd ec[16]; int ne = sqt_row_cmds(P, r, SQT_ENS, ec, 16); for (int k = 0; k < ne; k++) if (ec[k].cmd == SQT_C_FER) fq[nf++] = q[r]; }
        int next_has = 0; if (mode == SQT_PLAY_SONG && b < n) { const sqt_pattern *N = &s->pat[pat_of(s, mode, pattern, tl->ord[b])]; int nbn = (int)rub_bar_dens(s, N, dens_n, &barq_n, &med_n); next_has = nbn > 0 && med > 0 && med_n > 0; }
        int section_end = 0, last = 0;                               /* followed by a jump in the order; the last of the song */
        if (mode == SQT_PLAY_SONG) { last = (b >= n); section_end = !last && s->order[o + 1 < s->n_order ? o + 1 : o] != s->order[o] + 1; }
        double pick = P->name[0] == 'm' && P->name[1] == '.' && P->name[2] == '0' && P->name[3] == 0 ? fmod(Q, barq) : 0;   /* an anacrusis pattern (m.0) begins with a short bar */
        { sqt_xcmd ec[16]; int ne = sqt_row_cmds(P, 0, SQT_ENS, ec, 16);
          for (int k = 0; k < ne; k++) if (ec[k].cmd == SQT_C_BEAT) pick = 0; } /* explicit metric phase already included in q[] */
        if (pick < 1e-3) pick = 0;
        for (int r = 0; r < rows; r++) {
            double am = mult[a + r], log_m = 0, qm = q[r] + len[r] / 2; int bar = (int)((q[r] - pick) / barq + 1e-6); if (bar < 0) bar = 0; if (bar >= nbar) bar = nbar - 1;
            if (am <= 0) { mult[a + r] = 1; continue; }
            double inb = qm - pick - bar * barq, term = 0;
            if (arch_n && inb >= 0) { int bt = (int)(inb + 1e-6); if (bt >= arch_n) bt = arch_n - 1; term += arch_n == 3 ? RUB_ARCH3[bt] : RUB_ARCH4[bt]; }
            if (med > 0) {                                           /* the next bar's texture against this one's (log of density, soft at zero) */
                double rd = log((dens[bar < 256 ? bar : 255] + .3 * med) / (1.3 * med)), rdn = rd;
                if (bar + 1 < nbar) rdn = log((dens[bar + 1] + .3 * med) / (1.3 * med)); else if (next_has) rdn = log((dens_n[0] + .3 * med_n) / (1.3 * med_n));
                double g = RUB_DENS_NEXT * rdn - RUB_DENS_THIS * rd; term += g > .05 ? .05 : g < -.05 ? -.05 : g;
            }
            { static const double X[7] = {-3.5, -2.5, -1.5, -.5, .5, 1.5, 2.5}, Y[7] = {0, -.028, -.040, -.080, -.063, -.035, -.002};   /* a fermata: slowing over the three bars into it, recovering over three out */
              double vmin = 0;
              for (int k = 0; k < nf; k++) {
                  double d = (qm - fq[k]) / barq, v = 0;
                  if (d > -3.5 && d < 3.5) { if (d >= X[6]) v = Y[6] * (3.5 - d); else { int jj = 0; while (jj < 5 && d >= X[jj + 1]) jj++; v = Y[jj] + (Y[jj + 1] - Y[jj]) * (d - X[jj]) / (X[jj + 1] - X[jj]); } }
                  if (v < vmin) vmin = v;                            /* the deepest wins: neighbouring fermatas do not stack */
              }
              term += vmin; }
            if (qm < pick) term -= RUB_PICKUP;
            if (section_end) { double x = (qm - (Q - 2 * barq)) / (2 * barq); if (x > 0) term -= RUB_SECTION * (x > 1 ? 1 : x) * (x > 1 ? 1 : x); }
            log_m = am * term;
            if (last) { double x = (qm - (Q - 1.5 * barq)) / (1.5 * barq); if (x > 0) log_m -= RUB_FINAL * am * (x > 1 ? 1 : x) * (x > 1 ? 1 : x); }
            mult[a + r] = exp(log_m);
        }
    }
}

static void build_timeline(const sqt_song *s, int mode, int pattern, sqt_timeline *tl)
{
    tl->n = 0;
    if (mode == SQT_PLAY_PATTERN) {
        int rows = s->pat[pattern].rows, reps = (tl->max - 1) / rows; if (reps > 64) reps = 64; if (reps < 1) reps = 1;
        for (int k = 0; k < reps; k++) for (int r = 0; r < rows && tl->n < tl->max - 1; r++) { tl->ord[tl->n] = 0; tl->row[tl->n++] = (unsigned char)r; }
    } else
        for (int o = 0; o < s->n_order; o++) for (int r = 0; r < s->pat[s->order[o]].rows && tl->n < tl->max - 1; r++) { tl->ord[tl->n] = (unsigned char)o; tl->row[tl->n++] = (unsigned char)r; }
    rubato_mult(s, mode, pattern, tl, tl->t);                    /* the rubato factors, parked in tl->t until each row's time is written */
    double bpm = s->bpm, t = 0; int glide = 0, g0 = 0, g1 = 0; double gfrom = 0, gto = 0;
    int sub_left = 0; double sub_scale = 1;          /* a subdivision: rows left in it, and each one's length re a usual row */
    for (int i = 0; i < tl->n; i++) {
        const sqt_pattern *P = &s->pat[pat_of(s, mode, pattern, tl->ord[i])]; double extra = 0, mu = tl->t[i];   /* mu: its rubato factor */
        if (tl->row[i] == 0) sub_left = 0;                /* a subdivision ends with its pattern (one can start on its first row) */
        sqt_xcmd ec[16]; int ne = sqt_row_cmds(P, tl->row[i], SQT_ENS, ec, 16);   /* the ensemble's commands at this row */
        for (int k = 0; k < ne; k++) {
            int cmd = ec[k].cmd, prm = ec[k].param;
            if (cmd == SQT_C_BPM && prm >= 20) { bpm = prm; glide = 0; }
            else if (cmd == SQT_C_RIT && prm >= 20) {         /* the glide runs to the pattern's end, or to the next tempo command (a tempo) */
                glide = 1; gfrom = bpm; gto = prm; g0 = i; int last = P->rows - 1;
                for (int j = tl->row[i] + 1; j < P->rows; j++) { sqt_xcmd e2[16]; int n2 = sqt_row_cmds(P, j, SQT_ENS, e2, 16), hit = 0; for (int q = 0; q < n2; q++) if (e2[q].cmd == SQT_C_BPM) hit = 1; if (hit) { last = j - 1; break; } }
                g1 = i + (last - tl->row[i]);
            }
            else if (cmd == SQT_C_FER) extra += prm ? prm : 2;
            else if (cmd == SQT_C_SUB && prm / 10 >= 1 && prm % 10 >= 1 && prm <= 99) { sub_left = prm / 10; sub_scale = (double)(prm % 10) / (prm / 10); }
        }
        double b = bpm;
        if (glide) { b = gfrom + (gto - gfrom) * (i - g0 + .5) / (g1 - g0 + 1); if (i >= g1) { glide = 0; bpm = gto; } }
        b *= mu;
        double scale = 1; if (sub_left > 0) { scale = sub_scale; sub_left--; }
        tl->t[i] = t; t += scale * 60.0 / (b * sqt_lpb(s, P)) + extra * 60.0 / b;   /* each pattern its own grid; a subdivision's rows shorter or longer */
    }
    tl->t[tl->n] = t; tl->end = t; tl->duration = t + 3.0;
}

typedef struct {
    double level;                   /* velocity of the current level mark */
    int hp; double hp_t0, hp_t1, hp_L0, hp_L1;
    double lon;                     /* the onset level the expression is relative to */
    double expr;                    /* last emitted expression value */
    int tech, pizz_pt, style, trem, contact, vflag, sul, bal, mvol, bal_on;   /* mvol: the ensemble's level offset (lvl); bal_on: the offset when the sounding note started */
    int open[SQT_VOICES + 1], glide[SQT_VOICES + 1], port_ms[SQT_VOICES + 1];   /* slot SQT_VOICES: a roll's extra (4th) chord note */
    double last_start;
} pstate;

static void add_ctl(sqt_part *pt, double t, double v, int kind, int *full)
{
    if (pt->n_ctl >= pt->max_ctl) { *full = 1; return; }
    pt->ctl[pt->n_ctl++] = (pf_control){t, (float)v, kind};
}

static void close_note(sqt_part *pt, pstate *st, int v, double t_end, int next_pitch, int *full)
{
    int i = st->open[v]; if (i < 0) return;
    pf_note *n = &pt->notes[i]; n->end = t_end > n->start + .01 ? t_end : n->start + .01;
    if (st->glide[v] && next_pitch > 0 && next_pitch != SQT_OFF && next_pitch != (int)n->pitch) {
        double dur = n->end - n->start, d = next_pitch - n->pitch;
        if (pt->n_bends + 2 > pt->max_bends) *full = 1;
        else {
            double t0 = 0;
            if (st->glide[v] == 2) { double T = (st->port_ms[v] ? st->port_ms[v] : 150) * .001; if (T > .8 * dur) T = .8 * dur; t0 = dur - T; }
            n->bend_first = pt->n_bends; n->bend_count = 2;
            pt->bends[pt->n_bends++] = (pf_bend_point){t0, 0, 0}; pt->bends[pt->n_bends++] = (pf_bend_point){dur, (float)d, 0};
        }
    }
    st->open[v] = -1; st->glide[v] = 0;
}

static double level_at(pstate *st, double t)
{
    if (!st->hp) return st->level;
    double a = (t - st->hp_t0) / (st->hp_t1 - st->hp_t0 + 1e-9); if (a > 1) a = 1; if (a < 0) a = 0;
    return st->hp_L0 + a * (st->hp_L1 - st->hp_L0);
}

/* a note's detuning, cents: the concert pitch's, and an open string's own tuning (a stopped note's finger puts it where the player
 * hears it, so only the open string follows its tuning). A note is open if it is the string's pitch and not forced to another string. */
static double pitch_cents(const sqt_song *s, int p, int nt, int string, int plucked)
{
    double c = s->a4 > 0 ? 1200 * log2(s->a4 / 440.0) : 0; (void)plucked;
    const int *op = SQT_OPEN[s->player[p].instrument];
    for (int k = 0; k < 4; k++) if (op[k] == nt && (string <= 0 || string == k + 1)) { c += s->player[p].tune[k]; break; }
    return c;
}
static const int GLO[4] = {55, 48, 36, 28};   /* open-string floor; no conventional upper range ceiling */
/* How a player's onsets scatter around the beat. Measured on real quartets (research/quartets/RUBATO.md, K.421 stems): simultaneous onsets of two
 * players differ by ~30 ms sd at most, with no one leading. A player's own scatter is slow (the hand drifts a little ahead or behind for
 * a second or so) plus a small per-note part; humanize h scales both: at 0.5 the drift is ~15 ms sd and the per-note scatter ~3.5 ms,
 * so two players differ by ~21 ms (it used to be a flat +-5 ms per note: 3 ms sd, far tighter than any quartet). */
static double onset_jitter(int p, int i, double ti, double hum)
{
    const double T = 1.3, SLOW = .065, WHITE = .012;
    double x = ti / T, f = x - floor(x); unsigned k = (unsigned)floor(x); f = f * f * (3 - 2 * f);
    double drift = (1 - f) * urand((unsigned)p, k, 77u) + f * urand((unsigned)p, k + 1, 77u);
    return hum * (SLOW * drift + WHITE * urand((unsigned)p, (unsigned)i, 1u));
}

/* The expression a level X plays at for a note that started at velocity ref. Old law (dynk = 0): X / ref, the ratio of written levels.
 * With a dynamic range set (dynk dB per velocity unit): the loudness each level should have, 10^(dynk (X - 74)/20) in amplitude, taken over
 * the instrument's dynamic law at exponent 1 (loudness ~ velocity x expression, sqt_engine.c): recorded quartets run about 0.2-0.25 dB a
 * unit (p to f ~ 10 dB). (The bow's own response, without the law, was only 0.09: bow speed ~ velocity^0.6.) bal shifts the level a part
 * plays at. Without a dynk the engine's law runs at exponent 2, which gives about the same slope by itself (40 log10(v/90)). */
static double dyn_ex(double dynk, double bal, double bal_on, double X, double ref)   /* bal: the offset now; bal_on: when the note started */
{
    if (dynk <= 0) return X / ref;
    double e = pow(10, dynk * (X + bal - 74) / 20) * 74 / (ref + bal_on);   /* the engine's players follow velocity x expression one to one when a song has a dynamic range (sqt_engine.c, Dynamic exponent 1) */
    return e < .3 ? .3 : e > 2.2 ? 2.2 : e;
}
#define BALNOW (st.bal + st.mvol)                       /* this part's offset (bal) plus the ensemble's (lvl) */
#define EX(X, REF) dyn_ex(s->dynk, BALNOW, st.bal_on, (X), (REF))      /* a note held on from its onset */
#define EXN(X, REF) dyn_ex(s->dynk, BALNOW, BALNOW, (X), (REF))        /* a note starting now */
static void compile_player(const sqt_song *s, int mode, int pattern, int p, const sqt_timeline *tl, sqt_part *pt, int *full)
{
    pstate st; memset(&st, 0, sizeof st);
    st.level = SQT_DYN_VEL[SQT_DYN_MF]; st.lon = st.level; st.expr = dyn_ex(s->dynk, 0, 0, st.lon, st.lon); st.trem = 0;
    for (int v = 0; v <= SQT_VOICES; v++) st.open[v] = -1;
    const double hum = s->player[p].humanize;
    for (int i = 0; i < tl->n; i++) {
        const sqt_pattern *P = &s->pat[pat_of(s, mode, pattern, tl->ord[i])]; const sqt_cell *c = &P->cell[tl->row[i]][p];
        const double ti = tl->t[i], rowdur = tl->t[i + 1] - ti;
#ifndef SQT_NO_JUMP_CLOSE
        if (i > 0 && tl->row[i] == 0 && tl->ord[i] != tl->ord[i - 1]) {      /* a jump in the order (not on to the next pattern) ends what sounds: a
                                                                      * tie only ever runs on into the next pattern */
            int from = pat_of(s, mode, pattern, tl->ord[i - 1]), to = pat_of(s, mode, pattern, tl->ord[i]);
            if (to != from + 1) for (int v = 0; v < SQT_VOICES; v++) close_note(pt, &st, v, ti, 0, full);
        }
        else if (i > 0 && tl->row[i] == 0 && mode == SQT_PLAY_PATTERN) for (int v = 0; v < SQT_VOICES; v++) close_note(pt, &st, v, ti, 0, full);
#endif
        { sqt_xcmd ee[16]; int n2 = sqt_row_cmds(P, tl->row[i], SQT_ENS, ee, 16); for (int k = 0; k < n2; k++) if (ee[k].cmd == SQT_C_LVL) st.mvol = ee[k].param - 50; }   /* the ensemble's level */
        /* the part's commands at this row (its cell's, then the rest): modes last until changed; a technique and a glide
         * apply to the row's notes */
        sqt_xcmd rc[16]; int nrc = sqt_row_cmds(P, tl->row[i], p, rc, 16), tc = 0, tp = 0, gc = 0, gp = 0, ngr = 0; int gr_iv[8], gr_acc[8], rol = 0, rol_iv = 0;   /* gr_acc: 0 appoggiatura, 1 acciaccatura, 2 fast ornament note (turn, mordent); rol: a chord's 4th note */   /* grace notes of the row */
        for (int k = 0; k < nrc; k++) {
            int cmd = rc[k].cmd, prm = rc[k].param;
            switch (cmd) {
            case SQT_C_ARCO: st.tech = 0; break;
            case SQT_C_PIZZ: st.tech = 1; st.pizz_pt = prm; break;
            case SQT_C_DET: st.style = 0; break;
            case SQT_C_SPIC: case SQT_C_RIC: case SQT_C_MART: case SQT_C_LEGN: case SQT_C_LTRA: st.style = cmd; break;
            case SQT_C_TREM: st.style = cmd; st.trem = prm; break;
            case SQT_C_PONT: case SQT_C_TAST: st.contact = cmd; break;
            case SQT_C_ORD: st.contact = 0; st.sul = 0; break;
            case SQT_C_SORD: add_ctl(pt, ti, 1, PF_CTL_MUTE, full); break;
            case SQT_C_SENZ: add_ctl(pt, ti, 0, PF_CTL_MUTE, full); break;
            case SQT_C_VIB: st.vflag = 0; add_ctl(pt, ti, prm / 100.0, PF_CTL_VIBRATO, full); break;
            case SQT_C_NVIB: case SQT_C_MVIB: st.vflag = cmd; break;
            case SQT_C_SUL: st.sul = prm <= 4 ? prm : 0; break;
            case SQT_C_BAL: st.bal = prm - 50; break;
            case SQT_C_BART: case SQT_C_LHPZ: case SQT_C_CHOP: case SQT_C_TR: case SQT_C_HARM: case SQT_C_AHAR: if (!tc) { tc = cmd; tp = prm; } break;
            case SQT_C_GLIS: case SQT_C_PORT: if (!gc) { gc = cmd; gp = prm; } break;
            case SQT_C_APP: case SQT_C_ACC: case SQT_C_FST: if (ngr < 8) { gr_iv[ngr] = prm - 50; gr_acc[ngr++] = cmd == SQT_C_ACC ? 1 : cmd == SQT_C_FST ? 2 : 0; } break;
            case SQT_C_ROL: rol = 1; rol_iv = prm - 50; break;
            }
        }
        /* dynamics */
        int edge = 0, hp_started = 0, hp_ended = 0;      /* a hairpin begins or ends here: the swell's line needs a point */
        if (st.hp && ti >= st.hp_t1 - 1e-9) { st.hp = 0; st.level = st.hp_L1; edge = 1; hp_ended = 1; }
        const double Lprev = level_at(&st, ti);          /* the level in force until this row (a hairpin that ends here has reached its end level) */
        int d = c->dyn;
        if (d >= SQT_DYN_PPP && d <= SQT_DYN_FFF) { st.level = SQT_DYN_VEL[d]; st.hp = 0; }
        else if (d == SQT_DYN_CRESC || d == SQT_DYN_DIM) {
            double L0 = level_at(&st, ti), L1 = L0 + (d == SQT_DYN_CRESC ? 16 : -16), t1 = -1;
            for (int j = i + 1; j < tl->n; j++) {
                int dj = s->pat[pat_of(s, mode, pattern, tl->ord[j])].cell[tl->row[j]][p].dyn;
                if (dj >= SQT_DYN_PPP && dj <= SQT_DYN_FFF) { L1 = SQT_DYN_VEL[dj]; t1 = tl->t[j]; break; }
                if (dj == SQT_DYN_CRESC || dj == SQT_DYN_DIM || dj == SQT_DYN_FP || dj == SQT_DYN_SFP) break;
            }
            if (t1 < 0) t1 = tl->t[i + (P->rows - tl->row[i]) < tl->n ? i + (P->rows - tl->row[i]) : tl->n];
            if (L1 < 12) L1 = 12; if (L1 > 125) L1 = 125;
            st.level = L0; st.hp = 1; edge = 1; hp_started = 1; st.hp_t0 = ti; st.hp_t1 = t1 > ti ? t1 : ti + rowdur; st.hp_L0 = L0; st.hp_L1 = L1;
        }
        int onset = 0; for (int v = 0; v < SQT_VOICES; v++) if (c->note[v] && c->note[v] != SQT_OFF) onset = 1;
        double jt = onset_jitter(p, i, ti, hum), start = ti + jt;
        if (start < st.last_start) start = st.last_start; if (start < 0) start = 0;
        double gdur = 0, gpre = 0;                      /* grace notes: appoggiaturas take time from the main note, acciaccaturas come before the beat */
        if (onset && ngr) {
            int na = 0, nc = 0, nf = 0; for (int k = 0; k < ngr; k++) { if (gr_acc[k] == 1) nc++; else if (gr_acc[k] == 2) nf++; else na++; }
            double hold = 1e9; for (int j = i + 1; j < tl->n && j < i + 64; j++) { const sqt_cell *cj = &s->pat[pat_of(s, mode, pattern, tl->ord[j])].cell[tl->row[j]][p]; int any = 0;
                for (int v = 0; v < SQT_VOICES; v++) if (cj->note[v]) any = 1; if (any) { hold = tl->t[j] - ti; break; } }
            if (hold > 8) hold = 8;
            if (na) { gdur = .5 * hold; if (gdur > 1.0) gdur = 1.0; if (gdur < .06 * na) gdur = .06 * na; if (gdur > .6 * hold) gdur = .6 * hold; }
            if (nc && !na && !nf) { gpre = .045 * nc; if (gpre > .15) gpre = .15; if (start - gpre < st.last_start) gpre = start - st.last_start; if (gpre < 0) gpre = 0; }
            else if (nc) { gdur += .045 * nc; }
            if (nf) { double fd = .065 * nf; if (fd > .7 * hold - gdur) fd = .7 * hold - gdur; if (fd < .03 * nf) fd = .03 * nf; gdur += fd; }
        }
        /* ends: a new event in a column ends its note */
        for (int v = 0; v < SQT_VOICES; v++) if (c->note[v]) close_note(pt, &st, v, onset ? start - gpre : ti, c->note[v], full);
        { int any = 0; for (int v = 0; v < SQT_VOICES; v++) any |= c->note[v] != 0; if (any) close_note(pt, &st, SQT_VOICES, onset ? start - gpre : ti, 0, full); }   /* the roll's extra note goes with the chord */
        double L = level_at(&st, ti);
        if (onset) {
            double base = L, boost = 0; int accent = 0, a1 = c->art & 15, a2 = c->art >> 4;
            if (d == SQT_DYN_FP || d == SQT_DYN_SFP) { base = d == SQT_DYN_SFP ? 100 : SQT_DYN_VEL[SQT_DYN_F]; accent = d == SQT_DYN_SFP; }
            if (d == SQT_DYN_SFZ || d == SQT_DYN_SF || d == SQT_DYN_RFZ) { boost = d == SQT_DYN_RFZ ? 16 : 22; accent = 1; }
            if (a1 == SQT_A1_ACCENT) { boost += 6; accent = 1; } else if (a1 == SQT_A1_MARCATO) { boost += 12; accent = 1; } else if (a1 == SQT_A1_TENUTO) boost += 3;
            double vel = base + boost; if (vel > 127) vel = 127;
            if (s->dynk > 0 && vel > 108) vel = 108;   /* the bowed strings get no louder past ~106 (they get rougher and quieter: fff measured 2 dB under ff) */
            /* expression: back to 1 at the onset; an accent's level settles back; fp drops to piano */
            double dip = .8 * rowdur < .12 ? .8 * rowdur : .12;
            double eb = EX(Lprev, st.lon), nomn = EXN(vel, vel);   /* the point just before this onset closes the previous note's line at the level it was at: without a hairpin that is where it was (no ramp towards the next dynamic) */   /* the swell just before this onset (inside a hairpin there is no point per row); this note's own level */
            if (fabs(st.expr - nomn) > 1e-4 || st.hp || fabs(eb - nomn) > 1e-4) { add_ctl(pt, start - .0005 > 0 ? start - .0005 : 0, eb, PF_CTL_EXPRESSION, full); add_ctl(pt, start, nomn, PF_CTL_EXPRESSION, full); st.expr = nomn; }
            if (d == SQT_DYN_FP || d == SQT_DYN_SFP) {
                st.level = SQT_DYN_VEL[SQT_DYN_P]; st.hp = 0; st.lon = vel;
                add_ctl(pt, start, nomn, PF_CTL_EXPRESSION, full); add_ctl(pt, start + dip, EXN(st.level, vel), PF_CTL_EXPRESSION, full); st.expr = EXN(st.level, vel);
            } else if (d == SQT_DYN_SFZ || d == SQT_DYN_SF || d == SQT_DYN_RFZ) {
                st.lon = vel; add_ctl(pt, start, nomn, PF_CTL_EXPRESSION, full); add_ctl(pt, start + dip, EXN(L, vel), PF_CTL_EXPRESSION, full); st.expr = EXN(L, vel);
            } else st.lon = vel;
            st.bal_on = BALNOW;
            /* the technique */
            int art = PF_ART_NORMAL, fl = 0; double ap = 0;
            if (tc == SQT_C_BART) art = PF_ART_SNAP_PIZZ;
            else if (tc == SQT_C_LHPZ) art = PF_ART_LH_PIZZ;
            else if (st.tech == 1) { art = PF_ART_PIZZ; ap = st.pizz_pt / 100.0; }
            else if (tc == SQT_C_CHOP) art = PF_ART_CHOP;
            else if (tc == SQT_C_TR) { art = PF_ART_TRILL; ap = tp; }
            else if (tc == SQT_C_HARM) art = PF_ART_HARMONIC;
            else if (tc == SQT_C_AHAR) { art = PF_ART_ART_HARMONIC; ap = tp ? tp : 5; }
            else if (st.style == SQT_C_SPIC) art = PF_ART_SPICCATO;
            else if (st.style == SQT_C_RIC) art = PF_ART_RICOCHET;
            else if (st.style == SQT_C_TREM) { art = PF_ART_TREMOLO; ap = st.trem; }
            else if (st.style == SQT_C_MART) art = PF_ART_MARTELE;
            else if (st.style == SQT_C_LEGN) art = PF_ART_COL_LEGNO;
            else if (st.style == SQT_C_LTRA) art = PF_ART_COL_LEGNO_TRATTO;
            else if (a1 == SQT_A1_TENUTO && a2 == SQT_A2_STACCATO) art = PF_ART_PORTATO;
            else if (a2 == SQT_A2_STACCATO) art = PF_ART_STACCATO;
            else if (a2 == SQT_A2_WEDGE) art = PF_ART_MARTELE;
            if (accent) fl |= PF_FLAG_ACCENT;
            if (st.contact == SQT_C_PONT) fl |= PF_FLAG_SUL_PONT; else if (st.contact == SQT_C_TAST) fl |= PF_FLAG_SUL_TASTO;
            if (st.vflag == SQT_C_NVIB) fl |= PF_FLAG_SENZA_VIB; else if (st.vflag == SQT_C_MVIB) fl |= PF_FLAG_MOLTO_VIB;
            if (c->bow == SQT_BOW_DOWN) fl |= PF_FLAG_DOWN_BOW; else if (c->bow == SQT_BOW_UP) fl |= PF_FLAG_UP_BOW; else if (c->bow == SQT_BOW_SLUR) fl |= PF_FLAG_SAME_BOW;
            int vo[SQT_VOICES], nv = 0;                    /* the row's notes, highest first: the order the instrument lays a chord across strings */
            double main_start = start + gdur;               /* after the appoggiaturas */
            for (int v = 0; v < SQT_VOICES; v++) if (c->note[v] && c->note[v] != SQT_OFF) { int k = nv++; while (k > 0 && c->note[vo[k - 1]] < c->note[v]) { vo[k] = vo[k - 1]; k--; } vo[k] = v; }
            if (ngr && nv > 0) {                            /* the grace notes, on the row's top note */
                int na = 0, nc = 0, nf = 0; for (int k = 0; k < ngr; k++) { if (gr_acc[k] == 1) nc++; else if (gr_acc[k] == 2) nf++; else na++; }
                double fdur = nf ? (nf * .065 > .7 * (gdur) ? .7 * gdur / nf : .065) : 0;
                double tg = start - gpre, adur = na ? (gdur - .045 * nc - fdur * nf) / na : 0; if (adur < .03) adur = .03;
                int top = c->note[vo[0]];
                for (int k = 0; k < ngr && pt->n_notes < pt->max_notes; k++) {
                    double d = gr_acc[k] == 1 ? .045 : gr_acc[k] == 2 ? fdur : adur; pf_note *g = &pt->notes[pt->n_notes]; memset(g, 0, sizeof *g);
                    g->start = tg; g->end = tg + d; g->pitch = (float)(top + gr_iv[k] > 127 ? 127 : top + gr_iv[k]); g->velocity = (float)((vel + BALNOW) * (gr_acc[k] ? .8 : .95) > 4 ? (vel + BALNOW) * (gr_acc[k] ? .8 : .95) : 4);
                    g->string = (signed char)(st.sul ? st.sul : -1); g->fret = -1; g->finger = -1; g->articulation = (unsigned char)(gr_acc[k] == 1 ? PF_ART_STACCATO : PF_ART_NORMAL); g->flags = (unsigned char)(fl & ~PF_FLAG_SAME_BOW);
                    if (g->string >= 1 && g->string <= 4 && g->pitch < SQT_OPEN[s->player[p].instrument][g->string - 1]) g->string = -1;
                    if (g->pitch >= GLO[s->player[p].instrument]) pt->n_notes++;
                    tg += d;
                }
                if (na || nf) fl |= PF_FLAG_SAME_BOW;           /* the appoggiatura leans into its note on one bow */
            }
            for (int vi = 0; vi < nv; vi++) {
                int v = vo[vi], nt = c->note[v];
                if (nt < GLO[s->player[p].instrument]) continue; /* impossible below the lowest open string; never transpose */
                if (pt->n_notes >= pt->max_notes) { *full = 1; continue; }
                double nv = vel + BALNOW + hum * 3 * urand((unsigned)p, (unsigned)i, 2u + (unsigned)v); if (nv < 4) nv = 4; if (nv > 112) nv = 112;   /* the written level plus lvl / bal never goes past ff+ (the bowed strings get no louder, only rougher); bal: this part's place in the balance (the written level, and what swells follow, stay) */
                pf_note *n = &pt->notes[pt->n_notes]; memset(n, 0, sizeof *n);
                n->start = vi == 0 ? main_start : start; n->end = tl->end; n->pitch = (float)(nt + pitch_cents(s, p, nt, sqt_cell_string(c, v) ? sqt_cell_string(c, v) : st.sul, st.tech == 1) / 100); n->velocity = (float)nv; n->art_param = (float)ap;
                n->string = (signed char)(sqt_cell_string(c, v) ? sqt_cell_string(c, v) : st.sul ? st.sul : -1);   /* the note's own string, else sul */ if (n->string >= 1 && n->string <= 4 && nt < SQT_OPEN[s->player[p].instrument][n->string - 1]) n->string = -1;
                n->fret = -1; n->finger = -1; n->articulation = (unsigned char)art; n->flags = fl;
                st.open[v] = pt->n_notes++;
                st.glide[v] = gc == SQT_C_GLIS ? 1 : gc == SQT_C_PORT ? 2 : 0; st.port_ms[v] = gp;
            }
            if (rol && nv > 0 && pt->n_notes < pt->max_notes) {      /* a 4th chord note (no 4th column): the lowest, rolled in a little before the others */
                int top = c->note[vo[0]], pr = top + rol_iv, lo = GLO[s->player[p].instrument], hi = 127; pr = pr > hi ? hi : pr;
                if (pr < lo) continue; /* no string can reach the written extra note */
                pf_note *n = &pt->notes[pt->n_notes]; memset(n, 0, sizeof *n);
                n->start = (main_start - .035 > st.last_start ? main_start - .035 : main_start); n->end = tl->end; n->pitch = (float)pr; n->velocity = (float)(vel + BALNOW > 4 ? vel + BALNOW : 4);
                n->string = -1; n->fret = -1; n->finger = -1; n->articulation = (unsigned char)art; n->flags = fl;
                st.open[SQT_VOICES] = pt->n_notes++; st.glide[SQT_VOICES] = 0;
            }
            st.last_start = start;
        } else {                                       /* a held note swells with a hairpin */
            double e = EX(L, st.lon);
            /* the instrument joins the points linearly, so a written level that changes under a held note needs the old level held up to
             * the row (a point just before it), or the note swells or fades from its onset; a hairpin's start is the same, its end is the
             * point the ramp from the start reaches. Inside a hairpin the level is linear in time: no point per row */
            if (hp_started || hp_ended || (!st.hp && fabs(e - st.expr) > 1e-4)) {
                if (!hp_ended && ti > .001) add_ctl(pt, ti - .001, st.expr, PF_CTL_EXPRESSION, full);
                add_ctl(pt, ti, e, PF_CTL_EXPRESSION, full); st.expr = e;
            }
        }
    }
    for (int v = 0; v < SQT_VOICES; v++) close_note(pt, &st, v, tl->end, 0, full);
    for (int a = 1; a < pt->n_ctl; a++) {             /* controls in time order (an accent's settling can pass a row) */
        pf_control x = pt->ctl[a]; int b = a - 1;
        while (b >= 0 && pt->ctl[b].t > x.t) { pt->ctl[b + 1] = pt->ctl[b]; b--; }
        pt->ctl[b + 1] = x;
    }
}

int sqt_compile(const sqt_song *s, int mode, int pattern, sqt_part part[SQT_PLAYERS], sqt_timeline *tl)
{
    int full = 0;
    if (pattern < 0 || pattern >= s->n_pat) pattern = 0;
    build_timeline(s, mode, pattern, tl);
    for (int p = 0; p < SQT_PLAYERS; p++) {
        sqt_part *pt = &part[p]; pt->n_notes = pt->n_ctl = pt->n_bends = 0;
        compile_player(s, mode, pattern, p, tl, pt, &full);
        pt->score = (pf_score){pt->notes, pt->n_notes, pt->ctl, pt->n_ctl, pt->bends, pt->n_bends, 0, 0, tl->duration};
    }
    return full;
}

int sqt_timeline_find(const sqt_timeline *tl, double t)
{
    if (tl->n <= 0 || t < tl->t[0]) return -1;
    int lo = 0, hi = tl->n - 1;
    while (lo < hi) { int m = (lo + hi + 1) / 2; if (tl->t[m] <= t) lo = m; else hi = m - 1; }
    return lo;
}

double sqt_timeline_time(const sqt_timeline *tl, int ord, int row)
{
    for (int i = 0; i < tl->n; i++) if (tl->ord[i] == ord && tl->row[i] == row) return tl->t[i];
    return -1;
}
