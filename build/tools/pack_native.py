#!/usr/bin/env python3
"""Pack a core ELF linked at 0 (core.ld, -Wl,-q) into numc3ds/native.bin.

Layout: NuMC3DS_ModuleHeader | image | sorted u32 relocation offsets | zero pad
to the file size the bootstrap expects (NUMC3DS_NATIVE_FILE_SIZE).
"""
import argparse
import struct
import sys

from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection

MAGIC = 0x434D754E  # 'NuMC'
FORMAT_VERSION = 1
HOST_ABI = 1
HEADER_SIZE = 0x28
IMAGE_SECTIONS = ('.native', '.ARM.extab', '.ARM.exidx')
R_ARM_ABS32, R_ARM_TARGET1, R_ARM_TARGET2 = 2, 38, 41
ABSOLUTE = {R_ARM_ABS32, R_ARM_TARGET1}
PC_RELATIVE = {0, 28, 29, 42, 3, R_ARM_TARGET2}  # NONE, CALL, JUMP24, PREL31, REL32, TARGET2 (=rel)
SHN_ABS = 'SHN_ABS'


def image_bytes(elf):
    secs = [elf.get_section_by_name(n) for n in IMAGE_SECTIONS]
    secs = [s for s in secs if s is not None and s['sh_size']]
    end = max(s['sh_addr'] + s['sh_size'] for s in secs)
    img = bytearray(end)
    for s in secs:
        if s['sh_type'] != 'SHT_NOBITS':
            img[s['sh_addr']:s['sh_addr'] + s['sh_size']] = s.data()
    return img


def relocations(elf, image_size):
    symtab = elf.get_section_by_name('.symtab')
    offsets = set()
    for sec in elf.iter_sections():
        if not isinstance(sec, RelocationSection):
            continue
        target = elf.get_section(sec['sh_info'])
        if target.name not in IMAGE_SECTIONS:
            continue
        for rel in sec.iter_relocations():
            kind = rel['r_info_type']
            sym = symtab.get_symbol(rel['r_info_sym'])
            absolute_symbol = sym['st_shndx'] == SHN_ABS
            if kind in ABSOLUTE:
                if absolute_symbol:
                    continue  # fixed game address, must not move
                if sym['st_shndx'] == 'SHN_UNDEF':
                    continue  # unresolved weak reference: stays null
                offsets.add(rel['r_offset'])
            elif kind in PC_RELATIVE:
                if absolute_symbol and kind in (28, 29):
                    sys.exit(f'pc-relative branch to fixed address {sym.name} at {rel["r_offset"]:#x}')
            else:
                sys.exit(f'unsupported relocation type {kind} at {rel["r_offset"]:#x} ({sym.name})')
    out = sorted(offsets)
    for off in out:
        if off & 3 or off > image_size - 4:
            sys.exit(f'bad relocation offset {off:#x}')
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('elf')
    ap.add_argument('out')
    ap.add_argument('--file-size', type=lambda v: int(v, 0), default=0,
                    help='exact output size (NUMC3DS_NATIVE_FILE_SIZE); 0 = round up to 4 KiB')
    ap.add_argument('--print-size', action='store_true')
    ap.add_argument('--slack', type=lambda v: int(v, 0), default=0, help='extra bytes reserved after the relocations')
    a = ap.parse_args()

    with open(a.elf, 'rb') as f:
        elf = ELFFile(f)
        entry = elf.header['e_entry']
        img = image_bytes(elf)
        relocs = relocations(elf, len(img))
    while len(img) & 3:
        img.append(0)
    for off in relocs:
        if struct.unpack_from('<I', img, off)[0] > len(img):
            sys.exit(f'relocated word at {off:#x} points outside the image')
    reloc_off = HEADER_SIZE + len(img)
    body = struct.pack('<10I', MAGIC, FORMAT_VERSION, HEADER_SIZE, HOST_ABI, HEADER_SIZE, len(img), entry,
                       reloc_off, len(relocs), 0) + bytes(img) + struct.pack(f'<{len(relocs)}I', *relocs)
    needed = (len(body) + a.slack + 0xFFF) & ~0xFFF
    if a.print_size:
        print(hex(needed))
        return
    size = a.file_size or needed
    if size < len(body):
        sys.exit(f'native.bin needs {len(body):#x} bytes, file size is {size:#x}')
    with open(a.out, 'wb') as f:
        f.write(body + bytes(size - len(body)))
    print(f'{a.out}: image {len(img):#x}, {len(relocs)} relocations, file {size:#x}')


if __name__ == '__main__':
    main()
