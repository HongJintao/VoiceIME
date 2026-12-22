# Changelog

本项目遵循 [语义化版本](https://semver.org/lang/zh-CN/)。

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
