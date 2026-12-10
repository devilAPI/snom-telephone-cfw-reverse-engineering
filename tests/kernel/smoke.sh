#!/usr/bin/env bash
# Boot the 6.18 kernel with a tiny rootfs and check the new platform drivers.
#
#   tests/kernel/smoke.sh
#
# Checks the console, /proc/fb (snom-lcd), /dev/fb0 writes and
# /proc/bus/input/devices (snom keypad).  This does not need the 162 MB CFW
# rootfs and finishes in a few seconds after the kernel is built.
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
KVER=${KVER:-6.18.67}
OUT=$ROOT/out/kernel/$KVER
WORK=$ROOT/.work/kernel-smoke
LOG=$ROOT/.work/kernel-smoke.log

if [ ! -f "$OUT/uImage" ]; then
    "$ROOT/tools/kernel/build-kernel.sh"
fi

rm -rf "$WORK"
mkdir -p "$WORK"/{bin,lib,proc,sys,dev,tmp}
cp "$ROOT/rootfs/d375/bin/busybox" "$WORK/bin/"
for lib in ld-2.19.so ld-linux.so.3 libc-2.19.so libc.so.6 libm-2.19.so libm.so.6; do
    cp -a "$ROOT/rootfs/d375/lib/$lib" "$WORK/lib/" 2>/dev/null || true
done
for applet in sh ash mount echo uname cat head sleep grep ls poweroff; do
    ln -sf busybox "$WORK/bin/$applet"
done

cat > "$WORK/init" <<'EOF'
#!/bin/busybox ash
mount -t devtmpfs dev /dev 2>/dev/null
mount -t proc proc /proc 2>/dev/null
mount -t sysfs sys /sys 2>/dev/null
echo "SMOKE: kernel $(uname -r)"
grep -q snom-lcd /proc/fb && echo "SMOKE: fb ok" || echo "SMOKE: fb missing"
head -c 522240 /dev/urandom > /dev/fb0 && echo "SMOKE: fb write ok"
grep -q "snom keypad" /proc/bus/input/devices \
    && echo "SMOKE: keypad ok" || echo "SMOKE: keypad missing"
echo "SMOKE: done"
sleep 5
poweroff -f
EOF
chmod 755 "$WORK/init"

"$ROOT/tools/kernel/mkinitramfs.sh" "$WORK" "$WORK/initramfs.cpio.gz" >/dev/null

set +e
timeout 45 "$ROOT/tools/kernel/run-kernel.sh" \
    --initrd "$WORK/initramfs.cpio.gz" --headless > "$LOG" 2>&1
set -e

fail=0
for marker in "SMOKE: fb ok" "SMOKE: fb write ok" "SMOKE: keypad ok" "SMOKE: done"; do
    if grep -q "$marker" "$LOG"; then
        echo "ok   $marker"
    else
        echo "FAIL $marker"
        fail=1
    fi
done
[ "$fail" = 0 ] || { echo "log: $LOG" >&2; exit 1; }
