#!/usr/bin/env python3
"""Assemble luma/titles/00040000001B8700/code.ips.

The payload window (the dead splash/achievement code from SEAM_SplashLoader_payloadBase up to PAYLOAD_END) is cleared
and receives the splash loader, the bootstrap, the Old 3DS startup routine and the external loader bridge header.
Branches from game code into the payloads are encoded from the payload ELFs' symbols; the remaining static patches
come from patches/static_patches.tsv.
"""
import argparse
import re
import struct
import sys

from elftools.elf.elffile import ELFFile

VA_BASE = 0x100000
PAYLOAD_END = 0x462749  # end of the shipped payload window (SEAM_SplashLoader_payloadBase + 19545)
LOADER_MAGIC, LOADER_ABI, LOADER_BRIDGE_SIZE, LOADER_THUNK_OFFSET, LOADER_THUNK_BYTES = 0x4C45754E, 2, 36, 0x28, 0x40


def load_seams(path):
    seams = {}
    for m in re.finditer(r'#define (SEAM_\w+) 0x([0-9A-Fa-f]+)u', open(path).read()):
        seams[m.group(1)] = int(m.group(2), 16)
    return seams


def resolve(site, seams):
    m = re.fullmatch(r'(SEAM_\w+)(?:\+(\d+))?', site)
    if m:
        if m.group(1) not in seams:
            sys.exit(f'unknown seam {m.group(1)}')
        return seams[m.group(1)] + int(m.group(2) or 0)
    return int(site, 0)


def rows(path):
    for line in open(path, encoding='utf-8'):
        line = line.rstrip('\n')
        if line and not line.startswith('#'):
            yield line.split('\t')


def load_payload(path):
    """Loadable sections of a payload ELF: [(name, address, bytes)] (NOBITS sections have no bytes) and symbols."""
    with open(path, 'rb') as f:
        elf = ELFFile(f)
        sections = [(s.name, s['sh_addr'], b'' if s['sh_type'] == 'SHT_NOBITS' else bytes(s.data()), s['sh_size'])
                    for s in elf.iter_sections() if s['sh_flags'] & 2 and s['sh_size']]
        symbols = {s.name: s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols() if s.name}
        return sections, symbols


def branch(site, target, link):
    delta = target - (site + 8)
    if delta & 3 or not -(1 << 25) <= delta < (1 << 25):
        sys.exit(f'branch from {site:#x} to {target:#x} out of range')
    return struct.pack('<I', (0xEB if link else 0xEA) << 24 | (delta >> 2) & 0xFFFFFF)


class Image:
    def __init__(self, base_code, keep=(0, 0)):
        self.base = base_code
        self.keep = keep  # range written whole even where it matches the base (keeps records contiguous)
        self.writes = {}

    def put(self, va, data, what):
        for i, b in enumerate(data):
            prev = self.writes.get(va + i)
            if prev is not None and prev[1] != what and prev[0] != b:
                sys.exit(f'{what} overlaps {prev[1]} at {va + i:#x}')
            self.writes[va + i] = (b, what)

    def records(self):
        addrs = sorted(a for a, (b, _) in self.writes.items()
                       if self.base is None or self.keep[0] <= a < self.keep[1] or self.base[a - VA_BASE] != b)
        out, start, buf = [], None, bytearray()
        for a in addrs:
            if start is not None and a == start + len(buf) and len(buf) < 0xFFFF:
                buf.append(self.writes[a][0])
                continue
            if start is not None:
                out.append((start, bytes(buf)))
            start, buf = a, bytearray([self.writes[a][0]])
        if start is not None:
            out.append((start, bytes(buf)))
        return out


def write_ips(path, records):
    with open(path, 'wb') as f:
        f.write(b'PATCH')
        for va, data in records:
            off = va - VA_BASE
            if off == 0x454F46:  # would read as "EOF"
                sys.exit('record at the IPS EOF offset; widen it by one byte')
            f.write(struct.pack('>I', off)[1:] + struct.pack('>H', len(data)) + data)
        f.write(b'EOF')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--seams', required=True)
    ap.add_argument('--static', required=True)
    ap.add_argument('--branches', required=True)
    ap.add_argument('--payload', action='append', default=[], help='ELF:limit_seam_or_va')
    ap.add_argument('--base-code', help='decrypted update code.bin; verifies originals and drops no-op bytes')
    ap.add_argument('-o', '--out', required=True)
    a = ap.parse_args()

    seams = load_seams(a.seams)
    base = open(a.base_code, 'rb').read() if a.base_code else None
    window = seams['SEAM_SplashLoader_payloadBase']
    img = Image(base, (window, PAYLOAD_END))
    img.put(window, bytes(PAYLOAD_END - window), 'payload window')

    symbols = {}
    cave = (seams['SEAM_Old3DS_caveBase'], seams['SEAM_Old3DS_caveEnd'])
    for spec in a.payload:
        path, limit = spec.rsplit(':', 1)
        sections, syms = load_payload(path)
        end = resolve(limit, seams)
        for name, start, data, size in sections:
            if cave[0] <= start < cave[1]:
                lo, hi = cave
            else:
                lo, hi = window, end
            if start < lo or start + size > hi:
                sys.exit(f'{path} {name}: {start:#x}+{size:#x} does not fit in {lo:#x}..{hi:#x}')
            img.writes.update({start + i: (b, path) for i, b in enumerate(data)})
            print(f'{path} {name}: {start:#x}..{start + size:#x} ({hi - start - size} bytes free)')
        symbols.update(syms)

    bridge = seams['SEAM_ExternalLoader_bridge']
    header = struct.pack('<5I', LOADER_MAGIC, LOADER_ABI, LOADER_BRIDGE_SIZE, bridge + LOADER_THUNK_OFFSET,
                         LOADER_THUNK_BYTES)
    img.writes.update({bridge + i: (b, 'loader bridge') for i, b in enumerate(header)})

    for site, kind, target in rows(a.branches):
        va = resolve(site, seams)
        if target not in symbols:
            sys.exit(f'branch target {target} not found in payloads')
        img.put(va, branch(va, symbols[target], kind == 'bl'), f'branch {site}')

    for site, original, patched in rows(a.static):
        va = resolve(site, seams)
        original, patched = bytes.fromhex(original), bytes.fromhex(patched)
        if len(original) != len(patched):
            sys.exit(f'{site}: original and patched lengths differ')
        if base is not None and base[va - VA_BASE:va - VA_BASE + len(original)] != original:
            sys.exit(f'{site}: original bytes do not match the base code.bin')
        if window <= va < PAYLOAD_END:
            sys.exit(f'{site}: static patch inside the payload window')
        img.put(va, patched, site)

    records = img.records()
    write_ips(a.out, records)
    print(f'{a.out}: {len(records)} records, {sum(len(d) for _, d in records)} bytes')


if __name__ == '__main__':
    main()
