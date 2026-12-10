#!/usr/bin/env bash
# Build an ext4 image from a phone rootfs directory.
#
#   tools/kernel/mkdisk.sh ROOTFS OUT.img [SIZE]
#
# SIZE defaults to 320M, enough for the 162 MB CFW rootfs plus ext4 overhead.
# The image is populated with mke2fs -d inside Docker, so modes, owners and
# device nodes are preserved without mounting anything on the host.
set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
ROOTFS=${1:?usage: mkdisk.sh ROOTFS OUT.img [SIZE]}
OUT=${2:?usage: mkdisk.sh ROOTFS OUT.img [SIZE]}
SIZE=${3:-320M}
IMAGE=${KERNEL_DOCKER_IMAGE:-snom-kbuild}

[ -d "$ROOTFS" ] || { echo "no such rootfs: $ROOTFS" >&2; exit 1; }
ROOTFS=$(cd "$ROOTFS" && pwd)
mkdir -p "$(dirname "$OUT")"
OUT=$(cd "$(dirname "$OUT")" && pwd)/$(basename "$OUT")

if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
    echo "[disk] building docker image $IMAGE"
    docker build -q -t "$IMAGE" "$ROOT/tools/kernel"
fi

docker run --rm --user 0:0 \
    -e HOSTUID="$(id -u)" -e HOSTGID="$(id -g)" \
    -v "$ROOTFS":/rootfs:ro -v "$(dirname "$OUT")":/out \
    "$IMAGE" bash -euo pipefail -c '
        img="/out/$(basename "$1")"
        rm -f "$img"
        mke2fs -q -t ext4 -d /rootfs -F "$img" "$2"
        chown "$HOSTUID:$HOSTGID" "$img"
    ' _ "$(basename "$OUT")" "$SIZE"

ls -lh "$OUT"
