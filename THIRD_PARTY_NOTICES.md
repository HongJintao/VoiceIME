# 第三方组件声明（THIRD PARTY NOTICES）

VoiceIME 仓库内的**自研源码**（`src/`、根目录脚本）以 MIT 许可发布，见 [LICENSE](LICENSE)。
发布包中另含或依赖以下第三方组件，它们各自遵循原许可：

| 组件 | 用途 | 许可 | 来源 |
|---|---|---|---|
| Nova 星语（nova-windows）1.0.6.2 | 拼音输入法（含本地 GPT-2 选词小模型） | GPL-3.0 | https://github.com/nova-ime/nova-windows |
| Rime / librime | 输入法内核 | BSD-3-Clause | https://github.com/rime/librime |
| sherpa-onnx v2.0.4（Windows x64 shared MT） | 本地语音识别推理库 | Apache-2.0 | https://github.com/k2-fsa/sherpa-onnx |
| sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30 | 中文流式语音识别模型 | 见模型发布页 | https://github.com/k2-fsa/sherpa-onnx/releases/tag/asr-models |
| ONNX Runtime | 神经网络推理运行时（随 sherpa-onnx 分发） | MIT | https://github.com/microsoft/onnxruntime |

说明：
- 发布包中的 `Nova-1.0.6.2-installer.exe` 为上游原样文件，未做任何修改；VoiceIME 与其为独立进程，仅通过系统输入能力配合工作。
- 语音模型文件（`encoder.int8.onnx` / `decoder.onnx` / `joiner.int8.onnx` / `tokens.txt`）来自 sherpa-onnx 官方 `asr-models` 发布附件，许可与引用要求以官方发布页为准。
- 若你是上述项目的作者并认为本仓库引用方式有不妥之处，请开 Issue 联系调整。
