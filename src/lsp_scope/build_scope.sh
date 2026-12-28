#!/bin/bash
set -euo pipefail
BASE="/mnt/c/Users/Administrator/.gemini/antigravity/brain/8770b071-2903-4c7c-84a5-da2f487a8d4e/scratch/lsp_scope"
SYSLIB="/mnt/c/Users/Administrator/.gemini/antigravity/brain/8aaa6d83-9c5b-4d78-8cfe-832bdf02c542/scratch/syslib"
SQLITE="/mnt/c/Users/Administrator/.gemini/antigravity/brain/8770b071-2903-4c7c-84a5-da2f487a8d4e/scratch/libsqlite.so"
SRC="$BASE/tb710_lsp_scope.c"
OBJ="$BASE/tb710_lsp_scope.o"
OUT="$BASE/tb710_lsp_scope"

clang-18 \
  --target=aarch64-linux-android34 \
  -ffreestanding -O2 -fPIE -fno-stack-protector \
  -Wall -Wextra -Werror \
  -c "$SRC" -o "$OBJ"

ld.lld-18 \
  -pie -dynamic-linker /system/bin/linker64 \
  -z noexecstack -z relro -z now --gc-sections --hash-style=gnu \
  -e _start \
  -o "$OUT" \
  "$OBJ" \
  "$SQLITE" \
  "$SYSLIB/libc.so"

ls -lh "$OUT"
sha256sum "$OUT"
readelf -d "$OUT" | grep -E "NEEDED|FLAGS"
