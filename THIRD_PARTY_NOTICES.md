# 第三方组件与数据来源声明 · Third-Party Notices

许愿输入法（XuyuanIME）的自研源码以 MIT 协议开源。下列第三方数据、模型与运行库按其各自协议使用：

| 名称 | 用途 | 协议 | 链接 |
|---|---|---|---|
| sherpa-onnx（k2-fsa） | 语音条使用的流式语音识别 C API 与运行库 | Apache-2.0 | https://github.com/k2-fsa/sherpa-onnx |
| sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30 | 默认中文流式语音识别模型（随完整包分发，本地离线运行） | Apache-2.0 | https://github.com/k2-fsa/sherpa-onnx |
| ONNX Runtime | 语音识别推理运行库（sherpa-onnx 依赖） | MIT | https://github.com/microsoft/onnxruntime |
| jieba 词典 | 中文词表来源之一 | MIT | https://github.com/fxsjy/jieba |
| mozillazg/phrase_pinyin | 成语/短语拼音数据 | MIT | https://github.com/mozillazg/phrase_pinyin |
| pypinyin | 单字拼音音表（构建期工具） | MIT | https://github.com/mozillazg/python-pinyin |
| 中文 Wikipedia 词频/共现统计 | bigram 语言模型搭配统计粗粒度来源 | CC BY-SA 4.0 | https://zh.wikipedia.org |
| LCCC 中文口语语料 | bigram 语言模型搭配统计粗粒度来源 | Apache-2.0 | https://github.com/thu-coai/LCCC |
| rime-ice 雾凇拼音 | 词库运营 / 热梗 feed 思路参考（未直接复制其数据） | GPL-3.0（仅思路借鉴） | https://github.com/iDvel/rime-ice |
| 年度流行语 / 网络用语公开榜单 | `dicts/hotwords_feed.txt` 词条人工整理与拼音校对 | 事实性词语列表 | 各平台年度榜单公开报道 |

## 说明

- 许愿输入法本体（`XuyuanIME-IME.dll`、`XuyuanIME-Settings.exe`、`XuyuanIME-IME-Setup.exe` 及 `src/` 下自研代码）不包含上述第三方代码。
- 语音条 `XuyuanIME.exe` 以动态链接方式调用 sherpa-onnx 与 ONNX Runtime；它们以 Apache-2.0 / MIT 协议随完整包分发，许可文本见其各自仓库。
- `dicts/hotwords_feed.txt` 为社区维护的词条列表（词语 + 拼音 + 权重），不含任何受版权保护的段落文本。
- 如你是权利人并认为某项数据使用不当，请开 Issue，我们会在 24 小时内处理。