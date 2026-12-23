#!/usr/bin/env python3
"""MusicXML string quartets -> SQTracker songs (.sqt), one per movement.

    python3 tools/sqt_import.py score.mxl [more.mxl ...] --out src/sqt/songs/quartets [--rows 64]

What carries over, per part (Violin 1, Violin 2, Viola, Violoncello -> the four players):
  notes      onsets on a row grid (lines per beat = the smallest subdivision the movement needs: 1 2 3 4 6 8 12 16 per
             quarter); chords and parallel voices spread over the three note columns (a fourth simultaneous note is
             dropped, the lowest); tied notes continue without a new attack (only into the measure that follows when played); a rest becomes an off
  bowing     slurs -> slurred (same bow) after each slur's first note; down-bow / up-bow marks
  dynamics   ppp..fff, sf sfz rfz fp sfp (fz -> sfz, rf -> rfz); hairpins and "cresc." / "dim." -> < >
  marks      staccato, staccatissimo / spiccato (wedge), accent, strong accent (marcato), tenuto, detached legato (portato)
  commands   pizz. arco, sul ponticello / tasto, ord., con / senza sordino, col legno; trills -> tr; tremolo: measured
             (1-2 slashes) written out as repeated notes, unmeasured (3+) -> trem ... det; snap pizzicato -> bart;
             fermatas -> fer; tempo changes inside a movement -> bpm (the movement's first tempo is the song's)
  form       repeats (with first / second endings) and da capo al fine are played by the order list, each repeated
             section a run of its own patterns (patterns break at every jump)
  graces     grace notes -> app (appoggiatura) / acc (slashed: acciaccatura) on the note they lead into, stacked in order;
             trills' upper note from the key (half or whole tone); fermatas on rests too
  tempo      the movement's metronome mark (MuseScore's presets for the slow movements are scaled by note density,
             tempo_scale(); the movements with a measured pace in tools/sqt_pace.json are scaled to it); rit. / rall. / calando / smorzando -> rit + the tempo restored at the next bar or "a tempo"
  balance    where some parts carry a line and others accompany it (repeated notes, Alberti, held notes), the accompaniment
             gets bal 46; modes (pizz, mute, balance, level) are restated at the first row of a pattern a jump lands on
A movement starts where the measure numbers restart at 1 (or at a pickup measure 0).
"""
import argparse, re, sys, zipfile
from fractions import Fraction as Fr
from pathlib import Path
import xml.etree.ElementTree as ET

STEP = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}
DYN = {'pppp': 'ppp', 'ppp': 'ppp', 'pp': 'pp', 'p': 'p', 'mp': 'mp', 'mf': 'mf', 'f': 'f', 'ff': 'ff', 'fff': 'fff', 'ffff': 'fff',
       'sf': 'sf', 'sfz': 'sfz', 'sffz': 'sfz', 'fz': 'sfz', 'rfz': 'rfz', 'rf': 'rfz', 'fp': 'fp', 'sfp': 'sfp', 'sfpp': 'sfp'}
LEVEL = {'ppp', 'pp', 'p', 'mp', 'mf', 'f', 'ff', 'fff'}
WORD_CMD = [(r'\bpizz', 'pizz'), (r'\barco\b', 'arco'), (r'sul\s*pont|am\s*steg', 'pont'), (r'sul\s*tasto', 'tast'), (r'\bord(\.|inario|\b)|\bnat(\.|urale)|\bgew(\.|[oö]hnlich)', 'ord'),
            (r'senza\s*sord', 'senz'), (r'con\s*sord|mit\s*d[äa]mpfer', 'sord'), (r'col\s*legno', 'legn')]
CMDS_WITH_PARAM = {'beat', 'fst', 'rol', 'bal', 'pizz', 'trem', 'tr', 'ahar', 'port', 'vib', 'sul', 'bpm', 'rit', 'fer', 'key', 'sub', 'meter', 'app', 'acc'}


PRESETS = {50, 52.5, 65.5, 71, 86, 92}      # MuseScore's Largo / Lento / Larghetto / Adagio / Andante-ish defaults: the marks that are generic, not the editor's
SLOW_RATE = 5.0      # all-parts notes a second a slow movement is played at (recordings of 4 slow movements: 4.1-5.6)

import json as _json
def _load_pace():
    """tools/sqt_pace.json: movements whose tempo is known from recordings (the performers' median pace, quarter notes a minute): by
    "work:movement" and, for the harder repertoire, by file stem (accents dropped)"""
    try: j = _json.load(open(Path(__file__).with_name('sqt_pace.json')))
    except (OSError, ValueError): return {}, {}
    return j.get('pace', {}), j.get('pace_by_file', {})
PACE, PACE_FILE = _load_pace()
def ascii_stem(name):
    import unicodedata
    return re.sub(r'-{2,}', '-', ''.join(c for c in unicodedata.normalize('NFD', name) if not unicodedata.combining(c)))

def tempo_scale(bpm0, notes_played, q_played):
    """OpenScore's metronome marks are MuseScore presets or guesses (Adagio 71, Andante 92 ...); for the fast movements they hold up,
    for the slow ones they run 1.3-2x too fast against recordings (ratio recorded/marked: Andante cantabile K.465 0.49, Adagio K.458
    0.6, Andante K.421 0.55-0.71, Adagio affettuoso Op.18/1 0.76), and the movements that came out too fast are exactly the dense
    ones: at the marked tempo they play 7-10 notes a second (all four parts), where the recorded slow movements run 4-5.6. So a slow
    movement whose mark is one of those presets (<= 100) and denser than 5.6 notes a second is slowed to 5.0, at most by half; sparse ones and
    hand-set marks are left as they are. A movement listed in tools/sqt_pace.json (the performers' median pace, measured from recordings by
    tools/quartet_global.py) has all its marks scaled so its median bar tempo is that pace instead."""
    if bpm0 is None or bpm0 > 100 or q_played <= 0 or round(bpm0 * 2) / 2 not in PRESETS: return 1.0
    rate = notes_played / (q_played * 60.0 / bpm0)
    return max(0.5, SLOW_RATE / rate) if rate > 5.6 else 1.0


def real_bpm(tp, scale=1.0, everywhere=False):
    tp = float(tp)
    if tp <= 100 or everywhere: tp *= scale
    return int(max(20 if everywhere else 34, min(400, round(tp))))


def texture(notes):
    """what a part is doing in one measure: 'melody' (a line that goes somewhere), 'acc' (repeated notes, an Alberti or oscillating
    figure, a held note) or None (resting)"""
    ns = sorted((n for n in notes if n['dur'] > 0), key=lambda n: n['on'])
    if not ns: return None
    ps = [n['midi'] for n in ns]; distinct = len(set(ps)); durs = [float(n['dur']) for n in ns]
    if len(ns) <= 2 and max(durs) >= 1.5: return 'held'                                 # a held note: a pedal, or a melody's long note
    if len(ns) >= 3 and distinct <= 2: return 'acc'                                      # repeated notes, an oscillation
    if len(ns) >= 4 and distinct <= 3 and max(ps) - min(ps) <= 12 and max(durs) - min(durs) < .01 and max(durs) <= .5: return 'acc'   # Alberti
    return 'melody'


def dyn_tags(parent):
    """the dynamics in a <dynamics> element, in order; MuseScore writes mf / mp as <other-dynamics>m</other-dynamics><f/>"""
    out = []; kids = list(parent)
    for k, d in enumerate(kids):
        if d.tag == 'other-dynamics':
            if (d.text or '').strip() == 'm' and k + 1 < len(kids) and kids[k + 1].tag in ('f', 'p'): out.append('m' + kids[k + 1].tag)
            continue
        if k > 0 and kids[k - 1].tag == 'other-dynamics' and (kids[k - 1].text or '').strip() == 'm' and d.tag in ('f', 'p'): continue
        out.append(d.tag)
    return out


def text_of(el, path, default=''):
    x = el.find(path)
    return x.text.strip() if x is not None and x.text else default


def expand_tremolo(notes):
    """measured tremolo written out as notes, in place: a single note with 1-2 slashes repeats at eighths / sixteenths; a two-note tremolo
    (start ... stop) alternates its two notes over both notes' time at eighths / sixteenths (3 slashes play as sixteenths too). Unmeasured
    single tremolo (3+ slashes) is left for the `trem` command."""
    out = []; starts = {}
    for n in notes:
        t2 = n.get('trem2')
        if t2 and t2[0] == 'start': starts.setdefault(n['voice'], []).append(n); continue
        if t2 and t2[0] == 'stop' and starts.get(n['voice']):
            a = starts[n['voice']].pop(0); step = Fr(1, 2) if a['trem2'][1] == 1 else Fr(1, 4); t0 = a['on']; t1 = n['on'] + n['dur']; k = 0; tq = t0
            while tq < t1 - Fr(1, 1000):
                src = a if k % 2 == 0 else n; last = tq + step >= t1 - Fr(1, 1000)
                out.append(dict(src, on=tq, dur=min(step, t1 - tq), trem2=None, trem=0, slurs=a['slurs'] if k == 0 else (n['slurs'] if last else []),
                                tie_start=False, tie_stop=False, graces=a['graces'] if k == 0 else [], ferm=a['ferm'] and k == 0, ndyn=a['ndyn'] if k == 0 else []))
                tq += step; k += 1
            continue
        if n['trem'] in (1, 2) and n['dur'] > 0:
            step = Fr(1, 2) if n['trem'] == 1 else Fr(1, 4); tq = n['on']; k = 0; end = n['on'] + n['dur']
            while tq < end - Fr(1, 1000):
                out.append(dict(n, on=tq, dur=min(step, end - tq), trem=0, slurs=n['slurs'] if k == 0 else [], tie_stop=n['tie_stop'] and k == 0,
                                tie_start=n['tie_start'] and tq + step >= end - Fr(1, 1000), graces=n['graces'] if k == 0 else [], ndyn=n['ndyn'] if k == 0 else []))
                tq += step; k += 1
            continue
        out.append(n)
    for l in starts.values(): out.extend(l)          # a start with no stop: left as it was
    out.sort(key=lambda n: n['on']); notes[:] = out


def parse_part(part):
    measures, divisions, time = [], 1, (4, 4)
    octave_transpose = 0
    pend_all = {}
    for m in part.findall('measure'):
        M = {'number': m.get('number', ''), 'implicit': m.get('implicit') == 'yes', 'notes': [], 'dirs': [], 'bar': [], 'time': None, 'key': None}
        pos = Fr(0); maxpos = Fr(0); onset_prev = Fr(0); pend = pend_all   # (graces at a measure's end lead into the next measure's first note)          # pend: grace notes waiting for their main note, by voice
        for el in m:
            if el.tag == 'attributes':
                trans = el.find('transpose')
                if trans is not None:
                    chromatic = int(trans.findtext('chromatic') or 0)
                    if chromatic % 12:
                        raise ValueError('Only octave-transposing string parts are supported')
                    octave_transpose = int(trans.findtext('octave-change') or 0) + chromatic // 12
                d = el.findtext('divisions')
                if d: divisions = int(float(d))
                t = el.find('time')
                if t is not None and t.findtext('beats'):
                    try: time = (sum(int(b) for b in t.findtext('beats').split('+')), int(t.findtext('beat-type')))
                    except ValueError: pass
                    M['time'] = time
                k = el.find('key')
                if k is not None and k.findtext('fifths') is not None: M['key'] = max(-7, min(7, int(k.findtext('fifths'))))
            elif el.tag == 'note':
                if el.find('cue') is not None: continue
                if el.find('grace') is not None:
                    gp = el.find('pitch')
                    if gp is not None:
                        gmidi = 12 * (int(gp.findtext('octave')) + octave_transpose + 1) + STEP[gp.findtext('step')] + int(round(float(gp.findtext('alter') or 0)))
                        pend.setdefault(el.findtext('voice') or '1', []).append({'midi': gmidi, 'slash': el.find('grace').get('slash') == 'yes'})
                    M['grace_total'] = M.get('grace_total', 0) + 1
                    continue
                dur = Fr(int(float(el.findtext('duration') or 0)), divisions)
                chord = el.find('chord') is not None
                onset = onset_prev if chord else pos
                if el.find('rest') is not None and el.find('notations/fermata') is not None: M.setdefault('rest_ferm', []).append(onset)
                if el.find('rest') is None and el.find('pitch') is not None:
                    p = el.find('pitch'); alter = int(round(float(p.findtext('alter') or 0))); midi = 12 * (int(p.findtext('octave')) + octave_transpose + 1) + STEP[p.findtext('step')] + alter
                    ties = {t.get('type') for t in el.findall('tie')} | {t.get('type') for t in el.findall('notations/tied')}
                    nt = el.find('notations'); arts, slurs, orn, tech, trem, ferm, ndyn = set(), [], set(), set(), 0, False, []; trem2 = None
                    if nt is not None:
                        for a in nt.findall('articulations/*'): arts.add(a.tag)
                        for s in nt.findall('slur'): slurs.append((s.get('type'), s.get('number', '1')))
                        for o in nt.findall('ornaments/*'):
                            orn.add(o.tag)
                            if o.tag == 'accidental-mark': orn.add('acc:' + (o.text or ''))
                            if o.tag == 'tremolo' and o.get('type', 'single') == 'single': trem = int(o.text or 3)
                            elif o.tag == 'tremolo' and o.get('type') in ('start', 'stop'): trem2 = (o.get('type'), int(o.text or 2))
                        for t in nt.findall('technical/*'): tech.add(t.tag)
                        ferm = nt.find('fermata') is not None
                        for dy in nt.findall('dynamics'): ndyn.extend(dyn_tags(dy))
                    M['notes'].append({'midi': midi, 'letter': p.findtext('step'), 'alter': alter, 'woct': int(p.findtext('octave')) + octave_transpose, 'on': onset, 'dur': dur, 'tie_start': 'start' in ties, 'tie_stop': 'stop' in ties,
                                       'diamond': el.findtext('notehead') == 'diamond', 'hidden': el.get('print-object') == 'no',
                                       'natural_harmonic': el.find('notations/technical/harmonic/natural') is not None and el.find('notations/technical/harmonic/touching-pitch') is None and el.find('notations/technical/harmonic/base-pitch') is None,
                                       'voice': el.findtext('voice') or '1', 'arts': arts, 'slurs': slurs, 'orn': orn, 'tech': tech,
                                       'trem': trem, 'trem2': trem2, 'ferm': ferm, 'ndyn': ndyn, 'graces': pend.pop(el.findtext('voice') or '1', []) if not chord else []})
                if not chord: onset_prev = pos; pos += dur
                maxpos = max(maxpos, pos)
            elif el.tag == 'backup': pos -= Fr(int(float(el.findtext('duration'))), divisions)
            elif el.tag == 'forward': pos += Fr(int(float(el.findtext('duration'))), divisions); maxpos = max(maxpos, pos)
            elif el.tag == 'direction':
                off = el.findtext('offset'); t = pos + (Fr(int(float(off)), divisions) if off else 0)
                D = {'t': t, 'dyn': [], 'wedge': None, 'words': [], 'sound': {}}
                for dt in el.findall('direction-type'):
                    for dy in dt.findall('dynamics'): D['dyn'].extend(dyn_tags(dy))
                    w = dt.find('wedge')
                    if w is not None: D['wedge'] = w.get('type')
                    for w in dt.findall('words'):
                        if w.text and w.text.strip(): D['words'].append(w.text.strip())
                s = el.find('sound')
                if s is not None: D['sound'] = dict(s.attrib)
                M['dirs'].append(D)
            elif el.tag == 'sound':
                M['dirs'].append({'t': pos, 'dyn': [], 'wedge': None, 'words': [], 'sound': dict(el.attrib)})
            elif el.tag == 'barline':
                rep, end = el.find('repeat'), el.find('ending')
                M['bar'].append({'loc': el.get('location', 'right'), 'repeat': rep.get('direction') if rep is not None else None,
                                 'times': int(rep.get('times', 2)) if rep is not None else 2,
                                 'ending': (end.get('number', ''), end.get('type')) if end is not None else None})
        # Some MuseScore exports encode artificial harmonics as three voices:
        # ordinary stopped pitch, diamond touch pitch, hidden sounding pitch.
        # Collapse only the unambiguous fourth-touch / two-octave schema.
        for touch_note in list(M['notes']):
            if not touch_note.get('diamond'): continue
            same = [n for n in M['notes'] if n['on'] == touch_note['on'] and n['dur'] == touch_note['dur']]
            bases = [n for n in same if not n.get('hidden') and not n.get('diamond') and n['midi'] == touch_note['midi'] - 5]
            sounds = [n for n in same if n.get('hidden') and n['midi'] == touch_note['midi'] + 19]
            if len(bases) == len(sounds) == 1:
                base, sound = bases[0], sounds[0]
                base['midi'] = sound['midi']; base['artificial_harmonic'] = 5
                base['letter'], base['alter'], base['woct'] = sound['letter'], sound['alter'], sound['woct']
                M['notes'].remove(touch_note); M['notes'].remove(sound)
        expand_tremolo(M['notes'])
        M['content'] = maxpos; M['nominal'] = Fr(4 * time[0], time[1])
        measures.append(M)
    return measures


def normalize_meters(parts):
    """a time signature written in only some parts (Berg: part 1 alone) holds for all of them: every part's measure takes the signature in
    force in any part (the first part's first)"""
    cur = None
    for i in range(len(parts[0])):
        ts = [p[i]['time'] for p in parts if p[i]['time']]
        if ts: cur = ts[0]
        if cur:
            for p in parts:
                if not p[i]['implicit']: p[i]['nominal'] = Fr(4 * cur[0], cur[1])
                if p[i]['time'] is None and cur and (i == 0 or p[i - 1]['time'] != cur): p[i]['time'] = parts[0][i]['time']
    return parts


def normalize_short_measures(parts):
    """Some exporters omit implicit=yes. Trust matching positive extents in all
    parts, including rests/forwards; never shorten a sparse part on its own."""
    for i in range(min(map(len, parts))):
        lengths = {p[i]['content'] for p in parts}
        if len(lengths) == 1:
            length = next(iter(lengths))
            if length > 0 and all(length < p[i]['nominal'] for p in parts):
                for p in parts: p[i]['implicit'] = True
    return parts


def movements_of(meas):
    starts = [0]
    for i in range(1, len(meas)):
        n, prev = meas[i]['number'], meas[i - 1]['number']
        if n in ('0', '1') and prev != '0' and not (n == '1' and meas[i - 1]['implicit'] and i - 1 in starts):
            starts.append(i)
    return [(a, b) for a, b in zip(starts, starts[1:] + [len(meas)])]


def unfold(parts, a, b):
    """the measures of [a, b) in playing order: repeats (and endings), then da capo al fine"""
    P0 = parts[0]
    def bar(i, what):
        return [x for x in P0[i]['bar'] if x[what]]
    def sound(i, key):
        return any(key in d['sound'] for p in parts for d in p[i]['dirs'])
    order, i, last_fwd, passes, pass_no, in_dc, dc_done, skip_ending = [], a, a, {}, 1, False, False, False
    guard = 0
    while i < b and guard < 20000:
        guard += 1
        for x in bar(i, 'ending'):
            nums, typ = x['ending']
            if typ == 'start':
                ns = {int(n) for n in re.findall(r'\d+', nums)} or {1}
                want = 2 if in_dc else pass_no
                skip_ending = want not in ns
        if any(x['repeat'] == 'forward' for x in P0[i]['bar']) and not skip_ending and (i not in passes or not in_dc):
            if not order or order[-1] != i - 1 or True: last_fwd = i
        if not skip_ending: order.append(i)
        stop_here = any(x['ending'] and x['ending'][1] in ('stop', 'discontinue') for x in P0[i]['bar'])
        was_skipping = skip_ending
        if stop_here: skip_ending = False
        if not was_skipping and not in_dc and any(x['repeat'] == 'backward' for x in P0[i]['bar']):
            times = max(x['times'] for x in P0[i]['bar'] if x['repeat'] == 'backward')
            k = passes.get(i, 1)
            if k < times: passes[i] = k + 1; pass_no = k + 1; i = last_fwd; continue
            passes[i] = 1; pass_no = 1
        if in_dc and sound(i, 'fine'): break
        if not dc_done and sound(i, 'dacapo'):
            dc_done = in_dc = True; i = a; pass_no = 2; skip_ending = False; continue
        i += 1
    return order


def best_grid(parts, a, b):
    """the fewest rows per quarter that put every bar line and 99.5% of the onsets on a row (the rest snap)"""
    lens = [(p[i]['content'] if p[i]['implicit'] else p[i]['nominal']) for p in parts for i in range(a, b)]
    ons = [n['on'] for p in parts for i in range(a, b) for n in p[i]['notes']]
    best = (0, 24)
    for q in (1, 2, 3, 4, 6, 8, 12, 16, 24):
        if any((L * q).denominator != 1 for L in lens): continue
        fit = sum((o * q).denominator == 1 for o in ons) / max(1, len(ons))
        if fit >= .995: return q
        if fit > best[0]: best = (fit, q)
    return best[1]


ACC_TXT = {0: '--', 1: '#-', -1: 'b-', 2: '##', -2: 'bb'}
def note_word(n, sp):
    """version 2: the letter, the accidental in two characters, the written octave ("Ebb4", "C#-4", "C--4")"""
    if n == 0: return '....'
    if n == 255: return '===='
    if sp and sp[1] in ACC_TXT: return f"{sp[0]}{ACC_TXT[sp[1]]}{sp[2]}"
    N = ['C--', 'C#-', 'D--', 'D#-', 'E--', 'F--', 'F#-', 'G--', 'G#-', 'A--', 'A#-', 'B--']
    return N[n % 12] + str(n // 12 - 1)


def param_text(cmd, v):
    """a command's value as SQTracker writes it outside a cell: 2#, 3/4, 3:2, 96"""
    if cmd == 'key': k = v - 7; return '0' if k == 0 else f"{abs(k)}{'#' if k > 0 else 'b'}"
    if cmd == 'meter': return f'{v // 100}/{v % 100}'
    if cmd == 'sub': return f'{v // 10}:{v % 10}'
    return str(v) if cmd in CMDS_WITH_PARAM else ''


def cell_text(c):
    ns = ' '.join(note_word(x, c['spell'][v]) for v, x in enumerate(c['notes']))
    bow = c['bow'] or '.'; dyn = (c['dyn'] or '').ljust(3, '.'); art = (c['a1'] or '.') + (c['a2'] or '.')
    cmd = (c['cmd'] or '').ljust(4, '.')
    par = f"{c['param']:03d}" if c['cmd'] in CMDS_WITH_PARAM else '...'
    strs = ''.join(str(x) if x else '.' for x in c.get('strs', [0, 0, 0]))
    return f"{ns} {strs} {bow} {dyn} {art} {cmd}{par}"


QS = (1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 24)
def beat_grid(ons, length):
    """the fewest rows that put this beat's onsets (quarters from its start) and its end on rows"""
    for q in QS:
        if (length * q).denominator == 1 and all((o * q).denominator == 1 for o in ons): return q
    return None
def layout(parts, a, b):
    """each measure as beats (quarter notes; a partial last one), each with the grid it needs; the movement's default grid, chosen so the
    rows stay few and few beats need a subdivision; then each beat's rows (the default's, or its own with a sub command)"""
    from math import gcd, floor
    beats = {}
    for i in range(a, b):
        L = max((p[i]['content'] if p[i]['implicit'] else p[i]['nominal']) for p in parts); bl = []; k = Fr(0)
        while k < L:
            ln = min(Fr(1), L - k); ons = [n['on'] - k for p in parts for n in p[i]['notes'] if k <= n['on'] < k + ln]
            bl.append({'start': k, 'len': ln, 'need': beat_grid(ons, ln), 'ons': ons}); k += ln
        beats[i] = bl
    best = None
    for qd in (1, 2, 3, 4, 6, 8, 12):
        if any((bt['len'] * qd).denominator != 1 for bl in beats.values() for bt in bl): continue
        rows = nsub = 0
        for bl in beats.values():
            for bt in bl:
                nd = bt['need'] or 24
                if qd % nd == 0: rows += int(bt['len'] * qd)
                else: rows += int(bt['len'] * nd) if (bt['len'] * nd).denominator == 1 else int(bt['len'] * qd); nsub += 1
        c = rows + 8 * nsub
        if best is None or c < best[0]: best = (c, qd)
    qd = best[1] if best else 4
    for bl in beats.values():
        for bt in bl:
            nd = bt['need']; D = bt['len'] * qd
            if nd is None or qd % nd == 0 or (bt['len'] * nd).denominator != 1:
                bt['q'] = qd; bt['rows'] = int(D); bt['subs'] = []; bt['snap'] = nd is None or (nd and qd % nd != 0)
                continue
            N, M = int(bt['len'] * nd), int(D)
            if N <= 9 and M <= 9: groups = [(0, N, M)]
            else:
                g = gcd(N, M); n1, m1 = N // g, M // g
                groups = [(j * n1, n1, m1) for j in range(g)] if n1 <= 9 and m1 <= 9 else None
            if groups is None: bt['q'] = qd; bt['rows'] = int(D); bt['subs'] = []; bt['snap'] = True; continue
            bt['q'] = nd; bt['rows'] = N; bt['subs'] = [(r0, 10 * n + m) for r0, n, m in groups]; bt['snap'] = False
    mrows = [sum(bt['rows'] for bt in beats[i]) for i in range(a, b)]
    return qd, beats, mrows

def import_movement(parts, names, a, b, title, work, author, rows_target, stats):
    normalize_short_measures(parts)
    q, beats, mrows = layout(parts, a, b); grid_q = q           # (q is the grid: lines per quarter; grid_q is what the file states)
    stats['subs'] = sum(len(bt['subs']) for bl in beats.values() for bt in bl); stats['snapped_beats'] = sum(bt['snap'] for bl in beats.values() for bt in bl)
    order_meas = unfold(parts, a, b)
    # pattern breaks: every jump's source and target
    brk = {a}
    for x, y in zip(order_meas, order_meas[1:]):
        if y != x + 1: brk.add(x + 1); brk.add(y)
    for i in range(a, b):
        for bl in parts[0][i]['bar']:
            if bl['repeat'] == 'forward' or (bl['ending'] and bl['ending'][1] == 'start'): brk.add(i)
            if bl['repeat'] == 'backward' or (bl['ending'] and bl['ending'][1] in ('stop', 'discontinue')): brk.add(i + 1)
        if any('fine' in d['sound'] or 'dacapo' in d['sound'] for p in parts for d in p[i]['dirs']): brk.add(i + 1)
    for target in (rows_target, 128, 192, 256):
        pats = []; cur = []
        for i in range(a, b):
            r = mrows[i - a]
            newmeter = cur and round(max(p[i]['nominal'] for p in parts)) != round(max(p[cur[0]]['nominal'] for p in parts))   # a time signature change
            if cur and (i in brk or newmeter or sum(mrows[j - a] for j in cur) + r > target): pats.append(cur); cur = []
            cur.append(i)
        if cur: pats.append(cur)
        if len(pats) <= 255: break
    pat_of = {}; start_row = {}
    for k, ms in enumerate(pats):
        r = 0
        for i in ms: pat_of[i] = k; start_row[i] = r; r += mrows[i - a]
    order = []
    for j, i in enumerate(order_meas):
        if pats[pat_of[i]][0] == i: order.append(pat_of[i])
    if len(order) > 1024: order = order[:1024]
    cells = [[[{'notes': [0, 0, 0], 'spell': [None] * 3, 'bow': '', 'dyn': '', 'a1': '', 'a2': '', 'cmd': '', 'param': 0, 'more': []} for _ in range(4)] for _ in range(sum(mrows[i - a] for i in ms))] for ms in pats]
    ens = [[[] for _ in range(sum(mrows[i - a] for i in ms))] for ms in pats]   # the ensemble's commands at each row: tempo, fer, key, meter, sub
    gstart = {}; g = 0
    for i in range(a, b): gstart[i] = g; g += mrows[i - a]
    total_rows = g
    def row_at(i, t, up=False):         # a time in measure i (quarters from its start, may run past it) -> a global row
        while i < b - 1 and t >= sum(bt['len'] for bt in beats[i]): t -= sum(bt['len'] for bt in beats[i]); i += 1
        r = gstart[i]
        for bt in beats[i]:
            if t < bt['start'] + bt['len'] or bt is beats[i][-1]:
                x = (t - bt['start']) * bt['q']; return r + (int(-(-x // 1)) if up else int(round(x)))
            r += bt['rows']
        return r
    def loc(grow):                      # a global row -> (pattern, row)
        for i in range(a, b):
            if gstart[i] <= grow < gstart[i] + mrows[i - a]: return pat_of[i], start_row[i] + grow - gstart[i]
        return None
    bpm0 = None; tempo = None
    def ens_cmd(grow, cmd, param):      # the whole quartet's command (one of a kind a row)
        L = loc(grow)
        if L is None: return
        lst = ens[L[0]][L[1]]; lst[:] = [x for x in lst if x[0] != cmd] + [(cmd, param)]
    def part_cmd(cell, cmd, param=0):   # a part's command: its cell's slot, else one more at the row
        if not cell['cmd']: cell['cmd'], cell['param'] = cmd, param
        elif cell['cmd'] != cmd and all(c != cmd for c, _ in cell['more']): cell['more'].append((cmd, param))
    for i in range(a, b):                # the subdivisions
        r = gstart[i]
        for bt in beats[i]:
            for r0, prm in bt['subs']: ens_cmd(r + r0, 'sub', prm)
            r += bt['rows']
    # Metric position is independent of elapsed time: no silence is inserted.
    # A short closing repeat starts at beat 1; its complementary pickup starts late.
    phase = Fr(0)
    for i in range(a, b):
        nominal = max(p[i]['nominal'] for p in parts)
        length = sum(bt['len'] for bt in beats[i])
        closing = any(bl['repeat'] == 'backward' or (bl['ending'] and bl['ending'][1] in ('stop', 'discontinue')) for p in parts for bl in p[i]['bar'])
        pickup = i == a or any(bl['repeat'] == 'forward' for p in parts for bl in p[i]['bar'])
        offset = (nominal - length if pickup and not closing else phase % nominal) if length < nominal else Fr(0)
        if closing: offset = Fr(0)
        expected = Fr(0) if start_row[i] == 0 else phase % nominal
        if expected != offset:
            ts = next((p[j]['time'] for j in range(i, a - 1, -1) for p in parts if p[j]['time']), None) or (4, 4)
            unit = Fr(3, 2) if ts[1] == 8 and ts[0] % 3 == 0 else Fr(4, ts[1])
            ens_cmd(gstart[i], 'beat', float(1 + offset / unit))
        phase = offset + length
    adj = set(zip(order_meas, order_meas[1:]))        # measures that follow one another when played: a tie crosses only those
    kmeas = {}; kc = None                          # the signature in force at each measure (part 1), for trill intervals
    for i in range(0, b):
        if parts[0][i]['key'] is not None: kc = parts[0][i]['key']
        kmeas[i] = kc if kc is not None else 0
    def neighbour(e, up=True):
        """the scale step above (or below) the note, in semitones, from the key (or an accidental written over the ornament)"""
        n = e['n']; k = kmeas.get(e['meas'], 0); L = n['letter']; nxt = 'CDEFGAB'[('CDEFGAB'.index(L) + (1 if up else -1)) % 7]
        acc = 0
        for o in n['orn']:
            if o.startswith('acc:'): acc = {'sharp': 1, 'flat': -1, 'natural': 0}.get(o[4:], 0); break
        else:
            if k > 0 and nxt in 'FCGDAEB'[:k]: acc = 1
            elif k < 0 and nxt in 'BEADGCF'[:-k]: acc = -1
        iv = (STEP[nxt] + acc - (STEP[L] + n['alter']))
        iv = iv % 12 if up else -((-iv) % 12)
        return iv if abs(iv) in (1, 2) else (2 if up else -2)
    def trill_param(e): return neighbour(e, True)
    for pi, P in enumerate(parts[:4]):
        events = []                      # (grow, note dict, end grow)
        open_ties = {}
        for i in range(a, b):
            for key in [k for k, e0 in open_ties.items() if e0['last'] < i - 1]:     # a tie only reaches the next measure in score order
                del open_ties[key]; stats['ties_unmatched'] = stats.get('ties_unmatched', 0) + 1
            for n in P[i]['notes']:
                t = row_at(i, n['on']); end = Fr(row_at(i, n['on'] + n['dur'], up=True))
                key = (n['voice'], n['midi'])
                if n['tie_stop'] and key in open_ties and (open_ties[key]['last'] == i or (open_ties[key]['last'], i) in adj):
                    open_ties[key]['end'] = end; open_ties[key]['last'] = i
                    if not n['tie_start']: del open_ties[key]
                    continue
                e = {'row': t, 'end': end, 'n': n, 'meas': i, 'last': i}
                if n['tie_start']: open_ties[key] = e
                events.append(e)
        # columns
        by_row = {}
        for e in events: by_row.setdefault(e['row'], []).append(e)
        stats['xml_notes'] = stats.get('xml_notes', 0) + sum(1 for i in range(a, b) for n in P[i]['notes'] if not n['tie_stop'])   # once through
        stats['events'] = stats.get('events', 0) + len(events)
        stats['grace_xml'] = stats.get('grace_xml', 0) + sum(P[i].get('grace_total', 0) for i in range(a, b))
        rolls = {}
        busy = [Fr(-1)] * 3; voice_of = [None] * 3; col_events = [[] for _ in range(3)]
        for r in sorted(by_row):
            grp = sorted(by_row[r], key=lambda e: -e['n']['midi'])
            seen = set(); grp = [e for e in grp if not (e['n']['midi'] in seen or seen.add(e['n']['midi']))]
            if len(grp) > 3:
                rolls[r] = grp[3]; stats['rolled'] = stats.get('rolled', 0) + 1; stats['dropped_notes'] += len(grp) - 4; grp = grp[:3]
            used = set()
            for e in grp:
                free = [c for c in range(3) if c not in used and busy[c] <= r]
                pref = [c for c in free if voice_of[c] == e['n']['voice']]
                if pref: c = pref[0]
                elif free: c = free[0]
                else:
                    cands = [c for c in range(3) if c not in used]; c = min(cands, key=lambda c: busy[c])
                used.add(c); busy[c] = e['end']; voice_of[c] = e['n']['voice']; col_events[c].append(e); e['col'] = c
        # write notes and offs
        for c in range(3):
            evs = sorted(col_events[c], key=lambda e: e['row'])
            for k, e in enumerate(evs):
                L = loc(e['row'])
                if L is None: continue
                cells[L[0]][L[1]][pi]['notes'][c] = e['n']['midi']; cells[L[0]][L[1]][pi]['spell'][c] = (e['n']['letter'], e['n']['alter'], e['n']['woct'])
                endrow = max(int(-(-e['end'] // 1)), int(e['row']) + 1)        # a snapped note still ends: at the latest one row on
                nxt = evs[k + 1]['row'] if k + 1 < len(evs) else total_rows
                if endrow < nxt and endrow < total_rows:
                    L2 = loc(endrow)
                    if L2 and cells[L2[0]][L2[1]][pi]['notes'][c] == 0: cells[L2[0]][L2[1]][pi]['notes'][c] = 255
        # per onset row: bowing, marks, note commands
        slur_on = {}; trem_on = False
        for r in sorted(by_row):
            grp = [e for e in by_row[r] if 'col' in e]
            if not grp: continue
            L = loc(r)
            if L is None: continue
            cell = cells[L[0]][L[1]][pi]
            starts = any(s[0] == 'start' for e in grp for s in e['n']['slurs'])
            slurred = bool(slur_on) and not starts or any(s[0] == 'stop' for e in grp for s in e['n']['slurs']) and bool(slur_on)
            for e in grp:
                for typ, num in e['n']['slurs']:
                    if typ == 'start': slur_on[num] = True
            for e in grp:
                for typ, num in e['n']['slurs']:
                    if typ == 'stop': slur_on.pop(num, None)
            tech = set().union(*(e['n']['tech'] for e in grp)); arts = set().union(*(e['n']['arts'] for e in grp)); orn = set().union(*(e['n']['orn'] for e in grp))
            if 'down-bow' in tech: cell['bow'] = 'D'
            elif 'up-bow' in tech: cell['bow'] = 'U'
            elif slurred: cell['bow'] = '~'
            if 'strong-accent' in arts: cell['a1'] = '^'
            elif 'accent' in arts: cell['a1'] = '>'
            elif 'tenuto' in arts or 'detached-legato' in arts: cell['a1'] = '_'
            if 'staccatissimo' in arts or 'spiccato' in arts: cell['a2'] = 'v'
            elif 'staccato' in arts or 'detached-legato' in arts: cell['a2'] = '*'
            for e in grp:
                for d in e['n']['ndyn']:
                    if d in DYN and not cell['dyn']: cell['dyn'] = DYN[d]
            tremolo = any(e['n']['trem'] >= 3 for e in grp)
            if 'snap-pizzicato' in tech: part_cmd(cell, 'bart')
            if all(e['n'].get('artificial_harmonic') == 5 for e in grp):
                part_cmd(cell, 'ahar', 5)
                stats['artificial_harmonics'] = stats.get('artificial_harmonics', 0) + len(grp)
            if all(e['n'].get('natural_harmonic', False) for e in grp):
                part_cmd(cell, 'harm')
                stats['natural_harmonics'] = stats.get('natural_harmonics', 0) + len(grp)
            if r in rolls and grp:
                part_cmd(cell, 'rol', max(1, min(99, 50 + rolls[r]['n']['midi'] - max(e['n']['midi'] for e in grp))))
            oe = next((e for e in grp if e['n']['orn'] & {'turn', 'inverted-turn', 'delayed-turn', 'mordent', 'inverted-mordent'}), None)
            if oe and 'trill-mark' not in orn and not oe['n']['graces']:       # ornaments as quick notes before the note: turn = above, note, below; mordent = note, below; inverted = note, above
                o2 = oe['n']['orn']; up, dn = neighbour(oe, True), neighbour(oe, False)
                seq = ([up, 0, dn] if 'turn' in o2 else [dn, 0, up] if 'inverted-turn' in o2 else [0, dn] if 'mordent' in o2 else [0, up])
                for iv in seq: part_cmd(cell, 'fst', 50 + iv)
                stats['ornaments'] = stats.get('ornaments', 0) + 1
            if 'trill-mark' in orn: part_cmd(cell, 'tr', trill_param(next(e for e in grp if 'trill-mark' in e['n']['orn'])))
            if tremolo and not trem_on: part_cmd(cell, 'trem'); trem_on = True
            elif trem_on and not tremolo: part_cmd(cell, 'det'); trem_on = False
            if any(e['n']['ferm'] for e in grp):          # held 2.3-2.5x the written length in recordings (RUBATO.md): extra = 1.4 x written
                dq = max(float(e['n']['dur']) for e in grp if e['n']['ferm']); stats.setdefault('ferm_rows', {})[r] = max(1, min(8, round(1.4 * dq)))
            gsrc = next((e for e in sorted(grp, key=lambda e: -e['n']['midi']) if e['n']['graces']), None)   # grace notes ride on the row's highest note
            if gsrc:
                for g in gsrc['n']['graces'][-4:]:
                    iv = max(-24, min(24, g['midi'] - gsrc['n']['midi'])); gc = 'acc' if g['slash'] else 'app'
                    if not cell['cmd']: cell['cmd'], cell['param'] = gc, 50 + iv
                    else: cell['more'].append((gc, 50 + iv))
                stats['graces_written'] = stats.get('graces_written', 0) + len(gsrc['n']['graces'][-4:])
        for i in range(a, b):                           # fermatas on rests hold the pause
            for on in P[i].get('rest_ferm', []): stats.setdefault('ferm_rows', {}).setdefault(min(max(row_at(i, on), gstart[i]), gstart[i] + mrows[i - a] - 1), 2)
        # directions: dynamics, hairpins, words, tempo
        hp_starts, hp_stops = [], []
        for i in range(a, b):
            for D in P[i]['dirs']:
                r = row_at(i, D['t']); r = min(max(r, gstart[i]), gstart[i] + mrows[i - a] - 1)
                L = loc(r)
                if L is None: continue
                cell = cells[L[0]][L[1]][pi]
                for d in D['dyn']:
                    if d in DYN:
                        if not cell['dyn'] or cell['dyn'] in '<>': cell['dyn'] = DYN[d]
                hp = '<' if D['wedge'] == 'crescendo' else '>' if D['wedge'] == 'diminuendo' else None
                if D['wedge'] == 'stop': hp_stops.append(r)
                for w in D['words']:
                    wl = w.lower()
                    if re.search(r'cresc', wl): hp = '<'
                    elif re.search(r'dim|decresc', wl): hp = '>'
                    m_sul = re.search(r'\bsul[.\s]+([gdaec])\b', wl)
                    if m_sul:                                    # sul G, sul D ...: the string number for this instrument (1 = the highest)
                        nm = names[pi].lower(); tuning = 'eadg' if 'violin' in nm else 'gdae' if 'bass' in nm else 'adgc'
                        if m_sul.group(1) in tuning: part_cmd(cell, 'sul', tuning.index(m_sul.group(1)) + 1)
                    for pat_, cmd in WORD_CMD:
                        if re.search(pat_, wl): part_cmd(cell, cmd)
                if hp:
                    hp_starts.append((r, hp))
                    if not cell['dyn']: cell['dyn'] = hp
                    else:
                        L3 = loc(r + 1)
                        if L3 and not cells[L3[0]][L3[1]][pi]['dyn']: cells[L3[0]][L3[1]][pi]['dyn'] = hp
                if 'tempo' in D['sound']:
                    try: tp = round(float(D['sound']['tempo']))
                    except ValueError: tp = None
                    if tp:
                        if r == 0 and bpm0 is None: bpm0 = tp
                        elif pi == 0 and tp != tempo: stats.setdefault('tempo_rows', {})[r] = tp
                        if pi == 0: tempo = tp
        # a hairpin ends where its wedge does: at the next level if that is near, else at one step (two if long) from where it began
        LV = ['ppp', 'pp', 'p', 'mp', 'mf', 'f', 'ff', 'fff']
        glocs = [(k, rr) for k in range(len(cells)) for rr in range(len(cells[k]))]
        lev_g = [(g, LV.index(cells[k][rr][pi]['dyn'])) for g, (k, rr) in enumerate(glocs) if cells[k][rr][pi]['dyn'] in LV]
        for (rs0, hk) in hp_starts:
            stops = [x for x in hp_stops if x > rs0]
            if not stops: continue
            rs = min(stops)
            if any(r0 > rs0 and r0 < rs for r0, _ in hp_starts): continue
            g0 = rs0 - gstart[a]; g1 = rs - gstart[a]
            if not (0 <= g1 < len(glocs)): continue
            before = [lv for g, lv in lev_g if g <= g0]; after = [g for g, lv in lev_g if g > g1]
            start = before[-1] if before else 4
            if after and (after[0] - g1) <= 3 * grid_q: continue              # the next written level is right there: the hairpin reaches it
            span = (g1 - g0) / grid_q
            end = max(0, min(7, start + (1 if hk == '<' else -1) * (2 if span >= 6 else 1)))
            k, rr = glocs[g1]
            if end != start and not cells[k][rr][pi]['dyn']: cells[k][rr][pi]['dyn'] = LV[end]; stats['hairpin_ends'] = stats.get('hairpin_ends', 0) + 1
    # balance: where some parts carry a line and others accompany it, the accompaniment plays under it (a run of at least two measures)
    nm = b - a; tex = [[texture(parts[pi][i]['notes']) for i in range(a, b)] for pi in range(4)]
    def mean_pitch(pi, i):
        ps = [n['midi'] for n in parts[pi][i]['notes'] if n['dur'] > 0]; return sum(ps) / len(ps) if ps else None
    for k in range(nm):                          # a held note in the top-sounding part is the melody; below the others it is a pedal
        mp = [mean_pitch(qq, a + k) for qq in range(4)]
        for qq in range(4):                       # (not q: that is the movement's grid, lines per quarter)
            if tex[qq][k] == 'held': tex[qq][k] = 'melody' if mp[qq] >= max(x for x in mp if x is not None) else 'acc'
    for pi in range(4):
        state = []; cur = False
        raw = []
        for k in range(nm):
            others = [tex[q][k] for q in range(4) if q != pi]
            raw.append(None if tex[pi][k] is None else (tex[pi][k] == 'acc' and 'melody' in others))
        # smooth: a state change must last two measures (a rest keeps the state)
        k = 0; cur = False
        while k < nm:
            v = raw[k]
            if v is None or v == cur: state.append(cur); k += 1; continue
            run = 1
            while k + run < nm and raw[k + run] in (v, None): run += 1
            if run >= 2: cur = v
            state.append(cur); k += 1
        prev = False
        for k in range(nm):
            if state[k] != prev and tex[pi][k] is not None:
                L = loc(gstart[a + k])
                if L: part_cmd(cells[L[0]][L[1]][pi], 'bal', 46 if state[k] else 50); stats['bal_changes'] = stats.get('bal_changes', 0) + 1
                prev = state[k]
        stats['acc_measures'] = stats.get('acc_measures', 0) + sum(state)
    pace = PACE.get(stats.get('pace_key')) or PACE_FILE.get(stats.get('pace_stem'))
    if pace:                                     # measured: scale every mark so the movement's median bar tempo is the performers'
        cur, per = bpm0 or 100.0, []
        for i in range(a, b):
            for d in parts[0][i]['dirs']:
                if 'tempo' in d['sound']:
                    try: cur = float(d['sound']['tempo'])
                    except ValueError: pass
            per.append(min(cur, 400.0))
        per.sort(); tscale = pace / per[len(per) // 2]; stats['tempo_all'] = True
    else:
        tscale = tempo_scale(bpm0, sum(len(parts[q][i]['notes']) for q in range(4) for i in order_meas), sum(float(parts[0][i]['content'] if parts[0][i]['implicit'] else parts[0][i]['nominal']) for i in order_meas))
    stats['tempo_scale'] = tscale
    # ritardandos and a tempos named in words (every part states them; the quartet slows together)
    RIT = [(r'\baccel', 1.12), (r'molto\s+rit|molto\s+rall', .65), (r'poco\s+(a\s+poco\s+)?(rit|rall)', .9), (r'\brit|\brall|\britard|\bcalando|\bmorendo|\bsmorz|\bperdendosi', .8)]
    ATEMPO = r'\ba\s+tempo|\btempo\s+i\b|\bin\s+tempo|\btempo\s+primo|\bl.istesso'
    marks = {}
    for P in parts[:4]:
        for i in range(a, b):
            for D in P[i]['dirs']:
                for w in D['words']:
                    wl = w.lower(); r = min(max(row_at(i, D['t']), gstart[i]), gstart[i] + mrows[i - a] - 1)
                    if re.search(ATEMPO, wl): marks.setdefault(r, ('atempo', 1))
                    else:
                        for pat_, f in RIT:
                            if re.search(pat_, wl): marks.setdefault(r, ('rit', f)); break
    tmap = dict(stats.get('tempo_rows', {})); cur_t = bpm0 or 100
    def tempo_at(r):                     # the metronome mark in force at a global row
        k = bpm0 or 100
        for rr in sorted(tmap):
            if rr <= r: k = tmap[rr]
        return k
    meas_start = sorted(gstart.values())
    for r in sorted(marks):
        kind, f = marks[r]
        if kind != 'rit': continue
        base = real_bpm(tempo_at(r), tscale, stats.get('tempo_all', False)); ens_cmd(r, 'rit', max(20, int(round(base * f))))
        back = next((rr for rr in sorted(marks) if rr > r and marks[rr][0] == 'atempo' and rr - r <= 4 * max(mrows)), None)
        nxt = next((m for m in meas_start if m > r), None)
        end = back if back is not None else nxt                  # a tempo, else the next bar: the slowing is a bar's worth
        if end is not None and end - r <= 6 * max(mrows) + 1: ens_cmd(end, 'bpm', base); stats['rits'] = stats.get('rits', 0) + 1
        else: stats['rit_unended'] = stats.get('rit_unended', 0) + 1
    # the ensemble's: tempo changes and fermatas
    for r, tp in sorted(stats.pop('tempo_rows', {}).items()): ens_cmd(r, 'bpm', real_bpm(tp, tscale, stats.get('tempo_all', False)))
    for r, ex in sorted(stats.pop('ferm_rows', {}).items()): ens_cmd(r, 'fer', ex)
    ens_cmd(gstart[a], 'rub', 40)                 # the measured ritardando laws (RUBATO.md), modestly
    key_at = {}; kcur = None                     # the signature in force at each measure (part 1)
    for i in range(0, b):
        if parts[0][i]['key'] is not None: kcur = parts[0][i]['key']
        if i >= a: key_at[i] = kcur if kcur is not None else 0
    key0 = key_at[a]
    first_of = {ms[0] for ms in pats}            # a pattern's first measure: its header states its key and meter; changes inside it are the ensemble's
    for i in range(a + 1, b):
        if parts[0][i]['key'] is not None and key_at[i] != key_at[i - 1] and i not in first_of: ens_cmd(gstart[i], 'key', 7 + key_at[i])
    tcur = None
    for i in range(a, b):
        t = next((p[j]['time'] for j in range(i, a - 1, -1) for p in parts[:1] if p[j]['time']), None) or (4, 4)
        if tcur is not None and t != tcur and i not in first_of: ens_cmd(gstart[i], 'meter', t[0] * 100 + t[1])
        tcur = t
    # modes at jumps: a jump in the order (repeat, da capo) carries over whatever the other end left on (pizz, mute, balance, level);
    # simulate the order list, and where a pattern is entered in a state its score says otherwise, state it at the pattern's first row
    FAM = {'arco': 'tech', 'pizz': 'tech', 'ord': 'contact', 'pont': 'contact', 'tast': 'contact', 'senz': 'mute', 'sord': 'mute', 'bal': 'bal'}
    def scan(st, k, rows=None):
        for r in range(len(cells[k]) if rows is None else rows):
            for pi in range(4):
                c = cells[k][r][pi]; S = st[pi]
                for cmd, prm in [(c['cmd'], c['param'])] + c['more']:
                    if cmd in FAM:
                        fam = FAM[cmd]; S[fam] = (cmd, prm) if fam in ('tech', 'bal') else cmd
                        if cmd == 'ord': S['contact'] = 'ord'
                if c['dyn'] in LEVEL: S['level'] = c['dyn']
    def fresh(): return {'tech': ('arco', 0), 'contact': 'ord', 'mute': 'senz', 'bal': ('bal', 50), 'level': 'mf'}
    import copy
    score_state = {}; st = [fresh() for _ in range(4)]
    for k in range(len(cells)): score_state[k] = copy.deepcopy(st); scan(st, k)    # the state as the score reads going into each pattern
    need = {k: [set() for _ in range(4)] for k in range(len(cells))}
    st = [fresh() for _ in range(4)]
    for j, k in enumerate(order):
        for pi in range(4):
            for fam in ('tech', 'contact', 'mute', 'bal', 'level'):
                if st[pi][fam] != score_state[k][pi][fam]: need[k][pi].add(fam)
        st = copy.deepcopy(score_state[k]) if False else st
        for pi in range(4):                      # arrive in the score's own state at this row (what the playback will then have)
            for fam in need[k][pi]: st[pi][fam] = score_state[k][pi][fam]
        scan(st, k)
    for k in range(len(cells)):
        for pi in range(4):
            if not need[k][pi]: continue
            c0 = cells[k][0][pi]; own = {FAM.get(c) for c, _ in [(c0['cmd'], 0)] + c0['more'] if c in FAM}
            for fam in sorted(need[k][pi]):
                v = score_state[k][pi][fam]
                if fam == 'level':
                    # At the movement opening, an explicit level before the first
                    # note supersedes the synthesized reset (also on a repeat).
                    # Never remove score markings or resets in later patterns,
                    # where a note may be held across the pattern boundary.
                    superseded = False
                    if k == 0 and not c0['dyn']:
                        for row in cells[k]:
                            c = row[pi]
                            if c['dyn'] in LEVEL:
                                superseded = True
                                break
                            if c['dyn'] or any(c['notes']): break
                    if not c0['dyn'] and not superseded:
                        c0['dyn'] = v; stats['mode_restates'] = stats.get('mode_restates', 0) + 1
                elif fam not in own:
                    if fam in ('tech', 'bal'): part_cmd(c0, v[0], v[1])
                    else: part_cmd(c0, v)
                    stats['mode_restates'] = stats.get('mode_restates', 0) + 1
    # the text
    pnames = []
    for nm in names[:4]:
        n = nm.lower()
        inst = 'cello' if 'cello' in n else 'viola' if 'viola' in n else 'doublebass' if 'bass' in n else 'violin'
        label = re.sub(r'\bViolin\s*1\b', 'Violin I', re.sub(r'\bViolin\s*2\b', 'Violin II', nm.replace('Violoncello', 'Cello')))
        pnames.append((inst, label[:23]))
    pans = [-0.55, -0.2, 0.2, 0.55]
    out = ['SQTracker 4', f'# {work}: {title}. {author}.', '# Imported by tools/sqt_import.py from the OpenScore String Quartets corpus (CC0, https://github.com/OpenScore/StringQuartets).',
           f'title {(work + " - " + title)[:63]}', f'author {author[:63]}', f'bpm {real_bpm(bpm0 or 100, tscale, stats.get('tempo_all', False))}', f'lpb {grid_q}', 'reverb 0.3', 'restart 0'] + ([f'key {key0}'] if key0 else [])
    for k, (inst, label) in enumerate(pnames):
        out.append(f'player {k + 1} {inst} vol {-9 if inst == 'viola' else 0} pan {pans[k]} hum 0.5 show 3 body 1 mute 0 solo 0 name {label}')
    out.append('order ' + ' '.join(str(o) for o in order))
    for k, ms in enumerate(pats):
        rows = len(cells[k]); first = parts[0][ms[0]]['number']
        pk = key_at[ms[0]]                             # explicit: the signature in force at its first measure
        ts = next((p[i]['time'] for i in range(ms[0], a - 1, -1) for p in parts[:1] if p[i]['time']), None) or (4, 4)   # the signature in force
        out.append(f'pattern {k} {rows} key {pk}' + (f' meter {ts[0]}/{ts[1]}' if ts != (4, 4) else '') + f' m.{first}')
        for r in range(rows):                          # a row's other commands come before it
            if ens[k][r]: out.append(f'{r:03d} + ensemble: ' + ', '.join(f'{c} {param_text(c, v)}'.rstrip() for c, v in ens[k][r]))
            for p in range(4):
                if cells[k][r][p]['more']: out.append(f'{r:03d} + player {p + 1}: ' + ', '.join(f'{c} {param_text(c, v)}'.rstrip() for c, v in cells[k][r][p]['more']))
            out.append(f'{r:03d} | ' + ' | '.join(cell_text(cells[k][r][p]) for p in range(4)))
    return '\n'.join(out) + '\n', {'patterns': len(pats), 'order': len(order), 'lpb': grid_q, 'measures': b - a, 'played': len(order_meas), 'bpm': bpm0}


NICK = {('haydn', 'op076no3'): 'Emperor', ('haydn', 'op076no4'): 'Sunrise', ('haydn', 'op076no2'): 'Fifths', ('haydn', 'op064no5'): 'Lark',
        ('haydn', 'op074no3'): 'Rider', ('mozart', 'k458'): 'Hunt', ('mozart', 'k465'): 'Dissonance', ('mozart', 'k499'): 'Hoffmeister',
        ('mozart', 'k575'): 'Prussian No. 1', ('mozart', 'k589'): 'Prussian No. 2', ('mozart', 'k590'): 'Prussian No. 3', ('beethoven', 'op133'): 'Grosse Fuge'}
def work_id(comp, work):
    """("op076no4", "Op. 76 No. 4") or ("k458", "K. 458") from a work title; zero-padded so the files sort by number"""
    m = re.search(r'Op\.?\s*(\d+),?\s*No\.?\s*(\d+)', work)
    if comp == 'mozart':
        k = re.search(r'K\.?\s*(\d+)', work)
        if k: return f"k{int(k.group(1)):03d}", f"K. {int(k.group(1))}"
    if m: return f"op{int(m.group(1)):03d}no{m.group(2)}", f"Op. {m.group(1)} No. {m.group(2)}"
    m = re.search(r'Op\.?\s*(\d+)', work)
    if m: return f"op{int(m.group(1)):03d}", f"Op. {m.group(1)}"
    return slug(work)[:20], work
def slug(s):
    s = s.replace('♭', 'b').replace('♯', 's')
    return re.sub(r'[^a-z0-9]+', '-', s.lower()).strip('-')


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('files', nargs='+'); ap.add_argument('--out', required=True); ap.add_argument('--rows', type=int, default=64); ap.add_argument('--expect', help='also write each movement\'s expected onsets (part, quarters in play order, pitch) here, for build/translate-night/verify.py')
    a = ap.parse_args(); out = Path(a.out); out.mkdir(parents=True, exist_ok=True)
    for f in a.files:
        z = zipfile.ZipFile(f) if f.endswith('.mxl') else None
        data = z.read([n for n in z.namelist() if (n.endswith('.xml') or n.endswith('.musicxml')) and 'META' not in n][0]) if z else open(f, 'rb').read()
        root = ET.fromstring(data)
        work = root.findtext('work/work-title') or Path(f).stem
        creators = [c.text for c in root.findall('identification/creator') if c.get('type') == 'composer' and c.text]
        author = creators[0] if creators else ''
        if not author:
            for c in root.findall('credit'):
                t = ' '.join(w.text or '' for w in c.findall('credit-words')).strip()
                if re.search(r'Beethoven|Mozart|Haydn|Schubert', t): author = t; break
        names = [sp.findtext('part-name') or f'Player {k + 1}' for k, sp in enumerate(root.find('part-list').findall('score-part'))]
        parts = [parse_part(p) for p in root.findall('part')]
        if len(parts) < 4: print(f'{f}: {len(parts)} parts - skipped'); continue
        n = min(len(p) for p in parts); parts = normalize_meters([p[:n] for p in parts])
        for mi, (s, e) in enumerate(movements_of(parts[0])):
            words = [w for d in parts[0][s]['dirs'] for w in d['words'] if not re.search(r'^(arco|pizz|cresc|dim|dolce|p|f)\b', w.lower())]
            title = ' '.join(words[:2]).replace('  ', ' ').strip() or f'Movement {mi + 1}'
            title = re.sub(r'^([IVX]+)\.?\s+', r'\1. ', title)
            stats = {'dropped_notes': 0, 'dropped_commands': 0, 'tremolo_written': 0}
            comp0 = (author.split()[-1] if author else 'unknown').lower(); stats['pace_key'] = f'{work_id(comp0, work)[1]}:{mi + 1}'; stats['pace_stem'] = ascii_stem(f"{comp0}-{work_id(comp0, work)[0]}-{mi + 1}-{slug(title)[:40]}")
            text, info = import_movement(parts, names, s, e, title, work, author, a.rows, stats)
            comp = (author.split()[-1] if author else 'unknown').lower()
            wid, wshort = work_id(comp, work); nick = NICK.get((comp, wid), ''); wshort += f' "{nick}"' if nick else ''
            name = f"{comp}-{wid}-{mi + 1}-{slug(title)[:40]}.sqt"
            text = text.replace(f'title {(work + " - " + title)[:63]}\n', f'title {(wshort + " - " + title)[:95]}\n', 1)
            (out / name).write_text(text)
            if a.expect:
                Path(a.expect).mkdir(parents=True, exist_ok=True); order_m = unfold(parts, s, e); pos = Fr(0); lines = []
                for i in order_m:
                    for pi in range(4):
                        for nn in parts[pi][i]['notes']:
                            if not nn['tie_stop']: lines.append(f"{pi}\t{float(pos + nn['on']):.4f}\t{nn['midi']}")
                    pos += parts[0][i]['content'] if parts[0][i]['implicit'] else parts[0][i]['nominal']
                (Path(a.expect) / (name + '.tsv')).write_text('\n'.join(lines))
            print(f"{name}: {info['measures']} bars ({info['played']} played), {info['patterns']} patterns, lpb {info['lpb']}, {stats['subs']} subdivisions, "
                  f"{stats['snapped_beats']} beats snapped; dropped {stats['dropped_notes']} notes, {stats['dropped_commands']} commands; "
                  f"tempo x{stats.get('tempo_scale', 1):.2f}, orn {stats.get('ornaments', 0)} roll {stats.get('rolled', 0)}, graces {stats.get('graces_written', 0)}/{stats.get('grace_xml', 0)}, rit {stats.get('rits', 0)}/{stats.get('rit_unended', 0)}, notes {stats.get('events', 0)}/{stats.get('xml_notes', 0)}")


if __name__ == '__main__':
    main()
