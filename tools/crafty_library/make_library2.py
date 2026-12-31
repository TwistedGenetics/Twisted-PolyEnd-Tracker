#!/usr/bin/env python3
# Twisted (TG-153): library banks 11 to 23, presets 513 to 2,048, deterministically. The first ten banks are read (their names and sounds
# are taken), never written.
#   python3 tools/crafty_library/make_library2.py <tools bin dir (build.sh)> <work dir> [bank numbers, e.g. 11,12]
#   python3 tools/crafty_library/make_library2.py <tools bin dir> <work dir> --write    names, ids and the bank files
# Differences from make_library.py: candidates are rendered as they are needed; a sound must differ from every sound of the library that
# is measured on the same note, not only from its own bank's; a second note, an octave up, must be sound too; and a soft note must be
# heard. Every preset's largest block is held against the costliest factory preset's on the emulated Cortex-M7, as before.
import json, os, pickle, random, struct, sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from crlib import Tools, render, load
import make_library as ML
import recipes as R1
import recipes2 as R2
import validate as V

HERE = os.path.dirname(os.path.abspath(__file__))
LIB = os.path.join(HERE, 'library')
NEAR = 2.0          # as the first library
SHORT_T = int(4.0 * 44100 / 128)


def old_patches():
    out = []
    for k, (cat, short, quota, _, note, _) in enumerate(R1.CATEGORIES):
        d = open(os.path.join(LIB, 'Banks', f'{k + 1:02d} {cat}.crbank'), 'rb').read()
        for i in range(struct.unpack_from('<H', d, 10)[0]):
            out.append((bytearray(d[64 + 144 * i:64 + 144 * i + 128]), note))
    return out


def near(f, pool):
    return len(pool) and np.sqrt(np.mean((np.asarray(pool) - f) ** 2, axis=1)).min() < NEAR


def feature_pool(T, work, note, own):
    """features of the first library's presets on this note"""
    path = os.path.join(work, f'old_{note}.npy')
    if not os.path.exists(path):
        ps = [p for p, n in old_patches() if n == note]
        d = os.path.join(work, f'old_{note}')
        render(T, ps, [(i, note, 100, V.HELD_BLOCKS, SHORT_T, f'o{i}.f32') for i in range(len(ps))], d)
        np.save(path, np.array([V.features(load(d, f'o{i}.f32').mean(axis=1)) for i in range(len(ps))]).reshape(len(ps), -1))
        for f in os.listdir(d):
            os.remove(os.path.join(d, f))
    return list(np.load(path))


def one_bank(T, work, number, budget):
    cat, short, quota, archetypes, note, profile = R2.CATEGORIES2[number - 11]
    pool = feature_pool(T, work, note, cat)
    for other in range(11, number):                       # the new banks before it, on the same note
        if R2.CATEGORIES2[other - 11][4] == note:
            p = os.path.join(work, f'bank{other}.pkl')
            pool += [c['feat'] for c in pickle.load(open(p, 'rb'))['final']] if os.path.exists(p) else []
    first = len(pool)
    seq = ML.sequence(archetypes, quota * 8)
    final, reasons, k = [], {}, 0

    def skip(why):
        key = why.split(':')[0].split(' ')[0]
        reasons[key] = reasons.get(key, 0) + 1

    while len(final) < quota and k < len(seq):
        batch = []
        for _ in range(min(48, 8 + (quota - len(final)) * 3 // 2)):
            if k >= len(seq):
                break
            fn = seq[k]
            b = R2.Builder(T, random.Random(ML.seed_of('v2', short, cat, k)))
            words = fn(b)
            batch.append(dict(k=k, arch=fn.__name__, words=words, patch=b.b, profile=R2.PROFILE2.get(fn.__name__, profile),
                              pitched=fn.__name__ not in R2.UNPITCHED2 and b.get('SPREAD') < 64))
            k += 1
        d = os.path.join(work, f'w{number}')
        render(T, [c['patch'] for c in batch], [(i, note, 100, V.HELD_BLOCKS, V.TOTAL_BLOCKS, f'c{i}.f32') for i in range(len(batch))], d)
        good = []
        for i, c in enumerate(batch):
            x = load(d, f'c{i}.f32')
            M, fails = V.check(x, c['profile'], note, c['pitched'])
            hard = [r for r in fails if not r.startswith(V.FIXABLE)]
            if hard:
                skip(hard[0])
                continue
            f = V.features(x.mean(axis=1))
            if near(f, pool):
                skip('near-duplicate')
                continue
            c['feat'] = f
            ML.level_patch(T, c['patch'], M['level'], V.PROFILES[c['profile']]['target'], M['peak'])
            pool.append(f)
            good.append(c)
        if not good:
            continue
        n = len(good)
        render(T, [c['patch'] for c in good],
               [(i, note, 100, V.HELD_BLOCKS, V.TOTAL_BLOCKS, f't{i}.f32') for i in range(n)]
               + [(i, note + 12, 100, V.HELD_BLOCKS, V.TOTAL_BLOCKS, f'u{i}.f32') for i in range(n)]
               + [(i, note, 40, V.HELD_BLOCKS, SHORT_T, f's{i}.f32') for i in range(n)], d)
        cost = ML.costs([c['patch'] for c in good], d + '_cost')
        for i, c in enumerate(good):
            M, fails = V.check(load(d, f't{i}.f32'), c['profile'], note, c['pitched'])
            hi = load(d, f'u{i}.f32')
            top = V.db(np.max(np.abs(hi)))
            soft = V.level(load(d, f's{i}.f32').mean(axis=1), c['profile'])
            if not fails and (not np.all(np.isfinite(hi)) or top > 0.0 or top < -40 or V.tail_time(hi.mean(axis=1)) is None):
                fails = ['octave']
            if not fails and soft < M['level'] - 40:
                fails = ['soft']
            if not fails and cost[i] > budget:
                fails = ['cpu']
            if fails or len(final) >= quota:
                pool[:] = [p for p in pool if p is not c['feat']]
                if fails:
                    skip(fails[0])
                continue
            c['metrics'] = dict(M, cost=cost[i], octave_peak=top)
            final.append(c)
        print(f'{number} {cat}: {len(final)} of {quota}, {k} tried, {reasons}', flush=True)
    for f in os.listdir(d):
        os.remove(os.path.join(d, f))
    pickle.dump(dict(final=final, tried=k, reasons=reasons), open(os.path.join(work, f'bank{number}.pkl'), 'wb'))


def name_for(c, short, used, rng):
    words = R2.WORDS[short].split()
    rng.shuffle(words)
    nouns = list(c['words'])
    rng.shuffle(nouns)
    for noun in nouns:
        for w in words:
            n = f'{w} {noun}'
            if len(n) <= 11 and n not in used and w != noun:
                return n
    for k in range(2, 1000):
        for noun in nouns:
            n = f'{noun} {k}'
            if len(n) <= 11 and n not in used:
                return n
    raise RuntimeError('no name')


def write(work):
    old = [p for p in json.load(open(os.path.join(LIB, 'manifest.json'))) if int(p['id'], 16) <= ML.LIBRARY_ID_BASE + 512]
    assert len(old) == 512
    manifest, used, serial = list(old), {p['name'] for p in old}, 512
    lines = [l for l in open(os.path.join(LIB, 'report.txt')).read().splitlines() if ' of ' in l][:10]
    for k, (cat, short, quota, _, note, _) in enumerate(R2.CATEGORIES2):
        got = pickle.load(open(os.path.join(work, f'bank{k + 11}.pkl'), 'rb'))
        assert len(got['final']) == quota, (cat, len(got['final']))
        entries = []
        for i, c in enumerate(got['final']):
            nm = name_for(c, short, used, random.Random(ML.seed_of('name2', short, c['k'])))
            used.add(nm)
            c['patch'][0:12] = nm.encode().ljust(12, b'\0')
            serial += 1
            entries.append((c['patch'], ML.LIBRARY_ID_BASE + serial, 0, k + 10))
            manifest.append(dict(id=f'0x{ML.LIBRARY_ID_BASE + serial:08X}', name=nm, category=cat, bank=f'{k + 11:02d} {cat}.crbank', index=i, archetype=c['arch'],
                                 metrics={a: (round(float(v), 2) if isinstance(v, float) else v) for a, v in c['metrics'].items()}))
        open(os.path.join(LIB, 'Banks', f'{k + 11:02d} {cat}.crbank'), 'wb').write(ML.bank_bytes(cat, ML.LIBRARY_ID_BASE + k + 11, entries))
        lines.append(f"{cat}: {quota} of {quota} (tried {got['tried']}); skipped: {', '.join(f'{a} {b}' for a, b in sorted(got['reasons'].items())) or 'none'}")
    json.dump(manifest, open(os.path.join(LIB, 'manifest.json'), 'w'), indent=1)
    open(os.path.join(LIB, 'report.txt'), 'w').write('\n'.join(lines + [f'total: {serial} presets']) + '\n')
    print(serial, 'presets')


if __name__ == '__main__':
    bindir, work = sys.argv[1:3]
    os.makedirs(work, exist_ok=True)
    if '--write' in sys.argv:
        write(work)
        sys.exit()
    T = Tools(bindir)
    bp = os.path.join(work, 'budget.txt')
    if not os.path.exists(bp):
        open(bp, 'w').write(str(max(ML.costs(ML._factory_patches(bindir), os.path.join(work, 'factory')))))
    for number in map(int, sys.argv[3].split(',')) if len(sys.argv) > 3 else range(11, 24):
        one_bank(T, work, number, int(open(bp).read()))
