# Cross-build environment for the Snom D375 ARMv6 kernel.
#
# Debian bookworm's arm-linux-gnueabi toolchain targets the soft-float EABI
# userland used on the phone.  The kernel itself is freestanding, so the libc
# choice does not matter there, but using the same ABI keeps one toolchain for
# kernel and module work.
FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential gcc-arm-linux-gnueabi binutils-arm-linux-gnueabi \
    make bc bison flex libssl-dev libelf-dev xz-utils cpio \
    device-tree-compiler git ca-certificates file kmod patch \
 && rm -rf /var/lib/apt/lists/*
