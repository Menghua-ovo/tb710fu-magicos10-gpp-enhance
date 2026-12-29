#!/bin/bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"
SYSLIB="${SYSLIB:-/mnt/c/Users/Administrator/.gemini/antigravity/brain/8aaa6d83-9c5b-4d78-8cfe-832bdf02c542/scratch/syslib}"
SRC="$SCRIPT_DIR/sgsr_motion_engine.c"
OBJ="/tmp/sgsr_motion_engine.o"
OUT="$REPO_DIR/bin/libMotionEngine.so"

clang-18 \
  --target=aarch64-linux-android34 \
  -ffreestanding -O3 -fPIC -fvisibility=hidden -fno-stack-protector \
  -Wall -Wextra -Werror \
  -c "$SRC" -o "$OBJ"

ld.lld-18 \
  -shared -z noexecstack -z relro -z now --gc-sections --hash-style=gnu \
  -soname libMotionEngine.so \
  -o "$OUT" \
  "$OBJ" \
  "$SYSLIB/libEGL.so" \
  "$SYSLIB/liblog.so" \
  "$SYSLIB/libc.so" \
  "$SYSLIB/libdl.so"

rm -f "$OBJ"
ls -lh "$OUT"
sha256sum "$OUT"
nm -D --defined-only "$OUT"
echo "--- UNDEFINED ---"
nm -D -u "$OUT"
