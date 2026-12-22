# Changelog

本项目遵循 [语义化版本](https://semver.org/lang/zh-CN/)。

## [v2.2.0] - 2026-12-23 — 上下文语言模型 + Win10/11 触摸键盘 / 触屏

### 新增
- **上下文语言模型（词 bigram）**：`dict\bigram.bin`（VBIGM01，10.12 MB，1,529,644 条相邻词搭配，10.12 MB 由中文维基 20231101 + LCCC 统计、jieba 分词、去繁体变体、每前词最多 256 后继、`int16` 量化）
  - 引擎 DP 边权：`0.8·P(w|prev) + 0.2·P(w)`（插值，未命中退回 `P(w)`，再加用户词权重）；`EngineSettings.lm`（默认开）+ `LoadBigram(path)`
  - 跨句上下文：`Commit()` 记下上一句最后一个词作为下一句第一词的 `prev`
  - 效果：`zheshiyigeceshi` → 这是一个测试（原：这时一个测试）、`tahenxihuannizhegexiangmu` → 他很喜欢你这个项目、`woxiangqugongyuanwan` → 我想去公园玩、`niyoukongma` → 你有空吗、打完「今天」再打 `tianqi` → 天气
  - 构建工具 `scripts/lm_builder.py`；Linux 自检 50/50（含 LM 重排 / 跨上屏上下文 / 开关对比）
- **Win10/11 触摸键盘（触控优化布局）**：
  - 实现 `ITfFunctionProvider` + `ITfFnGetPreferredTouchKeyboardLayout`（`GetLayout` 返回 `TKBLT_OPTIMIZED` + `TKBL_OPT_SIMPLIFIED_CHINESE_PINYIN = 0x0804`），`Activate` 时用 `ITfSourceSingle::AdviseSingleSink(tid, IID_ITfFunctionProvider)` 注册
  - `VK_PACKET`（触摸键盘 / `SendInput` Unicode）字符：`GetKeyboardState` + `ToUnicode` 解码 → 组字、`'` 分隔、退格、空格首选、回车原样上屏、Esc 取消、1–9 选词、中文标点映射
  - 触摸键盘候选页键：`0xF003` 下一页、`0xF004` 上一页；非组合态的中文模式里字母与中文标点不泄漏到应用
- **触屏候选窗**：
  - 条目加高加大（`fontSize+14`，间距 20，宽度 +10）；独立可点的 ◀ ▶ 翻页按钮与居中页码；`HitTest` 支持 `-2/-3`
  - 作为宿主窗口 owned window（`GWLP_HWNDPARENT`）；`NotifyWinEvent(EVENT_OBJECT_IME_SHOW/HIDE/CHANGE)`
  - `IFrameworkInputPane` / `IFrameworkInputPaneHandler` 监听触摸键盘显隐与位置，`CandidateWindow::SetKeyboardRect` 让候选窗自动避开键盘（翻到光标上方或键盘上沿）；`WM_DPICHANGED` 动态缩放
  - `src/ime/touch_keyboard.h`：补 mingw 缺的接口 / GUID 定义（Windows SDK `ctffunc.h` / `shobjidl.h`）
- **设置界面**：新增「上下文语言模型」复选框（`lm=1`，默认开）
- **安装脚本**：`install.ps1` 复制 `dict\bigram.bin`；新增 `scripts/build_ime.sh` 一键交叉编译 4 个 exe/dll

### 清理
- **只发一个普通版**：不再提供 `ime-only` 精简包，Release 只挂 `VoiceIME-v2.2.0.zip`
- zip 内 `src/` 与仓库源码树一致，去掉重复源文件副本

### 验证
- 引擎自检：Linux 无 LM 44/44、带 bigram 50/50；39 字母整句平均 95.8 ms/轮（约 2.5 ms/键，无 LM 58 ms/轮）
- 天池-HONG（Windows 11 x64）实机：自检 50/50；记事本长句选词与跨句上下文全部通过；候选窗鼠标点击 ◀ 翻页（1/10→2/10）与点选候选正确上屏（豆包输入框宿主实测）；`SendInput` Unicode（`VK_PACKET`）在 Win11 新版记事本不进入 TIP 的 `OnKeyDown`（已加日志确认），故翻页键以候选窗 ◀ ▶ 按钮为实机验证路径
- 注册 `TFCAT_TIPCAP_IMMERSIVESUPPORT` 类别，声明兼容 WinUI/UWP 宿主（`ime_setup.cpp`）

## [v2.1.0] - 2026-12-23 — 从「能打字」到「像输入法」

### 新增
- **设置界面** `VoiceIME-Settings.exe`（Win32 原生 GUI，无第三方依赖）：9 组模糊音开关（zh=z / ch=c / sh=s / n=l / f=h / r=l / an=ang / en=eng / in=ing）+ 全开 / 仅平翘舌 / 全部关闭、简拼、渐进补全、每页候选数（5/7/9）、候选字号（16/20/24/28）、打开 / 清空用户词库、打开数据目录
- **热加载**：配置存 `%APPDATA%\VoiceIME\settings.ini`，DLL 每次按键比对 mtime，保存后下一次按键立即生效（无需重装 / 重启输入法）
- **渐进补全**：未打完的拼音 / 前缀也出候选（`n` → 你、`nih` → 你好、`zhongg` → 中国）
- **简拼**：每个字只打首字母（`nh`、`zgrm` → 中国人民、`wsm` → 为什么、`bj` → 北京），按词频排序，较全拼命中降权
- **模糊音**：词典 key 与输入走同一折叠函数（`FoldFuzzy`），模糊开启时自动重建索引；平翘舌 / 前后鼻音 / n-l / f-h / r-l 可选
- 引擎 `EngineSettings`（fuzzyMask / abbrev / prefix / maxCands）与 `SetSettings()` 运行期接口
- 设置界面快捷入口：`settings.bat`、安装时自动创建开始菜单「VoiceIME 设置」

### 修复 / 优化
- 修掉「必须打完整音节才出现候选窗」：现在任意前缀都会出候选
- 修掉简拼查表在短简拼拥挤时提前中断、漏掉长简拼（`wsm` → 为什么）的问题
- 修掉 n=l 模糊与 an/ang、in/ing 折叠不一致导致「向 / 新」等字打不出来的问题（折叠改为两遍处理）
- 每页候选数 / 字号不再写死在候选窗（5、20px），随设置生效
- 候选窗屏幕贴边时的定位与 DPI 缩放自适

### 验证
- 引擎自检 44/44（含简拼、模糊音、渐进、设置透传、持久化）
- Windows 11 x64 实机（天池-HONG）安装 + 记事本实测：`nih` / `nh` / 模糊 `zongguo` → 中国、设置界面截图验证

## [v2.0.0] - 2026-12-22 — 全自研里程碑

从 v2 起 VoiceIME **不再寄宿 Nova / Rime**，输入法本体完全自研。

### 新增
- 自研 Windows TSF 文本服务 `VoiceIME-IME.dll`（ITfKeyEventSink / ITfComposition / 自绘圆角候选窗 / 点选与滚轮翻页）
- 自研 C++17 拼音引擎：DP 整句解码（beam=24）、前缀分桶、用户词自学习（`%APPDATA%\VoiceIME\user_dict.tsv`）
- 自研词典 `dictionary.bin`（VDICT02，7.25 MB · 357,813 词条 · 409 音节），数据来自 jieba / phrase_pinyin / pypinyin（均 MIT）
- `VoiceIME-IME-Setup.exe`：`register` / `unregister` / `activate` 三个子命令
- `VoiceIME-IME-Selftest.exe`：引擎 25 项自检
- 完整键位：空格选首选 / 1-9 选词 / ←→·PgUp·PgDn 翻页 / Enter 原样上屏 / Esc 取消 / Backspace 退格 / 单击 Shift 中英切换
- 中文标点映射；组合中按标点 = 首选 + 中文标点
- 无候选时按空格/Enter 原样上屏
- v2 版 `install / uninstall / backup / restore` 脚本（TSF 注册 + 语言列表 TIP 管理 + 用户词库备份恢复）
- `docs/ARCHITECTURE-v2.md`

### 变更
- 安装路径不变（`%LOCALAPPDATA%\Programs\VoiceIME`），语音条 `VoiceIME.exe` 作为可选组件继续随完整包分发
- 系统输入法列表中显示为「VoiceIME 自研拼音」

### 已知限制
- 仅全拼；无模糊音 / 双拼 / 语言模型重排

## [v1.1.0] - 2026-12-22

### 新增
- `auto_punct`：句末没有标点时自动补「。」（默认开，`config.ini` 可关）
- `endpoint_silence`：持续监听自动断句的静音时长可配置（默认 0.8 秒，范围 0.3–5.0）
- 点按说话模式下也实时预览识别文字
- 仓库工程化：LICENSE / CHANGELOG / CONTRIBUTING / docs / Issue 与 PR 模板 / 架构图 / 发布组装脚本

### 优化
- 热词表按「修改时间 + 大小」缓存，文件不变不再每句读盘；改完保存仍立即生效
- 去掉 100 ms 轮询重绘定时器，监听时只在实际变化时刷新界面
- 启动日志补充 `auto_punct` 与 `silence` 配置值，便于排查

### 修复
- `--selftest` 不再被单实例互斥锁拦截（主程序已运行时也能跑自检）

## [v1.0.0] - 2026-12-22

- 首个版本：VoiceIME 悬浮条（点按说话 / 持续监听 / 全局热键 / 托盘 / 热词 / 自检）
- 一键安装 / 卸载 / 备份 / 恢复迁移脚本
- 集成 Nova 星语（Rime 内核 + 本地 1 亿参数小模型选词）安装包
- 发布 `VoiceIME-win-x64-v1.0.0.zip`
