# 从源码构建

VoiceIME 是单文件 C++17 / Win32 程序，原构建方式为 **Linux x64 → Windows x64 交叉编译**（llvm-mingw），也可在 Windows 的 MSYS2 / WSL 里用同样思路构建。

## 1. 依赖

| 依赖 | 说明 | 获取 |
|---|---|---|
| llvm-mingw（自带 `x86_64-w64-mingw32-clang++` 和 `windres`） | 交叉编译工具链 | https://github.com/mstorsjo/llvm-mingw/releases |
| sherpa-onnx v2.0.4 Windows x64 shared MT Release | 头文件与导入库 `sherpa-onnx-c-api.lib` | https://github.com/k2-fsa/sherpa-onnx/releases/tag/v2.0.4 |
| 中文流式模型 `sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30` | 运行期需要 | https://github.com/k2-fsa/sherpa-onnx/releases/tag/asr-models |
| Python 3 | 生成图标 `voiceime.ico` | 系统自带即可 |

直接下载命令（Linux/macOS）：

```bash
mkdir -p third_party && cd third_party
curl -fLO https://github.com/k2-fsa/sherpa-onnx/releases/download/v2.0.4/sherpa-onnx-v2.0.4-win-x64-shared-MT-Release.tar.bz2
tar -xjf sherpa-onnx-v2.0.4-win-x64-shared-MT-Release.tar.bz2
curl -fLO https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30.tar.bz2
tar -xjf sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30.tar.bz2
```

## 2. 编译 `VoiceIME.exe`

```bash
# TC、SHERPA 可省略（默认指向 $HOME/.local/llvm-mingw-... 与 ./third_party/...）
TC=/path/to/llvm-mingw SHERPA=$PWD/third_party/sherpa-onnx-v2.0.4-win-x64-shared-MT-Release \
  bash src/build.sh
# 产物：release/VoiceIME/VoiceIME.exe
```

`build.sh` 做的事：

1. `python3 src/make_icon.py` 生成 `src/voiceime.ico`
2. `windres` 编译 `src/voiceime.rc` → `voiceime.res`
3. `clang++ -O2 -std=c++17 -municode -mwindows -static` 链接 `sherpa-onnx-c-api.lib` 与 `winmm user32 gdi32 shell32`

## 3. 组装发布包

```bash
# 先把 Nova 安装器放到 third_party/Nova-1.0.6.2-installer.exe（上游 Releases 下载）
# 可选：third_party/selftest/{0.wav,1.wav}
bash scripts/make_release.sh
# 产出：release/VoiceIME-win-x64/
```

`make_release.sh` 会自动补齐 sherpa-onnx DLL 与模型，把脚本、配置、源码、文档复制成一个可直接 `install.bat` 的目录；再 `zip -r VoiceIME-win-x64-vX.Y.Z.zip VoiceIME-win-x64` 即可分发。

## 4. 验证

- 文件格式：`file release/VoiceIME/VoiceIME.exe` 应为 `PE32+ executable (GUI) x86-64`
- 自检（Windows）：把 exe 与模型放到一起，运行 `VoiceIME.exe --selftest selftest\0.wav`，看同目录 `selftest_result.txt` 是否 `OK` + 一行中文
- 启动：`voiceime.log` 应出现 `start hotkey ... ok=1 ... auto_punct=1 silence=0.80`

## 提示

- 仓库内**不包含**二进制、模型、Nova 安装器（见 `.gitignore`），发布物走发布包/Release。
- 想直接改代码，`src/voiceime.cpp` 是唯一源文件，改完按上面第 2 步重建即可。
