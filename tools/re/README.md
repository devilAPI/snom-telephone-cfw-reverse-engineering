# `tools/re` — reverse-engineering helpers

These are the tools that produced [docs/re](../../docs/re/). They are
deliberately small and dependency-free where possible.

## Symbolize the stock kernel

```sh
tools/re/fw-symbolize.sh firmware/stock/snomD375-10.1.64.17-SIP-r.bin /tmp/snom-re
```

Output:

- `/tmp/snom-re/Image` — decompressed 2.6.27 ARM kernel (4.1 MB);
- `/tmp/snom-re/Image.kallsyms` — 24,037 lines, `<addr> <type> <name>`;
- `/tmp/snom-re/vmlinux.elf` — ELF with `.symtab`, load base `0xc0008000`.

The firmware image is decrypted with `tools/fw/fw-unpack.sh`; the key is
taken from `backups/*/firmware1.pub` (override with `FW_PUB=...`).

## Disassemble with symbols

`llvm-objdump` handles the generated ELF directly:

```sh
llvm-objdump -d --no-show-raw-insn \
    --disassemble-symbols=ethHw_Init,esw_cmd_register \
    /tmp/snom-re/vmlinux.elf
```

For a relocatable module (`*.ko`), use `llvm-objdump -dr` on the `.ko`; the
modules are not stripped, so function names come from their own `.symtab`.

## Decompile with Ghidra 12

Ghidra is installed at `/opt/ghidra` on this machine.

Whole module (small, full analysis):

```sh
/opt/ghidra/support/analyzeHeadless /tmp/gh proj \
  -import path/to/module.ko -processor ARM:LE:32:v6 \
  -scriptPath tools/re/ghidra -postScript DecompileAll.java
```

A few kernel functions (fast; no whole-program analysis):

```sh
/opt/ghidra/support/analyzeHeadless /tmp/gh proj \
  -import /tmp/snom-re/vmlinux.elf -processor ARM:LE:32:v6 -noanalysis \
  -scriptPath tools/re/ghidra -postScript DecompileAt.java \
  ApmHw_init ApmHw_ChEnable I2sHw_Init halaudio_ioctl amxr_ioctl
```

The scripts print to stdout with `INFO ... .java>` prefixes on the first
line of each message and raw continuation lines. A small extractor:

```sh
python3 - <<'PY' < ghidra.out > out.c
import re, sys
out=[]; cap=False
for l in sys.stdin:
    l=l.rstrip('\n')
    m=re.search(r'\.java> (.*)$', l)
    if m: cap=True; out.append(m.group(1)); continue
    if cap:
        if re.match(r'^(INFO|WARN|ERROR|DEBUG|TRACE)\s', l) or l.strip()==' (GhidraScript)':
            cap=False; continue
        out.append(l)
print('\n'.join(out))
PY
```

## Why the kernel ELF is needed

The stock kernel image has no `.symtab`, but it has `CONFIG_KALLSYMS`. The
kallsyms table uses compressed names and is located by structure, not by
section headers:

- the ascending `kallsyms_addresses[]` array;
- the symbol count right after it (with padding);
- the compressed names;
- 256-entry marker array;
- a token table + 256-entry index (`idx[0] == 0`, strictly increasing).

`extract-kallsyms.py` finds these heuristically and validates the result by
looking for known symbols (`esw_cmd_register`, `halaudio_write`, ...).

## Caveats

- Kallsyms addresses are link addresses (`0xc0008000` base). The physical
  load address is different (`0x0d000000` for the uImage boot path).
- Symbol *sizes* are not in kallsyms; the generated ELF marks every symbol
  size as 4. Ghidra disassembles from the entry point anyway, and
  `llvm-objdump --disassemble-symbols` prints until the next symbol.
- A few symbols are duplicated at the same address (aliases, ARM mapping
  symbols); this is normal.
