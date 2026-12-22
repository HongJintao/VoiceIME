# 路线图（Roadmap）

> 欢迎在 [Issues](https://github.com/HongJintao/VoiceIME/issues) 里投票或补充需求。

## ✅ v1.1.0（已完成）

- 句末自动补「。」（`auto_punct`）
- 持续监听断句静音可配置（`endpoint_silence`）
- 点按模式实时预览识别文字
- 热词表 mtime+size 缓存
- 去掉 100ms 轮询重绘
- 修复 `--selftest` 被单实例锁拦截
- 仓库工程化：README / 文档 / 模板 / 发布脚本

## 🚧 v1.2（计划）

- **句内标点**：接入 sherpa-onnx 标点模型（CT-Transformer INT8）做可选后处理
- **按住说话模式**：按住热键说、松开上屏（`WM_HOTKEY` 之外用键盘钩子 / `GetAsyncKeyState`）
- **托盘菜单选择录音设备**：不用手改 `input_device`
- **悬浮条位置/尺寸微调** + 状态栏显示当前设备与热键
- **数字规整选项**：「十五 → 15」等（可开关）
- **发布自动化**：GitHub Actions 交叉编译 + 打包（体积原因，二进制与模型走 Release 附件）

## 💡 v2.0（想法池）

- 安装向导 GUI（替代逐条 PowerShell 提示）
- 模型热切换（不同口音/体积的 sherpa-onnx 模型）
- 中英混说与英文输入优化
- 自定义唤醒词 / 语音指令
- 更多界面语言（English / 繁體）
- 可选的全局「按住任意键说话」悬浮球
