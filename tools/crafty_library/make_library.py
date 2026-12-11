#!/usr/bin/env python3
# Twisted (TWP-F02): builds the CRAFTY preset library, deterministically: the same tree gives the same files.
#   python3 tools/crafty_library/make_library.py <tools bin dir (build.sh)> <out dir> [--cost] [--audition]
# For each category (recipes.py): candidates from its archetypes (seeded by category and index), each rendered with
# Crafty Synth's own engine and checked (validate.py); a candidate that fails a check, or sounds nearly the same as
# one already taken, is skipped for the next. The survivors are levelled (VOLUME) to the category's loudness,
# rendered and checked again. With --cost, each category's presets are measured on the emulated Cortex-M7
# (run_cost.sh) and any whose largest block costs more than the costliest factory preset's is replaced.
# Out: one bank file per category (<out>/Banks), manifest.json, report.txt and, with --audition, one MP3 per category
# (every preset, one note each) for listening review.
import json, os, random, struct, subprocess, sys, zlib
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from crlib import Tools, render, load, patch_name, SR
import recipes
import validate as V

BANK_MAGIC = b'TWCB'
BANK_VERSION = 1
HEADER_BYTES = 64
ENTRY_BYTES = 144
LIBRARY_ID_BASE = 0x54470000     # 'TG' + serial: the library's stable preset ids
DUP_DISTANCE = 2.0               # feature distance under which two presets count as the same sound
CANDIDATE_FACTOR = 4             # candidates tried per preset wanted, at most

UNPITCHED = {'fx_riser', 'fx_siren', 'fx_glitch', 'fx_drone', 'fx_metallic', 'fx_vinyl_lofi', 'neuro_growl',
             'neuro_fm_bite', 'neuro_reese_dist', 'pad_dark_atmos'}


# archetypes measured with another profile than their category's (short notes)
PROFILE_OF = {'garage_donk': 'shortbass', 'garage_bassline_house': 'shortbass', 'garage_organ_stab': 'stab'}


def seed_of(*parts):
    return zlib.crc32('/'.join(map(str, parts)).encode())


def sequence(archetypes, n):
    """the archetypes in weighted round robin, deterministic"""
    out = []
    while len(out) < n:
        for fn, w in archetypes:
            out.extend([fn] * w)
    return out[:n]


def make_name(short, noun, used, rng):
    adj = list(recipes.ADJECTIVES[short])
    rng.shuffle(adj)
    for a in adj:
        n = f"{a} {noun}"
        if len(n) <= 11 and n not in used:          # 11 characters and the terminator (cr_patch_check)
            return n
    for k in range(2, 100):
        n = f"{noun} {k}"
        if len(n) <= 11 and n not in used:          # 11 characters and the terminator (cr_patch_check)
            return n
    raise RuntimeError('no name')


def bank_bytes(name, bank_id, entries):
    body = b''
    for patch, pid, base, cat in entries:
        e = bytes(patch) + struct.pack('<IBBH8x', pid, base, cat, 0)
        assert len(e) == ENTRY_BYTES
        body += e
    h = struct.pack('<4sHHHHIHH32sI8x', BANK_MAGIC, BANK_VERSION, HEADER_BYTES, ENTRY_BYTES, len(entries), bank_id, 0, 0,
                    name.encode()[:31], zlib.crc32(body))    # the CRC-32 of the entries (CraftyBanks.cpp)
    assert len(h) == HEADER_BYTES
    return h + body


def level_patch(T, patch, measured, target, peak):
    k = 12 + T.id('VOLUME')
    v = patch[k]
    gain = target - measured
    gain = min(gain, V.PEAK_CEILING - 0.3 - peak)          # keep the peak under the ceiling
    nv = int(round(v * 10 ** (gain / 40.0)))               # VOLUME is a squared gain: 40 log10
    patch[k] = max(8, min(127, nv))
    return patch


def _factory_patches(bindir):
    d = open(os.path.join(bindir, 'factory.bin'), 'rb').read()
    return [d[i * 128:(i + 1) * 128] for i in range(len(d) // 128)]


def costs(patches, out_dir):
    """largest block of each patch, instructions on the emulated Cortex-M7 (run_cost.sh)"""
    os.makedirs(out_dir, exist_ok=True)
    pb = os.path.join(out_dir, 'cost_patches.bin')
    open(pb, 'wb').write(b''.join(bytes(p) for p in patches))
    res = os.path.join(out_dir, 'cost.txt')
    subprocess.run(['bash', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'run_cost.sh'), pb, '48', res],
                   check=True)
    import re
    return [int(m.group(1)) for m in re.finditer(r'largest (\d+) instructions', open(res).read())]


def main():
    bindir, out = sys.argv[1], sys.argv[2]
    audition = '--audition' in sys.argv
    with_cost = '--cost' in sys.argv
    budget = None
    if with_cost:
        budget = max(costs([T_factory for T_factory in _factory_patches(bindir)], os.path.join(out, 'work', 'factory')))
        print(f"CPU budget: the costliest factory preset's largest block, {budget} instructions", flush=True)
    T = Tools(bindir)
    os.makedirs(os.path.join(out, 'Banks'), exist_ok=True)
    work = os.path.join(out, 'work')
    manifest, report = [], []
    used_names = set()
    serial = 0
    for ci, (cat, short, quota, archetypes, note, profile) in enumerate(recipes.CATEGORIES):
        seq = sequence(archetypes, quota * CANDIDATE_FACTOR)
        # 1. candidates
        cands = []
        for k, fn in enumerate(seq):
            rng = random.Random(seed_of(short, k))
            b = recipes.Builder(T, rng)
            noun = fn(b)
            cands.append(dict(i=k, k=k, arch=fn.__name__, noun=noun, patch=b.b, orig=bytes(b.b), rng=rng,
                              profile=PROFILE_OF.get(fn.__name__, profile),
                              pitched=fn.__name__ not in UNPITCHED and b.get('SPREAD') < 64))
        # 2. render every candidate once
        d = os.path.join(work, short)
        render(T, [c['patch'] for c in cands],
               [(i, note, 100, V.HELD_BLOCKS, V.TOTAL_BLOCKS, f"c{i}.f32") for i in range(len(cands))], d)
        # 3. in order: skip faults levelling cannot fix and near-duplicates, level, render, check again; until the
        #    quota is met or the candidates run out
        excluded = set()
        for cost_round in range(6):
          reasons = {'cpu': len(excluded)} if excluded else {}
          final = []
          ptr = 0
          rnd = 0

          def skip(why):
              key = why.split(':')[0].split(' ')[0]
              reasons[key] = reasons.get(key, 0) + 1

          def is_dup(f, pool):
              return any(np.sqrt(np.mean((t['feat'] - f) ** 2)) < DUP_DISTANCE for t in pool)

          while len(final) < quota and ptr < len(cands):
              batch = []
              while len(batch) < quota - len(final) + 2 and ptr < len(cands):
                  c = cands[ptr]
                  ptr += 1
                  if c['k'] in excluded:
                      continue
                  c['patch'] = bytearray(c['orig'])   # level from the design, every round
                  prof = c['profile']
                  x = load(d, f"c{c['i']}.f32")
                  M0, fails = V.check(x, prof, note, c['pitched'])
                  hard = [r for r in fails if not r.startswith(V.FIXABLE)]
                  if hard:
                      skip(hard[0])
                      continue
                  f = V.features(x.mean(axis=1))
                  if is_dup(f, final + batch):
                      skip('near-duplicate')
                      continue
                  c['feat'] = f
                  level_patch(T, c['patch'], M0['level'], V.PROFILES[prof]['target'], M0['peak'])
                  batch.append(c)
              if not batch:
                  break
              rnd += 1
              dd = f"{d}_r{rnd}"
              render(T, [c['patch'] for c in batch],
                     [(i, note, 100, V.HELD_BLOCKS, V.TOTAL_BLOCKS, f"t{i}.f32") for i in range(len(batch))], dd)
              for i, c in enumerate(batch):
                  M, fails = V.check(load(dd, f"t{i}.f32"), c['profile'], note, c['pitched'])
                  if fails:
                      skip(fails[0])
                      continue
                  if len(final) < quota:
                      c['metrics'] = M
                      final.append(c)
          taken = final
          if not with_cost or not final:
              break
          big = [c for c, n in zip(final, costs([c['patch'] for c in final], d + '_cost')) if n > budget]
          if not big:
              break
          excluded.update(c['k'] for c in big)
        # 4. names, ids, the bank
        entries = []
        for idx, c in enumerate(final):
            nm = make_name(short, c['noun'], used_names, random.Random(seed_of('name', short, c['k'])))
            used_names.add(nm)
            c['patch'][0:12] = nm.encode().ljust(12, b'\0')
            serial += 1
            pid = LIBRARY_ID_BASE + serial
            entries.append((c['patch'], pid, 0, ci))
            manifest.append(dict(id=f"0x{pid:08X}", name=nm, category=cat, bank=f"{ci + 1:02d} {cat}.crbank",
                                 index=idx, archetype=c['arch'],
                                 metrics={k: (round(v, 2) if isinstance(v, float) else v) for k, v in c['metrics'].items()}))
        fn = os.path.join(out, 'Banks', f"{ci + 1:02d} {cat}.crbank")
        open(fn, 'wb').write(bank_bytes(cat, LIBRARY_ID_BASE + ci + 1, entries))
        line = (f"{cat}: {len(final)} of {quota} (candidates {len(cands)}, tried {ptr}); "
                f"skipped: {', '.join(f'{k} {v}' for k, v in sorted(reasons.items())) or 'none'}")
        report.append(line)
        print(line, flush=True)
        if audition and final:
            render(T, [c['patch'] for c in final],
                   [(i, note, 100, int(1.2 * SR / 128), int(2.0 * SR / 128), f"a{i}.f32") for i in range(len(final))],
                   d + '_aud')
            parts = [load(d + '_aud', f"a{i}.f32") for i in range(len(final))]
            gap = np.zeros((int(0.25 * SR), 2))
            mont = np.concatenate([np.concatenate([p, gap]) for p in parts]).astype(np.float32)
            raw = os.path.join(d + '_aud', 'montage.f32')
            mont.tofile(raw)
            os.makedirs(os.path.join(out, 'Audition'), exist_ok=True)
            subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-f', 'f32le', '-ar', str(SR), '-ac', '2', '-i', raw,
                            '-b:a', '128k', os.path.join(out, 'Audition', f"{ci + 1:02d} {cat}.mp3")], check=True)
    json.dump(manifest, open(os.path.join(out, 'manifest.json'), 'w'), indent=1)
    total = len(manifest)
    report.append(f"total: {total} presets")
    open(os.path.join(out, 'report.txt'), 'w').write('\n'.join(report) + '\n')
    print(f"total: {total} presets")


if __name__ == '__main__':
    main()
