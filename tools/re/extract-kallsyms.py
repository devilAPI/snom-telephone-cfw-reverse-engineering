#!/usr/bin/env python3
"""
Recover the kallsyms symbol table from a raw ARM Linux 2.6.27 kernel Image.

The stock D375 kernel is decompressed from boot/uImage (see fw-symbolize.sh).
CONFIG_KALLSYMS keeps:
    kallsyms_addresses[]  (u32, ascending link addresses)
    kallsyms_num_syms
    kallsyms_names[]      (compressed: len, then token indexes)
    kallsyms_markers[]    (every 256th name offset)
    kallsyms_token_table[] (256 NUL-terminated tokens)
    kallsyms_token_index[] (256 u16 offsets into the table)

The layout is found heuristically: the ascending address array, then the
symbol count, then the names, then the token table validated by its index
array. Output is one line per symbol: "<hex addr> <type> <name>".

Usage: extract-kallsyms.py Image > Image.kallsyms
"""
import re
import struct
import sys


def u16(d, o):
    return struct.unpack_from('<H', d, o)[0]


def u32(d, o):
    return struct.unpack_from('<I', d, o)[0]


def find_token_tables(d, n, limit=16):
    """Yield (token_table_off, token_index_off, tokens) candidates.

    Find the 256-entry u16 index first: it starts at 0 and is strictly
    increasing with small steps. That is a cheap filter; only then try the
    possible token-table lengths before it.
    """
    found = 0
    for q in range(0, n - 512, 2):
        if u16(d, q) != 0:
            continue
        idx = [u16(d, q + 2 * i) for i in range(256)]
        ok = True
        for i in range(255):
            if not (0 < idx[i + 1] - idx[i] <= 64):
                ok = False
                break
        if not ok:
            continue
        # The token table ends at q. Try its length; token i must start at a
        # string boundary and the concatenation must exactly fill it.
        for length in range(idx[255] + 1, min(idx[255] + 96, q)):
            ts = q - length
            if ts < 0 or d[q - 1] != 0:
                continue
            toks = []
            good = True
            for i in range(256):
                p = ts + idx[i]
                if p >= q or (p > ts and d[p - 1] != 0):
                    good = False
                    break
                e = d.find(b'\x00', p, q)
                if e < 0:
                    good = False
                    break
                tok = d[p:e]
                if any(c < 0x20 or c > 0x7e for c in tok):
                    good = False
                    break
                toks.append(tok)
            # A real token table is 1-4 KB of text, not 256 empty strings.
            if good and sum(len(t) for t in toks) > 500 and \
                    sum(1 for t in toks if not t) < 32:
                yield ts, q, toks
                found += 1
                if found >= limit:
                    return


def find_addresses(d, n):
    best = None
    i = 0
    while i < n - 4 * 64:
        v = u32(d, i)
        if 0xc0000000 <= v < 0xc2000000:
            j = i + 4
            run = 1
            prev = v
            while j < n - 4:
                w = u32(d, j)
                if prev <= w < 0xc2000000:
                    run += 1
                    prev = w
                    j += 4
                else:
                    break
            if best is None or run > best[1]:
                best = (i, run)
            i = max(j, i + 4)
        else:
            i += 4
    return best


def main():
    if len(sys.argv) != 2:
        sys.exit('usage: extract-kallsyms.py <Image>')
    d = open(sys.argv[1], 'rb').read()
    n = len(d)

    addr_off, run = find_addresses(d, n)
    # The count sits in the 64 bytes after the address array.
    numpos = None
    for off in range(addr_off + run * 4 - 8, addr_off + run * 4 + 64, 4):
        if u32(d, off) == run:
            numpos = off
            break
    if numpos is None:
        sys.exit('kallsyms_num_syms not found')

    cnt = run
    for names_off in (numpos + 4, (numpos + 4 + 3) & ~3, numpos + 16,
                      (numpos + 16 + 3) & ~3):
        p = names_off
        raw = []
        ok = True
        try:
            for _ in range(cnt):
                ln = d[p]
                p += 1
                if ln == 0 or ln > 96:
                    ok = False
                    break
                raw.append(d[p:p + ln])
                p += ln
        except IndexError:
            ok = False
        if not ok:
            continue
        for _ts, _q, toks in find_token_tables(d, n):
            try:
                out = [b''.join(toks[b] for b in nm).decode('latin1') for nm in raw]
            except IndexError:
                continue
            score = sum(1 for s in out[1:]
                        if re.match(r'^[A-Za-z_$.][A-Za-z0-9_$.]*$', s))
            if score < cnt * 0.9:
                continue
            if not any(s[1:] in ('esw_cmd_register', 'ethHw_get64', 'halaudio_write')
                       for s in out):
                continue
            for k, s in enumerate(out):
                print('%08x %s %s' % (u32(d, addr_off + k * 4), s[0], s[1:]))
            return

    sys.exit('kallsyms names could not be decoded')


if __name__ == '__main__':
    main()
