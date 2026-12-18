#!/usr/bin/env python3
"""Generate the Hapax instrument definition files (hapax/*.txt) from the firmware's own sound lists.
Run from the repo root:  python3 tools/gen_hapax_defs.py
Voices are MIDI channels 1..6; the port and channel are left NULL so the Hapax track keeps its own."""
import re, sys

def presets(path, var):
    src = open(path).read()
    m = re.search(r'\b' + var + r'\[\]\s*=\s*\{(.*?)\n\};', src, re.S)
    if not m:
        sys.exit("no preset table %s in %s" % (var, path))
    return re.findall(r'^\s*\{"([^"]+)"', m.group(1), re.M)

def clean(s):
    return re.sub(r'[^A-Za-z0-9 _+\-]', '', s)

E = 'firmware/engines/src/eng_analog.c'
analog = presets(E, 'ANALOG_PRESETS')
fm6 = presets('firmware/src/eng_fm6.c', 'FM6_PRESETS')
drum = presets('firmware/src/eng_drum.c', 'DRUM_PRESETS')
synth = analog + fm6
assert len(synth) <= 128 and len(drum) <= 128

COMMON = [(5, 'GLIDE'), (9, 'MUTE'), (29, 'VOICE'), (7, 'LEVEL'), (10, 'PAN'), (28, 'SUSTAIN'), (71, 'RES'), (72, 'RELEASE'), (73, 'ATTACK'),
          (74, 'CUTOFF'), (75, 'DECAY'), (91, 'REVERB'), (93, 'CHORUS'), (94, 'DELAY')]
FX = ['DLY TIME', 'DLY FDBK', 'DLY COLR', 'DLY MIX', 'REV TYPE', 'REV SIZE', 'REV DAMP', 'CHO RATE', 'CHO DEPTH']
ENGINE = {
    'ANALOG': ['WAVE', 'DETUNE', 'OSC MIX', 'NOISE', 'ENG CUT', 'ENG RES', 'DRIVE', 'KEY TRK'],
    'FM': ['ALGO', 'FEEDBK', 'MOD LVL', 'MOD RAT', 'MOD EG', 'VEL MOD', 'DETUNE', 'PATCH'],
    'DRUM': ['KIT', 'TUNE', 'TONE', 'DECAY', 'SNAP', 'ACCENT', 'KICK', 'DRIVE'],
}

def write(fn, track, typ, engine, names, bank, comment):
    L = ['VERSION 1', 'TRACKNAME %s' % track, 'TYPE %s' % typ, 'OUTPORT NULL', 'OUTCHAN NULL', 'INPORT NULL',
         'INCHAN NULL', 'MAXRATE NULL', '']
    if typ == 'DRUM':
        L += ['[DRUMLANES]']
        for r, (note, nm) in enumerate([(36, 'KICK'), (38, 'SNARE'), (39, 'CLAP'), (42, 'CL HAT'), (46, 'OP HAT'),
                                         (45, 'TOM'), (37, 'RIM'), (56, 'BELL')], 1):
            L.append('%d:NULL:NULL:%d %s' % (r, note, nm))
        L += ['[/DRUMLANES]', '']
    L += ['[PC]']
    for i, n in enumerate(names, 1):
        L.append('%d:%d:NULL %s' % (i, bank, clean(n)[:16]))
    L += ['[/PC]', '', '[CC]']
    cc = {c: n for c, n in COMMON}
    for k, n in enumerate(ENGINE[engine]):
        if n.strip('- '):
            cc[20 + k] = n
    for c in sorted(cc):
        L.append('%d %s' % (c, cc[c]))
    L += ['[/CC]', '', '[NRPN]']
    for i, n in enumerate(FX):
        L.append('1:%d:7 %s' % (i, n))
    L += ['[/NRPN]', '', '[COMMENT]', comment, '[/COMMENT]', '']
    open(fn, 'w').write('\n'.join(L))

import glob, os

def engine_info(path):
    """name, the eight edit labels and the preset names of one engine file"""
    src = open(path).read()
    name = re.search(r'\.name\s*=\s*"([^"]+)"', src).group(1)
    ed = re.search(r'\.edit\s*=\s*\{(.*?)\n\s*\},', src, re.S).group(1)
    labels = re.findall(r'^\s*\{"([^"]+)"', ed, re.M)[:8]
    var = re.search(r'\.presets\s*=\s*(\w+)', src).group(1)
    for p in [path] + glob.glob('build/gen/*.h'):
        t = open(p).read()
        m = re.search(r'\b' + var + r'\[\]\s*=\s*\{(.*?)\n\};', t, re.S)
        if m:
            return name, labels, re.findall(r'^\s*\{"([^"]+)"', m.group(1), re.M)
    sys.exit("no preset table %s for %s (build once first)" % (var, path))

# the other engines, in ENGINE_ORDER: bank 2, 3, ... (ui_hapax.c hx_other)
OTHERS = ['eng_phase', 'eng_lofi', 'eng_sample', 'eng_formant', 'eng_trio', 'eng_wheel', 'eng_grain', 'eng_phys',
          'eng_noise', 'eng_adpcm']
note = ('Hapax companion. Voices 1-6 are MIDI channels 1-6. Bank Select MSB 0 = SYNTH sounds, 1 = DRUM kits, 2 and up = the other '
        'engines, then Program Change. CC20-27 are the engine parameters named below.')
write('hapax/HC_ANALOG.txt', 'HC ANALOG', 'POLY', 'ANALOG', synth, 0, note + ' ANALOG is sounds 1-%d.' % len(analog))
write('hapax/HC_FM.txt', 'HC FM', 'POLY', 'FM', synth, 0, note + ' FM is sounds %d-%d.' % (len(analog) + 1, len(synth)))
write('hapax/HC_DRUM.txt', 'HC DRUM', 'DRUM', 'DRUM', drum, 1, note)
for k, stem in enumerate(OTHERS):
    path = [p for p in ('firmware/src/%s.c' % stem, 'firmware/engines/src/%s.c' % stem) if os.path.exists(p)][0]
    nm, labels, names = engine_info(path)
    ENGINE[nm] = labels
    write('hapax/HC_%s.txt' % nm, 'HC ' + nm, 'POLY', nm, names[:128], 2 + k,
          note + ' %s is Bank Select MSB %d.' % (nm, 2 + k))
print(len(analog), 'analog,', len(fm6), 'fm6,', len(drum), 'drum,', len(OTHERS), 'other engines')
