# 常见问题（FAQ）

### 1. 悬浮条点按钮会不会把我正在打的字弄丢？
不会。悬浮条是 `WS_EX_NOACTIVATE` + 处理 `WM_MOUSEACTIVATE` 返回 `MA_NOACTIVATE`，点击时不抢前台焦点；识别结果用 `SendInput` Unicode 发到当前前台窗口。

### 2. 为什么识别结果没有逗号？
流式 Zipformer 中文 int8 模型本身不输出标点。`auto_punct=1`（默认开）会在句末没有标点时自动补一个「。」；句内标点后续可接 sherpa-onnx 标点模型。

### 3. 数字为什么是「十五」而不是 15？
模型输出即汉字形式。可用 `hotwords.txt` 做简单替换，或等后续版本加数字规整。

### 4. 按了热键没反应？
- 看 `XuyuanIME\xuyuan.log` 里 `start hotkey ... ok=1` 是否两个都是 1（为 0 说明热键被别的软件占用，去 设置 → 语音 换一个）。
- 目标窗口若是管理员权限，语音条也要以管理员身份启动（Windows UIPI 限制）。

### 5. 怎么换语音模型？
把任意 sherpa-onnx 流式模型文件夹放到 `XuyuanIME\models\`，在 设置 → 高级（或 `config.ini` 的 `[asr]`）里改 `model_dir` 与 encoder / decoder / joiner / tokens 四个文件名即可，保存即生效。

### 6. Win+H 拦截为什么没反应？
`intercept_win_h` 默认是 0，要在 设置 → 高级（或 `config.ini`）里改成 1 并重启语音条。生效时 `xuyuan.log` 会出现 `WIN+H intercepted`。屏幕键盘的麦克风按钮属于系统私有 UI，若你的系统版本不发送 `Win+H`，就无法拦截。

### 7. 候选框怎么改成我喜欢的颜色？
设置 → 外观，选一套预设或直接填 6 位 `RRGGBB`；保存后 `settings.ini` 的 `[ui]` 段立即热加载。语音条同理（`config.ini` 的 `[bar_*]`）。

### 8. 词库导入会覆盖我的自学习词吗？
不会。导入按「词 + 全拼」去重，权重取大合并，不动自学习记录。热梗在线更新也只合并 `user_dict.tsv`。

### 9. 旧版 VoiceIME 的数据怎么办？
安装 v3 时 `install.ps1` 会把 `%APPDATA%\VoiceIME` 复制迁移到 `%APPDATA%\XuyuanIME`（目标已存在则跳过），CLSID 不变，直接升级。
