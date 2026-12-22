# VoiceIME

**On-device, fully local voice input bar for Windows — click once, keep talking, text lands in whatever window has focus.**

No internet · No login · No subscription · No per-minute billing · No Electron / Python runtime

[![Windows 10/11 x64](https://img.shields.io/badge/Windows-10%20%7C%2011%20x64-0078D4?logo=windows&logoColor=white)](#)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)](#)
[![100% Local](https://img.shields.io/badge/100%25-Local%20%26%20Offline-2ea44f)](#)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Release](https://img.shields.io/github/v/release/HongJintao/VoiceIME?style=flat-square&color=2ea44f)](https://github.com/HongJintao/VoiceIME/releases)
[![Downloads](https://img.shields.io/github/downloads/HongJintao/VoiceIME/total?style=flat-square)](https://github.com/HongJintao/VoiceIME/releases)

[中文 README](README.md)

## What is it?

VoiceIME is a tiny (0.8 MB) always-on-top Windows floating bar written in C++17. It runs a streaming Zipformer Chinese ASR model (sherpa-onnx, INT8, ~160 MB) purely on your CPU and types the recognized text straight into the focused window via `SendInput` — without stealing focus.

It ships alongside **Nova (星语)**, an open-source Rime-based Pinyin IME powered by a local 100M-parameter GPT-2 model that re-ranks whole-sentence candidates on every keystroke.

## Highlights

- **One-click continuous voice input** — floating bar with two modes: **tap-to-talk** (`Ctrl+Alt+S`) and **continuous listening** (`Ctrl+Alt+C`, auto-segments on ~1s silence)
- **Never steals focus** — `WS_EX_NOACTIVATE` + `MA_NOACTIVATE`; text is injected into the window you were already typing in
- **100% offline** — no account, no telemetry, no cloud; works with the network cable unplugged
- **Auto period** (`auto_punct`), configurable endpoint silence (`endpoint_silence`), hotword/replacement table (`hotwords.txt`, hot-reloaded)
- **One-click install / backup / migrate / uninstall** (`install.bat` / `backup.bat` / `restore.bat` / `uninstall.bat`)
- **Built-in self-test** — `VoiceIME\selftest.bat` verifies the recognition pipeline without recording audio

## Quick start (Windows 10 / 11 x64)

1. Download [VoiceIME-win-x64-v1.1.0.zip](https://github.com/HongJintao/VoiceIME/releases/download/v1.1.0/VoiceIME-win-x64-v1.1.0.zip) from [Releases](https://github.com/HongJintao/VoiceIME/releases) (~300 MB, MD5 `10a0c85839864296d83a8278576414b2`)
2. Extract the **whole** archive (keep models and DLLs next to `VoiceIME.exe`)
3. Run `install.bat` → follow the Nova installer → the floating bar appears at the top of your screen
4. Press `Ctrl+Alt+S` (tap-to-talk) or `Ctrl+Alt+C` (continuous listening) and start speaking

> Unsigned binary: Windows SmartScreen may warn — click “More info” → “Run anyway”.

## Screenshots

| Idle | Tap-to-talk | Continuous listening |
|:---:|:---:|:---:|
| ![idle](assets/screenshots/idle.png) | ![tap-to-talk](assets/screenshots/point-click.png) | ![continuous](assets/screenshots/continuous.png) |

## Tech stack

| Part | Choice | Why |
|---|---|---|
| IME core | Nova (Rime / Weasel, C++) | Mature open-source C++ IME: TSF, dictionaries, double-pinyin, typo correction, skins, plugins |
| On-device LM | Chinese GPT-2 100M, INT8 ~111 MB | Built for IME candidate re-ranking: ~10–66 ms per keystroke on CPU |
| ASR | sherpa-onnx streaming Zipformer zh INT8 (2025-06-30) | Streaming, CPU real-time (~0.18 RTF at 2 threads), ~160 MB |
| Floating bar | Hand-written C++17 / Win32 (GDI + waveIn + SendInput) | 0.8 MB, no Electron/Python, minimal footprint |

![architecture](assets/architecture.svg)

## Build from source

See [docs/BUILD.md](docs/BUILD.md). Short version: install llvm-mingw + sherpa-onnx Windows prebuilt, then `bash src/build.sh`.

## Docs

- [FAQ](docs/FAQ.md) · [Roadmap](docs/ROADMAP.md) · [Changelog](CHANGELOG.md) · [Contributing](CONTRIBUTING.md)
- [Third-party notices](THIRD_PARTY_NOTICES.md)

## License

VoiceIME source code: [MIT](LICENSE). Bundled Nova installer: GPL-3.0 (upstream, unmodified). sherpa-onnx: Apache-2.0.

---

If VoiceIME saves you a few Ctrl+C / Ctrl+V presses, **a ⭐ Star is the best way to say thanks.**
