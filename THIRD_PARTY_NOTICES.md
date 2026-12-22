# 第三方组件声明（THIRD PARTY NOTICES）

VoiceIME 仓库内的**自研源码**（`src/`、根目录脚本）以 MIT 许可发布，见 [LICENSE](LICENSE)。

## v2.0.0（自研拼音输入法 + 可选语音条）

| 组件 | 用途 | 许可 | 来源 |
|---|---|---|---|
| jieba 词典 | 现代汉语词表（构建 `dictionary.bin` 用） | MIT | https://github.com/fxsjy/jieba |
| mozillazg/phrase_pinyin | 成语 / 短语拼音（构建词典用） | MIT | https://github.com/mozillazg/phrase-pinyin-data |
| pypinyin | 单字拼音表（构建词典用） | MIT | https://github.com/mozillazg/python-pinyin |
| sherpa-onnx v2.0.4 | 语音条本地语音识别推理库 | Apache-2.0 | https://github.com/k2-fsa/sherpa-onnx |
| sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30 | 语音条中文流式模型 | 见模型发布页 | https://github.com/k2-fsa/sherpa-onnx/releases/tag/asr-models |
| ONNX Runtime | 推理运行时（随 sherpa-onnx 分发） | MIT | https://github.com/microsoft/onnxruntime |
| 中文维基百科与维基百科语料（20231101 中文 dump） | 统计词 bigram 搭配（构建 `dict/bigram.bin` 用） | CC BY-SA 4.0 / GFDL | https://dumps.wikimedia.org/zhwiki/ |
| LCCC（Large-scale Cleaned Chinese Conversation） | 统计词 bigram 搭配（构建 `dict/bigram.bin` 用） | Apache-2.0 | https://github.com/thu-coai/CDial-GPT |

说明：
- `dictionary.bin` 是由上述 MIT 开源词典数据离线构建的二进制词典，不包含 GPL 代码。
- `bigram.bin` 是由中文维基（CC BY-SA 4.0）与 LCCC（Apache-2.0）语料**统计派生**的相邻词共现计数（int16 量化），不含原文文本；统计结果按 CC BY-SA 4.0 相同方式共享。
- v2 发布包**不再包含** Nova 星语安装器（仅 v1.1.0 及更早版本包含）。
- 语音模型文件（`encoder.int8.onnx` / `decoder.onnx` / `joiner.int8.onnx` / `tokens.txt`）来自 sherpa-onnx 官方 `asr-models` 发布附件，许可与引用要求以官方发布页为准。

## v1.x（历史，寄宿 Nova 版本）

| 组件 | 用途 | 许可 | 来源 |
|---|---|---|---|
| Nova 星语（nova-windows）1.0.6.2 | 拼音输入法（含本地 GPT-2 选词小模型） | GPL-3.0 | https://github.com/nova-ime/nova-windows |
| Rime / librime | 输入法内核 | BSD-3-Clause | https://github.com/rime/librime |

说明：v1.x 发布包中的 `Nova-1.0.6.2-installer.exe` 为上游原样文件，未做任何修改。

若你是上述项目的作者并认为本仓库引用方式有不妥之处，请开 Issue 联系调整。
