<div align="center">
  <img src="assets/banner.svg" width="100%" alt="VoiceIME banner" />

  # VoiceIME

  **Windows 纯本地语音输入条 —— 点一下就能一直说，停顿自动断句上屏**

  不联网 · 不登录 · 不订阅 · 不按分钟计费 · 没有 Electron / Python 运行时

  [![Windows 10/11 x64](https://img.shields.io/badge/Windows-10%20%7C%2011%20x64-0078D4?logo=windows&logoColor=white)](#)
  [![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)](#)
  [![100% 本地离线](https://img.shields.io/badge/100%25-本地离线-2ea44f)](#)
  [![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
  [![Release](https://img.shields.io/github/v/release/HongJintao/VoiceIME?style=flat-square&color=2ea44f)](https://github.com/HongJintao/VoiceIME/releases)
  [![Downloads](https://img.shields.io/github/downloads/HongJintao/VoiceIME/total?style=flat-square)](https://github.com/HongJintao/VoiceIME/releases)
  [![sherpa-onnx](https://img.shields.io/badge/ASR-sherpa--onnx-ff6f00)](https://github.com/k2-fsa/sherpa-onnx)
  [![GitHub stars](https://img.shields.io/github/stars/HongJintao/VoiceIME?style=social)](https://github.com/HongJintao/VoiceIME/stargazers)

  **[⬇️ 下载 v1.1.0 完整包（约 300 MB）](https://github.com/HongJintao/VoiceIME/releases/download/v1.1.0/VoiceIME-win-x64-v1.1.0.zip)** · [Releases](https://github.com/HongJintao/VoiceIME/releases) · [源码构建](docs/BUILD.md) · [FAQ](docs/FAQ.md) · [English](README.en.md)

</div>

---

## 一句话：它是什么？

屏幕最顶上挂一条 **0.8 MB 的 C++ 悬浮条**：点「点按说话」或「持续监听」，对着麦克风说，识别出来的字直接落进**当前光标所在的任何窗口**——微信、Word、浏览器、IDE、终端都行。整个识别过程**全在本机 CPU 上跑**，装好之后就不用再联网。

再配一套带 **1 亿参数本地小模型** 的拼音输入法（Nova 星语，Rime 内核）：打字时每按一个键，小模型结合上文给整句候选重新打分，整句盲打直接上屏。

> 简单说：**把「语音转文字」和「拼音打字」都做成不联网的桌面能力，而且不抢你的焦点、不打断你的工作流。**

**⭐ 如果它帮到你，点个 Star 是对作者最直接的鼓励；Star 多了也会有更多人把问题反馈回来，让这个工具变更好用。**

## 30 秒看懂

| 待机（顶部置顶） | 点按说话（实时预览） | 持续监听（停顿自动上屏） |
|:---:|:---:|:---:|
| ![待机](assets/screenshots/idle.png) | ![点按说话](assets/screenshots/point-click.png) | ![持续监听](assets/screenshots/continuous.png) |

## 它能解决什么？

| 场景 | 常见方案 | VoiceIME |
| --- | --- | --- |
| 微信 / 文档 / 邮件里想说一段 | 手机语音输入 → 复制粘贴到电脑 | 悬浮条点一下，识别文字直接进光标处 |
| 口述长内容、念稿、写周报 | 按住说话每句按一次；或云端听写按分钟收费 | **持续监听**：停顿约 1 秒自动断句并上屏，可以一直说 |
| 没网 / 内网 / 涉密环境 | 云端听写断网就废；音频还要上传 | 模型全在本地，拔网线照常工作 |
| 打字慢、候选要翻页 | 传统 n-gram 选词 | 本地 1 亿参数小模型给整句候选项重排 |
| 换电脑不想重新折腾 | 手动配一堆 | `backup.bat` 一键备份，`restore.bat` 一键迁移 |

## 功能清单

### 🎙 语音输入（自研 `VoiceIME.exe`）

- **一键持续开启语音输入**：屏幕最前端悬浮按钮，提供两种模式——**点按输入** 与 **持续监听输入**；再按一次关闭。
- **点按说话**：`Ctrl+Alt+S`（或点按钮）开始听，再按结束并上屏，说话过程中状态栏实时预览识别文字。
- **持续监听**：`Ctrl+Alt+C`（或点按钮）一直听，停顿约 1 秒自动断句上屏，可连续说多句。
- **不抢焦点**：`WS_EX_NOACTIVATE` + `MA_NOACTIVATE`，点悬浮条不会打断你正在编辑的窗口；文字用 `SendInput` Unicode 逐字上屏（也可切剪贴板粘贴）。
- **句末自动标点**：v1.1 新增 `auto_punct`，句末没有标点时自动补「。」（可关）。
- **热词 / 纠错替换**：`hotwords.txt` 每行 `原文=>替换成`，改完保存立即生效（v1.1 起按修改时间缓存，不再每句读盘）。
- **悬浮条**：顶部置顶、可拖动、位置自动记忆、可收起；托盘图标右键菜单；单实例；出错会在条上提示。
- **全局热键可自定义**：`config.ini` 里 `point_hotkey` / `continuous_hotkey`，支持 `Ctrl/Alt/Shift/Win + A-Z / 0-9 / Space / F1-F24`。
- **选择录音设备**：`input_device` 可指定麦克风或「立体声混音」内录；启动时把可用设备列表写进 `voiceime.log`。
- **自带自检**：`VoiceIME\selftest.bat` 不建窗口、不录音，直接跑识别管线验证模型与运行库。

### ⌨️ 智能拼音输入法（Nova 星语 1.0.6.2，Rime 内核）

- 全拼 + 小鹤 / 自然码 / 微软 / 搜狗四种双拼；整句盲打；拼错自动纠正
- 本地 **1 亿参数中文 GPT-2**（量化约 111 MB）逐键结合上文给整句候选重新打分
- 选词自学习、辅助码、表情 / 符号 / 日期插件、自定义短语、`Shift` 中英切换、皮肤
- 上游公开测试：6486 句里 80.6% 一字不差（来自 Nova 官方测试数据）

> 只想要语音条也可以不装 Nova：`install.ps1 -NoNova`。

### 📦 安装 / 备份 / 迁移 / 卸载

- `install.bat`：一键安装（装 Nova 向导 → 复制 VoiceIME 到 `%LOCALAPPDATA%\Programs\VoiceIME` → 快捷方式 + 开机自启 → 启动），升级自动保留旧配置与热词
- `backup.bat`：把 `config.ini`、`hotwords.txt`、日志和 `%APPDATA%\Nova` 词库打成桌面 zip
- `restore.bat`：新电脑先 `install.bat`，再恢复备份（或把 zip 拖到 `restore.bat` 上）
- `uninstall.bat`：清理程序、自启、快捷方式

## 🚀 快速开始

**环境**：Windows 10 / 11 x64，有麦克风；建议 8 GB 内存、2 核以上 CPU。

1. 从 [GitHub Releases](https://github.com/HongJintao/VoiceIME/releases) 下载 [VoiceIME-win-x64-v1.1.0.zip](https://github.com/HongJintao/VoiceIME/releases/download/v1.1.0/VoiceIME-win-x64-v1.1.0.zip)
   - 大小 302,903,549 字节（约 300 MB），MD5：`10a0c85839864296d83a8278576414b2`
2. **完整解压**到任意目录（不要只把 `VoiceIME.exe` 拖出来，模型和 DLL 要一起）。
3. 双击 `install.bat`，UAC 点「是」；跟着 Nova 星语向导装完（推荐「全拼」）。
4. 屏幕顶部出现悬浮条 → 按 `Ctrl+Alt+S` 或点「点按说话」开始用。
5. 任务栏输入法里看不到「Nova 星语」？注销重登一次。

> ⚠️ 程序未签名，SmartScreen 可能提示「未知发布者」→ 点「更多信息」→「仍要运行」。
> 目标窗口如果是「以管理员身份运行」的，VoiceIME 也要以管理员身份启动（Windows UIPI 限制）。

## 操作速查

| 想做什么 | 怎么做 |
|---|---|
| 点按说一句 | 点悬浮条「点按说话」，或按 `Ctrl+Alt+S`；再按一次结束并上屏 |
| 开启 / 关闭持续监听 | 点悬浮条「持续监听」，或按 `Ctrl+Alt+C` |
| 调整断句快慢 | `config.ini` → `endpoint_silence=0.8`（秒，0.3–5.0） |
| 关掉自动句号 | `config.ini` → `auto_punct=0` |
| 改热键 | `config.ini` → `point_hotkey` / `continuous_hotkey`，重启生效 |
| 热词 / 纠错 | 编辑 `hotwords.txt`（`原文=>替换成`），保存即生效 |
| 移动 / 收起 | 按住空白处拖动；点 `×` 收起，双击托盘图标恢复 |
| 拼音打字 | 切到「Nova 星语」输入法，整句打完按空格；单按 `Shift` 切中英文 |
| 自检语音识别 | 双击 `VoiceIME\selftest.bat` |

## 配置一览 `VoiceIME\config.ini`

```ini
[general]
point_hotkey=Ctrl+Alt+S        ; 点按说话热键
continuous_hotkey=Ctrl+Alt+C   ; 持续监听开关热键
threads=2                      ; 语音模型推理线程数（1-8）
paste_mode=sendinput           ; sendinput=逐字模拟键盘（推荐）；clipboard=剪贴板粘贴
append_space=0                 ; 1=每次上屏后追加一个空格
auto_punct=1                   ; 1=句末自动补「。」（v1.1 新增）
endpoint_silence=0.8           ; 持续监听：静音多少秒后断句（v1.1 新增，0.3-5.0）
input_device=-1                ; 录音设备索引，-1=系统默认；可用索引见 voiceime.log
[window]
x=-999999                      ; 悬浮条位置；-999999=自动（顶部居中）
y=-999999
```

## 技术选型：为什么是它们

| 部件 | 选择 | 为什么 |
|---|---|---|
| 输入法内核 | Nova 星语（Rime / 小狼毫，C++） | 开源 C++ 输入法事实标准，TSF 接入、词库、双拼、纠错、皮肤、插件齐全——不重复造轮子 |
| 端载选词小模型 | 中文 GPT-2 1 亿参数，量化 111 MB（Nova 内置） | 最贴「输入法选词」场景：每按一键结合上下文给整句候选重排；CPU 每键约 10–66 ms；比 n-gram 准，比 0.5B–1.5B LLM 快一个数量级 |
| 语音识别 | sherpa-onnx 流式 Zipformer 中文 int8（2025-06-30） | 边说边出字、纯 CPU 实时（2 线程约 0.18 倍实时率）、中英混说、约 160 MB；比 Whisper 延迟低，比近 1 GB 的流式 Paraformer 小得多 |
| 推理库 | sherpa-onnx v2.0.4 Windows x64 预编译（MT 静态 CRT） | 官方 C++ 库，免装 VC++ 运行库 |
| 悬浮条 | 自研 C++17 / Win32（GDI 自绘 + waveIn + SendInput） | 单文件、0.8 MB、常驻内存小，无 Electron / Python 依赖 |

![架构图](assets/architecture.svg)

## 🧪 实测记录（只写测过的）

在 Windows 11（10.0.22621，x64，i5-13450HX / 24 GB）云电脑上实测：

- [x] 交叉编译通过：llvm-mingw clang → `PE32+ executable (GUI) x86-64`，只依赖系统 DLL + `sherpa-onnx-c-api.dll`
- [x] 启动 & 热键：`RegisterHotKey` 两个热键均成功（`voiceime.log`：`ok=1`）
- [x] 悬浮条按钮鼠标点击实测：点按 / 持续监听 / 停止上屏状态切换正常（200% DPI）
- [x] 识别自检（`--selftest`）：
  - `0.wav` → `对我做了介绍啊那么我想说的是呢大家如果对我的研究感兴趣呢`（3.8 秒，含加载模型）
  - `1.wav` → `重点呢想谈三个问题首先呢就是这一轮全球金融动荡的表现`（3.6 秒）
- [x] 端到端（立体声混音回环 → 识别 → SendInput 上屏）：点按模式与持续监听（停顿自动断句）均验证通过
- [x] v1.1.0：主程序运行时 `--selftest` 正常（不再被单实例锁拦截）；启动日志输出 `auto_punct=1 silence=0.80`
- [ ] 真人对着麦克风说话：云电脑没有真人说话条件，用「立体声混音」回环走的是同一条 waveIn → 识别 → 上屏链路
- [ ] `install.bat` 完整跑一遍 Nova 图形向导 / 托盘菜单 / 拖动：未做自动化实测

> 遇到问题请把 `VoiceIME\voiceime.log` 附在 Issue 里。

## v1.1.0 更新

- 新增 `auto_punct`：句末无标点时自动补「。」（默认开，可关）
- 新增 `endpoint_silence`：持续监听断句静音时长可调（默认 0.8 秒）
- 点按模式也实时预览识别文字
- 热词表按 mtime+size 缓存：改完保存即生效，不再每句读盘
- 去掉 100 ms 轮询重绘定时器，监听时不再空转刷新
- 修复：主程序已运行时 `--selftest` 被单实例锁拦下

完整历史见 [CHANGELOG.md](CHANGELOG.md)。

## 已知限制（不藏着）

- 语音模型偏向普通话，方言 / 口音重时准确率下降；数字输出为汉字形式（「十五」）
- `auto_punct` 只是句末补「。」，不做句内逗号；`hotwords.txt` 是上屏前文本替换，不是声学热词
- 未签名程序，SmartScreen 可能提示
- 管理员权限窗口需要 VoiceIME 也以管理员运行
- 安装包约 300 MB：包含 160 MB 语音模型 + 158 MB Nova 安装包，属正常体积

## 目录结构（仓库）

```
VoiceIME/
├─ README.md / README.en.md / LICENSE / CHANGELOG.md
├─ install.bat|ps1  uninstall.bat|ps1  backup.bat|ps1  restore.bat|ps1
├─ 安装说明（先读我）.txt
├─ VoiceIME/                 # 语音条默认配置（二进制与模型见 Release 发布包）
│  ├─ config.ini / hotwords.txt / selftest.bat
├─ src/                      # 单文件 C++17 源码 + 资源 + 构建脚本
│  ├─ voiceime.cpp / voiceime.rc / build.sh / make_icon.py
├─ scripts/make_release.sh   # 组装发布包
├─ docs/                     # FAQ / BUILD / ROADMAP / Release Notes
├─ assets/                   # banner.svg / architecture.svg / screenshots/
└─ .github/                  # Issue / PR 模板 / Release 工作流
```

发布包（zip）里的目录：`VoiceIME\`（exe + dll + 模型 + 自检音频）、`Nova-1.0.6.2-installer.exe`、上面那些脚本。

## 路线图

见 [docs/ROADMAP.md](docs/ROADMAP.md)（句内标点、按住说话、设备选择、安装向导 GUI 等）。

## 参与贡献

- 有想法 / 遇到 Bug：直接开 [Issue](https://github.com/HongJintao/VoiceIME/issues)
- 想改代码：`src/voiceime.cpp` 单文件约 1200 行，欢迎 PR（见 [CONTRIBUTING.md](CONTRIBUTING.md)）
- 觉得好用：**点个 Star ⭐**，或者把它转给同样被「复制粘贴语音」折磨的朋友

## 致谢与许可

- VoiceIME 自研源码：[MIT](LICENSE)
- [Nova 星语](https://github.com/nova-ime/nova-windows)：GPL-3.0，发布包内安装器为上游原样文件、未修改
- [Rime / librime](https://github.com/rime/librime)：BSD-3-Clause
- [sherpa-onnx](https://github.com/k2-fsa/sherpa-onnx)：Apache-2.0；语音模型为官方 asr-models 发布件
- 详见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)

---

<div align="center">
  如果这个项目让你少按了几次 Ctrl+C / Ctrl+V —— <b>点个 ⭐ Star 再走吧</b>
</div>
