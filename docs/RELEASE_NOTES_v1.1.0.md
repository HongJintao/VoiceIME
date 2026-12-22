<div align="center">

# VoiceIME v1.1.0

**Windows 纯本地语音输入条 —— 点一下就能一直说，停顿自动断句上屏**

不联网 · 不登录 · 不订阅 · 没有 Electron / Python 运行时

</div>

## ⬇️ 下载

| 文件 | 大小 | MD5 |
|---|---|---|
| [`VoiceIME-win-x64-v1.1.0.zip`](https://github.com/HongJintao/VoiceIME/releases/download/v1.1.0/VoiceIME-win-x64-v1.1.0.zip) | 302,903,549 字节（约 289 MiB） | `10a0c85839864296d83a8278576414b2` |

适用于 Windows 10 / 11 x64。

## 🚀 安装（3 步）

1. **完整解压**到任意目录（模型和 DLL 要和 `VoiceIME.exe` 放在一起，不要只拖出 exe）
2. 双击 `install.bat`，UAC 点「是」；跟着 Nova 星语向导装完（推荐「全拼」）
3. 屏幕顶部出现悬浮条 → 按 `Ctrl+Alt+S`（点按说话）或 `Ctrl+Alt+C`（持续监听）

- 程序未签名：SmartScreen 提示「未知发布者」→「更多信息」→「仍要运行」
- 管理员权限窗口要用 VoiceIME 时，VoiceIME 也需要以管理员身份启动
- 任务栏输入法里看不到「Nova 星语」？注销重新登录一次

## ✨ v1.1.0 更新

- 新增 `auto_punct`：句末没有标点时自动补「。」（默认开，可关）
- 新增 `endpoint_silence`：持续监听断句静音时长可调（默认 0.8 秒，范围 0.3–5.0）
- 点按模式也实时预览识别文字
- 热词表按 mtime + size 缓存：改完保存即生效，不再逐句读盘
- 去掉 100 ms 轮询重绘定时器，监听时不再空转
- 修复：主程序已运行时 `--selftest` 被单实例锁拦下的问题

## 📸 三种状态

| 待机（顶部置顶） | 点按说话（实时预览） | 持续监听（停顿自动上屏） |
|:---:|:---:|:---:|
| ![待机](https://raw.githubusercontent.com/HongJintao/VoiceIME/main/assets/screenshots/idle.png) | ![点按说话](https://raw.githubusercontent.com/HongJintao/VoiceIME/main/assets/screenshots/point-click.png) | ![持续监听](https://raw.githubusercontent.com/HongJintao/VoiceIME/main/assets/screenshots/continuous.png) |

## 📦 包内有什么

- `VoiceIME\`：`VoiceIME.exe`（0.8 MB，C++17 / Win32）、sherpa-onnx 运行库、流式 Zipformer 中文 int8 模型（约 160 MB）、`config.ini`、`hotwords.txt`、`selftest.bat`、自检音频
- `Nova-1.0.6.2-installer.exe`：Nova 上游原样安装包（GPL-3.0，未修改）——Rime 内核 + 1 亿参数本地小模型选词
- `install.bat` / `uninstall.bat` / `backup.bat` / `restore.bat` 及对应 `.ps1`
- `src/`：单文件 C++17 源码与构建脚本

## 🔐 校验

```powershell
Get-FileHash .\VoiceIME-win-x64-v1.1.0.zip -Algorithm MD5
# 应为 10a0c85839864296d83a8278576414b2
```

## 🔗 相关链接

- 仓库主页 / 完整文档 / FAQ / 路线图：https://github.com/HongJintao/VoiceIME
- 遇到问题请附 `VoiceIME\voiceime.log` 开 [Issue](https://github.com/HongJintao/VoiceIME/issues)
- 自研源码 MIT；第三方组件见 [THIRD_PARTY_NOTICES.md](https://github.com/HongJintao/VoiceIME/blob/main/THIRD_PARTY_NOTICES.md)

---

如果它让你少按了几次 Ctrl+C / Ctrl+V，**点个 ⭐ Star 再走吧**。
