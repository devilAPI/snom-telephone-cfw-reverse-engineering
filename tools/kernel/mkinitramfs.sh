#!/usr/bin/env bash
# Build a bootable initramfs from a phone rootfs directory.
#
#   tools/kernel/mkinitramfs.sh ROOTFS OUT.cpio.gz [INIT]
#
# INIT, when given, is installed as /init in ROOTFS (mode 755).  Device nodes
# are created inside a disposable root container because mknod needs root; the
# rest of the tree is not modified.
set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
ROOTFS=${1:?usage: mkinitramfs.sh ROOTFS OUT.cpio.gz [INIT]}
OUT=${2:?usage: mkinitramfs.sh ROOTFS OUT.cpio.gz [INIT]}
INIT=${3:-}
IMAGE=${KERNEL_DOCKER_IMAGE:-snom-kbuild}

[ -d "$ROOTFS" ] || { echo "no such rootfs: $ROOTFS" >&2; exit 1; }
ROOTFS=$(cd "$ROOTFS" && pwd)
mkdir -p "$(dirname "$OUT")"
OUT=$(cd "$(dirname "$OUT")" && pwd)/$(basename "$OUT")

if [ -n "$INIT" ]; then
    install -m 755 "$INIT" "$ROOTFS/init"
fi
[ -e "$ROOTFS/init" ] || {
    echo "$ROOTFS has no /init; pass an init script or add one" >&2
    exit 1
}
mkdir -p "$ROOTFS/dev" "$ROOTFS/proc" "$ROOTFS/sys" "$ROOTFS/tmp"

if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
    echo "[initramfs] building docker image $IMAGE"
    docker build -q -t "$IMAGE" "$ROOT/tools/kernel"
fi

docker run --rm --user 0:0 \
    -e HOSTUID="$(id -u)" -e HOSTGID="$(id -g)" \
    -v "$ROOTFS":/rootfs -v "$(dirname "$OUT")":/out \
    "$IMAGE" bash -euo pipefail -c '
        cd /rootfs
        rm -f dev/console dev/null
        mknod -m 600 dev/console c 5 1
        mknod -m 666 dev/null c 1 3
        find . | cpio -o -H newc 2>/dev/null | gzip -9 > "/out/$(basename "$1")"
        chown "$HOSTUID:$HOSTGID" "/out/$(basename "$1")"
        rm -f dev/console dev/null
    ' _ "$(basename "$OUT")"

ls -lh "$OUT"
