# 常见问题（FAQ）

### 1. 悬浮条点按钮会不会把我正在打的字弄丢？
不会。悬浮条是 `WS_EX_NOACTIVATE` + 处理 `WM_MOUSEACTIVATE` 返回 `MA_NOACTIVATE`，点击时不抢前台焦点；识别结果用 `SendInput` Unicode 发到当前前台窗口。

### 2. 为什么识别结果没有标点？
流式 Zipformer 中文 int8 模型本身不输出标点。v1.1 加了 `auto_punct=1`（默认开），句末没有标点时自动补一个「。」。句内逗号还没有，已在路线图中（可接 sherpa-onnx 标点模型）。

### 3. 数字为什么是「十五」而不是 15？
模型输出即汉字形式。可以用 `hotwords.txt` 做简单替换，或等后续版本加数字规整。

### 4. 按了热键没反应？
- 看 `VoiceIME\voiceime.log` 里 `start hotkey ... ok=1` 是否两个都是 1（为 0 说明热键被别的软件占用，改 `config.ini` 换一个）。
- 目标窗口若是管理员权限，VoiceIME 也要以管理员身份启动（Windows UIPI 限制）。

### 5. 持续监听多久断一句？
默认静音约 0.8 秒触发断句，规则 2 为 1.0 秒，最长 15 秒强制断句。v1.1 可用 `config.ini` 的 `endpoint_silence` 调（0.3–5.0）。

### 6. 怎么用「立体声混音」内录 / 换麦克风？
先启动一次 VoiceIME，在 `voiceime.log` 里找到 `input[i] 设备名` 列表，把 `config.ini` 的 `input_device` 设为对应索引，重启 VoiceIME。

### 7. 为什么要装 Nova？只装语音条行不行？
行。`powershell -ExecutionPolicy Bypass -File install.ps1 -NoNova` 只装语音条。Nova 是为了补齐「普通优秀输入法」的拼音输入 + 本地小模型选词部分。

### 8. 安装报毒 / SmartScreen 拦截？
程序未做代码签名，属正常现象：点「更多信息」→「仍要运行」。不放心可自行用 `src/` 源码交叉编译，或看 `voiceime.log` 了解运行行为。

### 9. 卸载后还有残留吗？
`uninstall.bat` 会删除程序目录、开机自启和快捷方式；Nova 到「设置 → 应用」卸载；`%APPDATA%\Nova` 是用户词库，不会自动删。

### 10. 支持 Windows 7 / 32 位吗？
不支持。目标为 Windows 10/11 x64，依赖现代 DPI 与 Win32 API（实测环境 Windows 11 10.0.22621）。

### 11. 能换成更大的模型或其它语言吗？
可以，改 `kModelDirRel` 与 `InitRecognizer()` 中的模型路径/类型即可（需重新编译）。当前只内置并验证了中文流式 Zipformer int8。
