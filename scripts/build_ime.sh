#!/usr/bin/env bash
# 交叉编译 VoiceIME v2 自研输入法的 3 个 Windows 产物（Linux 主机 → Windows x64，llvm-mingw）
# 用法：TC=/path/to/llvm-mingw bash scripts/build_ime.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
TC="${TC:-$HOME/.local/llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64}"
CXX="$TC/bin/x86_64-w64-mingw32-clang++"
OUT="$ROOT/out"
FLAGS="-O2 -std=c++17 -DUNICODE -D_UNICODE -finput-charset=UTF-8"
mkdir -p "$OUT"
cd "$ROOT"

echo "[1/3] VoiceIME-IME.dll（TSF 文本服务 + 拼音引擎 + 候选窗 + 触摸键盘）"
"$CXX" $FLAGS -shared -o "$OUT/VoiceIME-IME.dll" \
  src/ime/dllmain.cpp src/ime/text_service.cpp src/ime/candidate_window.cpp \
  src/engine/engine.cpp src/ime/VoiceIME-IME.def \
  -lole32 -loleaut32 -luuid -ladvapi32 -luser32 -lgdi32 -lshlwapi -static

echo "[2/3] VoiceIME-Settings.exe（设置界面）"
"$CXX" $FLAGS -municode -mwindows -o "$OUT/VoiceIME-Settings.exe" \
  src/tools/settings_gui.cpp -luser32 -lgdi32 -lshell32 -lcomdlg32 -static

echo "[3/3] VoiceIME-IME-Setup.exe（TSF 注册器）"
"$CXX" $FLAGS -municode -o "$OUT/VoiceIME-IME-Setup.exe" \
  src/tools/ime_setup.cpp -lole32 -loleaut32 -luuid -ladvapi32 -static

echo "[selftest] VoiceIME-IME-Selftest.exe"
"$CXX" $FLAGS -o "$OUT/VoiceIME-IME-Selftest.exe" \
  src/engine/engine.cpp src/engine/selftest_main.cpp -static

ls -la "$OUT"/VoiceIME-*.dll "$OUT"/VoiceIME-*.exe
echo "OK"