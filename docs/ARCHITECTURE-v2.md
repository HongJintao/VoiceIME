# VoiceIME v2 架构说明

## 组件

| 组件 | 源码 | 产物 | 作用 |
|---|---|---|---|
| TSF 文本服务 | `src/ime/` | `VoiceIME-IME.dll` | 注册为系统输入法（CLSID 见 `guids.h`），处理按键、组字、候选窗、上屏 |
| 拼音引擎 | `src/engine/` | 编进 DLL | 词典加载、DP 整句解码、用户词学习 |
| 注册工具 | `src/tools/ime_setup.cpp` | `VoiceIME-IME-Setup.exe` | `register <dll>` / `unregister` / `activate` |
| 引擎自检 | `src/engine/selftest_main.cpp` | `VoiceIME-IME-Selftest.exe` | 25 项单元测试 |
| 词典构建 | `scripts/dict_builder.py` | `dictionary.bin` | jieba + phrase_pinyin + pypinyin → VDICT02 |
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
- 首字母桶（bucket1）+ 双字母桶（bucket2）加速前缀匹配

## 引擎

- 输入：不带分隔的字母串（`jintiantianqihenhao`）
- 在「字母位置」上做 DP：每个可匹配词条是一条边，边权 = `ln(freq+1) + 用户词权重 - ln(总词频)`；beam=24
- 输出：top ≤ 60 候选，按文本去重（整句路径和单词路径共用同一候选列表）
- 用户词：`%APPDATA%\VoiceIME\user_dict.tsv`
  - 每次提交给对应词条加权（+0.35）
  - 多段整句（≤16 字母 / ≤12 字）会作为新词记入（freq=200, weight=0.8），即时落盘

## TSF 文本服务关键点

- 通过 `ITfSource::AdviseSink(ITfThreadMgrEventSink)` 监听焦点；`ITfKeystrokeMgr::AdviseKeyEventSink` 收键
- 组字使用 `ITfContextComposition::StartComposition`（QS `ITfContext` 拿 `ITfCompositionSink`）
- 每次修改通过同步 edit session（`TF_ES_SYNC | TF_ES_READWRITE`）完成
- 上屏用 `ITfInsertAtSelection::InsertTextAtSelection`，失败时回退 `selection.range->SetText`
- 候选窗：顶层无激活 GDI 窗口（`WS_EX_NOACTIVATE`），点选 / 滚轮回调 `OnCandidateClicked`
- 中英模式：单击 `Shift` 切换（`Ctrl`/`Alt` 按住不触发）；中文标点表见 `MapPunct`
- 日志：`%TEMP%\voiceime_ime.log`

## 注册 / 激活

```
CLSID  {7C3E9A21-5B41-4F0D-9E62-1A2B3C4D5E6F}   VoiceIME-IME.dll
Profile{7C3E9A22-5B41-4F0D-9E62-1A2B3C4D5E70}   LANGID 0x0804  「VoiceIME 自研拼音」
```

`ime_setup.cpp` 依次：写 `HKCR\CLSID\{...}\InprocServer32`（Apartment）→ `ITfInputProcessorProfiles::Register` / `AddLanguageProfile` / `EnableLanguageProfileByDefault` → `ITfCategoryMgr::RegisterCategory(TFCAT_TIP_KEYBOARD)`；`activate` 子命令做 `EnableLanguageProfile` + `SetDefaultLanguageProfile` + `ActivateLanguageProfile`。  
`install.ps1` 另外把 TIP 字符串 `0804:{CLSID}{Profile}` 加进 `zh-Hans-CN` 用户语言列表（`Set-WinUserLanguageList -Force`）。
