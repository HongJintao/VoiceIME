# 参与贡献

感谢你愿意花时间改进 VoiceIME！

## 报 Bug / 提需求

- 使用 [Issue 模板](https://github.com/HongJintao/VoiceIME/issues/new/choose) 提交，尽量写清楚：
  - 系统版本（如 Windows 11 23H2 x64）、CPU、麦克风类型
  - 使用的模式：点按说话 / 持续监听 / 安装脚本 / 拼音输入法
  - `VoiceIME\voiceime.log` 的相关行（通常位于 `%LOCALAPPDATA%\Programs\VoiceIME\voiceime.log`）

## 提交代码

1. Fork 本仓库并新建分支（如 `fix/hotkey-parse`）。
2. 源码是单文件：`src/voiceime.cpp`（C++17 / Win32 / sherpa-onnx C API），无需额外框架。
3. 本地验证：
   - Linux 交叉编译：见 [docs/BUILD.md](docs/BUILD.md)（`bash src/build.sh`）
   - Windows 上自检：`VoiceIME\selftest.bat`，或 `VoiceIME.exe --selftest selftest\0.wav`
4. 保持改动最小、聚焦；行为变化请同步更新 `README.md` / `CHANGELOG.md`。
5. 提交 Pull Request，描述里写清楚动机、改动点、验证方式。

## 代码风格

- 跟随 `voiceime.cpp` 现有风格（4 空格缩进、`static` 函数、全局配置项集中在文件顶部）。
- 不引入第三方运行时依赖（保持单 exe + 系统 DLL + sherpa-onnx 运行库）。
- 新增配置项请同时写入 `EnsureDefaultConfig()` 与 `VoiceIME/config.ini` 注释。

## 许可

提交贡献即表示你同意你的代码以 MIT 许可合入本项目。
