#!/usr/bin/env bash
# Boot the 6.18 kernel in the QEMU snom-d375 machine.
#
#   tools/kernel/run-kernel.sh --initrd FILE [--mem 512M] [--headless]
#   tools/kernel/run-kernel.sh --rootfs DIR  [--init INIT] [--mem 512M]
#   tools/kernel/run-kernel.sh --disk IMG    [--init /init] [--net] [--headless]
#
# --rootfs builds a temporary initramfs from DIR (see mkinitramfs.sh).
# --disk boots an ext4 image through virtio-blk (/dev/vda).  With --disk the
# default RAM is 256M, matching the phone; initramfs boots default to 512M so
# the full CFW rootfs fits while it is unpacked.
#
# --net adds a virtio-net NIC on the second transport, with the same
# 192.0.2.0/24 user network and host forwards as the stock emulator
# (SSH 12222, CFW panel 18080, phone web UI 18081).
#
# Extra arguments after -- are passed to QEMU.
set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
KVER=${KVER:-6.18.67}
OUT=$ROOT/out/kernel/$KVER
QEMU=$ROOT/emu/build/qemu-system-arm
MEM=512M
MEM_SET=0
HEADLESS=0
NET=0
INITRD=
ROOTFS=
DISK=
INIT=
MONITOR=

while [ $# -gt 0 ]; do
    case "$1" in
    --initrd) INITRD=${2:?}; shift 2 ;;
    --rootfs) ROOTFS=${2:?}; shift 2 ;;
    --disk) DISK=${2:?}; shift 2 ;;
    --init) INIT=${2:?}; shift 2 ;;
    --mem) MEM=${2:?}; MEM_SET=1; shift 2 ;;
    --net) NET=1; shift ;;
    --headless) HEADLESS=1; shift ;;
    --monitor) MONITOR=${2:?}; shift 2 ;;
    --) shift; break ;;
    -h|--help) sed -n '2,16p' "$0"; exit 0 ;;
    *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done

[ -x "$QEMU" ] || "$ROOT/tools/qemu/build-qemu.sh"
[ -f "$OUT/uImage" ] || {
    echo "no kernel in $OUT; run tools/kernel/build-kernel.sh" >&2
    exit 1
}

if [ -n "$DISK" ] && [ "$MEM_SET" = 0 ]; then
    MEM=256M
fi

MEM_MB=${MEM//[!0-9]/}
case "$MEM_MB" in
''|*[!0-9]*) echo "bad --mem: $MEM" >&2; exit 2 ;;
esac
DTB=$OUT/snom-d375.dtb
if [ "$MEM_MB" != 256 ]; then
    DTB=$(mktemp --suffix=.dtb)
    cp "$OUT/snom-d375.dtb" "$DTB"
    fdtput -t x "$DTB" /memory@200000 reg 0x00200000 \
        "$(printf '0x%x' $((MEM_MB * 1024 * 1024 - 0x200000)))"
fi

TMP_INITRD=
cleanup() {
    [ -z "$TMP_INITRD" ] || rm -f "$TMP_INITRD"
    [ "$DTB" = "$OUT/snom-d375.dtb" ] || rm -f "$DTB"
}
trap cleanup EXIT

if [ -n "$ROOTFS" ]; then
    TMP_INITRD=$(mktemp --suffix=.cpio.gz)
    "$ROOT/tools/kernel/mkinitramfs.sh" "$ROOTFS" "$TMP_INITRD" ${INIT:+"$INIT"}
    INITRD=$TMP_INITRD
fi

CMDLINE="console=ttyAMA0,115200n8 earlycon ethaddr=00:04:13:00:03:75"
QEMU_DEV=()
if [ -n "$DISK" ]; then
    [ -f "$DISK" ] || { echo "no such disk: $DISK" >&2; exit 1; }
    CMDLINE+=" root=/dev/vda rw rootwait init=${INIT:-/init}"
    QEMU_DEV+=(-drive "if=none,id=root,format=raw,file=$DISK"
               -device virtio-blk-device,drive=root,bus=virtio-mmio-bus.0)
else
    [ -n "$INITRD" ] || { echo "need --initrd, --rootfs or --disk" >&2; exit 2; }
    CMDLINE+=" rdinit=/init"
fi

if [ -n "$INITRD" ]; then
    [ -f "$INITRD" ] || { echo "no such initrd: $INITRD" >&2; exit 1; }
    QEMU_DEV+=(-initrd "$INITRD")
fi

if [ "$NET" = 1 ]; then
    NIC="user,id=net0,net=192.0.2.0/24,host=192.0.2.2,dns=192.0.2.3,dhcpstart=192.0.2.77"
    NIC+=",hostfwd=tcp:127.0.0.1:12222-192.0.2.77:22"
    NIC+=",hostfwd=tcp:127.0.0.1:18080-192.0.2.77:8080"
    NIC+=",hostfwd=tcp:127.0.0.1:18081-192.0.2.77:80"
    QEMU_DEV+=(-netdev "$NIC"
               -device virtio-net-device,netdev=net0,mac=00:04:13:00:03:75,bus=virtio-mmio-bus.1)
fi

if [ "$HEADLESS" = 1 ]; then
    DISPLAY_OPT=(-display none -serial stdio)
else
    DISPLAY_OPT=(-display gtk -serial mon:stdio)
fi
MON_OPT=()
[ -z "$MONITOR" ] || MON_OPT=(-monitor "unix:$MONITOR,server,nowait")

exec "$QEMU" -M snom-d375 -m "$MEM" \
    -kernel "$OUT/uImage" -dtb "$DTB" \
    -append "$CMDLINE" \
    "${QEMU_DEV[@]}" "${DISPLAY_OPT[@]}" "${MON_OPT[@]}" \
    -no-reboot -nic none "$@"
