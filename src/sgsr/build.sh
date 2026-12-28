#!/bin/bash
set -euo pipefail
BASE="/mnt/c/Users/Administrator/.gemini/antigravity/brain/8770b071-2903-4c7c-84a5-da2f487a8d4e/scratch/sgsr_v110"
SYSLIB="/mnt/c/Users/Administrator/.gemini/antigravity/brain/8aaa6d83-9c5b-4d78-8cfe-832bdf02c542/scratch/syslib"
SRC="$BASE/sgsr_motion_engine.c"
OBJ="$BASE/sgsr_motion_engine.o"
OUT="$BASE/libMotionEngine.so"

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
  "$SYSLIB/libc.so"

ls -lh "$OUT"
sha256sum "$OUT"
nm -D --defined-only "$OUT"
echo "--- UNDEFINED ---"
nm -D -u "$OUT"
