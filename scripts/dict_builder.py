#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""dictionary.bin 构建脚本（XuyuanIME 自研拼音引擎词库）

数据来源（均为宽松开源许可，详见 THIRD_PARTY_NOTICES.md）：
  * 词频：jieba dict.txt（MIT，Sun Junyi）           data/jieba_dict.txt
  * 词组拼音：mozillazg/phrase-pinyin-data（MIT）    data/phrase_pinyin.txt
  * 逐字拼音：mozillazg/pinyin-data（MIT）           data/pinyin_single.txt
  * 多音字兜底：pypinyin（MIT）                       pip install pypinyin

二进制格式（小端）VDICT02：
  magic[8]  = b"VDICT02\0"
  u32 n_words
  u32 n_syll
  n_syll 行：每行 "拼音\n"（UTF-8）
  n_words 条： float32 freq | u8 nsyll | u8 wlen | u16 syll[nsyll] | char word[wlen](UTF-8)
"""
import os, re, struct, sys, unicodedata
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(HERE, "..", "data")

# 合法普通话音节（无声调，ü 记作 v）——全表 412 个
SYLLABLES = """
a ai an ang ao ba bai ban bang bao bei ben beng bi bian biao bie bin bing bo bu
ca cai can cang cao ce cen ceng cha chai chan chang chao che chen cheng chi chong chou chu chua chuai chuan chuang chui chun chuo ci cong cou cu cuan cui cun cuo
da dai dan dang dao de dei den deng di dia dian diao die ding diu dong dou du duan dui dun duo
e ei en eng er
fa fan fang fei fen feng fo fou fu
ga gai gan gang gao ge gei gen geng gong gou gu gua guai guan guang gui gun guo
ha hai han hang hao he hei hen heng hong hou hu hua huai huan huang hui hun huo
ji jia jian jiang jiao jie jin jing jiong jiu ju juan jue jun
ka kai kan kang kao ke ken keng kong kou ku kua kuai kuan kuang kui kun kuo
la lai lan lang lao le lei leng li lia lian liang liao lie lin ling liu long lou lu luan lun luo lv lve
ma mai man mang mao me mei men meng mi mian miao mie min ming miu mo mou mu
na nai nan nang nao ne nei nen neng ni nian niang niao nie nin ning niu nong nou nu nuan nun nuo nv nve
o ou
pa pai pan pang pao pei pen peng pi pian piao pie pin ping po pou pu
qi qia qian qiang qiao qie qin qing qiong qiu qu quan que qun
ran rang rao re ren reng ri rong rou ru rua ruan rui run ruo
sa sai san sang sao se sen seng sha shai shan shang shao she shei shen sheng shi shou shu shua shuai shuan shuang shui shun shuo si song sou su suan sui sun suo
ta tai tan tang tao te teng ti tian tiao tie ting tong tou tu tuan tui tun tuo
wa wai wan wang wei wen weng wo wu
xi xia xian xiang xiao xie xin xing xiong xiu xu xuan xue xun
ya yan yang yao ye yi yin ying yo yong you yu yuan yue yun
za zai zan zang zao ze zei zen zeng zha zhai zhan zhang zhao zhe zhei zhen zheng zhi zhong zhou zhu zhua zhuai zhuan zhuang zhui zhun zhuo zi zong zou zu zuan zui zun zuo
""".split()
SYL_ID = {s: i for i, s in enumerate(SYLLABLES)}
MAX_SYLL = 8  # 单词最长音节数


# 现代常用热词 / 地名补充（jieba 词库偏旧，未收录的词在这里补，词频给中等偏上）
EXTRA_WORDS = """
微信 抖音 支付宝 淘宝 拼多多 小红书 哔哩哔哩 微博 知乎 快手 视频号 公众号 朋友圈 表情包 二维码 二维码支付
语音输入 语音识别 输入法 拼音输入法 输入法设置 候选词 拼音 五笔 双拼 简体中文 繁体中文
充电宝 蓝牙耳机 智能手机 平板电脑 笔记本电脑 机械键盘 鼠标垫 显示器 摄像头 麦克风
打工人 内卷 躺平 摸鱼 干饭 社恐 社牛 显眼包 情绪价值 松弛感 沉浸式 氛围感 搭子 种草 拔草 避雷
外卖小哥 快递员 网约车 高铁 地铁站 机场 火车站 汽车站 高速路口
潮州 汕头 揭阳 饶平 普宁 深圳 广州 杭州 成都 重庆 武汉 南京 苏州 厦门 青岛 大连 哈尔滨 沈阳 长春 郑州 长沙 合肥 福州 南昌 昆明 贵阳 南宁 海口 三亚 兰州 银川 西宁 乌鲁木齐 呼和浩特 拉萨 石家庄 太原 济南 西安 天津 北京 上海
潮州工夫茶 牛肉丸 肠粉 早茶 火锅 烧烤 奶茶 咖啡 螺蛳粉 麻辣烫
人工智能 大模型 机器学习 深度学习 程序员 开源 代码 仓库 语音合成 离线语音 全自研
""".split()

cjk = lambda ch: 0x4E00 <= ord(ch) <= 0x9FFF


def norm_syll(s):
    """把带声调/带分隔的拼音片段规范为无调音节；无法规范返回 None。"""
    s = s.strip().lower()
    if not s:
        return None
    # 去声调符号
    s = "".join(unicodedata.normalize("NFD", c) if c not in "üǖǘǚǜ" else c for c in s)
    s = unicodedata.normalize("NFD", s)
    s = "".join(c for c in s if not unicodedata.combining(c))
    s = s.replace("ü", "v").replace("u:", "v")
    return s if s in SYL_ID else None


def load_phrase_pinyin():
    out = {}
    for line in open(os.path.join(DATA, "phrase_pinyin.txt"), encoding="utf-8"):
        line = line.split("#", 1)[0].strip()
        if not line or ":" not in line:
            continue
        w, py = line.split(":", 1)
        w = w.strip()
        syls = [norm_syll(x) for x in py.split()]
        if w and syls and all(syls):
            out[w] = syls
    return out


def load_single_pinyin():
    out = {}
    for line in open(os.path.join(DATA, "pinyin_single.txt"), encoding="utf-8"):
        m = re.match(r"U\+([0-9A-Fa-f]+):\s*([^#]+)", line)
        if not m:
            continue
        ch = chr(int(m.group(1), 16))
        if not cjk(ch):
            continue
        for part in m.group(2).split(","):
            s = norm_syll(part)
            if s:
                out.setdefault(ch, s)  # 取第一个读音
                break
    return out


def main():
    words = {}  # word -> freq
    for line in open(os.path.join(DATA, "jieba_dict.txt"), encoding="utf-8"):
        parts = line.split()
        if len(parts) < 2:
            continue
        w, f = parts[0], parts[1]
        try:
            f = float(f)
        except ValueError:
            continue
        if not (1 <= len(w) <= MAX_SYLL) or not all(cjk(c) for c in w):
            continue
        if not (0x4E00 <= ord(w[0]) <= 0x9FFF and all(cjk(c) or c.isdigit() for c in w)):
            continue
        words[w] = max(words.get(w, 0.0), f)

    for w in EXTRA_WORDS:
        if all(cjk(c) for c in w) and 1 <= len(w) <= MAX_SYLL:
            words[w] = max(words.get(w, 0.0), 6000.0)

    phrase_py = load_phrase_pinyin()
    single_py = load_single_pinyin()
    try:
        from pypinyin import lazy_pinyin
    except Exception:
        lazy_pinyin = None

    # 补全常用单字（jieba 没收录的生僻字、以及单字保底词频）
    for ch, py in single_py.items():
        if ch not in words:
            words[ch] = 1.0
    for w in list(words):
        if len(w) == 1 and words[w] < 20:
            words[w] = 20.0

    entries = []  # (word, syll_list, freq)
    skipped = 0
    for w, f in words.items():
        syls = phrase_py.get(w)
        if syls is None and lazy_pinyin is not None:
            raw = lazy_pinyin(w)
            syls = [norm_syll(x) for x in raw]
            if not all(syls):
                syls = None
        if syls is None:
            if all(c in single_py for c in w):
                syls = [single_py[c] for c in w]
            else:
                skipped += 1
                continue
        if len(syls) != len(w) or not (1 <= len(syls) <= MAX_SYLL):
            skipped += 1
            continue
        # 单字：优先用 phrase 表/单字表的第一读法（保证与单字表一致）
        if len(w) == 1 and w in single_py:
            syls = [single_py[w]]
        entries.append((w, syls, f))

    # 单字词频归一（jieba 的单字词频量纲和词差不多；这里保持原值）
    entries.sort(key=lambda e: -e[2])

    out_path = os.path.join(HERE, "..", "dictionary.bin")
    if len(sys.argv) > 1:
        out_path = sys.argv[1]
    with open(out_path, "wb") as fp:
        fp.write(b"VDICT02\0")
        fp.write(struct.pack("<II", len(entries), len(SYLLABLES)))
        fp.write(("\n".join(SYLLABLES) + "\n").encode("utf-8"))
        for w, syls, f in entries:
            wb = w.encode("utf-8")
            fp.write(struct.pack("<fBB", float(f), len(syls), len(wb)))
            fp.write(struct.pack("<%dH" % len(syls), *[SYL_ID[s] for s in syls]))
            fp.write(wb)

    print(f"words={len(entries)} skipped={skipped} syllables={len(SYLLABLES)} size={os.path.getsize(out_path)/1e6:.2f} MB -> {out_path}")
    # 抽查
    for probe in ["你好", "我们", "输入法", "语音输入", "北京", "中国", "的", "了"]:
        hit = [e for e in entries if e[0] == probe]
        if hit:
            print("  ", hit[0])
    def counts():
        return None
    counts()


if __name__ == "__main__":
    main()