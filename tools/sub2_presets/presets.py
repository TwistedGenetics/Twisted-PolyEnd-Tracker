"""Twisted (Phase 2, TWP-F05): SUB2's factory sounds, as data. make_presets.py turns them into Sub2Presets.inc.

Each mode preset starts from INIT; the variations of a mode start from the mode preset. Values are the engine's own
(Sub2SynthVoice.cpp): choices count from 0, TRANS -24 plays where SUB plays.
"""

ORDER = ['SWAVE', 'SOCT', 'SLEVEL', 'EVEN', 'ODD',
         'SAW', 'PULSE', 'PW', 'PWM', 'PWMR', 'TRI', 'NOISE', 'UOCT',
         'PENV', 'PDEC', 'PHRST', 'PHASE', 'GLIDE', 'PORTA', 'LEGATO', 'TRANS',
         'PUNCH', 'PTIME', 'CLICK', 'RETRIG',
         'SPLIT', 'CUT', 'RES', 'ENV', 'KEY', 'ACC',
         'FA', 'FD', 'FS', 'FR',
         'DRIVE', 'DTYPE', 'DPOS', 'CRUSH', 'TONE',
         'ATK', 'DEC', 'SUS', 'REL', 'VCA', 'VEL', 'LEVEL',
         'LSHAPE', 'LRATE', 'LDEPTH', 'LKEY']
RANGE = {'SWAVE': (0, 2), 'SOCT': (0, 2), 'UOCT': (0, 1), 'PENV': (-48, 48), 'PHRST': (0, 2), 'PORTA': (0, 2),
         'LEGATO': (0, 1), 'TRANS': (-36, 36), 'CLICK': (0, 1), 'RETRIG': (0, 1), 'ENV': (-64, 63), 'DTYPE': (0, 4),
         'DPOS': (0, 1), 'VCA': (0, 1), 'LSHAPE': (0, 5), 'LDEPTH': (-64, 63), 'LKEY': (0, 1)}


def rng(k):
    return RANGE.get(k, (0, 127))


INIT = dict(SWAVE=0, SOCT=1, SLEVEL=110, EVEN=0, ODD=0,
            SAW=70, PULSE=0, PW=0, PWM=0, PWMR=50, TRI=0, NOISE=0, UOCT=0,
            PENV=0, PDEC=40, PHRST=2, PHASE=0, GLIDE=0, PORTA=0, LEGATO=1, TRANS=-24,
            PUNCH=0, PTIME=40, CLICK=0, RETRIG=0,
            SPLIT=50, CUT=70, RES=20, ENV=20, KEY=40, ACC=40,
            FA=0, FD=60, FS=60, FR=30,
            DRIVE=0, DTYPE=0, DPOS=0, CRUSH=0, TONE=127,
            ATK=0, DEC=70, SUS=110, REL=30, VCA=0, VEL=64, LEVEL=100,
            LSHAPE=0, LRATE=50, LDEPTH=0, LKEY=0)

# the nine sound modes (TWP-F05's categories), each a starting point
MODES = [
    ('Pure Sub', dict(SAW=0, SLEVEL=127, SPLIT=0, CUT=60, RES=0, ENV=0, SUS=120, DEC=80, REL=34)),
    ('Harmonic Sub', dict(SAW=0, SLEVEL=118, EVEN=60, ODD=45, SPLIT=0, SUS=120, REL=34)),
    ('808', dict(SAW=0, SLEVEL=127, ODD=20, PENV=12, PDEC=45, PHRST=1, PUNCH=60, PTIME=40, RETRIG=1, ATK=0,
                 DEC=96, SUS=0, REL=70, SPLIT=0, GLIDE=40, PORTA=1, DRIVE=30, DTYPE=0, DPOS=0)),
    ('Punchy Jungle', dict(SAW=50, PULSE=60, PW=20, SLEVEL=120, SPLIT=60, CUT=52, RES=40, ENV=26, FD=48, FS=20,
                           PENV=5, PDEC=30, PUNCH=70, PTIME=30, RETRIG=1, PHRST=1, DRIVE=50, DTYPE=1, DEC=70,
                           SUS=100)),
    ('Dark DnB', dict(SAW=110, PULSE=40, PW=40, PWM=40, PWMR=40, SLEVEL=118, SOCT=1, SPLIT=80, CUT=46, RES=50, ENV=12,
                      FD=70, FS=60, DRIVE=70, DTYPE=2, LSHAPE=1, LRATE=30, LDEPTH=6, SUS=118)),
    ('Garage', dict(SWAVE=1, SAW=0, PULSE=100, PW=50, PWM=50, PWMR=45, SLEVEL=105, SPLIT=70, CUT=58, RES=60, ENV=30,
                    FD=50, FS=30, KEY=60, GLIDE=36, PORTA=1, DRIVE=30, DTYPE=1, DEC=60, SUS=90)),
    ('Acid', dict(SAW=127, SLEVEL=60, SOCT=1, SPLIT=40, CUT=44, RES=104, ENV=40, KEY=64, ACC=110, FD=50, FS=20,
                  GLIDE=50, PORTA=1, DRIVE=50, DTYPE=0, DPOS=1, TRANS=-12, DEC=50, SUS=40)),
    ('Distorted', dict(SAW=120, PULSE=90, PW=60, SLEVEL=115, SPLIT=90, CUT=62, RES=50, ENV=10, DRIVE=110, DTYPE=3,
                       CRUSH=0, TONE=100, SUS=120)),
    ('Deep House', dict(SWAVE=0, SAW=0, TRI=80, PULSE=30, PW=30, SLEVEL=118, EVEN=30, SPLIT=55, CUT=50, RES=30,
                        ENV=18, FD=60, FS=40, KEY=50, ATK=6, DEC=80, SUS=100, REL=40, GLIDE=20, PORTA=1)),
]


# how many of each mode (with the mode preset itself), and what its variations move (value ranges, absolute)
COUNT = {'Pure Sub': 12, 'Harmonic Sub': 14, '808': 16, 'Punchy Jungle': 18, 'Dark DnB': 18, 'Garage': 14,
         'Acid': 12, 'Distorted': 12, 'Deep House': 11}
VARY = {
    'Pure Sub': dict(SWAVE=(0, 1), SOCT=(1, 2), DEC=(60, 110), SUS=(90, 127), REL=(20, 50), PHRST=(1, 2),
                     GLIDE=(0, 40), PORTA=(0, 1), ATK=(0, 20)),
    'Harmonic Sub': dict(EVEN=(10, 110), ODD=(10, 100), SOCT=(1, 2), DEC=(60, 110), SUS=(90, 127), REL=(20, 50),
                         DRIVE=(0, 40), DTYPE=(0, 1), GLIDE=(0, 40)),
    '808': dict(PENV=(4, 24), PDEC=(30, 75), DEC=(85, 110), REL=(55, 90), DRIVE=(0, 80), DTYPE=(0, 2), ODD=(0, 50),
                EVEN=(0, 30), PUNCH=(20, 100), PTIME=(20, 80), GLIDE=(0, 60), CLICK=(0, 1)),
    'Punchy Jungle': dict(SAW=(0, 110), PULSE=(0, 110), PW=(0, 80), CUT=(40, 66), RES=(10, 80), ENV=(8, 40),
                          FD=(30, 70), FS=(0, 60), DRIVE=(20, 90), DTYPE=(0, 2), PUNCH=(30, 110), PENV=(0, 12),
                          PDEC=(20, 50), SPLIT=(40, 90), SWAVE=(0, 1)),
    'Dark DnB': dict(SAW=(60, 127), PULSE=(0, 100), PWM=(0, 90), PWMR=(20, 80), CUT=(36, 60), RES=(20, 80),
                     ENV=(0, 24), DRIVE=(40, 120), DTYPE=(0, 4), LDEPTH=(0, 20), LRATE=(20, 70), LSHAPE=(0, 2),
                     SPLIT=(60, 110), UOCT=(0, 1)),
    'Garage': dict(PULSE=(60, 127), PW=(20, 80), PWM=(20, 90), PWMR=(30, 70), CUT=(48, 70), RES=(30, 90),
                   ENV=(16, 44), FD=(36, 70), GLIDE=(20, 60), DRIVE=(0, 60), DTYPE=(0, 1), SWAVE=(0, 1), TRI=(0, 60)),
    'Acid': dict(SAW=(90, 127), PULSE=(0, 80), CUT=(34, 58), RES=(88, 118), ENV=(24, 56), FD=(36, 70), ACC=(80, 127),
                 GLIDE=(30, 70), DRIVE=(20, 90), DTYPE=(0, 2), DPOS=(0, 1)),
    'Distorted': dict(SAW=(70, 127), PULSE=(40, 127), PW=(20, 90), CUT=(50, 80), RES=(20, 80), DRIVE=(80, 127),
                      DTYPE=(1, 4), CRUSH=(0, 60), TONE=(80, 127), SPLIT=(70, 120), UOCT=(0, 1)),
    'Deep House': dict(TRI=(40, 110), PULSE=(0, 60), PW=(10, 60), SAW=(0, 40), EVEN=(0, 60), CUT=(40, 62),
                       RES=(10, 60), ENV=(8, 30), ATK=(0, 20), DEC=(70, 100), GLIDE=(0, 40), SWAVE=(0, 1)),
}
WORDS = {
    'Pure Sub': ['Deep', 'Low', 'Clean', 'Round', 'Warm', 'Floor', 'Under', 'Still', 'Soft', 'Black', 'Wide',
                 'Long', 'True', 'Dark'],
    'Harmonic Sub': ['Bright', 'Rich', 'Even', 'Odd', 'Phone', 'Laptop', 'Grit', 'Glass', 'Hollow', 'Stack',
                     'Edge', 'Thick', 'Plain', 'Rough', 'Fifth'],
    '808': ['Boom', 'Long', 'Short', 'Trap', 'Slide', 'Drop', 'Thud', 'Kick', 'Tight', 'Swing', 'Fat', 'Drive',
            'Knock', 'Room', 'Hard', 'Soft', 'Dirty'],
    'Punchy Jungle': ['Amen', 'Roller', 'Step', 'Rinse', 'Rude', 'Junglist', 'Dub', 'Tear', 'Bubble', 'Skank',
                      'Bad', 'Vibe', 'Ruff', 'Bounce', 'Steppa', 'Ragga', 'Lick', 'Hit', 'Pressure'],
    'Dark DnB': ['Reese', 'Neuro', 'Abyss', 'Tunnel', 'Warp', 'Shadow', 'Grind', 'Smog', 'Doom', 'Venom', 'Riot',
                 'Hollow', 'Iron', 'Crypt', 'Void', 'Storm', 'Tar', 'Rust', 'Dread'],
    'Garage': ['2 Step', 'Bumpy', 'Speed', 'Organ', 'Swing', 'Wobble', 'Shuffle', 'Skip', 'Vocal', 'Warp',
               'Bump', 'Dub', 'Flex', 'Slick', 'Roll'],
    'Acid': ['303', 'Squelch', 'Line', 'Acid', 'Rubber', 'Chirp', 'Bite', 'Slide', 'Wet', 'Pump', 'Snap', 'Twist',
             'Rave'],
    'Distorted': ['Fuzz', 'Crush', 'Fold', 'Rasp', 'Saw', 'Grime', 'Razor', 'Blown', 'Scrape', 'Burn', 'Mash',
                  'Clip', 'Shred'],
    'Deep House': ['Organ', 'Velvet', 'Moog', 'Smooth', 'Late', 'Club', 'Soul', 'Pluck', 'Mellow', 'Dusk', 'Jazz',
                   'Round'],
}
NOUN = {'Pure Sub': 'Sub', 'Harmonic Sub': 'Sub', '808': '808', 'Punchy Jungle': 'Bass', 'Dark DnB': 'Bass',
        'Garage': 'Bass', 'Acid': 'Line', 'Distorted': 'Bass', 'Deep House': 'Bass'}


def full(base, over):
    v = dict(base)
    v.update(over)
    for k, x in v.items():
        lo, hi = rng(k)
        assert lo <= x <= hi, (k, x)
    return v


def table():
    """[(name, values)]: INIT, then the modes (variations: make_presets.py)"""
    out = [('Init', full(INIT, {}))]
    for name, over in MODES:
        out.append((name, full(INIT, over)))
    return out
