#!/usr/bin/env bash
# 组装可发布的 VoiceIME-win-x64 目录（exe / dll / 模型 / Nova 安装器 / 脚本 / 文档）
# 前置：
#   1) 已运行 bash src/build.sh，产出 release/VoiceIME/VoiceIME.exe
#   2) 本脚本会自动下载 sherpa-onnx 预编译库与中文流式模型到 third_party/
#   3) Nova 星语安装器请从 https://github.com/nova-ime/nova-windows/releases 下载，
#      放到 third_party/Nova-1.0.6.2-installer.exe（或用 NOVA_EXE=... 指定）
#   4) 自检音频 0.wav / 1.wav 放到 third_party/selftest/（可选）
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TP="$ROOT/third_party"
REL="$ROOT/release/VoiceIME-win-x64"
SHERPA="$TP/sherpa-onnx-v2.0.4-win-x64-shared-MT-Release"
MODEL="$TP/sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30"
NOVA_EXE="${NOVA_EXE:-$TP/Nova-1.0.6.2-installer.exe}"
SELFTEST_DIR="${SELFTEST_DIR:-$TP/selftest}"

fetch() {
  local url="$1" out="$2"
  [ -f "$out" ] && return 0
  echo "下载: $url"
  mkdir -p "$(dirname "$out")"
  curl -fL --retry 3 -o "$out" "$url"
}

[ -f "$ROOT/release/VoiceIME/VoiceIME.exe" ] || { echo "请先运行: bash src/build.sh" >&2; exit 1; }
if [ ! -d "$SHERPA" ]; then
  fetch "https://github.com/k2-fsa/sherpa-onnx/releases/download/v2.0.4/sherpa-onnx-v2.0.4-win-x64-shared-MT-Release.tar.bz2" "$TP/sherpa-win.tar.bz2"
  tar -xjf "$TP/sherpa-win.tar.bz2" -C "$TP"
fi
if [ ! -d "$MODEL" ]; then
  fetch "https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30.tar.bz2" "$TP/model-zh.tar.bz2"
  tar -xjf "$TP/model-zh.tar.bz2" -C "$TP"
fi
[ -f "$NOVA_EXE" ] || { echo "缺少 Nova 安装器: $NOVA_EXE（见脚本头部说明）" >&2; exit 1; }

rm -rf "$REL"
mkdir -p "$REL/VoiceIME/models" "$REL/src"
# 根目录脚本 / 文档
cp "$ROOT"/install.bat "$ROOT"/install.ps1 "$ROOT"/uninstall.bat "$ROOT"/uninstall.ps1 \
   "$ROOT"/backup.bat "$ROOT"/backup.ps1 "$ROOT"/restore.bat "$ROOT"/restore.ps1 \
   "$ROOT/README.md" "$ROOT/安装说明（先读我）.txt" "$REL/"
cp "$NOVA_EXE" "$REL/"
cp "$ROOT"/src/voiceime.cpp "$ROOT"/src/voiceime.rc "$ROOT"/src/build.sh "$ROOT"/src/make_icon.py "$REL/src/"
# 语音条本体
cp "$ROOT/release/VoiceIME/VoiceIME.exe" "$REL/VoiceIME/"
cp "$SHERPA/bin/onnxruntime.dll" "$SHERPA/bin/onnxruntime_providers_shared.dll" "$SHERPA/lib/sherpa-onnx-c-api.dll" "$REL/VoiceIME/"
cp -r "$MODEL" "$REL/VoiceIME/models/"
cp "$ROOT/VoiceIME/config.ini" "$ROOT/VoiceIME/hotwords.txt" "$ROOT/VoiceIME/selftest.bat" "$REL/VoiceIME/"
cp "$ROOT/README.md" "$REL/VoiceIME/README.md"
if [ -d "$SELFTEST_DIR" ]; then
  mkdir -p "$REL/VoiceIME/selftest"
  cp "$SELFTEST_DIR"/*.wav "$REL/VoiceIME/selftest/"
fi
echo "OK: $REL"
