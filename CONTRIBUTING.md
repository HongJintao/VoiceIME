# 参与贡献 · Contributing

感谢你愿意花时间改进「许愿输入法（XuyuanIME）」！

## 反馈问题 / 许愿

- 使用 [Issue 模板](https://github.com/HongJintao/XuyuanIME/issues/new/choose) 提交，尽量写清楚：
  - 系统版本（Win10 / Win11 具体版本号）与输入法版本
  - 复现步骤与期望结果
  - 语音条问题请附 `xuyuan.log` 的相关行（安装目录下）
  - 打字问题可附自检输出（双击 `XuyuanIME-IME-Selftest.exe`，或运行 `XuyuanIME-IME-Selftest.exe dict\dictionary.bin %TEMP%\u.tsv dict\bigram.bin`）

## 提交代码

1. 源码结构：
   - `src/ime/`：TSF 文本服务、候选窗自绘、触摸键盘（编进 `XuyuanIME-IME.dll`）
   - `src/engine/`：自研拼音引擎与自检（`selftest_main.cpp`）
   - `src/tools/`：注册器 `ime_setup.cpp`、设置中心 `settings_gui.cpp`
   - `src/voiceime/`：悬浮语音条（`xuyuan.cpp`，sherpa-onnx C API）
   - `scripts/`：词典 / bigram 构建、交叉编译脚本
2. 构建方式见 [docs/BUILD.md](docs/BUILD.md)。
3. 跟随现有风格：C++17、4 空格缩进、`static` 函数、全局配置集中在文件顶部，**不引入第三方运行时依赖**。
4. 新增配置项请同时写入 `EnsureDefaultConfig()` 与 `package/config.default.ini`（语音条）/ 设置界面（输入法）。
5. 改动引擎请跑一遍自检（应保持全过），并在 PR 里贴结果。

## 词库与热梗

- 热梗词库在 `dicts/hotwords_feed.txt`，每行 `词语<TAB>全拼<TAB>权重`，`#` 开头为注释。
- 欢迎 PR 补充新梗 / 新词，或修正全拼与权重。
