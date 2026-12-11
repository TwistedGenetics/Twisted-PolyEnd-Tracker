# Twisted (TWP-F02): the CRAFTY library's sound designs. Each category has archetypes: a sound-design idea written
# as parameter settings, with deterministic variation inside ranges chosen for that idea (no uniform randomisation of
# every parameter). Every preset starts from INIT (factory slot 0) and uses INIT's own value or a choice's canonical
# value for every stepped parameter, and no arp-seq pattern, so a Tracker part can hold it exactly as INIT + knobs.
# Original designs, inspired by the genres in TASK.md; nothing is copied from commercial preset libraries.

GLIDE_OFF, GLIDE_LEG_FAST, GLIDE_LEG_MED, GLIDE_ALWAYS_FAST, GLIDE_ALWAYS_MED = 64, 56, 48, 72, 80


class Builder:
    def __init__(self, tools, rng):
        self.T = tools
        self.r = rng
        self.b = tools.preset(0)

    # values
    def set(self, k, v):
        self.b[12 + self.T.id(k)] = int(max(0, min(127, round(v))))

    def get(self, k):
        return self.b[12 + self.T.id(k)]

    def lab(self, k, label):
        self.set(k, self.T.label_value(k, label))

    def at(self, k, unit_value):  # Hz or seconds, as the screen shows them
        self.set(k, self.T.raw_for(k, unit_value))

    def semis(self, k, n):  # TUNE OSC B: 4 raw steps per 3 semitones
        best = min(range(128), key=lambda v: abs(int(self.T.text(k, v).split()[0]) - n))
        self.set(k, best)

    def cents(self, k, c):  # FINE OSC B
        best = min(range(128), key=lambda v: abs(int(self.T.text(k, v).split()[0]) - c))
        self.set(k, best)

    # variation
    def u(self, lo, hi):
        return self.r.uniform(lo, hi)

    def i(self, lo, hi):
        return self.r.randint(lo, hi)

    def pick(self, seq):
        return self.r.choice(seq)

    def chance(self, p):
        return self.r.random() < p

    # building blocks
    def env(self, which, a, d, s, r):  # which: 'AMP EG', 'FILT EG', 'MOD EG'; seconds; sustain 0..1
        self.at('ATTACK ' + which, max(a, 0.001))
        self.at('DECAY ' + which, max(d, 0.001))
        self.set('SUSTAIN ' + which, s * 127)
        self.at('RELEASE ' + which, max(r, 0.001))

    def mod(self, src, dest, depth):  # src 'LFO 1' .. 'AFTTCH'; depth -63..63 (64 = none)
        self.lab('DEST ' + src, dest)
        self.set('DEPTH ' + src, 64 + depth)

    def lfo(self, n, hz, shape='SINE', mode='RETRIGGER'):
        self.at('RATE LFO %d' % n, hz)
        self.lab('SHAPE LFO %d' % n, shape)
        self.lab('MODE LFO %d' % n, mode)

    def osc(self, bank1, wave1, bank2=None, wave2=None, mix=0):
        self.lab('BANK 1', bank1)
        self.set('WAVE 1', wave1)
        if bank2 is not None:
            self.lab('BANK 2', bank2)
            self.set('WAVE 2', wave2)
        self.set('MIX OSC', mix)

    def filt(self, ftype, hz, res, morph=0):
        self.lab('TYPE FILTER', ftype)
        self.at('CUTOFF', hz)
        self.set('RESO FILTER', res)
        self.set('MORPH FILTER', morph)

    def sub(self, level, octave='-1 OCT', wave='SINE'):
        self.set('SUB LVL', level)
        self.lab('SUB OCT', octave)
        self.lab('SUB WAVE', wave)

    def reverb(self, mode, mix, size=80, decay=80):
        self.lab('MODE REVERB', mode)
        self.set('REVERB', mix)
        self.set('SIZE REVERB', size)
        self.set('DECAY REVERB', decay)

    def delay(self, mix, seconds, feedback, sync=False):
        self.set('DELAY', mix)
        self.at('TIME DELAY', seconds)
        self.set('FEEDBACK DELAY', feedback)
        self.lab('SYNC DELAY', 'ON' if sync else 'OFF')

    # shared foundations
    def bass(self):
        self.lab('OCTAVE', '-1')
        self.env('AMP EG', 0.001, 0.25, 1.0, self.u(0.06, 0.16))
        self.lab('TYPE FILTER', 'LADDER')
        self.sub(self.i(40, 64))

    def wheel(self, dest, depth):  # the mod wheel always does something useful
        self.mod('MOD WHL', dest, depth)


# ---------------------------------------------------------------------------------------------------------- basses
def reese_classic(b):
    b.bass()
    b.osc('ANALOGUE', 127, 'ANALOGUE', 127, b.i(52, 72))
    b.cents('FINE OSC B', b.pick([-12, -9, 9, 12, 15]))
    b.set('SPREAD', b.i(18, 46))
    b.filt(b.pick(['LADDER', 'SVF', 'SEM']), b.u(500, 1400), b.i(8, 30))
    b.set('DISTORT', b.i(10, 40))
    b.set('OTT', b.i(20, 50))
    b.set('CHORUS', b.pick([0, 0, b.i(15, 35)]))
    b.lfo(1, b.u(0.1, 0.4), 'SINE', 'FREE')
    b.mod('LFO 1', 'WAVE 1', b.pick([-12, -8, -5, 5, 8, 12]))
    b.wheel('CUTOFF', 24)
    return 'REESE'


def reese_dark_roller(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([112, 120, 127]), 'ANALOGUE', 127, b.i(40, 64))
    b.cents('FINE OSC B', b.pick([-9, -6, 6, 9]))
    b.set('SPREAD', b.i(10, 30))
    b.filt('LADDER', b.u(220, 520), b.i(18, 40))
    b.set('FILT EG', 64 + b.i(6, 18))
    b.env('FILT EG', 0.001, b.u(0.18, 0.4), b.u(0.2, 0.5), 0.1)
    b.lfo(1, b.u(0.15, 0.6), b.pick(['SINE', 'TRI']), 'FREE')
    b.mod('LFO 1', 'CUTOFF', b.i(5, 12))
    b.sub(b.i(58, 80))
    b.set('DISTORT', b.i(15, 45))
    b.wheel('L1 DEPTH', 30)
    return 'ROLLER'


def reese_techstep(b):
    b.bass()
    b.osc('ANALOGUE', 127, b.pick(['DIGITAL 1', 'DIGITAL 2', 'ANALOGUE']), b.i(80, 127), b.i(48, 80))
    b.cents('FINE OSC B', b.pick([-15, -12, 12, 15]))
    b.lab('MOD MODE OSC', b.pick(['HARD SYNC', 'PHASE MOD', 'WINDOW SYNC']))
    b.set('OSC MOD', b.i(15, 50))
    b.filt(b.pick(['MS-20', 'STEINER', 'POLIVOKS']), b.u(700, 2000), b.i(35, 65))
    b.set('DISTORT', b.i(40, 80))
    b.set('OTT', b.i(40, 70))
    b.env('MOD EG', 0.001, b.u(0.2, 0.6), 0.0, 0.1)
    b.mod('MOD EG', 'OSC MOD', b.i(12, 30))
    b.sub(b.i(45, 65))
    b.wheel('OSC MOD', 28)
    return 'TECH'


def reese_hollow(b):
    b.bass()
    b.osc('ANALOGUE', 127, 'FORMANT', b.i(20, 100), b.i(36, 60))
    b.cents('FINE OSC B', b.pick([-12, 9, 12]))
    b.set('SPREAD', b.i(20, 40))
    b.filt(b.pick(['SVF', 'SEM']), b.u(600, 1500), b.i(20, 45), b.pick([0, 58, 64]))
    b.set('PHASER', b.i(25, 55))
    b.set('PH RATE', b.i(15, 40))
    b.lfo(1, b.u(0.08, 0.3), 'TRI', 'FREE')
    b.mod('LFO 1', 'WAVE 2', b.i(10, 25))
    b.set('DISTORT', b.i(5, 25))
    b.wheel('PHASER', 30)
    return 'HOLLOW'


def reese_moving(b):
    b.bass()
    b.osc(b.pick(['ANALOGUE', 'CURATED 1', 'CURATED 2']), b.i(60, 127), 'ANALOGUE', 127, b.i(45, 70))
    b.cents('FINE OSC B', b.pick([-9, -6, 6, 9, 12]))
    b.set('SPREAD', b.i(15, 35))
    b.filt('LADDER', b.u(450, 1100), b.i(15, 35))
    b.lfo(1, b.u(0.12, 0.5), 'SINE', 'FREE')
    b.mod('LFO 1', 'WAVE 1', b.i(15, 30))
    b.lfo(2, b.u(0.05, 0.2), 'TRI', 'FREE')
    b.mod('LFO 2', 'FINE', b.i(4, 10))
    b.set('DISTORT', b.i(10, 35))
    b.set('OTT', b.i(15, 40))
    b.wheel('L1 RATE', 30)
    return 'MOTION'


# jungle and atmospheric
def jungle_sub_punch(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([0, 32]), 'ANALOGUE', 127, b.i(15, 40))
    b.filt('LADDER', b.u(180, 420), b.i(10, 30))
    b.set('FILT EG', 64 + b.i(16, 32))
    b.env('FILT EG', 0.001, b.u(0.12, 0.3), b.u(0.05, 0.25), 0.08)
    b.sub(b.i(60, 85))
    b.set('GLIDE', b.pick([GLIDE_LEG_FAST, GLIDE_LEG_MED, GLIDE_OFF]))
    b.wheel('CUTOFF', 20)
    return 'JUNGLE'


def jungle_atmos(b):
    b.bass()
    b.osc(b.pick(['CURATED 1', 'CURATED 2', 'DIGITAL 1']), b.i(10, 90), 'ANALOGUE', b.pick([0, 32]), b.i(50, 90))
    b.filt(b.pick(['SVF', 'SEM']), b.u(250, 700), b.i(10, 30))
    b.env('AMP EG', b.u(0.004, 0.02), 0.4, 0.9, b.u(0.15, 0.35))
    b.set('CHORUS', b.i(20, 45))
    b.reverb(b.pick(['ROOM', 'HALL']), b.i(10, 25), b.i(40, 70), b.i(40, 70))
    b.lfo(1, b.u(0.08, 0.25), 'SINE', 'FREE')
    b.mod('LFO 1', 'WAVE 1', b.i(8, 20))
    b.sub(b.i(55, 75))
    b.wheel('REVERB', 25)
    return 'ATMOS'


def jungle_808_slide(b):
    b.bass()
    b.osc('ANALOGUE', 0, 'ANALOGUE', 32, b.i(0, 30))
    b.filt('LADDER', b.u(300, 900), b.i(0, 15))
    b.env('AMP EG', 0.001, b.u(0.5, 1.2), b.u(0.0, 0.3), b.u(0.2, 0.4))
    b.env('MOD EG', 0.001, b.u(0.03, 0.09), 0.0, 0.05)
    b.mod('MOD EG', 'PITCH', b.i(6, 16))
    b.set('DISTORT', b.i(15, 45))
    b.set('GLIDE', b.pick([GLIDE_LEG_MED, GLIDE_ALWAYS_FAST]))
    b.sub(b.i(30, 60))
    b.wheel('DISTORT', 30)
    return '808'


def jungle_warm_round(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([96, 112, 127]), 'ANALOGUE', 96, b.i(30, 60))
    b.cents('FINE OSC B', b.pick([-6, -3, 3, 6]))
    b.filt('LADDER', b.u(200, 500), b.i(25, 45))
    b.set('FILT EG', 64 + b.i(10, 24))
    b.env('FILT EG', 0.001, b.u(0.15, 0.35), b.u(0.1, 0.3), 0.1)
    b.set('CHORUS', b.pick([0, b.i(10, 25)]))
    b.sub(b.i(45, 65))
    b.wheel('RESO', 25)
    return 'ROUND'


# sub and deep
def sub_pure(b):
    b.bass()
    b.osc('ANALOGUE', 0, 'SINE/NOISE', 0, b.pick([0, 64, 127]))
    b.filt('SVF', b.u(1500, 6000), 0)
    b.sub(b.i(0, 30), b.pick(['-1 OCT', '-1 OCT', '-2 OCT']), 'SINE')
    b.env('AMP EG', 0.002, 0.3, 1.0, b.u(0.06, 0.15))
    b.set('GLIDE', b.pick([GLIDE_OFF, GLIDE_LEG_FAST]))
    b.wheel('DISTORT', 24)
    return 'SUB'


def sub_harmonic(b):
    b.bass()
    b.osc('ANALOGUE', 0, 'ANALOGUE', b.pick([32, 96]), b.i(10, 35))
    b.filt('LADDER', b.u(220, 600), b.i(0, 20))
    b.set('DISTORT', b.i(15, 45))
    b.sub(b.i(40, 70), '-1 OCT', b.pick(['SINE', 'TRIANGLE']))
    b.wheel('CUTOFF', 22)
    return 'DEEP'


def sub_808(b):
    b.bass()
    b.osc('ANALOGUE', 0, 'ANALOGUE', 0, 0)
    b.filt('SVF', 4000, 0)
    b.env('AMP EG', 0.001, b.u(0.8, 2.0), 0.0, b.u(0.3, 0.6))
    b.env('MOD EG', 0.001, b.u(0.02, 0.07), 0.0, 0.05)
    b.mod('MOD EG', 'PITCH', b.i(8, 20))
    b.set('DISTORT', b.i(10, 50))
    b.sub(b.i(0, 30))
    b.wheel('DISTORT', 30)
    return 'BOOM'


def sub_deep_house(b):
    b.bass()
    b.osc('ANALOGUE', b.pick([32, 64]), 'ANALOGUE', 0, b.i(20, 50))
    b.filt(b.pick(['LADDER', 'SEM']), b.u(250, 700), b.i(10, 30))
    b.set('FILT EG', 64 + b.i(8, 20))
    b.env('FILT EG', 0.001, b.u(0.1, 0.25), b.u(0.1, 0.3), 0.08)
    b.env('AMP EG', 0.001, b.u(0.25, 0.5), b.u(0.4, 0.8), b.u(0.08, 0.15))
    b.sub(b.i(35, 60))
    b.wheel('CUTOFF', 24)
    return 'DEEP'


# neuro and distorted
def neuro_growl(b):
    b.bass()
    b.osc(b.pick(['DIGITAL 1', 'DIGITAL 2', 'MATH']), b.i(30, 110), 'ANALOGUE', 127, b.i(30, 60))
    b.lab('MOD MODE OSC', b.pick(['FREQ MOD', 'PHASE MOD', 'SINE FOLD', 'TRI FOLD']))
    b.set('OSC MOD', b.i(20, 55))
    b.filt(b.pick(['FORMANT', 'DUAL PEAK', 'COMB +/-']), b.u(500, 1800), b.i(40, 75))
    b.lfo(1, b.u(1.0, 4.0), b.pick(['SINE', 'TRI', 'SAW']), 'RETRIGGER')
    b.mod('LFO 1', 'CUTOFF', b.i(12, 30))
    b.lfo(2, b.u(0.5, 2.0), 'TRI', 'RETRIGGER')
    b.mod('LFO 2', 'OSC MOD', b.i(10, 25))
    b.set('DISTORT', b.i(50, 90))
    b.set('OTT', b.i(50, 85))
    b.sub(b.i(45, 65))
    b.wheel('L1 RATE', 30)
    return 'GROWL'


def neuro_fm_bite(b):
    b.bass()
    b.osc('ANALOGUE', 0, 'ANALOGUE', b.pick([0, 32]), b.i(20, 50))
    b.semis('TUNE OSC B', b.pick([12, 19, 24, 7]))
    b.lab('B MODE', 'FM FROM A')
    b.set('B MOD', b.i(30, 70))
    b.env('MOD EG', 0.001, b.u(0.08, 0.3), b.u(0.0, 0.3), 0.1)
    b.mod('MOD EG', 'B MOD', b.i(15, 35))
    b.filt(b.pick(['MS-20', 'TB-303', 'STEINER']), b.u(600, 2500), b.i(30, 60))
    b.set('DISTORT', b.i(45, 85))
    b.set('OTT', b.i(40, 75))
    b.sub(b.i(45, 70))
    b.wheel('B MOD', 30)
    return 'BITE'


def neuro_reese_dist(b):
    reese_techstep(b)
    b.set('DISTORT', b.i(70, 110))
    b.lab('ERA', b.pick(['SP-1200', 'S950', 'OFF']))
    b.lfo(1, b.u(2.0, 6.0), b.pick(['SQUARE', 'SAW']), 'RETRIGGER')
    b.mod('LFO 1', 'MORPH', b.i(10, 25))
    return 'NEURO'


def neuro_wobble(b):
    b.bass()
    b.osc('ANALOGUE', 127, 'ANALOGUE', 96, b.i(30, 60))
    b.set('SPREAD', b.i(10, 30))
    b.filt(b.pick(['LADDER', 'MS-20', 'SEM']), b.u(250, 600), b.i(35, 60))
    b.lfo(1, b.u(1.5, 5.0), b.pick(['SINE', 'TRI']), 'RETRIGGER')
    b.mod('LFO 1', 'CUTOFF', b.i(20, 40))
    b.set('DISTORT', b.i(35, 75))
    b.set('OTT', b.i(30, 60))
    b.sub(b.i(50, 70))
    b.wheel('L1 RATE', 35)
    return 'WOBBLE'


# UK garage and speed garage
def garage_donk(b):
    b.bass()
    b.lab('OCTAVE', '0')
    b.osc('ANALOGUE', b.pick([32, 64, 96]), 'SINE/NOISE', 0, b.i(10, 40))
    b.filt(b.pick(['TB-303', 'MS-20', 'SVF']), b.u(600, 1800), b.i(40, 75), b.pick([0, 58, 64]))
    b.env('AMP EG', 0.001, b.u(0.08, 0.2), 0.0, b.u(0.05, 0.12))
    b.set('FILT EG', 64 + b.i(10, 28))
    b.env('FILT EG', 0.001, b.u(0.05, 0.15), 0.0, 0.05)
    b.sub(b.i(20, 45))
    b.wheel('RESO', 25)
    return 'DONK'


def garage_speed_reese(b):
    b.bass()
    b.osc('ANALOGUE', 127, 'ANALOGUE', 127, b.i(50, 64))
    b.cents('FINE OSC B', b.pick([-12, -9, 9, 12]))
    b.filt(b.pick(['LADDER', 'SVF']), b.u(350, 900), b.i(20, 45))
    b.set('FILT EG', 64 + b.i(12, 28))
    b.env('FILT EG', 0.001, b.u(0.1, 0.25), b.u(0.1, 0.4), 0.08)
    b.env('AMP EG', 0.001, b.u(0.2, 0.4), b.u(0.5, 0.9), b.u(0.06, 0.12))
    b.set('DISTORT', b.i(20, 45))
    b.sub(b.i(45, 65))
    b.wheel('CUTOFF', 25)
    return 'SPEED'


def garage_warp_bass(b):
    b.bass()
    b.osc(b.pick(['DIGITAL 1', 'CURATED 1', 'POLYGON']), b.i(20, 110), 'ANALOGUE', 96, b.i(30, 60))
    b.lab('MOD MODE OSC', b.pick(['WINDOW SYNC', 'RISE/RUN', 'WINDOW AMP']))
    b.set('OSC MOD', b.i(20, 50))
    b.env('MOD EG', 0.001, b.u(0.1, 0.3), 0.0, 0.08)
    b.mod('MOD EG', 'OSC MOD', b.i(15, 30))
    b.filt('SVF', b.u(800, 2500), b.i(15, 40))
    b.env('AMP EG', 0.001, b.u(0.2, 0.4), b.u(0.4, 0.8), b.u(0.06, 0.12))
    b.set('OTT', b.i(25, 55))
    b.sub(b.i(40, 60))
    b.wheel('OSC MOD', 28)
    return 'WARP'


def garage_organ_stab(b):
    b.osc('ANALOGUE', b.pick([0, 32]), 'ANALOGUE', b.pick([0, 32]), b.i(40, 70))
    b.semis('TUNE OSC B', b.pick([12, 19, 24]))
    b.set('SPREAD', b.pick([64, 72, 80, 96]))
    b.filt('SVF', b.u(1500, 5000), b.i(0, 20))
    b.env('AMP EG', 0.001, b.u(0.12, 0.3), 0.0, b.u(0.08, 0.2))
    b.reverb('ROOM', b.i(8, 20), 40, 40)
    b.set('CHORUS', b.i(10, 30))
    b.wheel('CUTOFF', 20)
    return 'ORGAN'


def garage_bassline_house(b):
    garage_donk(b)
    b.lab('OCTAVE', '-1')
    b.set('DISTORT', b.i(25, 60))
    b.set('OTT', b.i(30, 60))
    b.lfo(1, b.u(2.0, 6.0), 'SQUARE', 'RETRIGGER')
    b.mod('LFO 1', 'CUTOFF', b.i(6, 16))
    return 'BASSLINE'


# ---------------------------------------------------------------------------------------------- pads, chords, leads
def pad_warm(b):
    b.osc('ANALOGUE', b.pick([96, 112, 127]), 'ANALOGUE', 127, b.i(40, 64))
    b.cents('FINE OSC B', b.pick([-9, -6, 6, 9]))
    b.set('SPREAD', b.i(25, 50))
    b.filt(b.pick(['SVF', 'SEM', 'LADDER']), b.u(900, 2500), b.i(5, 20))
    b.env('AMP EG', b.u(0.3, 1.2), 1.0, 0.9, b.u(0.8, 1.8))
    b.env('FILT EG', b.u(0.5, 1.5), 1.0, 0.7, 1.0)
    b.set('FILT EG', 64 + b.i(6, 16))
    b.set('CHORUS', b.i(30, 60))
    b.reverb(b.pick(['HALL', 'HALO']), b.i(20, 40), b.i(70, 100), b.i(60, 85))
    b.wheel('CUTOFF', 25)
    return 'PAD'


def pad_wavetable_motion(b):
    b.osc(b.pick(['CURATED 1', 'CURATED 2', 'FORMANT', 'POLYGON']), b.i(10, 110),
          b.pick(['DIGITAL 1', 'DIGITAL 2', 'MATH']), b.i(10, 110), b.i(40, 80))
    b.set('SPREAD', b.i(20, 45))
    b.filt('SVF', b.u(1200, 4000), b.i(10, 30))
    b.env('AMP EG', b.u(0.5, 1.5), 1.0, 0.9, b.u(1.0, 2.0))
    b.lfo(1, b.u(0.05, 0.25), 'TRI', 'FREE')
    b.mod('LFO 1', 'WAVE 1', b.i(15, 30))
    b.lfo(2, b.u(0.07, 0.3), 'SINE', 'FREE')
    b.mod('LFO 2', 'WAVE 2', b.i(10, 25))
    b.reverb(b.pick(['HALO', 'SWELL', 'ABYSS']), b.i(25, 45), b.i(80, 110), b.i(70, 90))
    b.set('CHORUS', b.i(15, 40))
    b.wheel('L1 DEPTH', 30)
    return 'MOTION'


def pad_dark_atmos(b):
    b.osc(b.pick(['FORMANT', 'CURATED 2', 'ANALOGUE']), b.i(20, 100), 'SINE/NOISE', b.i(80, 127), b.i(10, 35))
    b.filt(b.pick(['SVF', 'COMB +/-', 'PHASER']), b.u(400, 1200), b.i(20, 45))
    b.env('AMP EG', b.u(0.8, 2.0), 1.0, 0.85, b.u(1.2, 2.5))
    b.lfo(1, b.u(0.05, 0.2), 'SINE', 'FREE')
    b.mod('LFO 1', 'CUTOFF', b.i(8, 18))
    b.reverb(b.pick(['ABYSS', 'SWELL']), b.i(35, 55), b.i(90, 120), b.i(75, 95))
    b.lab('OCTAVE', '-1')
    b.wheel('MORPH', 30)
    return 'DARK'


def pad_dnb_atmos_strings(b):
    b.osc('ANALOGUE', 127, 'ANALOGUE', 127, b.i(50, 64))
    b.set('SPREAD', b.i(35, 60))
    b.filt('SEM', b.u(1500, 4000), b.i(5, 15))
    b.env('AMP EG', b.u(0.15, 0.6), 1.0, 0.95, b.u(0.7, 1.4))
    b.set('CHORUS', b.i(40, 70))
    b.set('PHASER', b.pick([0, b.i(15, 35)]))
    b.reverb('HALL', b.i(25, 45), b.i(80, 105), b.i(65, 85))
    b.wheel('PHASER', 30)
    return 'STRINGS'


def pad_glass(b):
    b.osc('ANALOGUE', 0, 'ANALOGUE', 0, 64)
    b.semis('TUNE OSC B', b.pick([12, 19, 24]))
    b.lab('B MODE', b.pick(['FM FROM A', 'PM FROM A']))
    b.set('B MOD', b.i(15, 40))
    b.filt('SVF', b.u(2500, 7000), b.i(0, 15))
    b.env('AMP EG', b.u(0.2, 0.8), 1.0, 0.8, b.u(1.0, 2.0))
    b.reverb(b.pick(['HALO', 'HALL']), b.i(30, 50), b.i(80, 110), b.i(70, 90))
    b.set('CHORUS', b.i(20, 40))
    b.wheel('B MOD', 25)
    return 'GLASS'


def chord_stab(b, spread):
    b.osc('ANALOGUE', b.pick([96, 112, 127]), 'ANALOGUE', 127, b.i(40, 64))
    b.set('SPREAD', spread)
    b.filt(b.pick(['SVF', 'LADDER', 'SEM']), b.u(1200, 3500), b.i(10, 30))
    b.set('FILT EG', 64 + b.i(12, 28))
    b.env('FILT EG', 0.001, b.u(0.15, 0.4), b.u(0.1, 0.4), 0.15)
    b.env('AMP EG', 0.001, b.u(0.2, 0.5), b.u(0.0, 0.3), b.u(0.15, 0.4))
    b.reverb(b.pick(['ROOM', 'HALL']), b.i(12, 28), b.i(50, 80), b.i(50, 75))
    b.set('CHORUS', b.i(10, 35))
    b.wheel('CUTOFF', 25)


def chord_minor_stab(b):
    chord_stab(b, b.i(72, 79))
    return 'MIN STAB'


def chord_major_stab(b):
    chord_stab(b, b.i(64, 71))
    return 'MAJ STAB'


def chord_rave_stab(b):
    chord_stab(b, b.pick([b.i(96, 103), b.i(104, 111)]))
    b.lab('MOD MODE OSC', b.pick(['HARD SYNC', 'WINDOW SYNC']))
    b.set('OSC MOD', b.i(20, 50))
    b.set('DISTORT', b.i(20, 50))
    b.set('OTT', b.i(20, 50))
    b.set('CHORUS', 0)   # the chord, the modifier and OTT are the sound; a chorus on top cost more than any factory preset
    return 'RAVE'


def chord_deep_house(b):
    chord_stab(b, b.pick([b.i(72, 79), b.i(80, 87), b.i(88, 95)]))
    b.osc('ANALOGUE', b.pick([0, 32, 64]), 'ANALOGUE', 96, b.i(30, 60))
    b.filt('LADDER', b.u(700, 1800), b.i(15, 35))
    b.delay(b.i(12, 28), b.u(0.2, 0.4), b.i(30, 55))
    return 'HOUSE'


def chord_dub(b):
    chord_stab(b, b.pick([b.i(72, 79), b.i(96, 103)]))
    b.delay(b.i(25, 45), b.u(0.25, 0.45), b.i(45, 70))
    b.reverb('DUB', b.i(20, 35), b.i(60, 90), b.i(60, 80))
    b.filt('SVF', b.u(900, 2200), b.i(15, 35), b.pick([0, 24, 32]))   # low pass or low shelf: a band pass was too thin
    return 'DUB'


def lead_saw(b):
    b.osc('ANALOGUE', 127, 'ANALOGUE', 127, b.i(40, 64))
    b.cents('FINE OSC B', b.pick([-9, -6, 6, 9]))
    b.set('SPREAD', b.pick([0, b.i(10, 30)]))
    b.filt(b.pick(['LADDER', 'SVF', 'MS-20']), b.u(1500, 5000), b.i(10, 35))
    b.env('AMP EG', 0.002, 0.3, 0.85, b.u(0.1, 0.3))
    b.set('GLIDE', b.pick([GLIDE_LEG_FAST, GLIDE_LEG_MED]))
    b.lfo(2, b.u(4.5, 6.0), 'SINE', 'RETRIGGER')
    b.mod('MOD WHL', 'L2 DEPTH', 30)
    b.mod('LFO 2', 'PITCH', 3)
    b.delay(b.pick([0, b.i(10, 25)]), b.u(0.2, 0.35), b.i(25, 45))
    return 'LEAD'


def lead_hoover(b):
    # the hoover's width and dip without an oscillator modifier (PHASE MOD and the syncs add DC): a wide unison of
    # pulses whose width moves, a pitch dip on the attack, glide, chorus
    b.osc('ANALOGUE', b.pick([64, 72, 80]), 'ANALOGUE', 127, b.i(30, 55))
    b.set('SPREAD', b.i(42, 60))
    b.lfo(1, b.u(0.4, 1.2), 'TRI', 'FREE')
    b.mod('LFO 1', 'WAVE 1', b.i(10, 20))
    b.filt('SVF', b.u(2000, 5000), b.i(5, 20))
    b.env('MOD EG', 0.001, b.u(0.15, 0.4), 0.0, 0.1)
    b.mod('MOD EG', 'PITCH', -b.i(4, 10))
    b.set('GLIDE', GLIDE_ALWAYS_FAST)
    b.set('CHORUS', b.i(35, 65))
    b.set('OTT', b.i(20, 45))
    b.wheel('SPREAD', 20)
    return 'HOOVER'


def lead_sync(b):
    b.osc('ANALOGUE', 127, 'ANALOGUE', 127, 127)
    b.lab('B MODE', 'SYNC TO A')
    b.set('B MOD', b.i(30, 80))
    b.env('MOD EG', 0.001, b.u(0.2, 0.6), b.u(0.0, 0.4), 0.15)
    b.mod('MOD EG', 'B MOD', b.i(15, 35))
    b.filt('SVF', b.u(2500, 6000), b.i(5, 25))
    b.env('AMP EG', 0.002, 0.3, 0.8, b.u(0.1, 0.25))
    b.wheel('B MOD', 30)
    return 'SYNC'


def lead_vocal(b):
    b.osc('FORMANT', b.i(0, 127), 'ANALOGUE', 127, b.i(10, 40))
    b.lab('MOD MODE OSC', 'VOCAL SYNC')
    b.set('OSC MOD', b.i(20, 60))
    b.filt('FORMANT', b.u(800, 2000), b.i(30, 60))
    b.lfo(1, b.u(0.3, 1.2), 'TRI', 'RETRIGGER')
    b.mod('LFO 1', 'WAVE 1', b.i(15, 35))
    b.env('AMP EG', 0.005, 0.3, 0.85, b.u(0.15, 0.35))
    b.reverb('HALL', b.i(10, 25), 70, 60)
    b.wheel('L1 DEPTH', 30)
    return 'VOX'


def pluck_basic(b):
    b.osc('ANALOGUE', b.pick([96, 112, 127]), 'ANALOGUE', b.pick([0, 32, 127]), b.i(20, 60))
    b.filt(b.pick(['LADDER', 'SVF', 'TB-303']), b.u(300, 900), b.i(15, 45))
    b.set('FILT EG', 64 + b.i(25, 45))
    b.env('FILT EG', 0.001, b.u(0.08, 0.25), 0.0, 0.1)
    b.env('AMP EG', 0.001, b.u(0.2, 0.5), 0.0, b.u(0.1, 0.3))
    b.reverb('ROOM', b.i(10, 25), 50, 50)
    b.wheel('FEG AMT', 25)
    return 'PLUCK'


def pluck_fm(b):
    b.osc('ANALOGUE', 0, 'ANALOGUE', 0, 64)
    b.semis('TUNE OSC B', b.pick([12, 19, 24, 31]))
    b.lab('B MODE', 'FM FROM A')
    b.set('B MOD', b.i(20, 60))
    b.env('MOD EG', 0.001, b.u(0.05, 0.2), 0.0, 0.1)
    b.mod('MOD EG', 'B MOD', b.i(20, 40))
    b.filt('SVF', 6000, 0)
    b.env('AMP EG', 0.001, b.u(0.3, 0.8), 0.0, b.u(0.2, 0.5))
    b.reverb(b.pick(['ROOM', 'HALL']), b.i(12, 30), 60, 60)
    b.wheel('B MOD', 25)
    return 'BELL'


def arp_rolling(b):
    pluck_basic(b)
    b.lab('ARP', 'ON')
    b.set('TEMPO', b.pick([b.i(44, 50), b.i(32, 40)]))  # ~128-140 BPM, ~104-120 BPM
    b.lab('RATE ARP', b.pick(['1/16', '1/8', '1/16T']))
    b.delay(b.i(10, 25), b.u(0.15, 0.3), b.i(25, 45))
    return 'ARP'


def arp_acid(b):
    b.osc('ANALOGUE', b.pick([96, 127]), 'ANALOGUE', 127, b.i(0, 30))
    b.filt('TB-303', b.u(300, 800), b.i(55, 85))
    b.set('FILT EG', 64 + b.i(20, 40))
    b.env('FILT EG', 0.001, b.u(0.1, 0.25), 0.0, 0.08)
    b.env('AMP EG', 0.001, 0.25, 0.6, 0.08)
    b.lab('ARP', 'ON')
    b.set('TEMPO', b.i(44, 50))
    b.lab('RATE ARP', '1/16')
    b.set('DISTORT', b.i(15, 40))
    b.wheel('CUTOFF', 30)
    return 'ACID'


# ------------------------------------------------------------------------------------------------- experimental, FX
def fx_riser(b):
    b.osc('ANALOGUE', 127, 'SINE/NOISE', 127, b.i(40, 80))
    b.filt('SVF', b.u(400, 1000), b.i(20, 40))
    b.env('AMP EG', b.u(1.5, 3.0), 1.0, 1.0, b.u(0.8, 1.6))
    b.env('MOD EG', b.u(1.5, 3.0), 1.0, 1.0, 0.5)
    b.mod('MOD EG', 'CUTOFF', b.i(30, 50))
    b.reverb(b.pick(['HALO', 'SWELL']), b.i(25, 45), 100, 80)
    b.wheel('REVERB', 30)
    return 'RISER'


def fx_siren(b):
    b.osc('ANALOGUE', b.pick([0, 32, 96]), 'ANALOGUE', 0, 0)
    b.lfo(1, b.u(0.5, 3.0), b.pick(['TRI', 'SAW', 'SQUARE']), 'RETRIGGER')
    b.mod('LFO 1', 'PITCH', b.i(10, 25))
    b.filt('SVF', 4000, 10)
    b.delay(b.i(25, 45), b.u(0.25, 0.45), b.i(40, 65))
    b.reverb('DUB', b.i(15, 30), 70, 70)
    b.env('AMP EG', 0.005, 0.5, 1.0, b.u(0.4, 0.9))
    b.wheel('L1 RATE', 35)
    return 'SIREN'


def fx_glitch(b):
    b.osc(b.pick(['MATH', 'DIGITAL 2', 'POLYGON']), b.i(0, 127), 'SINE/NOISE', b.i(60, 127), b.i(20, 60))
    b.lab('MOD MODE OSC', b.pick(['GLITCH SINE', 'DE-REZ', 'BIT CRUSH', 'SCRUNCH']))
    b.set('OSC MOD', b.i(30, 80))
    b.lfo(1, b.u(4.0, 12.0), 'S+H', 'FREE')
    b.mod('LFO 1', 'OSC MOD', b.i(15, 35))
    b.filt(b.pick(['DECIMATOR', 'COMB +/-', 'SVF']), b.u(800, 4000), b.i(20, 50))
    b.lab('ERA', b.pick(['SP-1200', 'AMIGA', 'MPC60']))
    b.env('AMP EG', 0.001, b.u(0.2, 0.8), b.u(0.0, 0.5), 0.2)
    b.wheel('L1 RATE', 30)
    return 'GLITCH'


def fx_drone(b):
    b.osc(b.pick(['FORMANT', 'CURATED 1', 'MATH']), b.i(0, 127), b.pick(['CURATED 2', 'POLYGON']), b.i(0, 127), b.i(30, 90))
    b.set('SPREAD', b.pick([b.i(30, 60), b.i(96, 103), b.i(112, 127)]))
    b.filt(b.pick(['COMB +/-', 'PHASER', 'DUAL PEAK', 'SVF']), b.u(300, 1500), b.i(30, 60))
    b.env('AMP EG', b.u(1.0, 2.5), 1.0, 1.0, b.u(1.5, 2.8))
    b.lfo(1, b.u(0.03, 0.12), 'SINE', 'FREE')
    b.mod('LFO 1', 'WAVE 1', b.i(20, 40))
    b.lfo(2, b.u(0.05, 0.2), 'TRI', 'FREE')
    b.mod('LFO 2', 'CUTOFF', b.i(10, 20))
    b.reverb(b.pick(['ABYSS', 'SWELL', 'HALO']), b.i(35, 55), b.i(100, 127), b.i(80, 100))
    b.lab('OCTAVE', '-1')
    b.wheel('MORPH', 30)
    return 'DRONE'


def fx_metallic(b):
    b.osc('ANALOGUE', 0, 'ANALOGUE', 0, 64)
    b.semis('TUNE OSC B', b.pick([7, 11, 13, 18, 23]))
    b.lab('B MODE', b.pick(['RING WITH A', 'FM FROM A', 'WAVEFOLD']))
    b.set('B MOD', b.i(40, 90))
    b.filt(b.pick(['COMB +/-', 'DUAL PEAK']), b.u(1000, 4000), b.i(30, 60))
    b.env('AMP EG', 0.001, b.u(0.3, 1.0), 0.0, b.u(0.3, 0.8))
    b.reverb(b.pick(['HALL', 'HALO']), b.i(20, 40), 90, 75)
    b.wheel('B MOD', 30)
    return 'METAL'


def fx_vinyl_lofi(b):
    b.osc(b.pick(['CURATED 1', 'ANALOGUE']), b.i(0, 96), 'SINE/NOISE', b.i(90, 127), b.i(5, 20))
    b.lab('ERA', b.pick(['SP-1200', 'S950', 'MPC60']))
    b.set('CRUSH', b.i(60, 100))
    b.filt('SVF', b.u(1500, 3500), b.i(10, 30))
    b.set('CHORUS', b.i(20, 45))
    b.env('AMP EG', b.u(0.01, 0.1), 0.5, 0.8, b.u(0.3, 0.7))
    b.reverb('ROOM', b.i(10, 25), 50, 50)
    b.wheel('CRUSH', 30)
    return 'LOFI'


# category, quantity, [(archetype, weight)], test note, validation profile
CATEGORIES = [
    ('Reese and Dark DnB Basses', 'REESE', 80,
     [(reese_classic, 3), (reese_dark_roller, 3), (reese_techstep, 2), (reese_hollow, 1), (reese_moving, 2)], 36, 'bass'),
    ('Jungle and Atmospheric Basses', 'JUNGLE', 48,
     [(jungle_sub_punch, 2), (jungle_atmos, 2), (jungle_808_slide, 1), (jungle_warm_round, 2)], 36, 'bass'),
    ('Sub and Deep Basses', 'SUB', 48,
     [(sub_pure, 3), (sub_harmonic, 2), (sub_808, 1), (sub_deep_house, 2)], 36, 'sub'),
    ('Neuro and Distorted Basses', 'NEURO', 48,
     [(neuro_growl, 3), (neuro_fm_bite, 2), (neuro_reese_dist, 2), (neuro_wobble, 2)], 36, 'bass'),
    ('UK Garage and Speed Garage', 'GARAGE', 64,
     [(garage_donk, 3), (garage_speed_reese, 2), (garage_warp_bass, 2), (garage_organ_stab, 2), (garage_bassline_house, 2)], 48, 'bass'),
    ('Pads and Atmospheres', 'PADS', 64,
     [(pad_warm, 3), (pad_wavetable_motion, 3), (pad_dark_atmos, 2), (pad_dnb_atmos_strings, 2), (pad_glass, 2)], 60, 'pad'),
    ('Chords and Stabs', 'CHORDS', 48,
     [(chord_minor_stab, 3), (chord_major_stab, 2), (chord_rave_stab, 2), (chord_deep_house, 2), (chord_dub, 2)], 60, 'stab'),
    ('Leads', 'LEADS', 32,
     [(lead_saw, 3), (lead_hoover, 2), (lead_sync, 2), (lead_vocal, 2)], 72, 'lead'),
    ('Plucks and Arpeggios', 'PLUCKS', 32,
     [(pluck_basic, 3), (pluck_fm, 2), (arp_rolling, 2), (arp_acid, 2)], 60, 'pluck'),
    ('Experimental and FX', 'FX', 48,
     [(fx_riser, 2), (fx_siren, 2), (fx_glitch, 2), (fx_drone, 2), (fx_metallic, 2), (fx_vinyl_lofi, 1)], 60, 'fx'),
]

ADJECTIVES = {
    'REESE': ['DARK', 'COLD', 'IRON', 'STEEL', 'SMOKE', 'NIGHT', 'GRIM', 'WIDE', 'RUST', 'VOID', 'CHROME', 'TAR', 'ASH',
              'GRIT', 'SLAB', 'MURK', 'STORM', 'BLACK', 'DEEP', 'SHARD', 'GHOST', 'COBALT', 'OXIDE', 'FLINT', 'NOIR'],
    'JUNGLE': ['DUB', 'RUFF', 'DREAD', 'ROOTS', 'AMEN', 'LION', 'YARD', 'BLUNT', 'HAZE', 'MOSS', 'RAIN', 'SOUND', 'STEPPA',
               'BADMAN', 'RINSE', 'VIBES', 'TEMPLE', 'DUSK'],
    'SUB': ['PURE', 'DEEP', 'LOW', 'CLEAN', 'ROUND', 'WARM', 'SOLID', 'FLOOR', 'CHEST', 'BODY', 'CORE', 'BASE', 'DOWN',
            'UNDER', 'HEAVY', 'GROUND', 'BED', 'SINK'],
    'NEURO': ['ACID', 'TOXIC', 'HEX', 'RAZOR', 'SAW', 'GRIND', 'MECH', 'CYBER', 'NANO', 'FERAL', 'RABID', 'VENOM',
              'SCRAP', 'BOLT', 'CRANK', 'DRILL', 'SHRED', 'RIOT'],
    'GARAGE': ['2STEP', 'SKIP', 'SHUFFLE', 'BUMP', 'FRIDAY', 'CLUB', 'SOHO', 'BOUNCE', 'SWING', 'BOOGIE', 'VIP',
               'DUBPLATE', 'PIRATE', 'SPEED', 'LATE', 'BREEZE', 'MOOD', 'GLOW', 'NEON', 'TUBE'],
    'PADS': ['LUSH', 'SOFT', 'AIR', 'MIST', 'DREAM', 'FLOAT', 'VAPOR', 'SILK', 'DAWN', 'TIDE', 'ORBIT', 'CLOUD',
             'AURORA', 'EMBER', 'POLAR', 'SPACE', 'HALO', 'LUMEN', 'DRIFT', 'VELVET'],
    'CHORDS': ['SUNDAY', 'LATE', 'MELLOW', 'RAVE', 'HARD', 'BRIGHT', 'MOODY', 'SOUL', 'SMOOTH', 'GOLD', 'FADE', 'NIGHT',
               'LOOSE', 'CLUB', 'SHORT', 'BLUE', 'DEEP', 'ROOM'],
    'LEADS': ['SOLO', 'HIGH', 'SCREAM', 'LASER', 'NEON', 'PIERCE', 'GLIDE', 'CRY', 'BLADE', 'RAY', 'SHINE', 'WIRE'],
    'PLUCKS': ['TINY', 'DROP', 'TICK', 'PING', 'BLINK', 'SNAP', 'PEBBLE', 'GLINT', 'SPARK', 'FLICK', 'DOT', 'BEAD'],
    'FX': ['ALIEN', 'WARP', 'STATIC', 'SIGNAL', 'RADAR', 'PROBE', 'FRACTAL', 'VORTEX', 'BEACON', 'ECHO', 'PULSE',
           'RIFT', 'SONAR', 'DATA', 'DUST', 'SPOOK'],
}
