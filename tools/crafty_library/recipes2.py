# Twisted (TG-153): the designs of library banks 11 to 23, presets 513 to 2,048. Same rules as recipes.py: every preset is INIT plus
# knobs, each archetype is one sound-design idea with its own ranges, all original. The first ten banks are not touched.
from recipes import *  # noqa: F401,F403  Builder's helpers and glide values
from recipes import chord_stab

WAVES = ['ANALOGUE', 'DIGITAL 1', 'MATH', 'POLYGON', 'CURATED 1', 'FORMANT', 'DIGITAL 2', 'CURATED 2']
RICH = ['ANALOGUE', 'CURATED 1', 'CURATED 2', 'POLYGON', 'DIGITAL 1', 'DIGITAL 2']
LOWS = ['LADDER', 'SVF', 'SEM', 'MS-20', 'STEINER', 'POLIVOKS']


def era(b, p=0.3, seq=('SP-1200', 'S950', 'MPC60', 'S1000', 'AMIGA')):
    if b.chance(p):
        b.lab('ERA', b.pick(seq))
        b.set('CRUSH', b.i(10, 60))


def drift(b, n, dest, lo, hi, hz=(0.05, 0.4)):  # slow movement that never lines up with the bar
    b.lfo(n, b.u(*hz), b.pick(['SINE', 'TRI']), 'FREE')
    b.mod('LFO %d' % n, dest, b.pick([-1, 1]) * b.i(lo, hi))


def decay_filter(b, amt, d, s=(0.0, 0.3)):
    b.set('FILT EG', 64 + b.i(*amt))
    b.env('FILT EG', 0.001, b.u(*d), b.u(*s), 0.1)


# ------------------------------------------------------------------------------------------------- 11 Reese
def r2_twin(b):  # two saws, nothing else: the tuning is the sound
    b.bass()
    b.osc('ANALOGUE', 127, 'ANALOGUE', 127, b.i(56, 68))
    b.cents('FINE OSC B', b.pick([-21, -18, -15, -6, -3, 3, 6, 15, 18, 21]))
    b.filt(b.pick(LOWS[:3]), b.u(350, 2200), b.i(0, 25))
    b.sub(b.i(30, 70))
    b.set('DISTORT', b.i(0, 25))
    b.wheel('CUTOFF', 26)
    return ['REESE', 'TWIN']


def r2_swarm(b):  # wide unison
    b.bass()
    b.osc(b.pick(['ANALOGUE', 'POLYGON']), b.i(90, 127), 'ANALOGUE', b.i(80, 127), b.i(30, 90))
    b.cents('FINE OSC B', b.pick([-9, -6, 6, 9, 12]))
    b.set('SPREAD', b.i(36, 62))
    b.filt(b.pick(LOWS), b.u(400, 1600), b.i(8, 35))
    b.sub(b.i(50, 80))
    b.set('DISTORT', b.i(5, 45))
    drift(b, 1, 'CUTOFF', 4, 12)
    b.wheel('SPREAD', 18)
    return ['SWARM', 'REESE']


def r2_phase(b):
    b.bass()
    b.osc('ANALOGUE', 127, b.pick(RICH), b.i(40, 127), b.i(45, 75))
    b.cents('FINE OSC B', b.pick([-12, -9, 9, 12]))
    b.set('PHASER', b.i(30, 80))
    b.set('PH RATE', b.i(8, 45))
    b.filt(b.pick(['LADDER', 'SVF']), b.u(500, 2500), b.i(5, 30))
    b.set('DISTORT', b.i(15, 55))
    b.sub(b.i(50, 75))
    b.wheel('PH RATE', 30)
    return ['PHASE', 'REESE']


def r2_notch(b):
    b.bass()
    b.osc('ANALOGUE', 127, 'ANALOGUE', 127, b.i(50, 64))
    b.cents('FINE OSC B', b.pick([-15, -12, 12, 15]))
    b.set('SPREAD', b.i(10, 40))
    b.filt(b.pick(['SVF', 'SEM', 'PHASER']), b.u(300, 1200), b.i(25, 60), b.i(54, 74))
    drift(b, 1, 'CUTOFF', 10, 28, (0.08, 0.7))
    b.set('DISTORT', b.i(20, 60))
    b.set('OTT', b.i(10, 45))
    b.sub(b.i(55, 80))
    b.wheel('L1 DEPTH', 30)
    return ['NOTCH', 'SWEEP']


def r2_grit(b):
    b.bass()
    b.osc('ANALOGUE', b.i(100, 127), b.pick(['DIGITAL 1', 'DIGITAL 2', 'MATH']), b.i(20, 127), b.i(25, 65))
    b.cents('FINE OSC B', b.pick([-15, -9, 9, 15]))
    b.filt(b.pick(['MS-20', 'POLIVOKS', 'STEINER', 'LADDER']), b.u(500, 1800), b.i(20, 55))
    b.set('DISTORT', b.i(60, 110))
    b.set('OTT', b.i(20, 70))
    b.set('SPREAD', b.i(0, 30))
    era(b, 0.5)
    b.sub(b.i(45, 70))
    b.wheel('DISTORT', 20)
    return ['GRIT', 'TEAR']


def r2_fold(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([0, 16, 32, 48]), 'ANALOGUE', b.pick([0, 32, 127]), b.i(20, 60))
    b.cents('FINE OSC B', b.pick([-12, -6, 6, 12]))
    b.lab('MOD MODE OSC', b.pick(['SINE FOLD', 'TRI FOLD']))
    b.set('OSC MOD', b.i(25, 80))
    drift(b, 1, 'OSC MOD', 8, 24, (0.1, 0.8))
    b.filt(b.pick(LOWS), b.u(500, 2200), b.i(5, 35))
    b.set('SPREAD', b.i(8, 35))
    b.sub(b.i(45, 70))
    b.wheel('OSC MOD', 26)
    return ['FOLD', 'REESE']


def r2_vowel(b):
    b.bass()
    b.osc('ANALOGUE', 127, 'FORMANT', b.i(0, 127), b.i(20, 60))
    b.cents('FINE OSC B', b.pick([-9, 9]))
    b.filt('FORMANT', b.u(400, 1400), b.i(20, 60), b.i(0, 127))
    drift(b, 1, 'MORPH', 10, 35, (0.1, 1.2))
    b.set('DISTORT', b.i(20, 70))
    b.set('SPREAD', b.i(10, 40))
    b.sub(b.i(55, 85))
    b.wheel('MORPH', 35)
    return ['VOWEL', 'SPEAK']


# ------------------------------------------------------------------------------------------------- 12 jungle basses
def j2_dread(b):  # long sine with a little body, for a sound system
    b.bass()
    b.osc('ANALOGUE', b.i(0, 24), 'SINE/NOISE', 0, b.i(0, 90))
    b.filt(b.pick(['SVF', 'LADDER']), b.u(250, 1400), b.i(0, 20))
    b.env('AMP EG', b.u(0.001, 0.01), b.u(0.4, 1.4), b.u(0.4, 1.0), b.u(0.08, 0.3))
    b.sub(b.i(20, 80), b.pick(['-1 OCT', '-1 OCT', '-2 OCT']), b.pick(['SINE', 'SINE', 'TRIANGLE']))
    b.set('DISTORT', b.i(0, 40))
    b.set('GLIDE', b.pick([GLIDE_OFF, GLIDE_LEG_FAST, GLIDE_LEG_MED]))
    b.wheel('DISTORT', 26)
    return ['DREAD', 'WEIGHT']


def j2_steppa(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([32, 48, 64, 80]), 'ANALOGUE', b.pick([0, 32, 64]), b.i(10, 60))
    b.filt('LADDER', b.u(140, 450), b.i(15, 50))
    decay_filter(b, (12, 40), (0.06, 0.3))
    b.env('AMP EG', 0.001, b.u(0.15, 0.6), b.u(0.3, 0.9), b.u(0.04, 0.15))
    b.sub(b.i(50, 85))
    b.wheel('CUTOFF', 24)
    return ['STEPPA', 'STEP']


def j2_sampled(b):  # a bass note off an old sampler
    b.bass()
    b.osc(b.pick(['CURATED 1', 'CURATED 2', 'ANALOGUE', 'DIGITAL 1']), b.i(0, 110), 'SINE/NOISE', b.i(0, 60), b.i(0, 35))
    b.lab('ERA', b.pick(['SP-1200', 'S950', 'MPC60', 'AMIGA', 'S1000']))
    b.set('CRUSH', b.i(20, 90))
    b.filt(b.pick(['LADDER', 'SVF', 'SEM']), b.u(300, 1600), b.i(0, 30))
    b.env('AMP EG', 0.001, b.u(0.3, 1.0), b.u(0.2, 0.9), b.u(0.05, 0.2))
    b.sub(b.i(50, 85))
    b.wheel('CRUSH', 30)
    return ['SAMPLE', '12BIT']


def j2_fm(b):
    b.bass()
    b.osc('ANALOGUE', 0, 'ANALOGUE', 0, b.i(20, 90))
    b.semis('TUNE OSC B', b.pick([0, 12, 12, 19, 24]))
    b.lab('B MODE', b.pick(['FM FROM A', 'PM FROM A']))
    b.set('B MOD', b.i(8, 45))
    b.env('MOD EG', 0.001, b.u(0.05, 0.35), b.u(0, 0.3), 0.1)
    b.mod('MOD EG', 'B MOD', b.i(8, 35))
    b.filt('LADDER', b.u(500, 3000), b.i(0, 15))
    b.env('AMP EG', 0.001, b.u(0.25, 1.0), b.u(0.3, 1.0), b.u(0.05, 0.18))
    b.sub(b.i(45, 80))
    b.wheel('B MOD', 26)
    return ['FM', 'DIGI']


def j2_warp(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([0, 32, 96]), 'ANALOGUE', b.pick([0, 127]), b.i(0, 40))
    b.lfo(1, b.u(2.5, 7.0), b.pick(['SINE', 'TRI']), 'RETRIGGER')
    b.mod('LFO 1', b.pick(['CUTOFF', 'VOLUME', 'WAVE 1']), b.i(8, 30))
    b.filt(b.pick(['LADDER', 'SEM']), b.u(180, 700), b.i(10, 45))
    b.env('MOD EG', 0.001, b.u(0.04, 0.25), 0.0, 0.05)
    b.mod('MOD EG', 'PITCH', b.pick([-1, 1]) * b.i(3, 14))
    b.sub(b.i(45, 80))
    b.set('DISTORT', b.i(0, 45))
    b.wheel('L1 RATE', 30)
    return ['WARBLE', 'RIDDIM']


def j2_hollow(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([64, 72, 80]), 'ANALOGUE', 64, b.i(10, 60))
    b.semis('TUNE OSC B', b.pick([0, 7, 12]))
    b.filt(b.pick(['SVF', 'SEM', 'LADDER']), b.u(250, 1000), b.i(15, 45))
    decay_filter(b, (4, 22), (0.1, 0.5))
    b.set('CHORUS', b.i(0, 45))
    b.reverb('ROOM', b.i(0, 18), b.i(20, 60), b.i(20, 50))
    b.sub(b.i(50, 80))
    b.wheel('RESO', 26)
    return ['HOLLOW', 'CAVE']


# ------------------------------------------------------------------------------------------------- 13 rollers, techstep, neuro
def n2_roller(b):
    b.bass()
    b.osc(b.pick(RICH), b.i(30, 127), 'ANALOGUE', b.pick([96, 127]), b.i(25, 70))
    b.cents('FINE OSC B', b.pick([-9, -6, -3, 3, 6, 9]))
    b.filt(b.pick(LOWS), b.u(250, 900), b.i(15, 50))
    decay_filter(b, (6, 26), (0.08, 0.35))
    b.set('DISTORT', b.i(20, 70))
    b.set('OTT', b.i(0, 50))
    drift(b, 1, b.pick(['WAVE 1', 'CUTOFF', 'MIX']), 5, 20)
    b.sub(b.i(55, 85))
    b.wheel('CUTOFF', 26)
    return ['ROLL', 'RUNNER']


def n2_foghorn(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([96, 112, 127]), 'ANALOGUE', 127, b.i(40, 70))
    b.cents('FINE OSC B', b.pick([-6, 6, 9]))
    b.set('SPREAD', b.i(0, 25))
    b.filt(b.pick(['LADDER', 'MS-20', 'SEM']), b.u(120, 350), b.i(20, 50))
    b.set('FILT EG', 64 + b.i(20, 45))
    b.env('FILT EG', b.u(0.05, 0.3), b.u(0.3, 0.9), b.u(0.1, 0.5), 0.15)
    b.set('DISTORT', b.i(30, 90))
    b.sub(b.i(55, 80))
    b.wheel('FEG AMT', 25)
    return ['HORN', 'FOG']


def n2_talk(b):
    b.bass()
    b.osc(b.pick(['DIGITAL 1', 'DIGITAL 2', 'FORMANT', 'MATH']), b.i(0, 127), 'ANALOGUE', 127, b.i(15, 55))
    b.filt(b.pick(['FORMANT', 'DUAL PEAK']), b.u(400, 1600), b.i(35, 75), b.i(0, 127))
    b.lfo(1, b.u(0.8, 6.0), b.pick(['SINE', 'TRI', 'SAW', 'SQUARE']), 'RETRIGGER')
    b.mod('LFO 1', b.pick(['MORPH', 'CUTOFF', 'WAVE 1']), b.i(15, 45))
    b.set('DISTORT', b.i(40, 100))
    b.set('OTT', b.i(30, 80))
    b.sub(b.i(55, 85))
    b.wheel('L1 RATE', 32)
    return ['TALK', 'YELL']


def n2_step(b):  # square and random steps
    b.bass()
    b.osc(b.pick(RICH), b.i(20, 127), 'ANALOGUE', b.pick([64, 127]), b.i(30, 70))
    b.filt(b.pick(['LADDER', 'MS-20', 'TB-303', 'SVF']), b.u(300, 900), b.i(30, 65))
    b.lfo(1, b.u(4.0, 12.0), b.pick(['SQUARE', 'S+H', 'SAW']), 'RETRIGGER')
    b.mod('LFO 1', b.pick(['CUTOFF', 'WAVE 1', 'RESO', 'DISTORT']), b.i(14, 40))
    b.set('DISTORT', b.i(30, 80))
    b.set('OTT', b.i(20, 65))
    b.sub(b.i(55, 80))
    b.wheel('L1 RATE', 35)
    return ['GEAR', 'CHOP']


def n2_ring(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([0, 64, 127]), 'ANALOGUE', b.pick([0, 32]), b.i(20, 60))
    b.semis('TUNE OSC B', b.pick([5, 7, 12, 19]))
    b.lab('B MODE', b.pick(['RING WITH A', 'WAVEFOLD', 'FM FROM A']))
    b.set('B MOD', b.i(25, 85))
    b.filt(b.pick(['MS-20', 'STEINER', 'LADDER']), b.u(400, 2000), b.i(15, 50))
    drift(b, 1, 'B MOD', 8, 24, (0.2, 2.0))
    b.set('DISTORT', b.i(35, 85))
    b.set('OTT', b.i(20, 60))
    b.sub(b.i(60, 88))
    b.wheel('B MOD', 28)
    return ['METAL', 'ALLOY']


def n2_comb(b):
    b.bass()
    b.osc('ANALOGUE', 127, b.pick(['ANALOGUE', 'POLYGON']), b.i(60, 127), b.i(30, 70))
    b.cents('FINE OSC B', b.pick([-12, 12]))
    b.filt('COMB +/-', b.u(200, 1200), b.i(25, 60), b.i(0, 127))
    drift(b, 1, 'CUTOFF', 8, 26, (0.08, 1.0))
    b.set('DISTORT', b.i(30, 75))
    b.set('OTT', b.i(15, 60))
    b.sub(b.i(60, 88))
    b.wheel('MORPH', 30)
    return ['COMB', 'TUBE']


# ------------------------------------------------------------------------------------------------- 14 speed garage
def s2_warp(b):  # the bent, resonant warp bass
    b.bass()
    b.osc('ANALOGUE', b.pick([64, 96, 112, 127]), 'ANALOGUE', b.pick([96, 127]), b.i(35, 65))
    b.cents('FINE OSC B', b.pick([-12, -9, -6, 6, 9, 12]))
    b.filt(b.pick(['LADDER', 'MS-20', 'SEM', 'SVF']), b.u(220, 700), b.i(35, 70))
    decay_filter(b, (16, 42), (0.08, 0.35), (0.0, 0.4))
    b.env('MOD EG', b.u(0.001, 0.03), b.u(0.06, 0.25), 0.0, 0.08)
    b.mod('MOD EG', 'PITCH', b.pick([-1, 1]) * b.i(3, 14))
    b.env('AMP EG', 0.001, b.u(0.2, 0.5), b.u(0.5, 1.0), b.u(0.04, 0.12))
    b.set('GLIDE', b.pick([GLIDE_OFF, GLIDE_LEG_FAST, GLIDE_LEG_MED]))
    b.set('DISTORT', b.i(15, 60))
    b.sub(b.i(45, 70))
    b.wheel('CUTOFF', 28)
    return ['WARP', 'BENDER']


def s2_reese(b):
    b.bass()
    b.osc('ANALOGUE', 127, 'ANALOGUE', b.i(100, 127), b.i(48, 68))
    b.cents('FINE OSC B', b.pick([-18, -15, -12, 12, 15, 18]))
    b.set('SPREAD', b.i(0, 34))
    b.filt(b.pick(['LADDER', 'SVF', 'SEM']), b.u(400, 1500), b.i(15, 45))
    decay_filter(b, (4, 22), (0.1, 0.4), (0.2, 0.6))
    b.env('AMP EG', 0.001, b.u(0.2, 0.5), b.u(0.7, 1.0), b.u(0.03, 0.1))
    b.set('DISTORT', b.i(15, 55))
    b.set('CHORUS', b.pick([0, 0, b.i(10, 35)]))
    b.sub(b.i(50, 75))
    b.wheel('CUTOFF', 26)
    return ['SPEED', 'REWIND']


def s2_wub(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([64, 96, 127]), 'ANALOGUE', 127, b.i(20, 64))
    b.filt(b.pick(['LADDER', 'MS-20', 'SEM']), b.u(150, 450), b.i(25, 60))
    b.lfo(1, b.u(2.0, 9.0), b.pick(['SINE', 'TRI', 'SAW']), 'RETRIGGER')
    b.mod('LFO 1', 'CUTOFF', b.i(18, 45))
    b.set('DISTORT', b.i(15, 60))
    b.sub(b.i(55, 80))
    b.wheel('L1 RATE', 35)
    return ['WUB', 'WOB']


def s2_square(b):
    b.bass()
    b.osc('ANALOGUE', b.i(60, 84), 'ANALOGUE', b.pick([0, 64]), b.i(0, 50))
    b.semis('TUNE OSC B', b.pick([0, 12, 7]))
    b.filt(b.pick(['LADDER', 'TB-303', 'SVF']), b.u(300, 1200), b.i(10, 55))
    decay_filter(b, (6, 30), (0.05, 0.25))
    b.env('AMP EG', 0.001, b.u(0.12, 0.45), b.u(0.2, 0.9), b.u(0.03, 0.1))
    b.sub(b.i(40, 70), '-1 OCT', b.pick(['SINE', 'SQUARE', 'TRIANGLE']))
    b.wheel('CUTOFF', 26)
    return ['SQUARE', 'BOX']


def s2_growl(b):
    b.bass()
    b.osc(b.pick(['DIGITAL 1', 'DIGITAL 2', 'POLYGON', 'FORMANT']), b.i(10, 120), 'ANALOGUE', 127, b.i(25, 60))
    b.lab('MOD MODE OSC', b.pick(['WINDOW SYNC', 'WINDOW AMP', 'RISE/RUN', 'SINE FOLD']))
    b.set('OSC MOD', b.i(10, 55))
    b.lfo(1, b.u(1.5, 8.0), b.pick(['SINE', 'TRI', 'SAW']), 'RETRIGGER')
    b.mod('LFO 1', b.pick(['OSC MOD', 'WAVE 1']), b.i(12, 36))
    b.filt(b.pick(['SVF', 'LADDER', 'MS-20']), b.u(500, 1800), b.i(20, 50))
    b.set('DISTORT', b.i(25, 75))
    b.set('OTT', b.i(10, 55))
    b.sub(b.i(55, 82))
    b.wheel('OSC MOD', 28)
    return ['GROWL', 'SNARL']


# ------------------------------------------------------------------------------------------------- 15 UK garage
def g2_skippy(b):  # short and round, between the kicks
    b.bass()
    b.osc('ANALOGUE', b.pick([0, 16, 32, 64]), 'ANALOGUE', b.pick([0, 64, 96]), b.i(0, 45))
    b.filt(b.pick(['LADDER', 'SVF', 'SEM']), b.u(250, 1100), b.i(5, 40))
    decay_filter(b, (6, 28), (0.04, 0.18))
    b.env('AMP EG', 0.001, b.u(0.12, 0.35), b.u(0.0, 0.5), b.u(0.04, 0.12))
    b.sub(b.i(35, 75))
    b.set('GLIDE', b.pick([GLIDE_OFF, GLIDE_LEG_FAST]))
    b.wheel('CUTOFF', 24)
    return ['SKIP', 'BUMP']


def g2_organ_bass(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([0, 0, 32]), 'ANALOGUE', 0, b.i(25, 80))
    b.semis('TUNE OSC B', b.pick([12, 19, 24, 7]))
    b.filt('SVF', b.u(800, 4000), b.i(0, 15))
    b.env('AMP EG', 0.001, b.u(0.08, 0.35), b.u(0.0, 0.5), b.u(0.04, 0.12))
    b.set('DISTORT', b.i(0, 35))
    b.sub(b.i(45, 80))
    b.wheel('MIX', 26)
    return ['ORGAN', 'B3']


def g2_fm_bass(b):
    b.bass()
    b.osc('ANALOGUE', 0, 'ANALOGUE', b.pick([0, 32]), b.i(25, 75))
    b.semis('TUNE OSC B', b.pick([0, 12, 24]))
    b.lab('B MODE', b.pick(['FM FROM A', 'PM FROM A', 'WAVEFOLD']))
    b.set('B MOD', b.i(10, 55))
    b.env('MOD EG', 0.001, b.u(0.03, 0.15), 0.0, 0.06)
    b.mod('MOD EG', 'B MOD', b.i(12, 45))
    b.filt('SVF', b.u(800, 4000), b.i(0, 20))
    b.env('AMP EG', 0.001, b.u(0.12, 0.35), b.u(0.0, 0.6), b.u(0.04, 0.1))
    b.sub(b.i(50, 80))
    b.wheel('B MOD', 28)
    return ['KNOCK', 'TWO STEP']


def g2_vocal_bass(b):
    b.bass()
    b.osc('FORMANT', b.i(0, 127), 'ANALOGUE', b.pick([64, 127]), b.i(10, 50))
    b.filt(b.pick(['FORMANT', 'SVF', 'DUAL PEAK']), b.u(400, 1500), b.i(15, 50), b.i(0, 40))
    b.env('MOD EG', b.u(0.001, 0.08), b.u(0.08, 0.3), 0.0, 0.08)
    b.mod('MOD EG', b.pick(['WAVE 1', 'CUTOFF', 'MORPH']), b.i(14, 40))
    b.env('AMP EG', 0.001, b.u(0.15, 0.45), b.u(0.2, 0.9), b.u(0.04, 0.12))
    b.set('DISTORT', b.i(10, 45))
    b.sub(b.i(55, 82))
    b.wheel('WAVE 1', 30)
    return ['CHAT', 'WAH']


def g2_wide(b):
    b.bass()
    b.osc(b.pick(RICH), b.i(20, 127), b.pick(RICH), b.i(20, 127), b.i(30, 90))
    b.cents('FINE OSC B', b.pick([-6, -3, 3, 6]))
    b.set('SPREAD', b.i(12, 48))
    b.filt(b.pick(['SVF', 'LADDER', 'SEM']), b.u(400, 1600), b.i(5, 35))
    b.env('AMP EG', 0.001, b.u(0.2, 0.5), b.u(0.3, 1.0), b.u(0.05, 0.14))
    b.set('CHORUS', b.i(0, 40))
    b.sub(b.i(55, 82))
    b.wheel('CUTOFF', 24)
    return ['CRUISE', 'GLOSS']


# ------------------------------------------------------------------------------------------------- 16 house basses
def h2_deep(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([0, 32, 64, 96]), 'ANALOGUE', b.pick([0, 32, 64]), b.i(10, 70))
    b.filt(b.pick(['LADDER', 'SEM', 'SVF']), b.u(180, 700), b.i(5, 35))
    decay_filter(b, (6, 26), (0.08, 0.3))
    b.env('AMP EG', 0.001, b.u(0.2, 0.6), b.u(0.2, 0.8), b.u(0.05, 0.16))
    b.sub(b.i(35, 75))
    b.wheel('CUTOFF', 24)
    return ['DEEP', 'LOUNGE']


def h2_acid(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([64, 96, 127]), 'ANALOGUE', 127, b.pick([0, 0, b.i(5, 40)]))
    b.filt(b.pick(['TB-303', 'TB-303', 'MS-20', 'LADDER']), b.u(200, 800), b.i(50, 88))
    decay_filter(b, (18, 45), (0.08, 0.4), (0.0, 0.1))
    b.env('AMP EG', 0.001, b.u(0.2, 0.5), b.u(0.4, 0.9), 0.05)
    b.set('GLIDE', b.pick([GLIDE_LEG_FAST, GLIDE_LEG_MED]))
    b.set('DISTORT', b.i(0, 70))
    b.sub(b.i(20, 60))
    b.wheel('CUTOFF', 32)
    return ['ACID', '303']


def h2_rubber(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([64, 96]), 'ANALOGUE', b.pick([96, 127]), b.i(10, 50))
    b.filt(b.pick(['SEM', 'SVF', 'STEINER']), b.u(250, 900), b.i(30, 65))
    decay_filter(b, (10, 34), (0.05, 0.18))
    b.env('AMP EG', 0.001, b.u(0.12, 0.35), b.u(0.0, 0.6), b.u(0.04, 0.1))
    b.sub(b.i(40, 70))
    b.wheel('RESO', 26)
    return ['RUBBER', 'ELASTIC']


def h2_pick(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([32, 96, 112]), 'SINE/NOISE', b.i(0, 70), b.i(0, 25))
    b.lab('MOD MODE OSC', b.pick(['WINDOW AMP', 'RISE/RUN', 'TRI FOLD']))
    b.set('OSC MOD', b.i(0, 45))
    b.env('MOD EG', 0.001, b.u(0.02, 0.08), 0.0, 0.05)
    b.mod('MOD EG', b.pick(['OSC MOD', 'CUTOFF']), b.i(12, 40))
    b.filt('LADDER', b.u(300, 1500), b.i(5, 25))
    b.env('AMP EG', 0.001, b.u(0.3, 0.9), b.u(0.1, 0.6), b.u(0.05, 0.15))
    b.sub(b.i(40, 72))
    b.wheel('OSC MOD', 26)
    return ['FUNK', 'DISCO']


def h2_tech(b):
    b.bass()
    b.osc(b.pick(RICH), b.i(0, 127), 'SINE/NOISE', b.i(0, 90), b.i(5, 30))
    b.filt(b.pick(LOWS), b.u(200, 900), b.i(20, 60))
    decay_filter(b, (8, 32), (0.04, 0.2))
    b.env('AMP EG', 0.001, b.u(0.1, 0.35), b.u(0.0, 0.7), b.u(0.03, 0.1))
    b.set('DISTORT', b.i(10, 60))
    era(b, 0.25)
    b.sub(b.i(50, 80))
    b.wheel('CUTOFF', 28)
    return ['TECH', 'PUMP']


# ------------------------------------------------------------------------------------------------- 17 house keys, organs, stabs
def k2_organ(b):
    b.osc('ANALOGUE', b.pick([0, 0, 32, 64]), 'ANALOGUE', b.pick([0, 0, 32]), b.i(25, 90))
    b.semis('TUNE OSC B', b.pick([7, 12, 19, 24, 28]))
    b.filt(b.pick(['SVF', 'LADDER']), b.u(1200, 6000), b.i(0, 20))
    b.env('AMP EG', 0.001, b.u(0.15, 0.8), b.u(0.0, 0.9), b.u(0.06, 0.25))
    b.set('SPREAD', b.pick([0, 0, b.i(8, 30), b.i(72, 79), b.i(64, 71)]))
    b.set('DISTORT', b.i(0, 30))
    b.set('CHORUS', b.i(0, 45))
    b.reverb('ROOM', b.i(4, 22), b.i(30, 60), b.i(25, 55))
    b.wheel('CUTOFF', 22)
    return ['ORGAN', 'DRAWBAR']


def k2_epiano(b):
    b.osc('ANALOGUE', 0, 'ANALOGUE', 0, b.i(35, 80))
    b.semis('TUNE OSC B', b.pick([0, 12, 24, 31, 36]))
    b.lab('B MODE', b.pick(['FM FROM A', 'PM FROM A']))
    b.set('B MOD', b.i(6, 32))
    b.env('MOD EG', 0.001, b.u(0.08, 0.5), b.u(0, 0.2), 0.15)
    b.mod('MOD EG', 'B MOD', b.i(8, 30))
    b.mod('VELO', 'B MOD', b.i(5, 20))
    b.filt('SVF', b.u(2000, 7000), 0)
    b.env('AMP EG', 0.001, b.u(0.6, 1.8), b.u(0.0, 0.4), b.u(0.12, 0.4))
    b.set('CHORUS', b.i(10, 55))
    b.lfo(2, b.u(3.5, 6.5), 'SINE', 'FREE')
    b.mod('LFO 2', 'VOLUME', b.pick([0, 4, 7, 10]))
    b.reverb(b.pick(['ROOM', 'HALL']), b.i(6, 24), b.i(40, 75), b.i(30, 60))
    b.wheel('L2 DEPTH', 22)
    return ['KEYS', 'TINE', 'RHODE']


def k2_m1ish(b):  # a bright digital piano-like stab, its own recipe
    b.osc(b.pick(['CURATED 1', 'CURATED 2', 'DIGITAL 1']), b.i(0, 120), 'ANALOGUE', b.pick([0, 96, 127]), b.i(20, 70))
    b.semis('TUNE OSC B', b.pick([0, 12]))
    b.set('SPREAD', b.pick([b.i(0, 24), b.i(64, 71), b.i(72, 79), b.i(80, 95)]))
    b.filt('SVF', b.u(2200, 7500), b.i(0, 18))
    decay_filter(b, (4, 20), (0.15, 0.6), (0.1, 0.5))
    b.env('AMP EG', 0.001, b.u(0.3, 1.1), b.u(0.0, 0.35), b.u(0.1, 0.35))
    era(b, 0.35)
    b.reverb(b.pick(['ROOM', 'HALL']), b.i(8, 26), b.i(40, 75), b.i(35, 65))
    b.wheel('CUTOFF', 22)
    return ['PIANO', 'IVORY']


def k2_stab(b):
    chord_stab(b, b.pick([b.i(64, 71), b.i(72, 79), b.i(80, 87), b.i(88, 95)]))
    b.osc(b.pick(RICH), b.i(20, 127), 'ANALOGUE', b.pick([64, 96, 127]), b.i(30, 90))
    b.filt(b.pick(['LADDER', 'SVF', 'SEM', 'MS-20']), b.u(500, 2800), b.i(5, 45))
    b.delay(b.pick([0, b.i(8, 26)]), b.u(0.18, 0.42), b.i(20, 55))
    era(b, 0.25)
    return ['STAB', 'CHORD']


def k2_garage_chord(b):
    chord_stab(b, b.pick([b.i(72, 79), b.i(80, 95), b.i(96, 103)]))
    b.osc('ANALOGUE', b.pick([0, 32]), 'ANALOGUE', b.pick([0, 32, 64]), b.i(35, 90))
    b.semis('TUNE OSC B', b.pick([0, 12, 19]))
    b.filt('SVF', b.u(1200, 5000), b.i(0, 20))
    b.env('AMP EG', 0.001, b.u(0.1, 0.35), b.u(0.0, 0.2), b.u(0.08, 0.25))
    return ['CHOP', 'SWING']


# ------------------------------------------------------------------------------------------------- 18 rave and hardcore
def v2_hoover(b):
    b.osc('ANALOGUE', b.i(60, 90), 'ANALOGUE', b.pick([64, 96, 127]), b.i(25, 75))
    b.semis('TUNE OSC B', b.pick([0, 12, -12]))
    b.set('SPREAD', b.i(38, 63))
    b.lfo(1, b.u(0.3, 3.5), b.pick(['TRI', 'SINE']), 'FREE')
    b.mod('LFO 1', 'WAVE 1', b.i(8, 24))
    b.filt(b.pick(['SVF', 'LADDER', 'SEM']), b.u(1500, 6000), b.i(0, 25))
    b.env('MOD EG', b.u(0.001, 0.05), b.u(0.1, 0.6), 0.0, 0.2)
    b.mod('MOD EG', 'PITCH', b.pick([-1, -1, 1]) * b.i(3, 16))
    b.set('GLIDE', b.pick([GLIDE_ALWAYS_FAST, GLIDE_LEG_MED, GLIDE_OFF]))
    b.set('CHORUS', b.i(20, 75))
    b.set('DISTORT', b.i(0, 45))
    b.wheel('SPREAD', 18)
    return ['HOOVER', 'DOMINATE']


def v2_stab(b):
    chord_stab(b, b.pick([b.i(64, 71), b.i(72, 79), b.i(96, 103), b.i(104, 111), b.i(80, 87)]))
    b.osc(b.pick(['ANALOGUE', 'DIGITAL 1', 'POLYGON']), b.i(60, 127), 'ANALOGUE', 127, b.i(35, 80))
    b.filt(b.pick(['LADDER', 'MS-20', 'SVF']), b.u(1000, 4500), b.i(10, 45))
    b.set('DISTORT', b.i(10, 70))
    b.set('CHORUS', 0)
    b.lab('ERA', b.pick(['OFF', 'SP-1200', 'S950', 'AMIGA', 'S1000']))
    b.set('CRUSH', b.i(10, 70))
    return ['STAB', 'RAVE', 'HIT']


def v2_mentasm(b):
    b.osc('ANALOGUE', b.i(56, 88), 'ANALOGUE', b.i(56, 88), b.i(40, 90))
    b.cents('FINE OSC B', b.pick([-18, -12, 12, 18]))
    b.set('SPREAD', b.i(20, 55))
    b.filt(b.pick(['COMB +/-', 'PHASER', 'SVF']), b.u(600, 3000), b.i(20, 55), b.i(0, 127))
    drift(b, 1, 'CUTOFF', 8, 30, (0.1, 1.5))
    b.env('AMP EG', 0.002, 0.4, b.u(0.7, 1.0), b.u(0.1, 0.4))
    b.set('PHASER', b.i(0, 60))
    b.set('DISTORT', b.i(10, 60))
    b.set('OTT', b.i(0, 45))
    b.wheel('CUTOFF', 30)
    return ['SWIRL', 'BELGIAN']


def v2_acid_lead(b):
    b.osc('ANALOGUE', b.pick([64, 127]), 'ANALOGUE', 127, b.i(0, 30))
    b.filt('TB-303', b.u(400, 1800), b.i(55, 90))
    decay_filter(b, (14, 40), (0.1, 0.5), (0.0, 0.3))
    b.env('AMP EG', 0.001, 0.4, b.u(0.6, 1.0), b.u(0.05, 0.15))
    b.set('GLIDE', b.pick([GLIDE_LEG_FAST, GLIDE_LEG_MED]))
    b.set('DISTORT', b.i(25, 95))
    b.delay(b.i(0, 25), b.u(0.15, 0.35), b.i(20, 45))
    b.wheel('CUTOFF', 34)
    return ['SQUELCH', 'ACID']


def v2_bleep(b):
    b.osc('ANALOGUE', b.pick([0, 32, 64]), 'ANALOGUE', b.pick([0, 64]), b.i(0, 60))
    b.semis('TUNE OSC B', b.pick([0, 7, 12, 19, 24]))
    b.filt('SVF', b.u(2000, 7000), b.i(0, 25))
    b.env('AMP EG', 0.001, b.u(0.06, 0.35), b.u(0.0, 0.3), b.u(0.05, 0.25))
    b.delay(b.i(0, 40), b.u(0.12, 0.4), b.i(20, 60))
    b.reverb(b.pick(['ROOM', 'HALL', 'DUB']), b.i(0, 25), b.i(40, 80), b.i(30, 65))
    era(b, 0.4)
    b.wheel('DELAY', 28)
    return ['BLEEP', 'PIP']


# ------------------------------------------------------------------------------------------------- 19 jungle pads, strings; 20 atmospheres
def p2_strings(b):
    b.osc('ANALOGUE', b.i(96, 127), 'ANALOGUE', b.i(90, 127), b.i(40, 80))
    b.semis('TUNE OSC B', b.pick([0, 0, 12, 7]))
    b.cents('FINE OSC B', b.pick([-9, -6, 6, 9]))
    b.set('SPREAD', b.i(20, 62))
    b.filt(b.pick(['SEM', 'SVF', 'LADDER']), b.u(900, 5000), b.i(0, 20))
    b.env('AMP EG', b.u(0.08, 0.9), 1.0, b.u(0.8, 1.0), b.u(0.5, 1.8))
    b.set('CHORUS', b.i(20, 80))
    era(b, 0.4, ('S950', 'S1000', 'MPC60', 'SP-1200'))
    b.reverb('HALL', b.i(15, 45), b.i(60, 105), b.i(50, 85))
    b.wheel('CUTOFF', 26)
    return ['STRINGS', 'BOWED', 'ENSEMBL']


def p2_chordpad(b):  # one finger, a whole chord, as sampled pads were
    b.osc(b.pick(RICH), b.i(20, 127), 'ANALOGUE', b.pick([0, 96, 127]), b.i(25, 85))
    b.set('SPREAD', b.pick([b.i(64, 71), b.i(72, 79), b.i(80, 87), b.i(88, 95), b.i(96, 103)]))
    b.filt(b.pick(['SVF', 'SEM', 'LADDER']), b.u(700, 3500), b.i(0, 30))
    b.env('AMP EG', b.u(0.05, 0.9), 1.2, b.u(0.6, 1.0), b.u(0.6, 1.8))
    drift(b, 1, 'CUTOFF', 4, 14)
    b.set('CHORUS', b.i(0, 50))
    era(b, 0.35)
    b.reverb(b.pick(['HALL', 'HALO', 'ROOM']), b.i(15, 45), b.i(60, 105), b.i(50, 85))
    b.wheel('CUTOFF', 28)
    return ['CHORD', 'SAMPLED']


def p2_choir(b):
    b.osc('FORMANT', b.i(0, 127), b.pick(['FORMANT', 'ANALOGUE']), b.i(0, 127), b.i(25, 80))
    b.cents('FINE OSC B', b.pick([-6, 6, 9]))
    b.set('SPREAD', b.i(18, 55))
    b.filt(b.pick(['FORMANT', 'SVF']), b.u(900, 3500), b.i(5, 40), b.i(0, 40))
    drift(b, 1, 'WAVE 1', 6, 26, (0.06, 0.5))
    b.lfo(2, b.u(4.0, 6.0), 'SINE', 'FREE')
    b.mod('LFO 2', 'PITCH', b.pick([0, 1, 2]))
    b.env('AMP EG', b.u(0.15, 1.0), 1.0, 0.95, b.u(0.6, 1.8))
    b.set('CHORUS', b.i(15, 60))
    b.reverb(b.pick(['HALL', 'HALO', 'SWELL']), b.i(20, 48), b.i(70, 110), b.i(60, 88))
    b.wheel('WAVE 1', 30)
    return ['CHOIR', 'VOICES']


def p2_sweep(b):
    b.osc(b.pick(RICH), b.i(20, 127), 'ANALOGUE', 127, b.i(30, 80))
    b.cents('FINE OSC B', b.pick([-9, 9, 12]))
    b.set('SPREAD', b.i(20, 55))
    b.filt(b.pick(['SVF', 'SEM', 'LADDER', 'PHASER']), b.u(350, 1200), b.i(20, 55))
    b.set('FILT EG', 64 + b.i(12, 36))
    b.env('FILT EG', b.u(0.6, 2.0), b.u(0.8, 2.0), b.u(0.2, 0.7), 1.0)
    b.env('AMP EG', b.u(0.15, 0.8), 1.0, 0.95, b.u(0.7, 1.8))
    b.set('PHASER', b.i(0, 60))
    b.reverb(b.pick(['HALL', 'HALO']), b.i(15, 42), b.i(70, 105), b.i(55, 85))
    b.wheel('RESO', 26)
    return ['SWEEP', 'RISE']


def a2_glass(b):
    b.osc('ANALOGUE', 0, 'ANALOGUE', b.pick([0, 16]), b.i(35, 90))
    b.semis('TUNE OSC B', b.pick([7, 12, 19, 24, 31]))
    b.lab('B MODE', b.pick(['FM FROM A', 'PM FROM A', 'RING WITH A']))
    b.set('B MOD', b.i(8, 45))
    drift(b, 1, 'B MOD', 5, 20, (0.05, 0.5))
    b.filt('SVF', b.u(1800, 7000), b.i(0, 15))
    b.env('AMP EG', b.u(0.1, 1.0), 1.0, b.u(0.6, 1.0), b.u(0.8, 2.0))
    b.set('SPREAD', b.i(0, 45))
    b.reverb(b.pick(['HALO', 'HALL', 'SWELL']), b.i(25, 55), b.i(80, 115), b.i(65, 90))
    b.wheel('B MOD', 26)
    return ['GLASS', 'CRYSTAL']


def a2_mist(b):  # noise and air around a soft tone
    b.osc(b.pick(['ANALOGUE', 'CURATED 1', 'CURATED 2']), b.i(0, 90), 'SINE/NOISE', b.i(70, 127), b.i(8, 45))
    b.filt(b.pick(['SVF', 'SEM', 'COMB +/-']), b.u(500, 2500), b.i(10, 50))
    drift(b, 1, 'CUTOFF', 6, 24, (0.04, 0.3))
    b.env('AMP EG', b.u(0.4, 1.5), 1.0, 0.9, b.u(0.9, 2.2))
    b.set('SPREAD', b.i(0, 45))
    b.set('CHORUS', b.i(0, 50))
    b.reverb(b.pick(['HALO', 'ABYSS', 'SWELL', 'HALL']), b.i(30, 58), b.i(85, 120), b.i(65, 92))
    b.wheel('MIX', 28)
    return ['MIST', 'AIR', 'FOG']


def a2_wavescan(b):
    b.osc(b.pick(WAVES), b.i(0, 127), b.pick(WAVES), b.i(0, 127), b.i(25, 100))
    b.semis('TUNE OSC B', b.pick([0, 0, 7, 12]))
    b.set('SPREAD', b.i(8, 50))
    b.filt(b.pick(['SVF', 'SEM', 'LADDER']), b.u(800, 4000), b.i(0, 30))
    drift(b, 1, 'WAVE 1', 14, 50, (0.03, 0.25))
    drift(b, 2, 'WAVE 2', 14, 50, (0.03, 0.25))
    b.env('AMP EG', b.u(0.3, 1.4), 1.0, 0.92, b.u(0.8, 2.0))
    b.set('CHORUS', b.i(0, 45))
    b.reverb(b.pick(['HALL', 'HALO', 'SWELL']), b.i(18, 48), b.i(70, 115), b.i(55, 88))
    b.wheel('L1 DEPTH', 30)
    return ['DRIFT', 'NEBULA']


def a2_lofi(b):
    b.osc(b.pick(['CURATED 1', 'CURATED 2', 'ANALOGUE']), b.i(0, 120), 'SINE/NOISE', b.i(80, 127), b.i(3, 22))
    b.lab('ERA', b.pick(['SP-1200', 'S950', 'AMIGA', 'MPC60']))
    b.set('CRUSH', b.i(40, 110))
    b.set('SPREAD', b.pick([b.i(0, 40), b.i(72, 95)]))
    b.filt('SVF', b.u(900, 3500), b.i(0, 25))
    b.lfo(2, b.u(0.3, 1.2), 'TRI', 'FREE')
    b.mod('LFO 2', 'PITCH', b.pick([1, 2, 3]))
    b.env('AMP EG', b.u(0.02, 0.7), 1.0, 0.9, b.u(0.4, 1.6))
    b.reverb(b.pick(['HALL', 'ROOM', 'DUB']), b.i(12, 40), b.i(50, 95), b.i(45, 80))
    b.wheel('CRUSH', 30)
    return ['VHS', 'CASSETTE', 'DUSTY']


def a2_dark(b):
    b.lab('OCTAVE', '-1')
    b.osc(b.pick(WAVES), b.i(0, 127), b.pick(['ANALOGUE', 'SINE/NOISE']), b.i(0, 127), b.i(10, 60))
    b.cents('FINE OSC B', b.pick([-12, 12, 18]))
    b.filt(b.pick(['SVF', 'LADDER', 'COMB +/-', 'PHASER']), b.u(300, 1300), b.i(10, 50))
    drift(b, 1, 'CUTOFF', 8, 24, (0.03, 0.2))
    b.env('AMP EG', b.u(0.5, 1.8), 1.0, 0.92, b.u(1.0, 2.4))
    b.set('SPREAD', b.i(10, 55))
    b.reverb(b.pick(['ABYSS', 'SWELL', 'HALL']), b.i(25, 55), b.i(90, 122), b.i(70, 94))
    b.wheel('MORPH', 30)
    return ['DARK', 'OMEN', 'CAVERN']


# ------------------------------------------------------------------------------------------------- 21 leads
def l2_mono(b):
    b.osc('ANALOGUE', b.i(56, 127), 'ANALOGUE', b.i(56, 127), b.i(20, 80))
    b.semis('TUNE OSC B', b.pick([0, 0, 7, 12, -12]))
    b.cents('FINE OSC B', b.pick([-9, -6, -3, 3, 6, 9]))
    b.filt(b.pick(LOWS), b.u(1200, 6000), b.i(5, 45))
    b.env('AMP EG', 0.002, 0.4, b.u(0.6, 1.0), b.u(0.08, 0.3))
    b.set('GLIDE', b.pick([GLIDE_LEG_FAST, GLIDE_LEG_MED, GLIDE_ALWAYS_FAST]))
    b.lfo(2, b.u(4.2, 6.5), 'SINE', 'RETRIGGER')
    b.mod('LFO 2', 'PITCH', b.i(1, 4))
    b.mod('MOD WHL', 'L2 DEPTH', 30)
    b.delay(b.i(0, 30), b.u(0.18, 0.42), b.i(15, 50))
    b.reverb('HALL', b.i(0, 25), b.i(50, 85), b.i(40, 70))
    return ['SOLO', 'LINE']


def l2_flute(b):
    b.osc('ANALOGUE', b.i(0, 40), 'SINE/NOISE', b.i(80, 127), b.i(2, 16))
    b.filt('SVF', b.u(1800, 6000), b.i(0, 20))
    b.env('AMP EG', b.u(0.005, 0.018), 0.4, b.u(0.7, 1.0), b.u(0.1, 0.35))
    b.lfo(2, b.u(4.0, 6.0), 'SINE', 'RETRIGGER')
    b.mod('LFO 2', 'PITCH', b.i(1, 4))
    b.mod('MOD WHL', 'L2 DEPTH', 28)
    b.set('GLIDE', b.pick([GLIDE_OFF, GLIDE_LEG_FAST]))
    b.reverb(b.pick(['HALL', 'HALO']), b.i(10, 35), b.i(60, 100), b.i(50, 80))
    b.delay(b.i(0, 28), b.u(0.25, 0.45), b.i(20, 50))
    era(b, 0.35)
    return ['FLUTE', 'REED', 'PIPE']


def l2_digital(b):
    b.osc(b.pick(['DIGITAL 1', 'DIGITAL 2', 'POLYGON', 'MATH', 'CURATED 2']), b.i(0, 127), 'ANALOGUE', 127, b.i(5, 50))
    b.filt(b.pick(['SVF', 'LADDER']), b.u(1800, 7000), b.i(0, 30))
    b.env('MOD EG', 0.001, b.u(0.1, 0.6), b.u(0, 0.4), 0.2)
    b.mod('MOD EG', 'WAVE 1', b.pick([-1, 1]) * b.i(10, 40))
    b.env('AMP EG', 0.002, 0.4, b.u(0.5, 1.0), b.u(0.1, 0.3))
    b.set('SPREAD', b.i(0, 35))
    b.delay(b.i(0, 30), b.u(0.18, 0.4), b.i(15, 50))
    b.set('OTT', b.i(0, 40))
    b.wheel('WAVE 1', 30)
    return ['PIXEL', 'CIRCUIT']


# ------------------------------------------------------------------------------------------------- 22 plucks, bells, arps
def q2_bell(b):
    b.osc('ANALOGUE', 0, 'ANALOGUE', 0, b.i(40, 90))
    b.semis('TUNE OSC B', b.pick([12, 19, 24, 28, 31, 36]))
    b.lab('B MODE', b.pick(['FM FROM A', 'PM FROM A']))
    b.set('B MOD', b.i(10, 60))
    b.env('MOD EG', 0.001, b.u(0.05, 0.7), b.u(0, 0.2), 0.2)
    b.mod('MOD EG', 'B MOD', b.i(8, 40))
    b.filt('SVF', b.u(3000, 9000), 0)
    b.env('AMP EG', 0.001, b.u(0.3, 1.8), 0.0, b.u(0.2, 0.9))
    b.reverb(b.pick(['ROOM', 'HALL', 'HALO']), b.i(8, 40), b.i(50, 100), b.i(45, 80))
    b.delay(b.pick([0, b.i(10, 30)]), b.u(0.2, 0.45), b.i(20, 50))
    b.wheel('B MOD', 25)
    return ['BELL', 'CHIME', 'KALIMBA']


def q2_pluck(b):
    b.osc(b.pick(WAVES), b.i(0, 127), 'ANALOGUE', b.pick([0, 64, 127]), b.i(10, 80))
    b.semis('TUNE OSC B', b.pick([0, 7, 12]))
    b.filt(b.pick(LOWS), b.u(300, 2000), b.i(10, 55))
    decay_filter(b, (14, 45), (0.04, 0.3), (0, 0.1))
    b.env('AMP EG', 0.001, b.u(0.15, 0.8), 0.0, b.u(0.08, 0.45))
    b.set('SPREAD', b.pick([0, b.i(5, 40), b.i(72, 79)]))
    b.reverb(b.pick(['ROOM', 'HALL']), b.i(5, 32), b.i(40, 90), b.i(35, 75))
    b.delay(b.pick([0, b.i(10, 32)]), b.u(0.15, 0.42), b.i(20, 55))
    b.wheel('FEG AMT', 25)
    return ['PLUCK', 'HARP', 'PIZZ']


def q2_arp(b):
    q2_pluck(b)
    b.lab('ARP', 'ON')
    b.set('TEMPO', b.pick([b.i(44, 52), b.i(30, 42), b.i(60, 72)]))
    b.lab('RATE ARP', b.pick(['1/8', '1/16', '1/16T', '1/8T']))
    return ['ARP', 'RUN']


# ------------------------------------------------------------------------------------------------- 23 dub, sirens, FX
def x2_siren(b):
    b.osc('ANALOGUE', b.pick([0, 32, 64, 96]), 'ANALOGUE', b.pick([0, 64]), b.i(0, 50))
    b.lfo(1, b.u(0.3, 9.0), b.pick(['TRI', 'SAW', 'SQUARE', 'SINE']), b.pick(['RETRIGGER', 'FREE']))
    b.mod('LFO 1', 'PITCH', b.pick([-1, 1]) * b.i(6, 30))
    b.filt('SVF', b.u(1500, 6000), b.i(0, 30))
    b.delay(b.i(15, 50), b.u(0.18, 0.45), b.i(35, 68))
    b.reverb(b.pick(['DUB', 'HALL']), b.i(8, 35), b.i(60, 95), b.i(50, 78))
    b.env('AMP EG', 0.004, 0.5, 1.0, b.u(0.2, 0.9))
    b.wheel('L1 RATE', 35)
    return ['SIREN', 'ALARM']


def x2_space(b):
    b.osc(b.pick(WAVES), b.i(0, 127), 'SINE/NOISE', b.i(30, 127), b.i(10, 80))
    b.lfo(1, b.u(0.2, 14.0), b.pick(['S+H', 'SAW', 'TRI', 'SQUARE']), 'FREE')
    b.mod('LFO 1', b.pick(['WAVE 1', 'CUTOFF', 'PITCH', 'MIX']), b.pick([-1, 1]) * b.i(10, 45))
    b.filt(b.pick(['SVF', 'COMB +/-', 'PHASER', 'DUAL PEAK', 'LADDER']), b.u(400, 4000), b.i(15, 60), b.i(0, 127))
    b.env('AMP EG', b.u(0.001, 1.0), 1.0, b.u(0.3, 1.0), b.u(0.3, 1.8))
    b.delay(b.i(0, 45), b.u(0.12, 0.45), b.i(20, 62))
    b.reverb(b.pick(['HALO', 'SWELL', 'ABYSS', 'DUB']), b.i(15, 50), b.i(70, 120), b.i(55, 90))
    b.wheel('L1 RATE', 34)
    return ['SPACE', 'SIGNAL', 'ORBIT']


def x2_drop(b):
    b.osc('ANALOGUE', b.pick([0, 32, 96, 127]), 'SINE/NOISE', b.i(0, 127), b.i(0, 50))
    b.env('MOD EG', 0.001, b.u(0.3, 2.0), 0.0, 0.5)
    b.mod('MOD EG', 'PITCH', b.pick([-1, 1]) * b.i(20, 60))
    b.filt('LADDER', b.u(800, 6000), b.i(5, 40))
    b.env('AMP EG', 0.002, b.u(0.6, 2.0), b.u(0.0, 0.5), b.u(0.3, 1.2))
    b.set('DISTORT', b.i(0, 60))
    b.reverb(b.pick(['HALL', 'ABYSS', 'DUB']), b.i(10, 42), b.i(60, 115), b.i(50, 88))
    b.wheel('REVERB', 30)
    return ['DIVE', 'DROP', 'FALL']


# category, name words, quantity, [(archetype, weight)], test note, profile
CATEGORIES2 = [
    ('Reese Vol 2', 'REESE', 208, [(r2_twin, 2), (r2_swarm, 2), (r2_phase, 2), (r2_notch, 2), (r2_grit, 2), (r2_fold, 1), (r2_vowel, 1)], 36, 'bass'),
    ('Jungle Basses Vol 2', 'JUNGLE', 144, [(j2_dread, 2), (j2_steppa, 2), (j2_sampled, 2), (j2_fm, 2), (j2_warp, 1), (j2_hollow, 1)], 36, 'bass'),
    ('Rollers and Techstep', 'NEURO', 160, [(n2_roller, 3), (n2_foghorn, 1), (n2_talk, 2), (n2_step, 2), (n2_ring, 1), (n2_comb, 1)], 36, 'bass'),
    ('Speed Garage Vol 2', 'SPEED', 128, [(s2_warp, 3), (s2_reese, 2), (s2_wub, 2), (s2_square, 2), (s2_growl, 2)], 36, 'bass'),
    ('UK Garage Basses', 'GARAGE', 128, [(g2_skippy, 2), (g2_organ_bass, 2), (g2_fm_bass, 2), (g2_vocal_bass, 1), (g2_wide, 1)], 36, 'bass'),
    ('House Basses', 'HOUSE', 112, [(h2_deep, 2), (h2_acid, 2), (h2_rubber, 1), (h2_pick, 1), (h2_tech, 2)], 36, 'bass'),
    ('House Keys and Stabs', 'KEYS', 112, [(k2_organ, 2), (k2_epiano, 2), (k2_m1ish, 2), (k2_stab, 2), (k2_garage_chord, 1)], 60, 'stab'),
    ('Rave and Hardcore', 'RAVE', 96, [(v2_hoover, 2), (v2_stab, 3), (v2_mentasm, 1), (v2_acid_lead, 1), (v2_bleep, 2)], 60, 'stab'),
    ('Jungle Pads and Strings', 'PADS', 128, [(p2_strings, 2), (p2_chordpad, 3), (p2_choir, 1), (p2_sweep, 2)], 60, 'pad'),
    ('Atmospheres Vol 2', 'ATMOS', 128, [(a2_glass, 1), (a2_mist, 1), (a2_wavescan, 2), (a2_lofi, 1), (a2_dark, 2)], 60, 'pad'),
    ('Leads Vol 2', 'LEADS', 64, [(l2_mono, 2), (l2_flute, 1), (l2_digital, 2)], 72, 'lead'),
    ('Plucks and Bells Vol 2', 'PLUCKS', 80, [(q2_bell, 2), (q2_pluck, 3), (q2_arp, 1)], 60, 'pluck'),
    ('Dub Sirens and Space', 'SPACE', 48, [(x2_siren, 2), (x2_space, 2), (x2_drop, 1)], 60, 'fx'),
]
assert sum(c[2] for c in CATEGORIES2) == 1536

UNPITCHED2 = {'n2_talk', 'n2_ring', 'n2_comb', 'n2_step', 'x2_siren', 'x2_space', 'x2_drop', 'a2_mist', 'a2_dark', 'v2_mentasm', 'v2_hoover',
              'r2_vowel', 's2_growl', 'a2_glass', 'q2_bell', 'g2_vocal_bass'}
PROFILE2 = {'g2_skippy': 'shortbass', 'g2_organ_bass': 'shortbass', 'g2_fm_bass': 'shortbass', 'h2_rubber': 'shortbass', 'h2_tech': 'shortbass',
            's2_square': 'shortbass', 'v2_hoover': 'lead', 'v2_mentasm': 'lead', 'v2_acid_lead': 'lead', 'v2_bleep': 'pluck'}

WORDS = {
    'REESE': 'ASH BLACK COLD IRON RUST TAR VOID SOOT GRAVE EMBER ONYX SLATE OBSID MERCURY STEEL DUSK RAVEN WOLF VIPER COBRA HYDRA TITAN CRYPT TOMB SMOG OIL PETROL DIESEL TURBO SHADOW GHOST NOIR INK COAL FLINT GRANITE LEAD ZINC CHROME NICKEL',
    'JUNGLE': 'LION ZION ROOTS YARD KING QUEEN RUFF TUFF IRIE CONGO SELECTA MASSIVE JAH NYAH BUSH VINE FERN MANGO PALM RIVER DELTA SWAMP TIGER PANTHER GORILLA PARROT MONSOON RAIN HUMID CANOPY DUB ECHO WAREHSE RINSE AMEN THINK APACHE',
    'NEURO': 'HEX TOXIC RAZOR MECH CYBER NANO FERAL RABID VENOM SCRAP BOLT CRANK DRILL SHRED RIOT PISTON TORQUE CLUTCH AXLE ROTOR LASER PLASMA FUSION REACTOR CORTEX SYNAPSE NEURON VIRUS TENSOR VECTOR SERVO DROID CYBORG KRAKEN MANTIS HORNET WASP',
    'SPEED': 'BASSBIN RELOAD PIRATE SUNDAY VAUXHALL CASTLE COVENT BRISTOL LEEDS NORTH SOUTH EAST WEST CLUB VIP CHAMP TURBO GTI ALLOY LIMO TAXI NIGHTBUS CAMDEN HACKNEY BRIXTON DALSTON PECKHAM CROYDON LUTON ESSEX KENT SURREY THAMES',
    'GARAGE': '2STEP SKIP SHUFFLE FRIDAY SOHO BOUNCE SWING BOOGIE DUBPLATE LATE BREEZE MOOD GLOW NEON CHAMPERS GOLD SILK VELVET CASHMERE LOAFER SATIN PEARL RUBY AMBER JADE OPAL HONEY SUGAR CARAMEL COCOA MOCHA LATTE ESPRESSO',
    'HOUSE': 'CHICAGO DETROIT JERSEY IBIZA MIAMI NY LOFT PARLOUR CELLAR ATTIC PATIO TERRACE POOL SUNSET SUNRISE MIDNIGHT DAWN DINER MOTEL AVENUE BROADWAY HARLEM QUEENS BRONX WINDY LAKE MOTOR SOUL GOSPEL SPIRIT TEMPLE CHAPEL',
    'KEYS': 'GOSPEL CHAPEL SUNDAY MELLOW LATE LOFT SMOKY VELVET WALNUT MAPLE CEDAR IVORY EBONY BRASS COPPER AMBER GOLD SOUL VINYL CLUB JERSEY CHICAGO PARIS ROME MILAN LISBON MADRID ATHENS',
    'RAVE': 'WAREHSE FIELD M25 LASER STROBE SMILEY WHISTLE GLOVE SUMMER 88 89 90 91 92 93 94 HARDCORE BELGIUM DEVON ESSEX COVENTRY STAFFS MUNICH GHENT ROTTER HYPER MEGA GIGA ULTRA TURBO TOXIC',
    'PADS': 'LUSH DREAM CLOUD DAWN TIDE ORBIT AURORA EMBER POLAR LUMEN VELVET LAGOON HARBOUR MEADOW ORCHID LOTUS JASMINE WILLOW CORAL REEF OCEAN PACIFIC ARCTIC NORDIC ALPINE MIST HAZE INDIGO VIOLET AZURE TEAL SAPPHIR',
    'ATMOS': 'LUNAR SOLAR COMET METEOR PULSAR QUASAR SATURN TITAN EUROPA JUNO VENUS PLUTO CERES ZENITH NADIR ECLIPSE SOLSTICE TUNDRA GLACIER CANYON DESERT DUNE CAVERN ABBEY RUIN MONOLITH STONE HENGE BARROW DOWNS MARSH FEN MOOR',
    'LEADS': 'NEON BLADE RAY WIRE COMET ARROW FALCON HAWK SWIFT EAGLE KITE LANCE SABRE KATANA MERCURY SILVER COPPER BRIGHT SHARP SILK TOKYO OSAKA SEOUL',
    'PLUCKS': 'TINY PING SNAP GLINT SPARK BEAD PEARL PEBBLE DEW FROST ICE SNOW CRYSTAL PRISM AMBER JADE BAMBOO CEDAR TEMPLE GARDEN LANTERN PAPER RICE KOI ZEN',
    'SPACE': 'ALIEN RADAR SONAR PROBE BEACON VORTEX NEBULA COSMIC ASTRO ROCKET SATURN MARS APOLLO SPUTNIK UFO PHOTON ION QUANTUM GAMMA BETA DELTA OMEGA',
}
