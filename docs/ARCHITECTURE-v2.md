# VoiceIME v2 架构说明

## 组件

| 组件 | 源码 | 产物 | 作用 |
|---|---|---|---|
| TSF 文本服务 | `src/ime/` | `VoiceIME-IME.dll` | 注册为系统输入法（CLSID 见 `guids.h`），处理按键、组字、候选窗、上屏、触摸键盘 |
| 拼音引擎 | `src/engine/` | 编进 DLL | 词典 / bigram 加载、DP 整句解码、用户词学习 |
| 注册工具 | `src/tools/ime_setup.cpp` | `VoiceIME-IME-Setup.exe` | `register <dll>` / `unregister` / `activate` |
| 设置界面 | `src/tools/settings_gui.cpp` | `VoiceIME-Settings.exe` | Win32 GUI 编辑 `%APPDATA%\VoiceIME\settings.ini` |
| 引擎自检 | `src/engine/selftest_main.cpp` | `VoiceIME-IME-Selftest.exe` | 50 项单元测试（含 LM；argv：dict [user] [bigram]） |
| 词典构建 | `scripts/dict_builder.py` | `dictionary.bin` | jieba + phrase_pinyin + pypinyin → VDICT02 |
| 语言模型构建 | `scripts/lm_builder.py` | `bigram.bin` | 维基 + LCCC 语料 → VBIGM01 |
| 一键编译 | `scripts/build_ime.sh` | 4 个 exe/dll | llvm-mingw 交叉编译 |
| 触摸键盘定义 | `src/ime/touch_keyboard.h` | 头文件 | `ITfFnGetPreferredTouchKeyboardLayout`、`IFrameworkInputPane` 接口与 GUID（补 mingw 缺失） |
| 语音条（可选） | `src/voiceime/` | `VoiceIME.exe` | sherpa-onnx 流式 Zipformer 本地语音输入，独立进程 |

## 词典格式 VDICT02

```
"VDICT02\0"
u32 n_words
u32 n_syll
音节名行 × n_syll（UTF-8，\n 分隔）
n_words × { float freq | u8 nsyll | u8 wlen | u16 syll[nsyll] | utf8 word }
```

- 7.25 MB，357,813 词条，409 个无调音节
- 首字母桶（bucket1）+ 双字母桶（bucket2）加速前缀匹配；`abbrevIdx` 前缀/简拼索引

## 语言模型格式 VBIGM01

```
"VBIGM01\0"
u32 n_words
u32 n_entries
u32 offsets[n_words+1]     // 前词 prev → 条目区间 [offsets[prev], offsets[prev+1])
u32 next[n_entries]        // 后继词 id（同 prev 内升序，可二分）
i16 q[n_entries]           // round(ln P(next|prev) * 256)
```

- 10.12 MB，1,529,644 条，词 id 与 `dictionary.bin` 词表一一对应（同形多音取最高频 id）
- 来源：中文维基百科 20231101（CC BY-SA 4.0）+ LCCC（Apache-2.0），jieba 分词统计、丢弃繁体变体、`--min-count 2 --max-followers 256`
- 加载：`Engine::LoadBigram(path)`；缺文件自动禁用；`EngineSettings.lm` 控制开关

## 引擎

- 输入：不带分隔的字母串（`jintiantianqihenhao`）；支持全拼 / 简拼 / 前缀补全 / 模糊音（`FoldFuzzy`）
- 在「字母位置」上做 DP：每个可匹配词条是一条边，beam=24
  - 边权（无 LM 或 `prev<0`）：`ln(freq+1) - ln(总词频)`，再加用户词权重
  - 边权（LM 开）：`ln(0.8·e^{q(prev→w)} + 0.2·P_uni(w))`；未命中 `P_uni(w)·0.2`，再加用户词权重；`prev` 取路径上一节点的词 id，第一词取 `ctxPrev`（上一句最后上屏的词）
- 输出：top ≤ 60 候选，按文本去重（整句路径和单词路径共用同一候选列表）
- 用户词：`%APPDATA%\VoiceIME\user_dict.tsv`
  - 每次提交给对应词条加权（+0.35）
  - 多段整句（≤16 字母 / ≤12 字）会作为新词记入（freq=200, weight=0.8），即时落盘
- 自测：无 LM 44 项 / 带 bigram 50 项；39 字母整句平均 95.8 ms/轮（约 2.5 ms/键）

## TSF 文本服务关键点

- 通过 `ITfSource::AdviseSink(ITfThreadMgrEventSink)` 监听焦点；`ITfKeystrokeMgr::AdviseKeyEventSink` 收键
- 组字使用 `ITfContextComposition::StartComposition`（QS `ITfContext` 拿 `ITfCompositionSink`）
- 每次修改通过同步 edit session（`TF_ES_SYNC | TF_ES_READWRITE`）完成
- 上屏用 `ITfInsertAtSelection::InsertTextAtSelection`，失败时回退 `selection.range->SetText`
- 候选窗：顶层无激活 GDI 窗口（`WS_EX_NOACTIVATE`），点选 / 滚轮回调 `OnCandidateClicked`
- 中英模式：单击 `Shift` 切换（`Ctrl`/`Alt` 按住不触发）；中文标点表见 `MapPunct`
- 设置：`%APPDATA%\VoiceIME\settings.ini`（`fuzzy_mask / abbrev / prefix / page_size / font_size / lm`），每次按键比对 mtime 热加载
- 日志：`%TEMP%\voiceime_ime.log`

## 触摸键盘 / 触屏（v2.2.0）

- 文本服务额外实现 `ITfFunctionProvider`（`GetType`=CLSID、`GetFunction(GUID_NULL)` 返回 `ITfFnGetPreferredTouchKeyboardLayout`）
- `ITfFnGetPreferredTouchKeyboardLayout::GetLayout` → `TKBLT_OPTIMIZED (2)` + `TKBL_OPT_SIMPLIFIED_CHINESE_PINYIN (0x0804)`
- `Activate`：`ITfThreadMgr::QueryInterface(IID_ITfSourceSingle)` → `AdviseSingleSink(tid, IID_ITfFunctionProvider, this)`；`Deactivate` → `UnadviseSingleSink` 并释放 InputPane
- 输入路径：`OnTestKeyDown/OnKeyDown` 遇 `VK_PACKET` → `DecodePacketChar`（`GetKeyboardState` + `ToUnicode(VK_PACKET, 0, ...)`，兜底 `lParam & 0xFFFF`）→ `HandlePacketChar`
  - `0xF003` 下一页 / `0xF004` 上一页；`\b`/`0x7f` 退格；`\r\n` 原样上屏；Esc 取消；`1–9` 选词；空格选首选；`'` 分隔；半角标点映射为中文标点
  - 组合中一律吃键；非组合态仅中文模式字母/中文标点吃键（`PacketEaten`）
- 避让：`ShowCandidates` → `UpdateKeyboardState()` 惰性 `CoCreateInstance(CLSID_FrameworkInputPane)`、`AdviseWithHWND(GetForegroundWindow(), handler, &cookie)`、`Location(&rc)` → `CandidateWindow::SetKeyboardRect(true, rc)`；`Showing/Hiding` 回调 `OnKeyboardChanged` → 刷新 `Location` 并移窗
- 候选窗：`Show(owner)` 设 `GWLP_HWNDPARENT`；`WM_DPICHANGED` 更新 `dpi_` 重算尺寸；`NotifyWinEvent(EVENT_OBJECT_IME_SHOW / HIDE / CHANGE, hwnd, OBJID_CLIENT, CHILDID_SELF)`
- 已注册 `GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT`（`{13a016df-560b-46cd-947a-4c3af1e0e35d}`，mingw 头缺失故手写）声明兼容 UWP/WinUI 宿主
- 实测边界：Win11 新版记事本不把 `SendInput` Unicode（`VK_PACKET`）交给 TIP 的 `OnKeyDown`，该路径只在路由 `VK_PACKET` 的宿主生效；触屏翻页/选词以候选窗 ◀ ▶ 按钮与点选为实机验证路径
- 未实现（可选）：UIA `AutomationId=IME_Candidate_Window`

## 注册 / 激活

```
CLSID  {7C3E9A21-5B41-4F0D-9E62-1A2B3C4D5E6F}   VoiceIME-IME.dll
Profile{7C3E9A22-5B41-4F0D-9E62-1A2B3C4D5E70}   LANGID 0x0804  「VoiceIME 自研拼音」
```

`ime_setup.cpp` 依次：写 `HKCR\CLSID\{...}\InprocServer32`（Apartment）→ `ITfInputProcessorProfiles::Register` / `AddLanguageProfile` / `EnableLanguageProfileByDefault` → `ITfCategoryMgr::RegisterCategory(TFCAT_TIP_KEYBOARD)`、`RegisterCategory(TFCAT_TIPCAP_IMMERSIVESUPPORT)`；`activate` 子命令做 `EnableLanguageProfile` + `SetDefaultLanguageProfile` + `ActivateLanguageProfile`。  
`install.ps1` 另外把 TIP 字符串 `0804:{CLSID}{Profile}` 加进 `zh-Hans-CN` 用户语言列表（`Set-WinUserLanguageList -Force`），并复制 `dictionary.bin`、`bigram.bin`。
