# 许愿输入法 v3 架构说明

> v2 时代定的文件名沿用至今（`docs/ARCHITECTURE-v2.md`），内容已更新到 v3.0.0。

## 组件

| 组件 | 源码 | 产物 | 作用 |
|---|---|---|---|
| TSF 文本服务 | `src/ime/` | `XuyuanIME-IME.dll` | 注册为系统输入法（CLSID 见 `guids.h`），处理按键、组字、候选窗、上屏、智能联想、触摸键盘 |
| 拼音引擎 | `src/engine/` | 编进 DLL | 词典加载、DP 整句解码、上下文 bigram 重排、用户词学习、上屏联想 |
| 注册工具 | `src/tools/ime_setup.cpp` | `XuyuanIME-IME-Setup.exe` | `register <dll>` / `unregister` / `activate` |
| 引擎自检 | `src/engine/selftest_main.cpp` | `XuyuanIME-IME-Selftest.exe` | 56 项单元测试（argv：dict [user] [bigram]） |
| 设置中心 | `src/tools/settings_gui.cpp` | `XuyuanIME-Settings.exe` | 6 页 Tab：输入 / 外观 / 词库 / 语音 / 高级 / 关于 |
| 词典构建 | `scripts/dict_builder.py`、`lm_builder.py` | `dictionary.bin`、`bigram.bin` | jieba + phrase_pinyin + pypinyin → VDICT02；语料共现 → bigram |
| 语音条 | `src/voiceime/` | `XuyuanIME\XuyuanIME.exe` | sherpa-onnx 流式 Zipformer 本地语音输入，独立进程，悬浮条 + 托盘 |

## 目录与数据文件

- 安装目录：`%LOCALAPPDATA%\Programs\XuyuanIME`（DLL / 工具 / `dict\` / `XuyuanIME\` 语音条）
- 数据目录：`%APPDATA%\XuyuanIME`
  - `settings.ini`：`[general]` 输入参数（fuzzy_mask / abbrev / prefix / lm / assoc / page_size / max_cands / lm_lambda）、`[ui]` 候选窗样式、`[feed]` 热梗更新源
  - `user_dict.tsv`：用户词 / 导入词 / 热梗词（权重合并，即时落盘）
- 语音条配置：`XuyuanIME\config.ini`
  - `[general]` 热键 / 线程 / 上屏方式 / 断句 / 设备 / `intercept_win_h`
  - `[asr]` 模型目录与四个模型文件 / 解码方式 / beam / provider / 最长单句
  - `[ui]` 语音条字体、字号、圆角、不透明度、配色
  - `[window]` 悬浮条位置
- 词库：`dict\dictionary.bin`（7.25 MB，357,813 词条，409 音节）、`dict\bigram.bin`（10.1 MB，约 152 万条搭配）

## 词典格式 VDICT02

```
"VDICT02\0"
u32 n_words
u32 n_syll
音节名行 × n_syll（UTF-8，\n 分隔）
n_words × { float freq | u8 nsyll | u8 wlen | u16 syll[nsyll] | utf8 word }
```

- 首字母桶（bucket1）+ 双字母桶（bucket2）加速前缀匹配

## 引擎

- 输入：不带分隔的字母串（`jintiantianqihenhao`）
- 在「字母位置」上做 DP：每个可匹配词条是一条边，边权 = `ln(freq+1) + 用户词权重 - ln(总词频)`，beam 搜索
- 上下文 bigram：候选整句按相邻词搭配得分做重排（λ = `lm_lambda`，默认 0.80）；上一句的实词作为跨句上下文参与下一句重排
- 上屏联想：`Predict(lastWord)` 取 top-K 后续词；选中后链式继续预测，直到 Esc / Backspace / 无预测

## TSF 层

- `text_service.cpp`：`ITfKeyEventSink` / `ITfComposition` / `ITfEditSession`；每按键比对 `settings.ini` mtime 热加载 `[general]` 与 `[ui]`
- 智能联想状态机：上屏后进入 predict 状态，`1-9` 选词 → 链式；Esc / Backspace / 其他按键退出
- `candidate_window.cpp`：GDI 自绘圆角候选窗，`CandidateStyle` + `SetStyle`；`opacity < 100` 才加 `WS_EX_LAYERED`
- `touch_keyboard.h`：Win10/Win11 触摸键盘的 VK / PUA 翻页键（0xF003 / 0xF004）与触控布局适配

## 语音条

- 录音（WASAPI）→ sherpa-onnx 流式 Zipformer 中文 int8 识别（边录边出字）→ 结束 / 停顿后按 `paste_mode` 上屏（SendInput Unicode 或剪贴板粘贴），自动补句号
- 悬浮条 `WS_EX_NOACTIVATE`，点击不抢前台焦点；实时电平条（原子变量 + 定时重绘）
- `intercept_win_h=1`：`WH_KEYBOARD_LL` 吞掉 `Win+H` 并 `PostMessage(WM_APP_WINH)` 唤起语音条（默认关闭）

## 注册信息

```
DLL    %LOCALAPPDATA%\Programs\XuyuanIME\XuyuanIME-IME.dll
CLSID  {7C3E9A21-5B41-4F0D-9E62-1A2B3C4D5E6F}
Profile{7C3E9A22-5B41-4F0D-9E62-1A2B3C4D5E70}   LANGID 0x0804
```

CLSID / GUID 与旧版 VoiceIME 保持一致，升级时无需重新注册；数据目录会从 `%APPDATA%\VoiceIME` 自动迁移。
