#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""bigram.bin 构建脚本（XuyuanIME 上下文语言模型 / 词 bigram）

数据来源：中文维基百科纯文本（Wikimedia 官方 dump，CC BY-SA 4.0）
  * 例：huggingface.co/datasets/wikimedia/wikipedia 的 20231101.zh 分片（parquet，含 text 列）
  * 口语补充：LCCC 中文对话语料（thu-coai/LCCC，Apache-2.0；jsonl.gz，字段 conversations[].content）
  所有文本先经 zhconv（MIT）转简体，避免繁体变体抢占简体词的搭配概率。
分词：jieba（MIT）cut(HMM=False)；只统计「前后两个词都在 dictionary.bin 里」的相邻词对，
      未登录词 / 标点 / 段落边界处断开上下文。

二进制格式（小端）VBIGM01：
  magic[8]   = b"VBIGM01\\0"
  u32 n_words    （必须等于 dictionary.bin 的词条数，词 id 直接对应）
  u32 n_entries
  u32 offsets[n_words + 1]   （prev 词 id -> entries 区间 [offsets[i], offsets[i+1])）
  u32 next[n_entries]        （后继词 id，同一 prev 内按 next 升序，供二分查找）
  i16 q[n_entries]           （量化条件对数概率 q = round(ln P(next|prev) * 256)，-32767 表示下溢）

用法：
  python3 scripts/lm_builder.py --dict dictionary.bin --parquet zhwiki-part2.parquet \\
      --row-groups 80 --out out/bigram.bin
"""
import argparse
import math
import os
import struct
import sys
import time

import numpy as np


def load_dict_words(dict_path):
    """读 dictionary.bin，返回 [word_utf8]（顺序即词 id）。"""
    with open(dict_path, "rb") as f:
        magic = f.read(8)
        if magic != b"VDICT02\0":
            raise SystemExit("bad dictionary magic: %r" % magic)
        n_words, n_syll = struct.unpack("<II", f.read(8))
        # 跳过音节表（每行一个拼音，\n 结尾）
        line, cnt = bytearray(), 0
        while cnt < n_syll:
            ch = f.read(1)
            if not ch:
                raise SystemExit("unexpected EOF in syllable table")
            if ch == b"\n":
                line, cnt = bytearray(), cnt + 1
            elif ch != b"\r":
                line += ch
        words, freqs = [], []
        for _ in range(n_words):
            hdr = f.read(6)
            if len(hdr) < 6:
                break
            freq, nsyll, wlen = struct.unpack("<fBB", hdr)
            f.read(2 * nsyll)
            w = f.read(wlen).decode("utf-8", "replace")
            words.append(w)
            freqs.append(freq)
    return words, np.asarray(freqs, dtype=np.float32)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dict", default="dictionary.bin")
    ap.add_argument("--parquet", default="", help="含 text 列的 parquet 语料（中文维基分片）")
    ap.add_argument("--row-groups", type=int, default=80, help="只读前 N 个 row group（0=全部）")
    ap.add_argument("--out", default="bigram.bin")
    ap.add_argument("--min-count", type=int, default=2, help="词对最少出现次数")
    ap.add_argument("--max-followers", type=int, default=256, help="每个前词最多保留的后继词数")
    ap.add_argument("--lccc", default="", help="可选：LCCC 对话语料 jsonl.gz（口语补充）")
    ap.add_argument("--lccc-lines", type=int, default=1500000, help="LCCC 最多读取多少行对话")
    ap.add_argument("--report", default="", help="可选：写出统计报告文本")
    args = ap.parse_args()

    t0 = time.time()
    words, freqs = load_dict_words(args.dict)
    n_words = len(words)
    print("dict: %d words" % n_words)
    # 词 -> 词 id（同形多音词取词频最大的 id）
    wid = {}
    for i, w in enumerate(words):
        if w not in wid or freqs[i] > freqs[wid[w]]:
            wid[w] = i

    import pyarrow.parquet as pq
    import jieba

    from zhconv import convert as to_simp
    # 词典里「繁体变体」词 id：统计时丢弃（避免 天氣/我們/吃飯 这类繁体搭配抢占简体词的上下文）
    trad_ids = set()
    for i, w in enumerate(words):
        if len(w) >= 1 and to_simp(w, "zh-cn") != w:
            trad_ids.add(i)
    print("traditional-variant word ids dropped: %d" % len(trad_ids))
    pf = pq.ParquetFile(args.parquet)
    n_rg = pf.metadata.num_row_groups
    use_rg = n_rg if args.row_groups <= 0 else min(n_rg, args.row_groups)
    chunks = []
    n_tok = n_hit = n_pair = 0
    t1 = time.time()
    prev = -1

    def segment_text(text, keys):
        """把一段文本分词并统计相邻词对；返回 (token 数, 命中词库数, 词对数)"""
        nonlocal prev
        prev = -1
        nt = nh = npair = 0
        for tok in jieba.cut(text, HMM=False):
            w = wid.get(tok, -1)
            nt += 1
            if w < 0 or w in trad_ids:
                prev = -1
                continue
            nh += 1
            if prev >= 0:
                keys.append(prev * n_words + w)
                npair += 1
            prev = w
        return nt, nh, npair

    for rg in range(use_rg):
        col = pf.read_row_group(rg, columns=["text"]).column("text")
        keys = []
        for s in col:
            a, b, c = segment_text(s.as_py() or "", keys)
            n_tok += a; n_hit += b; n_pair += c
        if keys:
            chunks.append(np.asarray(keys, dtype=np.uint64))
        if (rg + 1) % 10 == 0 or rg + 1 == use_rg:
            print("  wiki rg %d/%d  pairs=%d  elapsed=%.0fs" % (rg + 1, use_rg, n_pair, time.time() - t1))
            sys.stdout.flush()
    del pf

    if args.lccc:
        # LCCC（base）每行是一个 JSON 字符串数组，每个字符串是空格分开的已分词句子
        import gzip
        import json
        keys = []
        n_lines = n_sent = 0
        with gzip.open(args.lccc, "rt", encoding="utf-8") as f:
            for line in f:
                if args.lccc_lines > 0 and n_lines >= args.lccc_lines:
                    break
                n_lines += 1
                try:
                    obj = json.loads(line)
                except Exception:
                    continue
                sents = obj if isinstance(obj, list) else []
                if not sents and isinstance(obj, dict):
                    for turn in (obj.get("conversations") or []):
                        c = (turn.get("content") or "").strip()
                        if c:
                            sents.append(c.replace("\n", " 。 "))
                for sent in sents:
                    if not isinstance(sent, str) or not sent:
                        continue
                    n_sent += 1
                    prev = -1
                    for tok in sent.replace("\n", " ").split(" "):
                        if not tok:
                            continue
                        w = wid.get(tok, -1)
                        n_tok += 1
                        if w < 0 or w in trad_ids:
                            prev = -1
                            continue
                        n_hit += 1
                        if prev >= 0:
                            keys.append(prev * n_words + w)
                            n_pair += 1
                        prev = w
                if len(keys) > 4000000:
                    chunks.append(np.asarray(keys, dtype=np.uint64)); keys = []
                if n_lines % 200000 == 0:
                    print("  lccc lines=%d sents=%d pairs=%d elapsed=%.0fs" % (n_lines, n_sent, n_pair, time.time() - t1))
                    sys.stdout.flush()
        if keys:
            chunks.append(np.asarray(keys, dtype=np.uint64))
        print("  lccc done: lines=%d sents=%d pairs=%d" % (n_lines, n_sent, n_pair))

    keys = np.concatenate(chunks)
    del chunks
    keys.sort()
    ukeys, ucnt = np.unique(keys, return_counts=True)
    del keys
    prev = (ukeys // np.uint64(n_words)).astype(np.int64)
    nxt = (ukeys % np.uint64(n_words)).astype(np.int64)
    del ukeys
    print("unique pairs: %d (total %d), token coverage=%.1f%% (%.2f pair/token)" % (
        len(prev), n_pair, 100.0 * n_hit / max(1, n_tok), n_pair / max(1, n_tok)))

    # 每个 prev 的总后继次数（未剪枝前的最大似然分母）
    prev_total = np.bincount(prev, weights=ucnt, minlength=n_words)

    keep = ucnt >= args.min_count
    prev_k, nxt_k, cnt_k = prev[keep], nxt[keep], ucnt[keep]
    del prev, nxt, ucnt, keep

    # 每个 prev 按 count 降序只留前 K 个后继
    order = np.lexsort((-cnt_k, prev_k))
    prev_k, nxt_k, cnt_k = prev_k[order], nxt_k[order], cnt_k[order]
    del order
    new_seg = np.empty(len(prev_k), dtype=bool)
    new_seg[0] = True
    new_seg[1:] = prev_k[1:] != prev_k[:-1]
    idx = np.arange(len(prev_k))
    start = np.maximum.accumulate(np.where(new_seg, idx, 0))
    rank = idx - start
    sel = rank < args.max_followers
    prev_k, nxt_k, cnt_k = prev_k[sel], nxt_k[sel], cnt_k[sel]

    # 量化条件对数概率
    lnp = np.log(cnt_k.astype(np.float64) / np.maximum(1.0, prev_total[prev_k]))
    q = np.clip(np.rint(lnp * 256.0), -32767, 0).astype(np.int16)

    # 写盘前按 (prev, next) 排序
    order = np.lexsort((nxt_k, prev_k))
    prev_k, nxt_k, q = prev_k[order], nxt_k[order], q[order]
    n_entries = len(prev_k)

    offsets = np.zeros(n_words + 1, dtype=np.uint32)
    np.add.at(offsets, prev_k.astype(np.int64) + 1, 1)
    np.cumsum(offsets, out=offsets)

    out_path = args.out
    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    with open(out_path, "wb") as f:
        f.write(b"VBIGM01\0")
        f.write(struct.pack("<II", n_words, n_entries))
        f.write(offsets.astype("<u4").tobytes())
        f.write(nxt_k.astype("<u4").tobytes())
        f.write(q.astype("<i2").tobytes())
    print("wrote %s: %d entries, %.2f MB, %.0fs total" % (
        out_path, n_entries, os.path.getsize(out_path) / 1048576.0, time.time() - t0))

    # 报告：样例 + 质量指标
    lines = []
    lines.append("dictionary words: %d" % n_words)
    lines.append("corpus: %s (first %d/%d row groups)" % (args.parquet, use_rg, n_rg))
    lines.append("tokens=%d in_dict=%d (%.1f%%) pairs=%d" % (n_tok, n_hit, 100.0 * n_hit / max(1, n_tok), n_pair))
    lines.append("entries=%d (%.2f MB) min_count=%d max_followers=%d" % (
        n_entries, os.path.getsize(out_path) / 1048576.0, args.min_count, args.max_followers))

    def show(prev_word, topn=6):
        pid = wid.get(prev_word)
        if pid is None:
            lines.append("  [%s] 不在词典" % prev_word)
            return
        a, b = int(offsets[pid]), int(offsets[pid + 1])
        if a >= b:
            lines.append("  [%s] 无后继" % prev_word)
            return
        seg_n = nxt_k[a:b]
        seg_q = q[a:b]
        o = np.argsort(-seg_q)[:topn]
        desc = ", ".join("%s(%.2f)" % (words[int(seg_n[i])], seg_q[i] / 256.0) for i in o)
        lines.append("  [%s] -> %s" % (prev_word, desc))

    for w in ["今天", "我们", "中国", "因为", "所以", "然后", "可以", "已经", "时候", "非常"]:
        show(w)
    report = "\n".join(lines) + "\n"
    print(report)
    if args.report:
        with open(args.report, "w", encoding="utf-8") as f:
            f.write(report)


if __name__ == "__main__":
    main()