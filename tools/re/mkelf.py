#!/usr/bin/env python3
"""
Build a symbolized ELF32-relocatable-less ARM image from a raw kernel Image
plus the kallsyms output of extract-kallsyms.py.

Ghidra and llvm-objdump can then use real function names when analysing a
kernel image that has no ELF symbol table of its own.

Usage: mkelf.py Image Image.kallsyms vmlinux.elf [base]
"""
import struct
import sys

img, ks, out = sys.argv[1], sys.argv[2], sys.argv[3]
BASE = int(sys.argv[4], 0) if len(sys.argv) > 4 else 0xc0008000

data = open(img, 'rb').read()
syms = []
for line in open(ks):
    parts = line.split(None, 2)
    if len(parts) != 3:
        continue
    a, t, name = int(parts[0], 16), parts[1], parts[2].strip()
    if name:
        syms.append((a, t, name))

e_ident = b'\x7fELF' + bytes([1, 1, 1, 0]) + b'\x00' * 8
ehsize, phentsize, shentsize = 52, 32, 40
text_off = ehsize
text_size = len(data)
shstr = b'\x00.text\x00.shstrtab\x00.strtab\x00.symtab\x00'
shstr_off = text_off + text_size
strtab = bytearray(b'\x00')
name_offs = {}
for a, t, name in syms:
    name_offs[(a, name)] = len(strtab)
    strtab += name.encode() + b'\x00'
strtab_off = shstr_off + len(shstr)
strtab_size = len(strtab)
symtab_off = (strtab_off + strtab_size + 3) & ~3
symtab = bytearray(16)
for a, t, name in syms:
    typ = 2 if t in 'TtWw' else (1 if t in 'rRdDbB' else 0)
    symtab += struct.pack('<IIIBBH', name_offs[(a, name)], a, 4,
                          (1 << 4) | typ, 0, 1)
symtab_size = len(symtab)
shoff = (symtab_off + symtab_size + 3) & ~3
nsec = 5

ehdr = e_ident + struct.pack('<HHIIIIIHHHHHH',
                             2, 40, 1, BASE, 0, shoff, 0, ehsize, phentsize,
                             0, shentsize, nsec, 2)


def sh(name, typ, flags, addr, off, size, link=0, info=0, align=4, entsize=0):
    return struct.pack('<IIIIIIIIII', name, typ, flags, addr, off, size,
                       link, info, align, entsize)


shdrs = b''.join([
    sh(0, 0, 0, 0, 0, 0),
    sh(1, 1, 0x6, BASE, text_off, text_size, 0, 0, 4, 0),
    sh(7, 3, 0, 0, shstr_off, len(shstr)),
    sh(17, 3, 0, 0, strtab_off, strtab_size),
    sh(25, 2, 0, 0, symtab_off, symtab_size, 3, 1, 4, 16),
])
blob = bytearray(ehdr) + data + shstr + strtab
blob += b'\x00' * (symtab_off - len(blob))
blob += symtab
blob += b'\x00' * (shoff - len(blob))
blob += shdrs
open(out, 'wb').write(blob)
print('wrote %s (%d bytes, %d symbols)' % (out, len(blob), len(syms)))
