#!/usr/bin/env bash
# 交叉编译 VoiceIME.exe（Linux x86_64 host -> Windows x64 target）
# 依赖：llvm-mingw 工具链 + sherpa-onnx Windows 预编译包（含 include/ 和 lib/）
# 用法：
#   TC=/path/to/llvm-mingw SHERPA=/path/to/sherpa-onnx-win-x64 bash src/build.sh
# 产物：默认输出到 release/VoiceIME/VoiceIME.exe（可用 OUT=... 覆盖）
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"

TC="${TC:-$HOME/.local/llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64}"
SHERPA="${SHERPA:-$ROOT/third_party/sherpa-onnx-v2.0.4-win-x64-shared-MT-Release}"
OUT="${OUT:-$ROOT/release/VoiceIME}"

if [ ! -x "$TC/bin/x86_64-w64-mingw32-clang++" ]; then
  echo "找不到 llvm-mingw 工具链：$TC（请设置 TC=...，见 docs/BUILD.md）" >&2
  exit 1
fi
if [ ! -f "$SHERPA/include/sherpa-onnx/c-api/c-api.h" ]; then
  echo "找不到 sherpa-onnx Windows 库：$SHERPA（请设置 SHERPA=...，见 docs/BUILD.md）" >&2
  exit 1
fi

cd "$HERE"
python3 make_icon.py
"$TC/bin/x86_64-w64-mingw32-windres" -i voiceime.rc -O coff -o voiceime.res
mkdir -p "$OUT"
"$TC/bin/x86_64-w64-mingw32-clang++" -O2 -std=c++17 -municode -mwindows -static \
    -I"$SHERPA/include" \
    voiceime.cpp voiceime.res "$SHERPA/lib/sherpa-onnx-c-api.lib" \
    -lwinmm -luser32 -lgdi32 -lshell32 \
    -o "$OUT/VoiceIME.exe"
ls -la "$OUT/VoiceIME.exe"
echo "OK: $OUT/VoiceIME.exe"
