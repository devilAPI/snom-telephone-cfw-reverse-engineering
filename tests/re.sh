#!/bin/sh
# Host-side tests for the reverse-engineered replacements.
# No phone, no cross toolchain; these are pure C libraries.
set -e
cd "$(dirname "$0")/.."
make -C src/audio/amxr test
make -C src/audio/apm test
make -C src/net/esw test
echo "all replacement tests passed"
