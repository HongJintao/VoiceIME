# 构建说明（BUILD）

推荐 **Linux x64 → Windows x64 交叉编译**（llvm-mingw，ucrt），本仓库所有二进制都是这样构建的。

## 依赖

| 依赖 | 用途 |
|---|---|
| `llvm-mingw`（x86_64-w64-mingw32-clang++ / windres） | 交叉编译 C++17 / Win32 源码 |
| sherpa-onnx v2.0.4 Windows x64 shared MT Release | 语音条：`include/` + `lib/` + `bin/*.dll` |
| Python 3 | 生成图标（`src/voiceime/make_icon.py`）、构建词典与 bigram |

## 1. 引擎自检（Linux 本机）

```bash
g++ -O2 -std=c++17 -o /tmp/st src/engine/engine.cpp src/engine/selftest_main.cpp
/tmp/st dictionary.bin /tmp/u.tsv out/bigram.bin
# RESULT: pass=56 fail=0
```

## 2. 构建输入法四个产物

```bash
bash scripts/build_ime.sh
# 产物（默认写入 out/）：
#   XuyuanIME-IME.dll           TSF 文本服务 + 拼音引擎
#   XuyuanIME-Settings.exe       设置中心（6 页 Tab，链接 comctl32 / urlmon / ole32）
#   XuyuanIME-IME-Setup.exe      注册 / 激活工具
#   XuyuanIME-IME-Selftest.exe   引擎自检
```

## 3. 构建语音条

需要 sherpa-onnx Windows 共享库（见脚本内 `SHERPA` / `CHAT/dl/x_sherpa/...` 路径设置）：

```bash
bash src/voiceime/build.sh
# 产物：release/XuyuanIME/XuyuanIME.exe
```

## 4. 组装发布包

发布包结构（见 Release 附件 `XuyuanIME-v3.0.0.zip`）：

```
XuyuanIME-v3.0.0/
  install.bat / install.ps1 / uninstall.* / backup.* / restore.* / settings.bat
  XuyuanIME-IME.dll  XuyuanIME-Settings.exe  XuyuanIME-IME-Setup.exe  XuyuanIME-IME-Selftest.exe
  dict/{dictionary.bin,bigram.bin}
  XuyuanIME/{XuyuanIME.exe, config.ini, hotwords.txt, *.dll, models/…}
  docs/ dicts/ scripts/ src/ README.md CHANGELOG.md THIRD_PARTY_NOTICES.md LICENSE
```

## 词典数据

- `scripts/dict_builder.py` → `dictionary.bin`（jieba 词典 + mozillazg/phrase_pinyin + pypinyin）
- `scripts/lm_builder.py` → `bigram.bin`（Wikipedia 中文词频/共现 + LCCC 口语语料统计）
