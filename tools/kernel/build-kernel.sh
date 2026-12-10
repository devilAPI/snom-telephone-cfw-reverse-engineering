#!/usr/bin/env bash
# Build the Linux 6.18 LTS kernel for the Snom D375 (BCM11107).
#
#   tools/kernel/build-kernel.sh [--clean] [--no-docker]
#
# Downloads the pinned stable tarball once into .work/kernel-build, applies
# the patches from dropins/snom-kernel-drivers (or kernel/patches/), and
# writes the images to out/kernel/<version>/:
#
#   Image                 raw kernel at 0x00208000
#   zImage                self-decompressing kernel (for the final boot image)
#   uImage                uncompressed uImage for the QEMU snom-d375 machine
#   snom-d375.dtb         256 MB phone memory map
#   snom-d375-512m.dtb    emulator map, for unpacking the full rootfs in RAM
#   snom-d385.dtb
#   snom-d785.dtb
#   config, System.map
#
# KVER can override the version, for example KVER=6.18.67.
set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
KVER=${KVER:-6.18.67}
WORK=${KERNEL_WORK:-$ROOT/.work/kernel-build}
SRC=$WORK/linux-$KVER
OUT=$ROOT/out/kernel/$KVER
PATCH=$ROOT/kernel/patches/0001-ARM-add-Snom-D375-BCM11107-platform.patch
PATCH2=$ROOT/dropins/snom-kernel-drivers/patches/0002-ARM-snom-add-DMA-ESW-and-APM-audio.patch
[ -f "$PATCH2" ] || PATCH2=$ROOT/kernel/patches/0002-ARM-snom-add-DMA-ESW-and-APM-audio.patch
DEFCONFIG=$ROOT/kernel/configs/snom_d375_defconfig
IMAGE=${KERNEL_DOCKER_IMAGE:-snom-kbuild}
CROSS=${CROSS_COMPILE:-arm-linux-gnueabi-}
JOBS=${JOBS:-$(nproc)}
CLEAN=0
DOCKER=1

for arg in "$@"; do
    case "$arg" in
    --clean) CLEAN=1 ;;
    --no-docker) DOCKER=0 ;;
    -h|--help) sed -n '2,22p' "$0"; exit 0 ;;
    *) echo "unknown option: $arg" >&2; exit 2 ;;
    esac
done

if [ "$CLEAN" = 1 ]; then
    rm -rf "$SRC" "$OUT"
fi

mkdir -p "$WORK" "$OUT"

# 1) Fetch and extract the stable tarball once.
if [ ! -f "$WORK/linux-$KVER.tar.xz" ]; then
    echo "[kernel] downloading linux-$KVER.tar.xz"
    curl -L --fail --retry 3 -o "$WORK/linux-$KVER.tar.xz.part" \
        "https://cdn.kernel.org/pub/linux/kernel/v6.x/linux-$KVER.tar.xz"
    mv "$WORK/linux-$KVER.tar.xz.part" "$WORK/linux-$KVER.tar.xz"
fi
if [ ! -d "$SRC" ]; then
    echo "[kernel] extracting"
    tar -xJf "$WORK/linux-$KVER.tar.xz" -C "$WORK"
fi

# 2) Apply the platform and driver patches once.
APPLY=$ROOT/dropins/snom-kernel-drivers/tools/apply.sh
if [ -x "$APPLY" ]; then
    echo "[kernel] applying patches from dropins/snom-kernel-drivers"
    "$APPLY" "$SRC" >/dev/null
else
    echo "[kernel] driver submodule missing; applying kernel/patches"
    for p in "$ROOT"/kernel/patches/*.patch; do
        if patch -p1 -d "$SRC" --dry-run --forward < "$p" >/dev/null 2>&1; then
            echo "[kernel] applying $(basename "$p")"
            patch -p1 -d "$SRC" --forward < "$p"
        fi
    done
    install -m 644 "$DEFCONFIG" "$SRC/arch/arm/configs/snom_d375_defconfig"
fi

# 3) Build.
build() {
    cd "$SRC"
    make ARCH=arm CROSS_COMPILE="$CROSS" snom_d375_defconfig
    make -j"$JOBS" ARCH=arm CROSS_COMPILE="$CROSS" zImage dtbs
}

if [ "$DOCKER" = 1 ]; then
    if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
        echo "[kernel] building docker image $IMAGE"
        docker build -q -t "$IMAGE" "$ROOT/tools/kernel"
    fi
    docker run --rm -e HOME=/tmp \
        -v "$SRC":/src -w /src "$IMAGE" bash -lc \
        "make ARCH=arm CROSS_COMPILE=$CROSS snom_d375_defconfig && \
         make -j$JOBS ARCH=arm CROSS_COMPILE=$CROSS zImage dtbs"
else
    build
fi

# 4) Collect the artefacts and build the emulator DTB with 512 MB.
install -m 644 "$SRC/arch/arm/boot/Image" "$OUT/Image"
install -m 644 "$SRC/arch/arm/boot/zImage" "$OUT/zImage"
install -m 644 "$SRC/arch/arm/boot/dts/snom/snom-d375.dtb" "$OUT/snom-d375.dtb"
install -m 644 "$SRC/arch/arm/boot/dts/snom/snom-d385.dtb" "$OUT/snom-d385.dtb"
install -m 644 "$SRC/arch/arm/boot/dts/snom/snom-d785.dtb" "$OUT/snom-d785.dtb"
install -m 644 "$SRC/.config" "$OUT/config"
install -m 644 "$SRC/System.map" "$OUT/System.map"
cp "$OUT/snom-d375.dtb" "$OUT/snom-d375-512m.dtb"
fdtput -t x "$OUT/snom-d375-512m.dtb" /memory@200000 reg 0x00200000 0x1fe00000
python3 "$ROOT/tools/kernel/mkuimage.py" "$OUT/Image" "$OUT/uImage" 0x208000 0x208000

# The phone's kernel partition is 4 MB.  Leave room for the uImage header and
# the DTB; the emulator's uncompressed uImage is not the phone image.
ZIMAGE_MAX=${ZIMAGE_MAX:-3900000}
ZSIZE=$(stat -c %s "$OUT/zImage")
if [ "$ZSIZE" -gt "$ZIMAGE_MAX" ]; then
    echo "[kernel] ERROR: zImage is $ZSIZE bytes, over the $ZIMAGE_MAX budget" >&2
    exit 1
fi
echo "[kernel] zImage $ZSIZE bytes (budget $ZIMAGE_MAX)"
echo "[kernel] built linux-$KVER -> $OUT"
