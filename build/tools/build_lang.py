#!/usr/bin/env python3
"""Merge NuMC3DS message tables into the game's .blang files.

blang: u32 count | count x {u32 key hash, u32 text offset} sorted by hash | u32 text bytes | NUL-terminated texts.
Keys hash with Jenkins one-at-a-time over the lower-cased key (the game's localization lookup).
Sources, later ones winning: romfs/loc/<lang>-pocket.blang, build/recovered/loc/<lang>.tsv (hash-keyed),
every <lang>.tsv message table in the tree.
"""
import argparse
import glob
import os
import re
import struct
import sys


def key_hash(key):
    h = 0
    for c in key.encode('utf-8'):
        if 65 <= c <= 90:
            c += 32
        if c >= 128:
            c -= 256
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


def read_blang(path):
    d = open(path, 'rb').read()
    n = struct.unpack_from('<I', d)[0]
    blob = d[4 + 8 * n + 4:]
    out = {}
    for i in range(n):
        h, off = struct.unpack_from('<II', d, 4 + 8 * i)
        out[h] = blob[off:blob.index(b'\0', off)]
    return out


def write_blang(path, entries):
    table, blob = bytearray(), bytearray()
    for h in sorted(entries):
        table += struct.pack('<II', h, len(blob))
        blob += entries[h] + b'\0'
    with open(path, 'wb') as f:
        f.write(struct.pack('<I', len(entries)) + table + struct.pack('<I', len(blob)) + blob)


def read_tsv(path, hashed=False):
    out = {}
    for line in open(path, encoding='utf-8'):
        line = line.rstrip('\n')
        if not line or (line.startswith('#') and not hashed) or '\t' not in line:
            continue
        key, text = line.split('\t', 1)
        if hashed:
            try:
                out[int(key[1:], 16)] = text.encode('utf-8')
            except ValueError:
                continue
        else:
            # Bedrock .lang convention: '#' after whitespace starts a comment
            comment = re.search(r'\s#', text)
            if comment:
                text = text[:comment.start()]
            out[key_hash(key)] = text.rstrip().encode('utf-8')
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--src', required=True, help='source tree root')
    ap.add_argument('--out', required=True, help='output loc directory')
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    tables = [p for p in glob.glob(os.path.join(a.src, '**', '*.tsv'), recursive=True)
              if os.sep + 'build' + os.sep not in p[len(a.src):]]
    for blang in sorted(glob.glob(os.path.join(a.src, 'romfs', 'loc', '*-pocket.blang'))):
        name = os.path.basename(blang)
        lang = name.split('-')[0]
        entries = read_blang(blang)
        recovered = os.path.join(a.src, 'build', 'recovered', 'loc', lang + '.tsv')
        if os.path.exists(recovered):
            entries.update(read_tsv(recovered, hashed=True))
        merged = 0
        for t in tables:
            if os.path.basename(t) == lang + '.tsv':
                rows = read_tsv(t)
                entries.update(rows)
                merged += len(rows)
        write_blang(os.path.join(a.out, name), entries)
        print(f'{name}: {len(entries)} entries ({merged} from message tables)')


if __name__ == '__main__':
    sys.exit(main())
