#!/usr/bin/env python3
"""Twisted (Phase 2, TWP-F02): checks CRAFTY bank files (.crbank) as the firmware does (CraftyBanks.cpp), and more.

    bank_check.py FILE_OR_FOLDER...            check; exit 1 on any fault
    bank_check.py --write-crc FILE_OR_FOLDER   (re)write each bank's CRC-32, then check
    bank_check.py --wavetables=FOLDER FILE...  also find each preset's wavetable files in FOLDER (a card's
                                               Crafty/Wavetables): there and unchanged, or a fault

Checks: header (magic, version, sizes, count), file size, CRC-32 of the entries, each entry's patch (magic, version,
a terminated printable name, parameters 0..127, unused parameters 0, arp steps <= 16), base < 64, and ids: unique
across all the banks given, library ids (0x5447nnnn) in library banks (bank id 0x5447nnnn) and only there.
Version 2 (presets with wavetable files, TWP-074): also each file's path (inside the folder, terminated, nothing after
it), size and content mark.
"""
import os, struct, sys, zlib

HEADER = struct.Struct('<4sHHHHIHH32sI8x')
ENTRY_TAIL = struct.Struct('<IBBH8x')
HEADER_BYTES, PATCH_BYTES = 64, 128
ENTRY_BYTES = {1: 144, 2: 512}                              # by version
TABLE_REF = struct.Struct('<168sII8s')
CR_NP, CR_NP_MAX, CR_NSTEP, CR_NFACTORY = 82, 96, 16, 64
MAGIC, PATCH_MAGIC, PATCH_VER = b'TWCB', 0xC5, 2
LIBRARY_ID = 0x5447


def check_patch(p):
    name = p[0:12]
    if name[11] != 0:
        return 'name not terminated'
    if any(c and (c < 32 or c > 126) for c in name[:11]):
        return 'name not printable'
    params = p[12:12 + CR_NP_MAX]
    if any(v > 127 for v in params[:CR_NP]):
        return 'parameter above 127'
    if any(params[CR_NP:]):
        return 'unused parameter not 0'
    steps, magic, ver = p[108], p[109], p[110]
    if magic != PATCH_MAGIC or ver != PATCH_VER:
        return 'not a patch (magic/version)'
    if steps > CR_NSTEP:
        return 'arp steps above 16'
    if any(v > 127 for v in p[112:128]):
        return 'arp step above 127'
    return None


def file_mark(path):
    """as fileMark in CraftyBanks.cpp: the size, and the CRC-32 of all of it up to 8 KB, else of 16 spread blocks"""
    n = os.path.getsize(path)
    with open(path, 'rb') as f:
        if n <= 8192:
            return n, zlib.crc32(f.read())
        crc = 0
        for i in range(16):
            f.seek((n - 512) * i // 15)
            crc = zlib.crc32(f.read(512), crc)
        return n, crc


def check_ref(raw, tables):
    path, size, crc, pad = TABLE_REF.unpack(raw)
    if not any(raw):
        return None
    name, _, rest = path.partition(b'\0')
    if len(name) == len(path) or any(rest) or any(pad):
        return 'wavetable path not terminated or not clean'
    if not name or size == 0:
        return 'wavetable path or size missing'
    if name[:1] == b'/' or b'\\' in name or b'..' in name.split(b'/') or any(c < 32 for c in name):
        return 'wavetable path leaves the folder'
    if tables is None:
        return None
    text = name.decode('utf-8', 'replace')
    full = os.path.join(tables, text)
    if not os.path.isfile(full):
        return f'wavetable not found: {text}'
    if file_mark(full) != (size, crc):
        return f'wavetable is another file: {text}'
    return None


def check(path, ids, errors, tables=None):
    data = open(path, 'rb').read()
    where = os.path.basename(path)
    if len(data) < HEADER_BYTES:
        errors.append(f'{where}: shorter than a header')
        return 0
    magic, ver, hb, eb, count, bank_id, flags, _, name, crc = HEADER.unpack_from(data)
    if magic != MAGIC or hb != HEADER_BYTES or ENTRY_BYTES.get(ver) != eb or count > 1024:
        errors.append(f'{where}: not a CRAFTY bank (version 1 or 2)')
        return 0
    if len(data) != HEADER_BYTES + count * eb:
        errors.append(f'{where}: size {len(data)} for {count} entries')
        return 0
    body = data[HEADER_BYTES:]
    if zlib.crc32(body) != crc:
        errors.append(f'{where}: CRC {crc:08X}, entries give {zlib.crc32(body):08X}')
    library = bank_id >> 16 == LIBRARY_ID                   # the library's banks and presets have its ids
    for i in range(count):
        e = body[i * eb:(i + 1) * eb]
        for k in range(2 if ver == 2 else 0):
            fault = check_ref(e[144 + k * TABLE_REF.size:144 + (k + 1) * TABLE_REF.size], tables)
            if fault:
                errors.append(f'{where} #{i + 1}: Table {k + 1}: {fault}')
        bad = check_patch(e[:PATCH_BYTES])
        pid, base, cat, _ = ENTRY_TAIL.unpack_from(e, PATCH_BYTES)
        if bad:
            errors.append(f'{where} #{i + 1}: {bad}')
        if base >= CR_NFACTORY:
            errors.append(f'{where} #{i + 1}: base {base} is not a factory preset')
        if (pid >> 16 == LIBRARY_ID) != library:
            errors.append(f'{where} #{i + 1}: id {pid:08X} in the wrong kind of bank')
        if pid in ids:
            errors.append(f'{where} #{i + 1}: id {pid:08X} also in {ids[pid]}')
        ids[pid] = f'{where} #{i + 1}'
    return count


def write_crc(path):
    data = bytearray(open(path, 'rb').read())
    struct.pack_into('<I', data, 52, zlib.crc32(bytes(data[HEADER_BYTES:])))
    open(path, 'wb').write(bytes(data))


def main(argv):
    fix = '--write-crc' in argv
    tables = next((a.split('=', 1)[1] for a in argv if a.startswith('--wavetables=')), None)
    paths = []
    for a in (a for a in argv if not a.startswith('--')):
        if os.path.isdir(a):
            for root, _, files in os.walk(a):
                paths += [os.path.join(root, f) for f in sorted(files) if f.endswith('.crbank')]
        else:
            paths.append(a)
    if not paths:
        print(__doc__)
        return 2
    errors, ids, total = [], {}, 0
    for p in sorted(paths):
        if fix:
            write_crc(p)
        total += check(p, ids, errors, tables)
    for e in errors:
        print('FAULT', e)
    print(f'{len(paths)} banks, {total} presets, {len(errors)} faults')
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
