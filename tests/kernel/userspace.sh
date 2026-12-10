#!/usr/bin/env bash
# Boot the real CFW rootfs on 6.18 and check that the userland still works.
#
#   tests/kernel/userspace.sh [ROOTFS]
#
# ROOTFS defaults to .work/fwrootfs, the directory produced by unpacking
# firmware/custom/snomD375-10.1.64.17-SIP-r.bin with tools/fw/fw-unpack.sh.
# The test uses a hardlink copy, so the source tree is not modified.
#
# This is deliberately a smoke test, not a replacement for the on-phone tests:
# QEMU has no audio, DSP, switch or USB.  It checks the parts that must be
# kernel-independent: the glibc 2.19 loader, the static musl tools, the
# framebuffer, the keypad and the start of lcsD815/lid.
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
KVER=${KVER:-6.18.67}
SRC=${1:-$ROOT/.work/fwrootfs}
WORK=$ROOT/.work/kernel-userspace
LOG=$ROOT/.work/kernel-userspace.log

[ -d "$SRC" ] || {
    echo "no rootfs at $SRC" >&2
    echo "unpack one with: tools/fw/fw-unpack.sh firmware/custom/snomD375-10.1.64.17-SIP-r.bin keys/custom-d375/firmware.pub $SRC" >&2
    exit 2
}
[ -f "$ROOT/out/kernel/$KVER/uImage" ] || "$ROOT/tools/kernel/build-kernel.sh"

# Hardlink copy: fast and safe because the test only adds /init and temporary
# device nodes, never rewrites existing files.  /dev, /proc, /sys and /tmp are
# left out: the test supplies fresh ones.
rm -rf "$WORK"
mkdir -p "$WORK"
for entry in "$SRC"/* "$SRC"/.[!.]*; do
    [ -e "$entry" ] || [ -L "$entry" ] || continue
    case "$(basename "$entry")" in
    dev|proc|sys|tmp) continue ;;
    esac
    cp -al "$entry" "$WORK"/ 2>/dev/null || cp -a "$entry" "$WORK"/
done
mkdir -p "$WORK"/{dev,proc,sys,tmp}
rm -f "$WORK/init"       # break the hardlink before installing the test init

cat > "$WORK/init" <<'EOF'
#!/bin/bash
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/snom/cfw/bin:/snom/cfw
ulimit -c 0
mount -t devtmpfs dev /dev 2>/dev/null
mount -t proc proc /proc 2>/dev/null
mount -t sysfs sys /sys 2>/dev/null
mount -t tmpfs tmpfs /tmp 2>/dev/null
mkdir -p /tmp/var /tmp/run /tmp/cfw /tmp/var/lock

run() {
    local name="$1"; shift
    "$@" </dev/null >/tmp/t.out 2>&1 &
    local p=$!
    ( sleep 5; kill -9 "$p" 2>/dev/null ) 2>/dev/null &
    local w=$!
    wait "$p"; local rc=$?
    kill "$w" 2>/dev/null
    echo "USER: $name rc=$rc"
    head -3 /tmp/t.out | sed 's/^/USER:   /'
}

echo "USER: kernel $(uname -r)"
grep -q snom-lcd /proc/fb && echo "USER: fb ok" || echo "USER: fb missing"
grep -q "snom keypad" /proc/bus/input/devices \
    && echo "USER: keypad ok" || echo "USER: keypad missing"
run bash /bin/bash -c 'echo bash-ok'
run htop /usr/bin/htop --version
run nano /usr/bin/nano --version
run fbshot /snom/cfw/bin/fbshot
/snom/cfw/bin/fbshot 1 >/dev/null 2>&1 && echo "USER: fb read ok"
run doom /snom/cfw/doom/doom
run infones /snom/cfw/nes/infones
run gambatte /snom/cfw/gb/gambatte
run gpsp /snom/cfw/gba/gpsp
run navplay /snom/cfw/navidrome/navplay

/snom/start.sh >/tmp/start.log 2>&1 &
sleep 45
if ps | grep -q '[l]csD815'; then echo "USER: lcsD815 running"; else echo "USER: lcsD815 missing"; fi
echo "USER: done"
sleep 5
poweroff -f
EOF
chmod 755 "$WORK/init"

"$ROOT/tools/kernel/mkinitramfs.sh" "$WORK" "$WORK/rootfs.cpio.gz" >/dev/null

set +e
timeout 180 "$ROOT/tools/kernel/run-kernel.sh" \
    --initrd "$WORK/rootfs.cpio.gz" --mem 512M --headless > "$LOG" 2>&1
set -e

fail=0
check() {
    if grep -q "$1" "$LOG"; then echo "ok   $2"; else echo "FAIL $2"; fail=1; fi
}
check "USER: fb ok" "framebuffer"
check "USER: keypad ok" "keypad"
check "USER: bash rc=0" "bash"
check "USER: htop rc=0" "htop"
check "USER: nano rc=0" "nano"
check "USER: fb read ok" "framebuffer read"
check "USER: lcsD815 running" "phone app process"
check "USER: done" "test completed"
if grep -qE 'Segmentation fault|Illegal instruction|Kernel panic' "$LOG"; then
    echo "FAIL crash in log"; fail=1
else
    echo "ok   no crash"
fi

[ "$fail" = 0 ] || { echo "log: $LOG" >&2; exit 1; }
