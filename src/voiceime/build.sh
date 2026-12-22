#!/usr/bin/env bash
# 交叉编译 XuyuanIME.exe（Linux x86_64 host -> Windows x64 target）
# 用法： bash build.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
CHAT="$(cd "$HERE/../../.." && pwd)"

TC="${TC:-/home/user/.local/llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64}"
SHERPA="${SHERPA:-$CHAT/dl/x_sherpa/sherpa-onnx-v2.0.4-win-x64-shared-MT-Release}"
OUT="${OUT:-$CHAT/release/XuyuanIME}"

cd "$HERE"
python3 make_icon.py
"$TC/bin/x86_64-w64-mingw32-windres" -i xuyuan.rc -O coff -o xuyuan.res
mkdir -p "$OUT"
"$TC/bin/x86_64-w64-mingw32-clang++" -O2 -std=c++17 -municode -mwindows -static \
    -I"$SHERPA/include" \
    xuyuan.cpp xuyuan.res "$SHERPA/lib/sherpa-onnx-c-api.lib" \
    -lwinmm -luser32 -lgdi32 -lshell32 \
    -o "$OUT/XuyuanIME.exe"
ls -la "$OUT/XuyuanIME.exe"
echo "OK: $OUT/XuyuanIME.exe"