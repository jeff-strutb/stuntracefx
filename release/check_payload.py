#!/usr/bin/env python3
"""check_payload.py: prove that a download carries none of the cartridge's data.

    check_payload.py ROM MANIFEST PACK PATH...

Takes the ROM's data (MANIFEST, the game's tools/assets.csv: every range of it the converters read) and the game's own
form of it (PACK, srfxdata.bin) in windows of 32 bytes, keeps those with enough different bytes to mean anything, and
looks for each at every place in every file of each PATH: folders are gone through, and zips (an .apk) are looked into. A
window of plain text is counted and does not fail.

It also fails on the name of the home folder of whoever builds it.
"""
import csv
import io
import os
import struct
import sys
import zipfile

WIN = 32
STEP = 64


def counts(w):
    """numbers of 8 or 16 bits that go up or down by one each, as any program's lists do"""
    rows = [list(w)] + [struct.unpack_from('%s%dH' % (e, (WIN - at) // 2), w, at) for at in (0, 1) for e in '<>']
    return any(len({b - a for a, b in zip(n, n[1:])}) == 1 for n in rows)


def windows(data, start, end, name, into):
    for o in range(start, end - WIN + 1, STEP):
        w = data[o:o + WIN]
        if len(set(w)) >= 12 and not counts(w):
            into.setdefault(w, '%s 0x%X' % (name, o))


def files(path):
    if os.path.isdir(path):
        for d, _, names in sorted(os.walk(path)):
            for n in sorted(names):
                yield from files(os.path.join(d, n))
        return
    body = open(path, 'rb').read()
    yield path, body
    if body[:4] == b'PK\3\4':
        with zipfile.ZipFile(io.BytesIO(body)) as z:
            for n in z.namelist():
                yield path + '!' + n, z.read(n)


def is_text(w):
    return all(32 <= b < 127 or b in (0, 9, 10, 13) for b in w)


def main():
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    look = {}
    rom = open(sys.argv[1], 'rb').read()
    if len(rom) & 0x200:
        rom = rom[0x200:]                       # a copier's header
    for r in csv.DictReader(open(sys.argv[2])):
        windows(rom, int(r['start'], 16), int(r['end'], 16), 'the ROM at', look)
    pack = open(sys.argv[3], 'rb').read()
    windows(pack, 0, len(pack), 'srfxdata.bin at', look)
    heads = {w[:8] for w in look}               # (most places are done with after 8 bytes)
    home = os.path.expanduser('~').encode()
    bad = count = 0
    for path in sys.argv[4:]:
        for name, body in files(path):
            hits = text = 0
            for i in range(len(body) - WIN + 1):
                if body[i:i + 8] in heads and body[i:i + WIN] in look:
                    w = body[i:i + WIN]
                    if is_text(w):
                        text += 1
                        continue
                    hits += 1
                    if hits <= 5:
                        print('%s: at 0x%X, %s' % (name, i, look[w]))
            if hits or text:
                print('%s: %d windows of the game\'s data (and %d of text)' % (name, hits, text))
            if home in body:
                print('%s: names the folder %s' % (name, home.decode()))
                hits += 1
            bad += hits
            count += 1
    if bad:
        sys.exit('check_payload: the download holds what it must not')
    print('check_payload: %d files hold none of %d windows of the game\'s data' % (count, len(look)))


if __name__ == '__main__':
    main()
