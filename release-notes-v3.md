# 许愿输入法 v3.0.0 ·「许愿成真」🎂

更名后的第一个正式版：从「一个会语音的输入法」，变成「一个懂上下文、能 DIY、可扩展的 AI 输入法」。

## 📦 下载

**`XuyuanIME-v3.0.0.zip`**（约 150 MB，唯一附件）——解压后双击 `install.bat`，`Win+Space` 切到「许愿输入法」即可打字；顶部语音条按 `Ctrl+Alt+S` 说话。

## ✨ 这一版「哇」在哪

- 🧠 **智能联想**：上屏「今天」→ 候选窗自己接 `晚上 / 早上 / 生日 / 中午 …`，按 `1-9` 选，选中后继续链式联想；上一句的实词也会参与下一句选词
- 🎨 **外观 DIY**：候选框 + 语音条：字体 / 字号 / 配色 / 圆角 / 间距 / 不透明度；5 套候选主题 + 3 套语音条主题，写进 ini 热加载
- 📚 **词库系统**：用户词库导出 `.zip`（`词库.md` + `user_dict.tsv` + `hotwords.txt`）或 `.md`；导入 `.zip/.md/.txt/.tsv`；热梗词库一键在线更新（`dicts/hotwords_feed.txt`，169 条 2024–2026 热梗）
- 🔧 **专业接口**：`config.ini` 换任意 sherpa-onnx 流式模型 / 解码方式 / beam / provider；`max_cands`、`lm_lambda`、`assoc` 可调
- ⚙️ **设置中心**：6 页 Tab（输入 / 外观 / 词库 / 语音 / 高级 / 关于），关于页含版本号、协议与更新记录
- 🎙️ **语音条**：实时录音电平条、托盘「打开设置…」、可选 `intercept_win_h=1` 拦截 `Win+H` 唤起许愿语音条
  （屏幕键盘的麦克风按钮是系统私有 UI，没有公开 API 可接管；它实际触发的是系统语音键入 Win+H，所以我们拦截的是 Win+H，边界如实写明）
- 🏷️ 全量更名「许愿输入法 / XuyuanIME」，旧版 `%APPDATA%\VoiceIME` 安装时自动迁移

## 🐞 补丁（已包含在本附件）

**补丁 2**
- 修复 `-` / `=` 不能翻页：组合状态下 `-` 上一页、`=` 下一页（与主流拼音一致，Shift 组合仍输出 `_` `+`）
- 修复候选窗出现在宿主窗口左上角而非光标处：对 `rcCaret` 为空的宿主（Chromium / Electron，如豆包、VS Code、浏览器）回退到 `GetCaretPos`，再回退到鼠标位置
- 修复设置中心「关于」页仓库地址一行被下方按钮遮挡
- 说明：旧版安装脚本的 COM 注册未更新指向新 DLL 时，Windows 仍会加载旧版 DLL —— 请重新运行 `install.bat` 或 `XuyuanIME-IME-Setup.exe register <新 DLL>`，并重启所有占用输入法的已开窗口

**补丁 3**
- 修复简拼/混拼不准：新增「简拼 + 全拼」混合匹配（`bru`→比如、`nhao`→你好、`shur`→输入），整词/逐音节混打都行
- 修复全拼被过度补全：补全惩罚随缺失字母数递增 —— `shur` 首选「输入」而不是「输入法」（`shuru` 仍是「输入」优先）
- 补齐中文标点：`(`→（、`)`→）、`Shift+'`→“ ”自动配对、`<`→《、`>`→》、`~`→～

## ✅ 验证状态（如实）

- 引擎自检 `XuyuanIME-IME-Selftest.exe`：**61/61 通过**（Windows 11 x64），含智能联想 7.6 用例与混合简拼 7.7 用例（`bru`→比如、`nhao`→你好、`shur`→输入、`shuru`→输入）
- `XuyuanIME-IME-Setup.exe activate`：Enable / SetDefault / Activate 三步 `hr=0x00000000`
- 实机点测：设置中心 6 页可打开；记事本内拼音候选、空格选词上屏、跨词上下文选词正常
- 补丁 3 已重新编译、重新注册并部署；已打开过的窗口需关闭重开才会加载新 DLL

## 🗣 许愿

下一步做什么，Issue 里说。完整更新记录见仓库 [CHANGELOG.md](https://github.com/HongJintao/VoiceIME/blob/main/CHANGELOG.md)。
