#!/usr/bin/env bash
# Symbolize the stock 2.6.27 kernel of a snom firmware image.
#
#   tools/re/fw-symbolize.sh firmware/stock/snomD375-10.1.64.17-SIP-r.bin [outdir]
#
# Produces:
#   <outdir>/uImage            stock boot/uImage from the rootfs
#   <outdir>/Image             decompressed ARM kernel Image
#   <outdir>/Image.kallsyms    "<addr> <type> <name>", 24k symbols
#   <outdir>/vmlinux.elf       ELF with a .symtab, for Ghidra/llvm-objdump
#
# Needs: openssl, tar/gzip, python3. The firmware key is read from
# backups/*/firmware1.pub (or pass FW_PUB=...).
set -euo pipefail

IN=${1:?usage: fw-symbolize.sh <firmware.bin> [outdir]}
OUT=${2:-/tmp/snom-re}
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
PUB=${FW_PUB:-$(ls "$ROOT"/backups/*/firmware1.pub 2>/dev/null | head -1)}

mkdir -p "$OUT"
if [ ! -f "$OUT/Image" ]; then
  if [ ! -f "$OUT/uImage" ]; then
    [ -n "${PUB:-}" ] || { echo "no firmware1.pub found; set FW_PUB" >&2; exit 1; }
    tmp=$(mktemp -d)
    trap 'rm -rf "$tmp"' EXIT
    "$ROOT/tools/fw/fw-unpack.sh" "$IN" "$PUB" "$tmp/rootfs" >/dev/null
    cp "$tmp/rootfs/boot/uImage" "$OUT/uImage"
  fi
  python3 - "$OUT/uImage" "$OUT/Image" <<'PY'
import sys, zlib
src, dst = sys.argv[1], sys.argv[2]
d = open(src, 'rb').read()[64:]           # skip the 64-byte uImage header
for i in range(len(d) - 3):
    if d[i:i+3] != b'\x1f\x8b\x08':
        continue
    try:
        out = zlib.decompressobj(31).decompress(d[i:])
    except Exception:
        continue
    if len(out) > 1_000_000:
        open(dst, 'wb').write(out)
        print('decompressed %d bytes' % len(out))
        sys.exit(0)
sys.exit('gzip payload not found in uImage')
PY
fi

if [ ! -f "$OUT/Image.kallsyms" ]; then
  python3 "$ROOT/tools/re/extract-kallsyms.py" "$OUT/Image" > "$OUT/Image.kallsyms"
  echo "symbols: $(wc -l < "$OUT/Image.kallsyms")"
fi
python3 "$ROOT/tools/re/mkelf.py" "$OUT/Image" "$OUT/Image.kallsyms" "$OUT/vmlinux.elf"
echo "done: $OUT/vmlinux.elf"
