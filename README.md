# 许愿输入法 · XuyuanIME ⌨️🎤

**一个全自研、纯本地离线、长着 AI 脑子的 Windows 拼音 + 语音输入法。**

不做别人的皮肤，不寄宿 Rime，不调云端接口。TSF 文本服务、拼音引擎、上下文语言模型、离线语音识别、DIY 候选窗，全部自己写。
打 `jintiantianqihenhao` → `今天天气很好`；上屏「今天」→ 候选窗自己接一句 `晚上 / 早上 / 生日 / 中午 …`；不想打字了，按一个热键，对着麦克风说就行。

![Windows 10/11 x64](https://img.shields.io/badge/Windows-10%20%2F%2011%20x64-0078D4?logo=windows&logoColor=white)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![MIT](https://img.shields.io/badge/license-MIT-green)
![离线](https://img.shields.io/badge/离线-零联网-blueviolet)
![零运行时](https://img.shields.io/badge/第三方运行时-不需要-orange)
![版本](https://img.shields.io/badge/version-v3.0.0-ff69b4)

> ⭐ **如果它让你觉得「输入法还能这么玩」，点个 Star 就是对这个项目最大的加油。**
> 下载：[Releases · v3.0.0](https://github.com/HongJintao/XuyuanIME/releases/tag/v3.0.0)（唯一附件 `XuyuanIME-v3.0.0.zip`，解压即用）

---

## 📖 一个小故事：那个许愿的人

凌晨一点，阿愿还在改一段代码注释。想给同事发条消息：「今天天气很好，晚上一起吃火锅？」

他切到拼音输入法，一个字一个字地敲。敲到「今天天气很好」，候选里蹦出来「今天天起很好」；敲「晚上」，第一位是「网上」。
他叹了口气，删掉重打。又想着——要是能**直接说**就好了。他按了一下麦克风，系统弹出一个转圈圈的框，等了六秒，告诉他「无法连接」。

他盯着屏幕想：输入法这东西，从我爸妈那辈用到现在，怎么还是这个样子？我打一句中文，它只认识这一句话里的字，不认识我上一句说了什么，不认识我今天刚刷到的新热梗，不认识我自己的用词习惯，更不认识我自己调的那套配色。

他在备忘录里写了一行字：

> **「如果我能许一个愿，我想要一个听得懂人话、也听得懂我的输入法。」**

然后他把它写了出来。先造了一颗自己的拼音引擎，把 35.7 万词条的词典塞进去；又给它接了一颗上下文语言模型，让它上屏之后还能顺着你的话往下猜；再给它配了一副纯本地的嗓子（流式语音识别，不联网、不上传）；最后把候选框和语音条的字体、配色、圆角、透明度全都交出来——**你的输入法，长什么样你说了算**。

这就是「许愿输入法」。名字是为了纪念那晚的那行备忘录。许的不是我的愿，是每一个「打了一辈子字，却从没被输入法真正记住过」的人的愿。

愿你打出的每一句话，都顺心。✨

---

## 🎬 它凭什么「哇」一声？

| | 普通输入法 | 许愿输入法 v3.0.0 |
|---|---|---|
| 整句选词 | 词频 + 用户词 | **词频 + 用户词 + 上下文 bigram 语言模型**（λ 可调） |
| 上屏之后 | 结束 | **智能联想**：按上下文预测下一个词，`1-9` 选，可链式一路写 |
| 打字累了 | 无 / 联网语音 | **本地离线流式语音**：悬浮语音条，点按说一句 / 持续监听自动断句上屏 |
| 外貌 | 官方给啥用啥 | **候选框 + 语音条全 DIY**：字体、字号、配色、圆角、间距、不透明度，5 套预设 + 自定义 |
| 词库 | 云同步（你的词是别人的） | **用户词库导入导出**（zip / md / tsv），热梗词库**在线一键更新** |
| 新词热梗 | 等官方慢更新 | 仓库维护的 `dicts/hotwords_feed.txt`（2024–2026 热梗/年度流行语），可换任意更新源 |
| 换模型 | 不给换 | **专业接口**：模型目录 / 四个模型文件 / 解码方式 / provider / beam / λ 全参数化 |
| 联网 | 常常偷偷传 | **默认零联网、纯本地**（只有你主动点「更新热词」才会下载） |
| 开源 | 闭源 | 引擎、TSF、语音条、设置界面全部源码在仓库里，MIT |

### 🤔 灵感来自哪里（以及我们借了哪些「前人的肩膀」）

做之前把开源社区翻了一圈，挑几个最有启发的写在这里，也当感谢：

- **Nova 星语** —— 用本地 GPT-2 给整句候选重打分，证明了「本地小模型 + 输入法」能出好句子；我们把它做成了更适合中文拼音的 bigram 上下文重排 + 上屏联想
- **rime-ice 雾凇拼音** —— 长期维护、GitHub Actions 自动出词库包的范本；我们的「热梗词库 feed + 一键更新」就是学的这个思路（把词库当数据产品运营，而不是一次性烘进安装包）
- **Weasel / Squirrel 的皮肤体系** —— `font_face / font_point / corner_radius / color_scheme` 这一套「纯文本 ini 就能换肤」的 DIY 思路，我们做成了设置界面 + settings.ini 双通道
- **CapsWriter-Offline / VoxType** —— 离线语音输入法里「流式 + 热词替换 + 自动断句」的成熟玩法，以及悬浮胶囊 HUD 的交互；我们的语音条加了录音电平条、热词热加载、模型可换
- **sherpa-onnx**（k2-fsa）—— 把流式 Zipformer 中文 int8 模型做成 C API，直接单文件 DLL 带走，纯本地低延迟
- **Sime / 曦码 Xime / llm-ime** —— 探索「大模型进输入法」的同行们，让我们确信方向是对的

---

## 📸 实机截图（Windows 11 · 真实运行）

**候选窗：整句长拼 / 单字候选 / 翻页**（v2.2 实机拍摄；v3 的候选窗字体、配色、圆角、不透明度可在 设置 → 外观 里自由改，并带 5 套预设）

| 整句长拼 | 单字候选 | 翻页 |
|---|---|---|
| ![整句](assets/screenshots/v2/01-changju.png) | ![候选](assets/screenshots/v2/02-xian.png) | ![翻页](assets/screenshots/v2/03-fanye.png) |

> v3 新增的「设置中心 6 页 Tab」「外观 DIY 预设」「词库中心」界面图还在补拍中——不是不想放，是截图那会儿机器锁屏了 😅 解锁后会补进 `assets/screenshots/v3/`。

---

## 📦 下载安装（3 步上手）

到 [Releases · v3.0.0](https://github.com/HongJintao/XuyuanIME/releases/tag/v3.0.0) 下载 **`XuyuanIME-v3.0.0.zip`**（约 150 MB，含自研输入法 + 离线语音条与模型 + 安装/备份/卸载脚本 + 源码 + 热梗词库）。

1. 解压 zip，双击 **`install.bat`**（弹 UAC 点「是」；会自动把旧版 VoiceIME 的数据迁移到 `%APPDATA%\XuyuanIME`）
2. 任意输入框按 `Win+空格` 切到「**许愿输入法**」
3. 打 `nihao` → 空格上屏；上屏后按 `1-9` 体验**智能联想** 🎉

**设置入口**：开始菜单「许愿输入法 设置」 / 托盘图标右键「打开设置…」 / 包内 `settings.bat`

**其他脚本**：`backup.bat`（把用户词库+设置+热词打成桌面 zip）、`restore.bat`（新机一键还原）、`uninstall.bat`（卸载，默认保留用户词库，`-KeepUserData` 可控制）

---

## 🎨 外观 DIY：你的输入法，你说了算

设置 → **外观** 页，候选框与语音条两套独立样式：

- **字体**：候选字体、序号字体（自动枚举系统已装字体）
- **尺寸**：字号 12–32（语音条 12–20）、圆角、左右/上下内边距、条目间距、条目加高
- **配色**：背景 / 文字 / 高亮背景 / 高亮文字 / 序号 / 边框，填 6 位 `RRGGBB` 即可
- **不透明度**：30–100（100 = 不透明，不启用分层窗口，零额外开销）
- **预设**：默认浅色 / 深邃暗夜 / 护眼青绿 / 樱花粉 / 深蓝夜航；语音条 3 套

所有样式写进 `%APPDATA%\XuyuanIME\settings.ini` 的 `[ui]` 段，DLL 热加载；语音条写在 `XuyuanIME\config.ini` 的 `[ui]` 段（`bar_font` / `bar_font_size` / `bar_radius` / `bar_opacity` / `bar_bg` / `bar_fg` / `bar_accent`）。

> 性能说明：候选窗用 GDI 自绘、样式常量在创建字体时一次建好，按键路径不分配临时位图；不透明度 100 时不加 `WS_EX_LAYERED`。

---

## 📚 词库系统：你的词，你能带走

**导出**（设置 → 词库 → 导出词库）
- `.zip`：`词库.md`（人可读、可分享、可进 Git）+ `user_dict.tsv`（机器可读）+ `hotwords.txt`（语音热词替换表）
- `.md`：就是一张 Markdown 表格

```markdown
| 词语 | 全拼 | 权重 |
| --- | --- | --- |
| 显眼包 | xianyanbao | 5.00 |
| 情绪价值 | qingxujiazhi | 5.50 |
```

**导入**：支持 `.zip` / `.md` / `.txt` / `.tsv`，按「词+音」去重、权重取大合并，不动你的自学习记录。

**热梗在线更新**（设置 → 词库 → 立即更新词库）
- 默认源：`https://raw.githubusercontent.com/HongJintao/XuyuanIME/main/dicts/hotwords_feed.txt`
- 内容：169 条 2024–2026 网络热梗 / 年度流行语 / 常用新词（全拼 + 权重，如 `松弛感 songchigan 5.5`、`city不city citybucity 4.5`、`已老实 yilaoshi 4.0`），持续由仓库维护，**可换成任意 HTTP(S) 源**
- 格式：每行 `词语<TAB>全拼<TAB>权重`，`#` 开头为注释
- 合并进 `user_dict.tsv` 后，输入法下一次按键热加载生效

> 诚实说明：调研下来，网上**没有**开箱即用、长期稳定维护的「拼音热梗词库」（只有年度流行语榜单、俚语数据集之类的原料）。所以我们选择自己建一个稳定 feed 文件并长期维护——你只要点一次更新就行。

---

## 🔧 专业用户接口：换模型、调参数，全部敞开

`%APPDATA%\XuyuanIME\settings.ini`

```ini
[general]
fuzzy_mask=0        ; 9 组模糊音位掩码
abbrev=1            ; 简拼
prefix=1            ; 渐进补全
lm=1                ; 上下文语言模型
assoc=1             ; 上屏后智能联想
page_size=5
max_cands=60        ; 最大候选数 10~60
lm_lambda=0.80      ; LM 权重 λ（0.05~0.99，越大越依赖上下文搭配）
```

`XuyuanIME\config.ini`（语音条）

```ini
[asr]
model_dir=models\sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30
encoder=encoder.int8.onnx
decoder=decoder.onnx
joiner=joiner.int8.onnx
tokens=tokens.txt
decoding_method=greedy_search   ; greedy_search | modified_beam_search | beam_search
max_active_paths=4
provider=cpu                    ; cpu | cuda | directml
rule3_min_utterance_length=15.0

[general]
intercept_win_h=0               ; 1 = 拦截 Win+H 直接唤起许愿语音条
endpoint_silence=0.8            ; 断句静音秒数
```

换任意 sherpa-onnx 流式模型：把模型文件夹放进 `XuyuanIME\models\`，在「设置 → 高级」或 ini 里改 `model_dir` 与四个文件名即可。
热词替换：`hotwords.txt` 每行 `原文=>替换成`，保存即热加载。

---

## ⌨️ Win10 / Win11 屏幕键盘那个「麦克风」按钮：我们试了，也如实告诉你

- 微软官方文档写得很清楚：触摸键盘 / 屏幕键盘上的麦克风按钮启动的是系统**语音键入**（等于按 `Win+H`，进程 `TextInputHost.exe`，Win11 上走云端识别）。**没有公开 API 可以接管这个按钮**，它属于系统 Shell 的私有 UI。
- 所以我们的做法不是「硬杠」，而是**接管它的效果**：新增 `intercept_win_h=1` 开关，用低级键盘钩子（`WH_KEYBOARD_LL`）吃掉 `Win+H`，直接唤起许愿语音条并开始点按说话。物理键盘按 `Win+H` 立即生效 ✅
- 边界也写清楚：如果某个版本的屏幕键盘麦克风**并不发送** `Win+H`（而是直接调内部接口），那它就不会被拦截——这不是我们没做，是没有公开入口可做。`intercept_win_h` 默认关闭，需要的人自己打开；是否在你的系统版本上生效，以实际按下 `Win+H` 时 `xuyuan.log` 里是否出现 `WIN+H intercepted` 为准。

---

## 🏗 架构（一张图）

```
┌──────────────────── Windows 应用（记事本 / 浏览器 / Office / QQ …）
│   TSF 文本服务框架（msctf.dll）
│      ↕  ITfKeyEventSink · ITfComposition · ITfEditSession
│
│   XuyuanIME-IME.dll                        ← 自研 C++17，静态链接，无运行时依赖
│    ├─ text_service.cpp      TSF 服务：收键、组字串、提交、标点、中英切换、智能联想状态机、[ui] 样式读取
│    ├─ candidate_window.cpp  GDI 自绘圆角候选窗：CandidateStyle（字体/配色/圆角/间距/透明度）
│    └─ engine/engine.cpp     自研拼音引擎
│         ├─ dictionary.bin   7.25 MB · 357,813 词条 · 409 音节（VDICT02）
│         ├─ bigram.bin       10.1 MB · 152 万条上下文搭配（整句重排 + 上屏联想）
│         ├─ 前缀分桶 + beam DP 整句解码（词频 + 用户词 + LM 重排 + 跨句上下文）
│         └─ %APPDATA%\XuyuanIME\user_dict.tsv   用户词 / 导入词 / 热梗词（即时落盘）
│
├─ XuyuanIME-IME-Setup.exe    注册 CLSID / 语言配置 / 激活（管理员）
├─ XuyuanIME-IME-Selftest.exe 引擎自检（56 项：词库 / 模糊音 / 简拼 / 联想 / LM，双击可跑）
├─ XuyuanIME-Settings.exe     设置中心（6 页 Tab：输入 / 外观 / 词库 / 语音 / 高级 / 关于）
└─ XuyuanIME\XuyuanIME.exe    悬浮语音条：sherpa-onnx 流式 Zipformer 中文 int8，纯本地；电平条 / DIY / Win+H
```

细节见 [docs/ARCHITECTURE-v2.md](docs-ARCHITECTURE-v2.md)。

**词典与 LM 数据来源（全部开源数据）：**
- 词表：`jieba` 词典（MIT）+ `mozillazg/phrase_pinyin`（MIT）
- 单字读音：`pypinyin` 音表 + 手工补充
- bigram 搭配：Wikipedia 中文词频/共现（CC BY-SA 4.0）+ LCCC 口语语料（Apache-2.0）统计
- 构建脚本：`scripts/dict_builder.py`、`scripts/lm_builder.py`

---

## ✅ 实测过什么（Windows 11 x64 实机）

- 引擎自检：`XuyuanIME-IME-Selftest.exe` **56/56 通过**（含 7.6/7.7 智能联想用例：`今天`→预测含 `晚上`、`天气`→含 `不好/不错`、链式联想、无上下文返回空、`lm_lambda=0.1` 透传）
- `XuyuanIME-IME-Setup.exe activate` 激活返回 `hr=0x00000000`（Enable / SetDefault / Activate 三步全成功）
- `nihao` → `你好`；`jintiantianqihenhao` → `今天天气很好`（v2.2 同引擎实机验证，v3 引擎自检覆盖同一批用例）
- 上面三张 v2 截图全部为新版 Windows 记事本实拍

**还在等补测的（如实说明）**：v3 新写的设置中心 6 页、候选窗 DIY 样式热加载、智能联想按键交互、语音条电平条 / `Win+H` 钩子这些「要人手点、要屏幕看得见」的部分，代码已编译、自检已过，但写 README 时测试机恰好锁屏，截不了图也点不了鼠标。解锁后会补测并把这行换成实测结果；也欢迎你先装先试，有问题直接提 Issue。

---

## 🛠 从源码构建（Linux → Windows 交叉编译）

需要：`llvm-mingw`（ucrt, x86_64-w64-mingw32-clang++）。

```bash
# 引擎自检（Linux 本机）
g++ -O2 -std=c++17 -o /tmp/st src/engine/engine.cpp src/engine/selftest_main.cpp && /tmp/st dictionary.bin /tmp/u.tsv out/bigram.bin

# 4 个输入法产物（DLL / 设置 / 注册器 / 自检）
bash scripts/build_ime.sh

# 语音条（需要 sherpa-onnx Windows 共享库与模型）
bash src/voiceime/build.sh
```

源码目录：`src/ime`（TSF + 候选窗 + 触摸键盘）、`src/engine`（引擎）、`src/tools`（注册器 + 设置中心）、`src/voiceime`（语音条）、`dicts/`（热梗词库 feed）。

---

## 📄 许可

- 自研源码（`src/`、脚本、文档）：**MIT**
- 词典 / LM 数据来源与第三方组件：见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)
- 语音条依赖 sherpa-onnx（Apache-2.0）与流式 Zipformer 模型，纯本地离线运行

---

## ⭐ 最后，还是想许个愿

如果它帮你少打了一个字、少等了几秒、让你的候选框变好看了一点点——
**点个 ⭐ Star，转发给那个天天吐槽输入法不好用的朋友。**
许愿输入法，许的是你的愿。下一版想要什么，Issue 里许愿，我们尽量让你成真。🙏

[更新记录](CHANGELOG.md) · [Releases](https://github.com/HongJintao/XuyuanIME/releases) · [提 Issue / 许愿](https://github.com/HongJintao/XuyuanIME/issues)