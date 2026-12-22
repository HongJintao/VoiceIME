// 许愿输入法（XuyuanIME）自研拼音引擎实现
#include "engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <unordered_map>

namespace xuyuan {

std::wstring Utf8ToWide(const std::string& s) {
    std::wstring out;
    out.reserve(s.size());
    size_t i = 0, n = s.size();
    while (i < n) {
        unsigned char c = (unsigned char)s[i];
        uint32_t cp = 0;
        int extra = 0;
        if (c < 0x80) { cp = c; extra = 0; }
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
        else { ++i; continue; }
        if (i + extra >= n + 0 && extra > 0 && i + extra > n - 1) { break; }
        for (int k = 1; k <= extra; ++k) {
            unsigned char d = (unsigned char)s[i + k];
            if ((d & 0xC0) != 0x80) { cp = 0xFFFD; break; }
            cp = (cp << 6) | (d & 0x3F);
        }
        i += extra + 1;
        if (cp <= 0xFFFF) {
            out.push_back((wchar_t)cp);
        } else {
            cp -= 0x10000;
            out.push_back((wchar_t)(0xD800 + (cp >> 10)));
            out.push_back((wchar_t)(0xDC00 + (cp & 0x3FF)));
        }
    }
    return out;
}

std::string WideToUtf8(const std::wstring& s) {
    std::string out;
    out.reserve(s.size() * 3 / 2);
    size_t i = 0, n = s.size();
    while (i < n) {
        uint32_t cp = (uint32_t)(unsigned short)s[i];
        if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < n) {
            uint32_t lo = (uint32_t)(unsigned short)s[i + 1];
            if (lo >= 0xDC00 && lo <= 0xDFFF) {
                cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                ++i;
            }
        }
        ++i;
        if (cp < 0x80) out.push_back((char)cp);
        else if (cp < 0x800) {
            out.push_back((char)(0xC0 | (cp >> 6)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back((char)(0xE0 | (cp >> 12)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else {
            out.push_back((char)(0xF0 | (cp >> 18)));
            out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

static const double kNegInf = -1e300;
static const int kBeam = 24;          // 每个字母位置保留的最优路径数
static const int kMaxCands = 60;      // 候选上限
static const double kLearnDelta = 0.35;
static const double kAbbrevPenalty = 2.6;  // 简拼命中相对全拼的降权
static const double kPrefixPenalty = 1.2;  // 前缀补全（未打完）相对完整输入的降权
static const double kLmLambdaDefault = 0.8; // 插值 bigram 权重默认值：P = λ·P(w|prev) + (1-λ)·P(w)

// 模糊音折叠：词典 key 与用户输入走同一函数，保证一致
std::string FoldFuzzy(const std::string& in, uint32_t m) {
    if (m == 0 || in.empty()) return in;
    const size_t n = in.size();
    std::string t;
    t.reserve(n);
    // 第一遍：平翘舌 / 前后鼻音（长度会变短）
    for (size_t i = 0; i < n; ) {
        if ((m & kFuzzZhZ) && i + 1 < n && in[i] == 'z' && in[i + 1] == 'h') { t += 'z'; i += 2; continue; }
        if ((m & kFuzzChC) && i + 1 < n && in[i] == 'c' && in[i + 1] == 'h') { t += 'c'; i += 2; continue; }
        if ((m & kFuzzShS) && i + 1 < n && in[i] == 's' && in[i + 1] == 'h') { t += 's'; i += 2; continue; }
        if ((m & kFuzzAnAng) && i + 2 < n && in[i] == 'a' && in[i + 1] == 'n' && in[i + 2] == 'g') { t += "an"; i += 3; continue; }
        if ((m & kFuzzEnEng) && i + 2 < n && in[i] == 'e' && in[i + 1] == 'n' && in[i + 2] == 'g') { t += "en"; i += 3; continue; }
        if ((m & kFuzzInIng) && i + 2 < n && in[i] == 'i' && in[i + 1] == 'n' && in[i + 2] == 'g') { t += "in"; i += 3; continue; }
        t += in[i];
        ++i;
    }
    // 第二遍：单字母替换（n/l、f/h、r/l），放在最后保证与第一遍产物一致
    if (m & (kFuzzNL | kFuzzFH | kFuzzRL)) {
        for (char& c : t) {
            if (c == 'n' && (m & kFuzzNL)) c = 'l';
            else if (c == 'f' && (m & kFuzzFH)) c = 'h';
            else if (c == 'r' && (m & kFuzzRL)) c = 'l';
        }
    }
    return t;
}

struct WordEntry {
    std::string word_utf8;
    std::wstring word;
    std::string letters;   // 无分隔全拼字母
    std::string abbrev;    // 简拼：每个音节首字母（如 你好 -> "nh"）
    float freq = 1.0f;
    float userWeight = 0.0f;  // 对数域加成
    bool userWord = false;    // 用户自造词
};

struct ImeEngine::Impl {
    bool loaded = false;
    EngineSettings st;
    std::vector<std::string> syllNames;
    std::unordered_map<std::string, int> syllId;
    int maxSyllLen = 6;

    std::vector<WordEntry> words;          // 主词典
    std::vector<std::string> keys;         // 每条主词典词在当前模糊音设置下的 key
    std::vector<std::string> userKeys;     // 用户词库对应的 key
    std::vector<int> sortedIdx;            // 主词典按 key 排序的下标
    std::vector<std::unique_ptr<WordEntry>> userWords; // 用户自造词条
    std::string userPath;
    bool userDirty = false;
    double totalFreq = 1.0;
    double logTotal = 0;

    std::unordered_map<std::string, std::vector<int>> bucket1; // 1 字母 key
    std::unordered_map<std::string, std::vector<int>> bucket2; // >=2 字母 key，按前 2 字母分桶
    std::unordered_map<std::string, std::vector<int>> abbrevIdx; // 简拼 -> 词 id

    // ---- 上下文语言模型（词 bigram，VBIGM01）----
    bool bgLoaded = false;
    size_t bgEntryCount = 0;
    std::vector<uint32_t> bgOff;   // words.size()+1：prev 词 id -> [off, off_next)
    std::vector<uint32_t> bgNext;  // 后继词 id（同一 prev 内升序）
    std::vector<int16_t> bgQ;      // 量化条件对数概率：q = round(ln P(w|prev) * 256)
    int ctxPrev = -1;              // 上一句最后落词的词 id（跨候选上屏保持上下文）；-1=无

    // 查 bigram 条件概率：命中返回 true 并写出 ln P(w|prev)
    bool FindBigram(int prev, int next, double* lnP) const {
        if (!bgLoaded || prev < 0 || next < 0 || (size_t)prev >= words.size()) return false;
        uint32_t lo = bgOff[(size_t)prev], hi = bgOff[(size_t)prev + 1];
        if (lo >= hi) return false;
        const uint32_t* base = bgNext.data();
        while (lo < hi) {
            uint32_t mid = lo + (hi - lo) / 2;
            uint32_t v = base[mid];
            if (v == (uint32_t)next) { *lnP = (double)bgQ[mid] / 256.0; return true; }
            if (v < (uint32_t)next) lo = mid + 1; else hi = mid;
        }
        return false;
    }

    // 按当前模糊音设置重建 key 与索引
    void RebuildIndex() {
        const uint32_t mask = st.fuzzyMask;
        keys.resize(words.size());
        for (size_t i = 0; i < words.size(); ++i)
            keys[i] = mask ? FoldFuzzy(words[i].letters, mask) : words[i].letters;
        sortedIdx.resize(words.size());
        for (size_t i = 0; i < words.size(); ++i) sortedIdx[i] = (int)i;
        std::sort(sortedIdx.begin(), sortedIdx.end(), [this](int a, int b) {
            int c = keys[a].compare(keys[b]);
            if (c != 0) return c < 0;
            return words[a].freq > words[b].freq;
        });
        bucket1.clear(); bucket2.clear();
        for (int id : sortedIdx) {
            const std::string& k = keys[id];
            if (k.empty()) continue;
            if (k.size() == 1) bucket1[k].push_back(id);
            else bucket2[k.substr(0, 2)].push_back(id);
        }
        userKeys.resize(userWords.size());
        for (size_t i = 0; i < userWords.size(); ++i)
            userKeys[i] = mask ? FoldFuzzy(userWords[i]->letters, mask) : userWords[i]->letters;
    }

    // 边的对数概率：ln P(w) + userWeight；上下文语言模型启用时用插值 bigram P(w|prev) 替换 P(w)
    double edgeScore(int wid, int prevId) const {
        const WordEntry& w = WordAt(wid);
        const double uni = std::log((double)w.freq + 1.0) - logTotal;
        double s = uni;
        if (bgLoaded && st.lm && wid >= 0 && prevId >= 0) {
            double q = 0;
            const double lam = (st.lmLambda > 0.05 && st.lmLambda < 0.99) ? st.lmLambda : kLmLambdaDefault;
            if (FindBigram(prevId, wid, &q)) {
                // ln( λ·exp(q) + (1-λ)·exp(uni) )
                const double a = lam * std::exp(q);
                const double b = (1.0 - lam) * std::exp(uni);
                s = std::log(a + b);
            } else {
                s = uni + std::log(1.0 - lam);  // 未见搭配只退回 unigram
            }
        }
        return s + (double)w.userWeight;
    }

    static bool MatchAt(const std::string& text, size_t pos, const std::string& key) {
        if (key.empty() || pos + key.size() > text.size()) return false;
        return std::memcmp(text.data() + pos, key.data(), key.size()) == 0;
    }

    // 返回从 pos 起所有可精确前缀匹配的词条（主词典 + 用户词库）
    void MatchWords(const std::string& m, size_t pos, std::vector<int>& out) const {
        out.clear();
        if (pos >= m.size()) return;
        auto it1 = bucket1.find(m.substr(pos, 1));
        if (it1 != bucket1.end()) {
            for (int id : it1->second)
                if (MatchAt(m, pos, keys[id])) out.push_back(id);
        }
        if (pos + 1 < m.size()) {
            auto it2 = bucket2.find(m.substr(pos, 2));
            if (it2 != bucket2.end()) {
                for (int id : it2->second)
                    if (MatchAt(m, pos, keys[id])) out.push_back(id);
            }
        }
        const char c0 = m[pos];
        for (size_t k = 0; k < userWords.size(); ++k) {
            if (!userKeys[k].empty() && userKeys[k][0] == c0 && MatchAt(m, pos, userKeys[k]))
                out.push_back(-(int)k - 1);
        }
    }

    // 简拼匹配：从 pos 起，raw 的前 k 个字母等于某词的简拼
    void MatchAbbrev(const std::string& m, size_t pos, std::vector<std::pair<int, int>>& out) const {
        out.clear();
        for (int k = 2; k <= 8 && pos + (size_t)k <= m.size(); ++k) {
            auto it = abbrevIdx.find(m.substr(pos, k));
            if (it == abbrevIdx.end()) continue;
            int cnt = 0;
            for (int id : it->second) {
                out.emplace_back(id, k);
                if (++cnt >= 200) break;  // 每个简拼最多取 200 条，防止极端拥挤
            }
        }
        // 用户词库（通常几十~几百条）线性检查
        for (size_t k = 0; k < userWords.size(); ++k) {
            const std::string& ab = userWords[k]->abbrev;
            if (ab.size() >= 2 && pos + ab.size() <= m.size() && MatchAt(m, pos, ab))
                out.emplace_back(-(int)k - 1, (int)ab.size());
        }
    }

    WordEntry& WordAt(int id) { return id >= 0 ? words[id] : *userWords[-id - 1]; }
    const WordEntry& WordAt(int id) const { return id >= 0 ? words[id] : *userWords[-id - 1]; }
    const std::string& KeyAt(int id) const { return id >= 0 ? keys[id] : userKeys[-id - 1]; }

    // 由全拼字母串推断简拼（贪心按最长音节切分，取每个音节首字母）
    std::string AbbrevOfLetters(const std::string& letters) const {
        std::string ab;
        size_t pos = 0;
        while (pos < letters.size()) {
            int best = 0;
            for (int len = maxSyllLen; len >= 1; --len) {
                if (pos + (size_t)len <= letters.size() && syllId.count(letters.substr(pos, len))) { best = len; break; }
            }
            if (best == 0) break;
            ab.push_back(letters[pos]);
            if (ab.size() > 8) { ab.clear(); break; }
            pos += (size_t)best;
        }
        return ab;
    }

    struct Node {
        double score;
        int prevPos;
        int prevNode;   // 在 paths[prevPos] 中的下标
        int wordId;
    };
    std::vector<std::vector<Node>> paths;

    static void Reconstruct(const std::vector<std::vector<Node>>& p, int pos, int nodeIdx, std::vector<int>* wids) {
        while (pos > 0 && nodeIdx >= 0 && nodeIdx < (int)p[pos].size()) {
            const Node& nd = p[pos][nodeIdx];
            if (wids) wids->push_back(nd.wordId);
            pos = nd.prevPos;
            nodeIdx = nd.prevNode;
        }
        if (wids) std::reverse(wids->begin(), wids->end());
    }

    void Relax(int to, double ns, int pos, int pi, int wid) {
        auto& dst = paths[to];
        if ((int)dst.size() >= kBeam && ns <= dst.back().score) return;
        dst.push_back(Node{ns, pos, pi, wid});
        int k = (int)dst.size() - 1;
        while (k > 0 && dst[k].score > dst[k - 1].score) { std::swap(dst[k], dst[k - 1]); --k; }
        if ((int)dst.size() > kBeam) dst.pop_back();
    }

    struct Res {
        double score;
        std::wstring text;
        std::vector<int> wids;
    };

    void Search(const std::string& rawLetters, std::vector<Candidate>& out) {
        out.clear();
        if (rawLetters.empty()) return;
        const std::string m = st.fuzzyMask ? FoldFuzzy(rawLetters, st.fuzzyMask) : rawLetters;
        const int L = (int)m.size();
        if (L == 0 || L > 64) return;
        paths.assign(L + 1, {});
        paths[0].push_back(Node{0.0, 0, -1, 0});

        std::vector<int> hits;
        std::vector<std::pair<int, int>> abHits;
        for (int pos = 0; pos < L; ++pos) {
            const int nPaths = (int)paths[pos].size();
            if (nPaths == 0) continue;
            hits.clear();
            MatchWords(m, (size_t)pos, hits);
            if (st.abbrev) {
                MatchAbbrev(m, (size_t)pos, abHits);
                for (auto& pr : abHits) {
                    const int to = pos + pr.second;
                    for (int pi = 0; pi < nPaths; ++pi) {
                        const int prevId = (pos == 0) ? ctxPrev : paths[pos][pi].wordId;
                        const double sc = edgeScore(pr.first, prevId) - kAbbrevPenalty;
                        Relax(to, paths[pos][pi].score + sc, pos, pi, pr.first);
                    }
                }
            }
            for (int wid : hits) {
                const int to = pos + (int)KeyAt(wid).size();
                if (to > L) continue;
                for (int pi = 0; pi < nPaths; ++pi) {
                    const int prevId = (pos == 0) ? ctxPrev : paths[pos][pi].wordId;
                    const double sc = edgeScore(wid, prevId);
                    Relax(to, paths[pos][pi].score + sc, pos, pi, wid);
                }
            }
        }

        std::vector<Res> res;
        // 1) 完整匹配（整词 / 整句 / 简拼）
        for (int i = 0; i < (int)paths[L].size(); ++i) {
            Res r;
            r.score = paths[L][i].score;
            Reconstruct(paths, L, i, &r.wids);
            for (int wid : r.wids) r.text += WordAt(wid).word;
            res.push_back(std::move(r));
        }
        // 2) 前缀补全 / 渐进：在任意可达位置，把剩余字母当作下一个词的开头
        if (st.prefix) {
            std::vector<std::wstring> bestText(L + 1);
            std::vector<char> haveText(L + 1, 0);
            std::vector<double> topScore(L + 1, 0.0);
            for (int p = 0; p <= L; ++p)
                if (!paths[p].empty()) topScore[p] = paths[p][0].score;

            struct TailHit { double sc; int wid; };
            std::vector<TailHit> tail;
            for (int pos = 0; pos < L; ++pos) {
                if (paths[pos].empty()) continue;
                const std::string rem = m.substr((size_t)pos);
                auto lo = std::lower_bound(sortedIdx.begin(), sortedIdx.end(), rem,
                    [this](int id, const std::string& v) { return keys[id] < v; });
                int idx = (int)(lo - sortedIdx.begin());
                tail.clear();
                int scanned = 0;
                const int prevAtPos = (pos == 0) ? ctxPrev : paths[pos][0].wordId;
                for (; idx < (int)sortedIdx.size() && scanned < 20000; ++idx, ++scanned) {
                    int id = sortedIdx[idx];
                    const std::string& k = keys[id];
                    if (k.size() <= rem.size()) { if (k.compare(rem) != 0) break; continue; }
                    if (k.compare(0, rem.size(), rem) != 0) break;
                    tail.push_back(TailHit{edgeScore(id, prevAtPos) - kPrefixPenalty, id});
                }
                if (tail.empty()) continue;
                int take = std::min<int>((int)tail.size(), 24);
                std::partial_sort(tail.begin(), tail.begin() + take, tail.end(),
                    [](const TailHit& a, const TailHit& b) { return a.sc > b.sc; });
                if (!haveText[pos]) {
                    Reconstruct(paths, pos, 0, nullptr);
                    std::vector<int> wids;
                    Reconstruct(paths, pos, 0, &wids);
                    for (int wid : wids) bestText[pos] += WordAt(wid).word;
                    haveText[pos] = 1;
                }
                for (int t = 0; t < take; ++t) {
                    Res r;
                    r.score = topScore[pos] + tail[t].sc;
                    r.text = bestText[pos] + WordAt(tail[t].wid).word;
                    Reconstruct(paths, pos, 0, &r.wids);
                    r.wids.push_back(tail[t].wid);
                    res.push_back(std::move(r));
                }
            }
        }

        // 排序 & 去重
        std::sort(res.begin(), res.end(), [](const Res& a, const Res& b) { return a.score > b.score; });
        std::vector<std::wstring> seen;
        int limit = std::min(st.maxCands > 0 ? st.maxCands : kMaxCands, kMaxCands);
        for (auto& r : res) {
            if (r.text.empty()) continue;
            if (std::find(seen.begin(), seen.end(), r.text) != seen.end()) continue;
            seen.push_back(r.text);
            Candidate c;
            c.text = r.text;
            c.letters = rawLetters;
            c.score = r.score;
            c.wordIds = r.wids;
            out.push_back(std::move(c));
            if ((int)out.size() >= limit) break;
        }
    }
};

ImeEngine::ImeEngine() : p_(new Impl()) {}
ImeEngine::~ImeEngine() { delete p_; }

void ImeEngine::SetSettings(const EngineSettings& s) {
    bool fuzzyChanged = p_->st.fuzzyMask != s.fuzzyMask;
    p_->st = s;
    if (!p_->loaded) return;
    if (fuzzyChanged) p_->RebuildIndex();
    if (!raw_.empty()) Rebuild();
}
const EngineSettings& ImeEngine::settings() const { return p_->st; }

bool ImeEngine::Load(const std::string& dict_path, const std::string& user_path) {
    p_->userPath = user_path;
    p_->bgLoaded = false; p_->bgEntryCount = 0;
    p_->bgOff.clear(); p_->bgNext.clear(); p_->bgQ.clear();
    p_->ctxPrev = -1;
    std::ifstream fp(dict_path, std::ios::binary);
    if (!fp) return false;
    char magic[8];
    fp.read(magic, 8);
    if (fp.gcount() != 8 || std::memcmp(magic, "VDICT02\0", 8) != 0) return false;
    uint32_t n_words = 0, n_syll = 0;
    fp.read((char*)&n_words, 4);
    fp.read((char*)&n_syll, 4);
    if (!fp || n_words == 0 || n_syll == 0 || n_syll > 2000) return false;

    p_->syllNames.clear();
    p_->syllId.clear();
    p_->maxSyllLen = 1;
    std::string line;
    for (uint32_t i = 0; i < n_syll; ) {
        char ch;
        if (!fp.get(ch)) return false;
        if (ch == '\n') {
            p_->syllId[line] = (int)p_->syllNames.size();
            p_->maxSyllLen = std::max(p_->maxSyllLen, (int)line.size());
            p_->syllNames.push_back(line);
            line.clear();
            ++i;
        } else if (ch != '\r') line.push_back(ch);
    }

    p_->words.clear();
    p_->words.reserve(n_words);
    p_->totalFreq = 0;
    for (uint32_t i = 0; i < n_words; ++i) {
        float freq; uint8_t nsyll, wlen;
        fp.read((char*)&freq, 4);
        fp.read((char*)&nsyll, 1);
        fp.read((char*)&wlen, 1);
        if (!fp || nsyll == 0 || nsyll > 16 || wlen == 0 || wlen > 64) break;
        uint16_t ids[16];
        fp.read((char*)ids, 2 * nsyll);
        char wb[64];
        fp.read(wb, wlen);
        if (!fp) break;
        WordEntry w;
        w.word_utf8.assign(wb, wlen);
        w.word = Utf8ToWide(w.word_utf8);
        w.letters.reserve(nsyll * 5);
        w.abbrev.reserve(nsyll);
        bool ok = true;
        for (int k = 0; k < nsyll; ++k) {
            if (ids[k] >= p_->syllNames.size()) { ok = false; break; }
            const std::string& sy = p_->syllNames[ids[k]];
            w.letters += sy;
            if (!sy.empty()) w.abbrev.push_back(sy[0]);
        }
        if (!ok || w.letters.empty()) continue;
        w.freq = freq;
        p_->totalFreq += std::max(1.0, (double)freq);
        p_->words.push_back(std::move(w));
    }
    if (p_->words.empty()) return false;
    p_->logTotal = std::log(p_->totalFreq + 1.0);

    // 简拼索引（仅在加载时构建一次；与模糊音无关，简拼本身即首字母）
    p_->abbrevIdx.clear();
    for (size_t i = 0; i < p_->words.size(); ++i) {
        const WordEntry& w = p_->words[i];
        if (w.abbrev.size() >= 2 && w.abbrev.size() <= 8)
            p_->abbrevIdx[w.abbrev].push_back((int)i);
    }

    // 载入用户词库
    p_->userWords.clear();
    if (!user_path.empty()) {
        std::ifstream uf(user_path);
        std::string ln;
        while (std::getline(uf, ln)) {
            while (!ln.empty() && (ln.back() == '\r' || ln.back() == '\n')) ln.pop_back();
            if (ln.empty() || ln[0] == '#') continue;
            std::istringstream is(ln);
            std::string word, letters; double wgt;
            if (!(is >> word >> letters >> wgt)) continue;
            if (letters.empty() || word.empty()) continue;
            bool merged = false;
            for (auto& up : p_->userWords) {
                if (up->word_utf8 == word && up->letters == letters) { up->userWeight = (float)wgt; merged = true; break; }
            }
            if (merged) continue;
            auto up = std::make_unique<WordEntry>();
            up->word_utf8 = word; up->word = Utf8ToWide(word); up->letters = letters;
            up->abbrev = p_->AbbrevOfLetters(letters);
            up->freq = 200.0f; up->userWeight = (float)wgt; up->userWord = true;
            p_->userWords.push_back(std::move(up));
        }
    }
    p_->RebuildIndex();
    p_->loaded = true;
    return true;
}

bool ImeEngine::LoadBigram(const std::string& path) {
    p_->bgLoaded = false; p_->bgEntryCount = 0;
    p_->bgOff.clear(); p_->bgNext.clear(); p_->bgQ.clear();
    if (!p_->loaded || path.empty()) return false;
    std::ifstream fp(path, std::ios::binary);
    if (!fp) return false;
    char magic[8];
    fp.read(magic, 8);
    if (fp.gcount() != 8 || std::memcmp(magic, "VBIGM01\0", 8) != 0) return false;
    uint32_t nWords = 0, nEntries = 0;
    fp.read((char*)&nWords, 4);
    fp.read((char*)&nEntries, 4);
    if (!fp || nWords == 0 || nWords != (uint32_t)p_->words.size()) return false;
    if (nEntries == 0 || nEntries > 60000000u) return false;
    p_->bgOff.resize((size_t)nWords + 1);
    fp.read((char*)p_->bgOff.data(), (std::streamsize)((size_t)nWords + 1) * 4);
    p_->bgNext.resize(nEntries);
    fp.read((char*)p_->bgNext.data(), (std::streamsize)nEntries * 4);
    // 一次性读入 q 数组（int16，按小端存储；x86/ARM64 均小端）
    std::vector<uint8_t> qbuf((size_t)nEntries * 2);
    fp.read((char*)qbuf.data(), (std::streamsize)qbuf.size());
    if (!fp) { p_->bgOff.clear(); p_->bgNext.clear(); return false; }
    p_->bgQ.resize(nEntries);
    std::memcpy(p_->bgQ.data(), qbuf.data(), qbuf.size());
    p_->bgLoaded = true;
    p_->bgEntryCount = nEntries;
    if (!raw_.empty()) Rebuild();
    return true;
}

bool ImeEngine::hasBigram() const { return p_->bgLoaded; }
size_t ImeEngine::bigramEntries() const { return p_->bgEntryCount; }

bool ImeEngine::SaveUser() {
    if (p_->userPath.empty() || !p_->loaded) return false;
    std::ofstream of(p_->userPath, std::ios::trunc);
    if (!of) return false;
    of << "# XuyuanIME user dictionary: word<TAB>letters<TAB>weight\n";
    for (auto& up : p_->userWords)
        of << up->word_utf8 << "\t" << up->letters << "\t" << up->userWeight << "\n";
    for (auto& w : p_->words)
        if (w.userWeight > 0.001f) of << w.word_utf8 << "\t" << w.letters << "\t" << w.userWeight << "\n";
    p_->userDirty = false;
    return true;
}

void ImeEngine::Clear() {
    raw_.clear(); display_.clear(); cands_.clear();
}

bool ImeEngine::Append(char c) {
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    if (c == '\'') {
        if (display_.empty() || display_.back() == '\'') return false;
        display_.push_back('\'');
        Rebuild();
        return false;
    }
    if (c < 'a' || c > 'z') return false;
    if (raw_.size() >= 60) return false;
    raw_.push_back(c);
    display_.push_back(c);
    Rebuild();
    return true;
}

bool ImeEngine::Backspace() {
    if (display_.empty()) return false;
    char back = display_.back();
    display_.pop_back();
    if (back != '\'') raw_.pop_back();
    Rebuild();
    return true;
}

bool ImeEngine::CommitRaw() {
    if (raw_.empty()) return false;
    raw_.clear(); display_.clear(); cands_.clear();
    p_->ctxPrev = -1;   // 上屏的是拼音字母，不构成语言上下文
    return true;
}

void ImeEngine::Rebuild() {
    cands_.clear();
    if (!p_->loaded || raw_.empty()) return;
    p_->Search(raw_, cands_);
}

std::wstring ImeEngine::Commit(int idx) {
    if (idx < 0 || idx >= (int)cands_.size()) { Clear(); return L""; }
    Candidate c = cands_[(size_t)idx];
    for (int wid : c.wordIds) {
        p_->WordAt(wid).userWeight += (float)kLearnDelta;
    }
    // 多段候选/简拼选词：记成用户词（下次整词优先）
    std::string fullLetters;
    for (int wid : c.wordIds) fullLetters += p_->WordAt(wid).letters;
    if (c.wordIds.size() >= 2 && fullLetters.size() <= 16 && c.text.size() <= 12 && !fullLetters.empty()) {
        bool exists = false;
        for (auto& up : p_->userWords) {
            if (up->letters == fullLetters && up->word == c.text) {
                up->userWeight += 1.0f; exists = true; break;
            }
        }
        for (auto& w : p_->words) {
            if (w.letters == fullLetters && w.word == c.text) {
                w.userWeight += 1.0f; exists = true; break;
            }
        }
        if (!exists && p_->userWords.size() < 4000) {
            auto up = std::make_unique<WordEntry>();
            up->word_utf8 = WideToUtf8(c.text); up->word = c.text; up->letters = fullLetters;
            up->abbrev = p_->AbbrevOfLetters(fullLetters);
            up->freq = 200.0f; up->userWeight = 0.8f; up->userWord = true;
            p_->userWords.push_back(std::move(up));
            if (p_->st.fuzzyMask) p_->userKeys.push_back(FoldFuzzy(fullLetters, p_->st.fuzzyMask));
            else p_->userKeys.push_back(fullLetters);
        }
    }
    p_->userDirty = true;
    SaveUser();
    // 记下本次上屏的最后一个词作为下一句的上下文（只认主词典词）
    p_->ctxPrev = (!c.wordIds.empty() && c.wordIds.back() >= 0) ? c.wordIds.back() : -1;
    Clear();
    return c.text;
}

// ---- 智能联想（v3.0）----
std::vector<Prediction> ImeEngine::Predict(int n) const {
    std::vector<Prediction> out;
    if (n <= 0) return out;
    if (!p_->loaded || !p_->bgLoaded || !p_->st.lm) return out;
    if (p_->ctxPrev < 0 || (size_t)p_->ctxPrev >= p_->words.size()) return out;
    const uint32_t lo = p_->bgOff[(size_t)p_->ctxPrev];
    const uint32_t hi = p_->bgOff[(size_t)p_->ctxPrev + 1];
    if (lo >= hi) return out;
    std::vector<std::pair<int, int>> v;   // (q, wordId)
    v.reserve((size_t)(hi - lo));
    for (uint32_t i = lo; i < hi; ++i) {
        const uint32_t wid = p_->bgNext[i];
        if (wid >= p_->words.size()) continue;
        const int q = (int)p_->bgQ[i];
        if (q < -1536) continue;          // P(w|prev) < 0.25%：太冷门的搭配不联想
        v.emplace_back(q, (int)wid);
    }
    if (v.empty()) return out;
    int take = std::min<int>((int)v.size(), n * 3);
    std::partial_sort(v.begin(), v.begin() + take, v.end(),
                      [](const std::pair<int, int>& a, const std::pair<int, int>& b) {
                          if (a.first != b.first) return a.first > b.first;
                          return a.second < b.second;
                      });
    for (int i = 0; i < take && (int)out.size() < n; ++i) {
        const int wid = v[i].second;
        const std::wstring& w = p_->words[(size_t)wid].word;
        if (w.size() < 2) continue;   // 联想只出词（≥2 字）：虚词单字（的/是/就…）做联想没有信息量
        bool dup = false;
        for (const auto& pr : out) if (pr.text == w) { dup = true; break; }
        if (dup) continue;
        Prediction pr;
        pr.text = w;
        pr.wordId = wid;
        pr.score = (double)v[i].first / 256.0;
        out.push_back(std::move(pr));
    }
    return out;
}

std::wstring ImeEngine::CommitPrediction(int wordId) {
    if (!p_->loaded || wordId < 0 || (size_t)wordId >= p_->words.size()) return L"";
    WordEntry& w = p_->words[(size_t)wordId];
    w.userWeight += (float)kLearnDelta;   // 选过的联想词下次更靠前
    p_->userDirty = true;
    SaveUser();
    p_->ctxPrev = wordId;                 // 上下文推进，可继续链式联想
    raw_.clear(); display_.clear(); cands_.clear();
    return w.word;
}

void ImeEngine::SetContextWord(int wordId) {
    p_->ctxPrev = (wordId >= 0 && (size_t)wordId < p_->words.size()) ? wordId : -1;
}

int ImeEngine::contextWord() const { return p_->ctxPrev; }

size_t ImeEngine::wordCount() const { return p_->words.size(); }
size_t ImeEngine::userWordCount() const { return p_->userWords.size(); }
double ImeEngine::meanWordFreq() const { return p_->words.empty() ? 0 : p_->totalFreq / p_->words.size(); }

} // namespace xuyuan