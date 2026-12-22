# XuyuanIME · 许愿输入法 ⌨️🎤

**A fully self-built, 100% local & offline Windows Pinyin + voice IME with an AI brain.**

No skins on top of someone else's IME, no Rime host, no cloud API. TSF text service, Pinyin engine, context language model, offline streaming speech recognition and a DIY candidate window — all written by hand (C++17, MIT).

Type `jintiantianqihenhao` → `今天天气很好`; commit `今天` → the candidate window predicts the next word (`晚上 / 早上 / 生日 / 中午 …`); tired of typing? Hit one hotkey and just talk.

> ⭐ If it makes you feel "an IME can do that?", a Star is the best push for this project.

## Download

[Releases · v3.0.0](https://github.com/HongJintao/XuyuanIME/releases/tag/v3.0.0) — single asset `XuyuanIME-v3.0.0.zip` (~150 MB): self-built IME + offline voice bar + model + install / backup / uninstall scripts + source + hot-word feed.

1. Unzip, run `install.bat` (accept UAC; old VoiceIME data in `%APPDATA%\VoiceIME` is migrated to `%APPDATA%\XuyuanIME`).
2. Press `Win+Space` in any text box and pick **许愿输入法**.
3. Type `nihao` → Space to commit; press `1-9` after committing to try predictive association.

## What's new in v3.0.0

- **Predictive association** — after committing a word, context-bigram predictions appear; pick with `1-9`, chain them, keep writing.
- **DIY look** — candidate window & voice bar: font, size, corner radius, padding, gaps, opacity, colours; 5 candidate themes + 3 voice-bar themes (settings UI or plain `settings.ini`).
- **Wordbook system** — export your user dictionary as `.zip` (`词库.md` + `user_dict.tsv` + `hotwords.txt`) or `.md`; import `.zip/.md/.txt/.tsv`; one-click online update of a hot-word feed (`dicts/hotwords_feed.txt`, 169 entries) from a configurable URL.
- **Pro interfaces** — swap any sherpa-onnx streaming model by editing `config.ini` (`model_dir`, encoder/decoder/joiner/tokens, decoding method, beam paths, provider); engine knobs `max_cands`, `lm_lambda`, `assoc`.
- **Settings center** — 6 tabs: Input / Appearance / Wordbook / Voice / Advanced / About (version, build date, license, changelog).
- **Voice bar** — live input-level meter, "open settings…" tray item, device / endpoint / hotkey settings.
- **Win+H attempt** — optional `intercept_win_h=1` low-level keyboard hook: swallows `Win+H` and opens the XuyuanIME voice bar instead of Windows voice typing. There is **no public API** to take over the on-screen keyboard's microphone button itself; it is private shell UI that (on Win11) triggers system voice typing. If your build's touch keyboard does not send `Win+H`, it cannot be intercepted — that's an honest boundary, not a missing feature.
- Renamed from VoiceIME to **许愿输入法 / XuyuanIME**.

## Status (honest)

- Engine self-test `XuyuanIME-IME-Selftest.exe`: **56/56 pass** on Windows 11 x64; `Setup.exe activate` returns `hr=0x0`.
- v2 screenshots in the README were captured on a real Windows 11 machine. The new v3 UI screenshots and click-through tests are pending (the test machine was locked while this was written).

## Build (Linux → Windows cross compile)

See [docs/BUILD.md](docs/BUILD.md). Architecture: [docs/ARCHITECTURE-v2.md](docs/ARCHITECTURE-v2.md). FAQ: [docs/FAQ.md](docs/FAQ.md).

## License

MIT for the original source (`src/`, scripts, docs). Third-party components and data sources: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
