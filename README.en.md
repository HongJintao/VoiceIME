# VoiceIME ⌨️🎤 — a self-built Windows Pinyin IME (TSF) + local voice bar

**No Rime. No Nova. No third-party IME to host it.**  
VoiceIME v2 is its own TSF text service (`VoiceIME-IME.dll`, C++17) with a hand-written Pinyin engine and a 357,813-entry dictionary (7.25 MB).

[中文 README](README.md)

## Download (v2.0.0)

Grab from [Releases](https://github.com/HongJintao/VoiceIME/releases/tag/v2.0.0):

| File | Contents |
|---|---|
| `VoiceIME-v2.0.0.zip` | Full: self-built IME + floating voice bar + ASR model + scripts + source (~135 MB) |
| `VoiceIME-v2.0.0-ime-only.zip` | IME only (~4.5 MB) |

## Install in 3 steps

1. Extract the zip, double-click `install.bat` (UAC → Yes)
2. Press `Win+Space` / `Ctrl+Shift` and pick **VoiceIME 自研拼音**
3. Type `nihao` → `Space` 🎉

## Features

- Whole-sentence full-pinyin decoding (`jintiantianqihenhao` → 今天天气很好)
- Candidate window: `1-9` select, `←/→` / `PgUp/PgDn` / mouse wheel paging, mouse click
- Single `Shift` toggles CN/EN; Chinese punctuation; in-composition punctuation = top candidate + punctuation
- Online user dictionary (`%APPDATA%\VoiceIME\user_dict.tsv`)
- One-click `install / uninstall / backup / restore` (`*.bat`)
- Optional voice bar: sherpa-onnx streaming Zipformer int8, 100% local/offline

## Verified

- Windows 11 x64, Notepad — live typing tested (see `assets/screenshots/v2/`)
- Engine self-test: 25/25 (`VoiceIME-IME-Selftest.exe`)

## License

Own code: MIT. Dictionary data built from MIT projects (jieba, phrase_pinyin, pypinyin). Voice bar uses Apache-2.0 sherpa-onnx. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

---

If "I wrote my own IME engine for fun" sounds like your kind of project, a ⭐ Star means a lot.
