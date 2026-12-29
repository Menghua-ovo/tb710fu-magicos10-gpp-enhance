#!/bin/bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"
SYSLIB="${SYSLIB:-/mnt/c/Users/Administrator/.gemini/antigravity/brain/8aaa6d83-9c5b-4d78-8cfe-832bdf02c542/scratch/syslib}"
SRC="$SCRIPT_DIR/tb710_vpp_ndk.c"
OBJ="/tmp/tb710_vpp_ndk.o"
OUT="$REPO_DIR/bin/libtb710_vpp_ndk.so"

clang-18 \
  --target=aarch64-linux-android34 \
  -ffreestanding -O2 -fPIC -fvisibility=hidden -fno-stack-protector \
  -Wall -Wextra -Werror \
  -c "$SRC" -o "$OBJ"

ld.lld-18 \
  -shared -z noexecstack -z relro -z now --gc-sections --hash-style=gnu \
  -soname libtb710_vpp_ndk.so \
  -o "$OUT" \
  "$OBJ" \
  "$SYSLIB/liblog.so" \
  "$SYSLIB/libc.so" \
  "$SYSLIB/libdl.so"

rm -f "$OBJ"
ls -lh "$OUT"
sha256sum "$OUT"
nm -D --defined-only "$OUT"
echo "--- UNDEFINED ---"
nm -D -u "$OUT"
