# VoiceIME ⌨️🎤 · 全自研 Windows 拼音输入法

![Windows 10/11 x64](https://img.shields.io/badge/Windows-10%20%2F%2011%20x64-0078D4?logo=windows&logoColor=white)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![MIT](https://img.shields.io/badge/license-MIT-green)
![Offline](https://img.shields.io/badge/离线-零联网-blueviolet)
![No Runtime](https://img.shields.io/badge/第三方运行时-不需要-orange)

**不寄宿 Rime / 搜狗 / 微软拼音，也不是什么外挂插件。**  
VoiceIME 自己就是一个注册进 Windows 的 TSF 文本服务（输入法 DLL），里面塞了一颗纯 C++17 写的拼音引擎、一份 35.7 万词条的二进制词典和一份 10 MB 的词搭配语言模型。  
解压 → `install.bat` → 按 `Win+空格` 切到「**VoiceIME 自研拼音**」→ 打拼音，出候选（全拼 / 简拼 / 模糊音 / 长句按上下文选词，边打边出）。

> v2.2.0 新增 **上下文语言模型（词 bigram，纯本地）** 与 **Win10/11 触摸键盘触控优化布局 + 触屏候选窗**；v2.1.0 起完全自研；v1 时代"寄宿 Nova/Rime"的旧版留在 [Releases v1.1.0](https://github.com/HongJintao/VoiceIME/releases/tag/v1.1.0)。

---

## 📸 实机截图（Windows 11 · 记事本里真打出来的）

**整句长拼一次上屏** —— `jintiantianqihenhao` → `今天天气很好`

![整句](assets/screenshots/v2/01-changju.png)

**单字候选 + 数字选词** —— `xian` → 按 `5` 上屏「西安」

![候选](assets/screenshots/v2/02-xian.png)

**翻页** —— 方向键 / PgUp·PgDn / 候选窗滚轮，页脚 `2/5`

![翻页](assets/screenshots/v2/03-fanye.png)

---

## 🤔 为什么又造了一个轮子？

第一版 VoiceIME 只是个悬浮语音条，打字靠内置的 Nova 星语（Rime 内核 + GPT-2 选词）。装一次输入法要 160 MB 的别人家的安装器，
用户吐槽得很准：**这不就是套在别人输入法上的外挂插件吗？**

于是推倒重来，做成了一个"和别人平起平坐"的真输入法：

| | 以前（v1） | 现在（v2.2.0） |
|---|---|---|
| 输入法本体 | Nova 星语（Rime 内核），别人的 | **自研 TSF DLL** `VoiceIME-IME.dll`，自己的 |
| 选词引擎 | Rime + 本地 GPT-2 | **自研 C++17 拼音引擎**（DP 整句解码 + 简拼 + 模糊音 + 渐进补全 + 自学习 + **词 bigram 上下文语言模型**） |
| 词库 | Rime 自带 | **自研词典** `dictionary.bin`：7.25 MB · 357,813 词条 · 409 音节 + `bigram.bin`：10.1 MB · 1,529,644 条词搭配 |
| 触摸键盘 | 无 | **Win10/11 触控优化拼音布局**（`ITfFnGetPreferredTouchKeyboardLayout`）+ 候选窗避让键盘 |
| 安装 | 跑 Nova 安装向导 | **一个 `install.bat`**，不用再装任何输入法 |
| 系统里叫什么 | Nova 星语 | **VoiceIME 自研拼音** |

语音条（`VoiceIME.exe`，sherpa-onnx 流式 Zipformer int8，纯本地）作为可选组件一起打包，不互相依赖。

---

## 📦 下载安装

到 [Releases](https://github.com/HongJintao/VoiceIME/releases/tag/v2.2.0) 下载（**只发一个普通版本，不搞精简版**）：

| 包 | 大小 | 内容 |
|---|---|---|
| **`VoiceIME-v2.2.0.zip`** | 约 160 MB | 自研输入法 + 设置界面 + 词典与语言模型 + 悬浮语音条（含语音模型）+ 安装/备份脚本 + 源码 |

**3 步上手：**

1. 解压 zip，双击 **`install.bat`**（会弹 UAC 请求管理员权限，点「是」）
2. 在记事本 / 浏览器 / 任意输入框按 `Win+空格` 或 `Ctrl+Shift`，切到「**VoiceIME 自研拼音**」
3. 打 `nihao` → 空格，完成 🎉  设置：开始菜单搜「**VoiceIME 设置**」或双击包内 `settings.bat`

**卸载 / 备份 / 迁移：**

- `uninstall.bat`：注销 TSF 输入法、从语言列表移除、删程序（默认保留 `%APPDATA%\VoiceIME` 用户词库，可加 `-KeepUserData` 控制）
- `backup.bat`：把 `%APPDATA%\VoiceIME` 用户词库 + 设置 + 配置/热词打成 zip
- `restore.bat [备份zip]`：新机器装好 v2 后一键还原

---

## 🆕 v2.2.0 新增：长句会说人话 + 触屏能打

| 能力 | 怎么用 | 说明 |
|---|---|---|
| **上下文语言模型（词 bigram）** | 默认开启，设置界面可关 | `zheshiyigeceshi` → **这是一个测试**（以前是「这时一个测试」）；`tahenxihuannizhegexiangmu` → **他很喜欢你这个项目**；`woxiangqugongyuanwan` → **我想去公园玩**；`niyoukongma` → **你有空吗**。DP 边权由 `P(w)` 换成插值 `0.8·P(w\|prev)+0.2·P(w)`，并带上**上一句上屏的最后一个词**做上下文（打完「今天」再打 `tianqi` → 天气） |
| **Win10/11 触摸键盘触控优化布局** | 点任务栏触摸键盘图标 | 实现 `ITfFunctionProvider` + `ITfFnGetPreferredTouchKeyboardLayout`，告诉系统切到**简体中文拼音触控优化布局**（`TKBLT_OPTIMIZED / 0x0804`）；另注册 `TFCAT_TIPCAP_IMMERSIVESUPPORT` 类别声明兼容 UWP / WinUI 宿主；`VK_PACKET`（触摸键盘 / `SendInput` Unicode）字符输入与 `0xF003` 下一页 / `0xF004` 上一页翻页键已接入（Win11 记事本实测不把 `VK_PACKET` 送入 TSF 按键回调，触屏翻页请用候选窗 ◀ ▶ 按钮） |
| **触屏候选窗** | 手指直接点候选 / 点 ◀ ▶ 翻页 | 条目加高加大、翻页做成独立可点按钮；作为宿主窗口的 owned window；`NotifyWinEvent(EVENT_OBJECT_IME_SHOW/HIDE/CHANGE)` 支持轻量消除；`IFrameworkInputPane` 取触摸键盘区域，**候选窗自动浮到键盘上方**不遮挡；多屏/DPI 变化重算 |
| **一个版本** | 只下 `VoiceIME-v2.2.0.zip` | 不再发 `ime-only` 精简包；仓库源码树与 zip 内 `src/` 一致，没有重复源文件 |

## 🆕 v2.1.0 新增：从「能打字」到「像输入法」

| 能力 | 怎么用 | 说明 |
|---|---|---|
| **设置界面** `VoiceIME-Settings.exe` | 开始菜单「VoiceIME 设置」/ `settings.bat` | 模糊音 9 组开关 + 简拼 + 渐进补全 + 每页候选数（5/7/9）+ 候选字号（16/20/24/28）+ 打开/清空用户词库；**保存即热加载，不用重装、不用重启** |
| **渐进补全** | `n` → 你；`nih` → 你好；`zhongg` → 中国；`shuruf` → 输入法 | 没打完拼音、只打前缀也先出候选（之前必须打完整音节才出） |
| **简拼** | `nh` → 你好 / 女孩 / 南海；`zgrm` → 中国人民；`wsm` → 为什么；`bj` → 北京 | 每个字只打首字母，可和全拼混合着打 |
| **模糊音** | 设置界面勾选后：`zongguo` → 中国、`cifan` → 吃饭、`lihao` → 你好、`xian` 也能出「向」 | 9 组可选：zh=z、ch=c、sh=s、n=l、f=h、r=l、an=ang、en=eng、in=ing；一键「全开 / 仅平翘舌 / 全部关闭」 |
| **候选窗可调** | 设置界面 | 每页 5 / 7 / 9 个候选，字号 16 / 20 / 24 / 28 随 150% 缩放自适应 |
| **修掉的小毛病** | — | 组合中翻页后选词下标错位、简拼候选被挤掉、选词后用户词字母串不完整等 |

设置存在 `%APPDATA%\VoiceIME\settings.ini`，输入法每次按键比对文件时间戳，改了立刻生效。

---

## ⌨️ 键位速查

| 按键 | 作用 |
|---|---|
| 字母 `a-z` | 全拼组字，实时出候选（组合串带下划线） |
| `空格` | 选当前页第 1 个候选；无候选时原样上屏 |
| `1`–`9` | 选对应当前页候选 |
| `←` `→` / `PgUp` `PgDn` / 候选窗滚轮 / 候选窗 ◀ ▶ 按钮 / 触摸键盘候选页键（`0xF004` 上页 · `0xF003` 下页，宿主路由 `VK_PACKET` 时生效） | 翻页 |
| `Enter` | 把当前字母原样上屏（英文） |
| `Esc` | 取消本次组合 |
| `Backspace` | 删一个字母；删完取消组合 |
| 单击 `Shift` | 中文 / 英文模式切换（`Ctrl`/`Alt` 按住时不触发） |
| 中文模式下的 `,` `.` `;` `:` `?` `!` `[` `]` `\` 等 | 直接上屏中文标点 `，。；：？！「」、` |
| 组合中按标点 | 先上屏当前首选，再跟一个中文标点（`nihao,` → `你好，`） |

候选窗支持鼠标点选与触屏点选（实机验证：点 ◀ ▶ 翻页、点候选直接上屏）；触摸键盘（触控优化布局）打出的普通字母键走正常按键通道，已可用；`VK_PACKET` 字符与翻页键已在代码中接管，取决于宿主是否把 `VK_PACKET` 交给 TSF。

---

## ⚙️ 设置界面（v2.1.0 起，v2.2.0 加语言模型开关）

- **模糊音**：9 组独立开关；「全开」「仅平翘舌」「全部关闭」三个快捷键
- **输入选项**：☑ 简拼　☑ 渐进补全　☑ 上下文语言模型（`lm=1`，关掉退回纯词频）
- **外观**：每页候选数 5 / 7 / 9；候选字号 16 / 20 / 24 / 28
- **用户词库**：打开（记事本编辑 `user_dict.tsv`）／清空自学习记录
- 配置写在 `%APPDATA%\VoiceIME\settings.ini`，保存后下一次按键自动热加载

---

## 🏗 架构（一张图）

```
┌──────────────────────────── Windows 应用（记事本 / 浏览器 / Office / QQ …）
│   TSF 文本服务框架（msctf.dll）
│      ↕  ITfKeyEventSink · ITfComposition · ITfEditSession
│
│   VoiceIME-IME.dll                         ← 自研 C++17，静态链接，无运行时依赖
│    ├─ text_service.cpp      TSF 服务：收键、组字串、提交、标点、中英切换
│    │                         + ITfFunctionProvider / 触摸键盘 VK_PACKET 字符 / InputPane 避让
│    ├─ candidate_window.cpp  GDI 自绘圆角候选窗（翻页按钮、点击、DPI、避开触摸键盘）
│    └─ engine/engine.cpp     自研拼音引擎
│         ├─ dictionary.bin   7.25 MB · 357,813 词条 · 409 音节（VDICT02）
│         ├─ bigram.bin       10.1 MB · 1,529,644 条词搭配（VBIGM01，中文维基 + LCCC 统计）
│         ├─ 前缀分桶 + beam=24 DP   整句解码（词频 + bigram 上下文 + 用户词权重）
│         └─ %APPDATA%\VoiceIME\user_dict.tsv  用户词自学习（即时落盘）
│
├─ VoiceIME-IME-Setup.exe    注册 CLSID / 语言配置 / 激活（管理员）
├─ VoiceIME-IME-Selftest.exe 引擎自检（50 项，Windows 双击可跑）
└─ VoiceIME.exe（可选）       悬浮语音条：sherpa-onnx 流式 Zipformer 中文 int8，纯本地
```

细节见 [docs/ARCHITECTURE-v2.md](docs/ARCHITECTURE-v2.md)。

**词典与语言模型怎么来的（全部开源数据）：**
- 词表：`jieba` 词典（MIT） + `mozillazg/phrase_pinyin` 成语/短语库（MIT）
- 单字读音：`pypinyin` 音表 + 手工补充热词
- 构建脚本：[scripts/dict_builder.py](scripts/dict_builder.py) → 输出 `VDICT02` 二进制
- 词 bigram：中文维基百科 20231101 dump（CC BY-SA 4.0）+ LCCC 中文对话语料（Apache-2.0），jieba 分词统计、丢弃繁体变体、每前词最多 256 后继、量化 `int16`；脚本 [scripts/lm_builder.py](scripts/lm_builder.py) → `VBIGM01`

---

## ✅ 实测过什么（Windows 11 实机）

- `nihao` → `你好`；`jintiantianqihenhao` → `今天天气很好`（整句）
- `xian` → `先/县/现/线/西安`，按 `5` → `西安`
- `←`/`→` 翻页，页脚 `n/总页数` 正常；候选窗滚轮翻页正常
- 组合中按 `,` → 首选 + `，`；非组合态 `.` `,` → `。` `，`
- 单击 `Shift` 切英文：`nihao` 原样上屏；再按 `Shift` 切回中文
- `Enter` 原样上屏；`Esc` 取消；`Backspace` 逐字母退格；`zzzz` 无候选按空格 → 原样上屏
- `VoiceIME-IME-Selftest.exe`：**44/44 通过**（含简拼、模糊音、渐进补全、设置透传）
- v2.1.0 实机（Windows 11 x64 · 记事本）：`nih` 出候选 → 选词上屏；`nh` 简拼出候选；`zongguo` 开启 zh=z 模糊音后 → 中国（改 `settings.ini` 后**不重启直接热加载**）；设置界面 9 组模糊音 + 下拉框正确回显
- v2.2.0 实机（天池-HONG · Windows 11 x64）：自检 **50/50**（含 bigram 三句重排、跨上屏上下文、语言模型开关）；记事本 `jintiantianqihenhao` → 今天天气很好、`tahenxihuannizhegexiangmu` → 他很喜欢你这个项目、`woxiangqugongyuanwan` → 我想去公园玩；候选窗触屏交互实测通过：鼠标模拟点击 ◀ 翻页（1/10 → 2/10）、点选第 2 项正确上屏（在豆包输入框宿主实测同样唤起自研候选窗）；已注册 `TFCAT_TIPCAP_IMMERSIVESUPPORT`；实测确认 Win11 新版记事本不把 `SendInput` Unicode（`VK_PACKET`）送入 TIP 的 `OnKeyDown`（故 `0xF003`/`0xF004` 翻页键在记事本内无法实测，触屏翻页以候选窗 ◀ ▶ 按钮为准）；设置界面新开关截图
- 实测环境：Windows 11 x64，系统输入法语言栏切换正常，记事本（Win11 新版 Notepad）验证

---

## ⚠️ 已知限制 / 路线图

- 上下文语言模型是**词 bigram**（前一后一共现统计），不是神经网络 LM；`dict\bigram.bin` 缺失时自动退回纯词频（不报错）
- 触摸键盘的「触控优化布局声明 / `IFrameworkInputPane` 避让」按微软 IME 要求实现，但测试机无实体触屏，只做了日志级验证（`InputPane ready`）；`VK_PACKET`（含 `0xF003`/`0xF004` 翻页键）在 Win11 记事本不会到达 TIP 按键回调，触屏翻页与选词以候选窗 ◀ ▶ 按钮和点选为实机已验证路径；真实触屏手感需触屏设备再验一把
- 仅支持 **Windows 10/11 x64**（TSF 是 Windows 专属）；暂不支持双拼、自定义短语、深色候选窗
- 语音条与输入法尚不联动（语音结果走剪贴板 / SendInput，不经过 TSF 组合串）
- Checklist：✅ 上下文语言模型 ✅ 触摸键盘 / 触屏 ✅ 模糊音 ✅ 简拼 ✅ 渐进补全 ✅ 设置界面 ✅ 用户词管理；待办：双拼 / 自定义短语 / 深色候选窗 / 语音条联动 TSF

---

## 🛠 从源码构建（Linux → Windows 交叉编译）

需要：`llvm-mingw`（ucrt, x86_64-w64-mingw32-clang++）。

```bash
# 一步到位：DLL + 设置界面 + 注册器 + 自检 exe
TC=~/.local/llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64 bash scripts/build_ime.sh

# 引擎自检（Linux 本机，第三个参数可选 bigram.bin）
clang++ -O2 -std=c++17 src/engine/engine.cpp src/engine/selftest_main.cpp -o /tmp/ime_selftest
/tmp/ime_selftest dictionary.bin "" out/bigram.bin
```

`src/ime/touch_keyboard.h` 里补了 mingw 缺失的 `ITfFnGetPreferredTouchKeyboardLayout` / `IFrameworkInputPane` 接口定义与 GUID（按 Windows SDK `ctffunc.h` / `shobjidl.h` 原样）。

源码目录：`src/ime`（TSF）、`src/engine`（引擎）、`src/tools`（注册器）、`src/voiceime`（v1 语音条，保留）。

---

## 📄 许可

- 自研源码（`src/`、脚本、文档）：**MIT**，见 [LICENSE](LICENSE)
- 词典 / 语言模型数据来源与第三方组件：见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)（含中文维基 CC BY-SA 4.0、LCCC Apache-2.0）
- 语音条依赖 sherpa-onnx（Apache-2.0）与流式 Zipformer 模型，纯本地离线运行

---

**如果这个"自己写输入法引擎"的项目让您觉得有点意思，点个 ⭐ Star 就是最大的鼓励。**
