// VoiceIME 自研拼音引擎实现
#include "engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <unordered_map>

namespace voiceime {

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

struct WordEntry {
    std::string word_utf8;
    std::wstring word;
    std::string letters;   // 无分隔拼音字母
    float freq = 1.0f;
    float userWeight = 0.0f;  // 对数域加成
    bool userWord = false;    // 用户自造词
};

struct ImeEngine::Impl {
    bool loaded = false;
    std::vector<std::string> syllNames;
    std::unordered_map<std::string, int> syllId;
    int maxSyllLen = 6;

    std::vector<WordEntry> words;          // 主词典
    std::vector<int> sortedIdx;            // 主词典按 letters 排序的下标
    std::vector<std::unique_ptr<WordEntry>> userWords; // 用户自造词条
    std::string userPath;
    bool userDirty = false;
    double totalFreq = 1.0;
    double logTotal = 0;

    // 以 letters 排序（主词典）
    void BuildIndex() {
        sortedIdx.resize(words.size());
        for (size_t i = 0; i < words.size(); ++i) sortedIdx[i] = (int)i;
        std::sort(sortedIdx.begin(), sortedIdx.end(), [this](int a, int b) {
            const std::string& x = words[a].letters;
            const std::string& y = words[b].letters;
            int c = x.compare(y);
            if (c != 0) return c < 0;
            return words[a].freq > words[b].freq;
        });
        bucket1.clear(); bucket2.clear();
        for (int id : sortedIdx) {
            const std::string& L = words[id].letters;
            if (L.size() == 1) bucket1[L].push_back(id);
            else bucket2[L.substr(0, 2)].push_back(id);
        }
    }

    double edgeScore(const WordEntry& w) const {
        return std::log((double)w.freq + 1.0) + (double)w.userWeight - logTotal;
    }

    static bool MatchAt(const std::string& letters, size_t pos, const std::string& w) {
        if (w.empty() || pos + w.size() > letters.size()) return false;
        return std::memcmp(letters.data() + pos, w.data(), w.size()) == 0;
    }

    std::unordered_map<std::string, std::vector<int>> bucket1; // 1 字母词
    std::unordered_map<std::string, std::vector<int>> bucket2; // >=2 字母词，按前 2 字母分桶

    // 返回从 pos 起所有可匹配的词条（主词典 + 用户词库）
    void MatchWords(const std::string& letters, size_t pos, std::vector<int>& out) const {
        out.clear();
        if (pos >= letters.size()) return;
        auto it1 = bucket1.find(letters.substr(pos, 1));
        if (it1 != bucket1.end()) {
            for (int id : it1->second) {
                if (MatchAt(letters, pos, words[id].letters)) out.push_back(id);
            }
        }
        if (pos + 1 < letters.size()) {
            auto it2 = bucket2.find(letters.substr(pos, 2));
            if (it2 != bucket2.end()) {
                for (int id : it2->second) {
                    if (MatchAt(letters, pos, words[id].letters)) out.push_back(id);
                }
            }
        }
        for (size_t k = 0; k < userWords.size(); ++k) {
            if (MatchAt(letters, pos, userWords[k]->letters)) out.push_back(-(int)k - 1);
        }
    }

    WordEntry& WordAt(int id) {
        return id >= 0 ? words[id] : *userWords[-id - 1];
    }
    const WordEntry& WordAt(int id) const {
        return id >= 0 ? words[id] : *userWords[-id - 1];
    }

    // 最长可匹配音节长度（在 pos 处）
    bool IsSyllableBoundary(const std::string& letters, size_t pos) const {
        // 位置 pos 是否为合法音节起始（至少一个音节能从这里开始）
        for (size_t len = 1; len <= (size_t)maxSyllLen && pos + len <= letters.size(); ++len) {
            if (syllId.count(letters.substr(pos, len))) return true;
        }
        return false;
    }

    struct Node {
        double score;
        int prevPos;
        int prevNode;   // 在 paths[prevPos] 中的下标
        int wordId;
        bool operator<(const Node& o) const { return score < o.score; } // 最大堆
    };
    std::vector<std::vector<Node>> paths;

    void Search(const std::string& letters, std::vector<Candidate>& out) {
        out.clear();
        const int L = (int)letters.size();
        if (L == 0 || L > 64) return;
        paths.assign(L + 1, {});
        paths[0].push_back(Node{0.0, -1, -1, 0});
        std::vector<int> hits;
        std::vector<std::pair<double, std::pair<int, int>>> heap; // 局部最大堆 (score, (prevPos, prevNode))
        for (int pos = 0; pos < L; ++pos) {
            if (paths[pos].empty()) continue;
            if (!IsSyllableBoundary(letters, (size_t)pos)) continue;
            MatchWords(letters, (size_t)pos, hits);
            if (hits.empty()) continue;
            for (int wid : hits) {
                const WordEntry& w = WordAt(wid);
                int to = pos + (int)w.letters.size();
                double sc = edgeScore(w);
                // 从 paths[pos] 的每个节点扩展
                for (int pi = 0; pi < (int)paths[pos].size(); ++pi) {
                    double ns = paths[pos][pi].score + sc;
                    auto& dst = paths[to];
                    if ((int)dst.size() >= kBeam && ns <= dst.back().score) continue;
                    Node nd{ns, pos, pi, wid};
                    dst.push_back(nd);
                    // 保持降序（插入排序，beam 很小）
                    int k = (int)dst.size() - 1;
                    while (k > 0 && dst[k].score > dst[k - 1].score) { std::swap(dst[k], dst[k - 1]); --k; }
                    if ((int)dst.size() > kBeam) dst.pop_back();
                }
            }
        }
        // 回溯重建
        struct Res { double score; std::wstring text; std::string letters; std::vector<int> wids; };
        std::vector<Res> res;
        auto& last = paths[L];
        for (int i = 0; i < (int)last.size(); ++i) {
            Res r; r.score = last[i].score;
            int p = L, ni = i;
            std::vector<int> rev;
            while (p > 0) {
                const Node& nd = paths[p][ni];
                rev.push_back(nd.wordId);
                int pp = nd.prevPos, pn = nd.prevNode;
                p = pp; ni = pn;
            }
            std::reverse(rev.begin(), rev.end());
            for (int wid : rev) r.text += WordAt(wid).word;
            r.letters = letters;
            r.wids = std::move(rev);
            res.push_back(std::move(r));
        }
        // 按分数排序 & 去重
        std::sort(res.begin(), res.end(), [](const Res& a, const Res& b) { return a.score > b.score; });
        std::vector<std::wstring> seen;
        for (auto& r : res) {
            if (std::find(seen.begin(), seen.end(), r.text) != seen.end()) continue;
            seen.push_back(r.text);
            Candidate c;
            c.text = r.text; c.letters = r.letters; c.score = r.score; c.wordIds = r.wids;
            out.push_back(std::move(c));
            if ((int)out.size() >= kMaxCands) break;
        }
    }
};

ImeEngine::ImeEngine() : p_(new Impl()) {}
ImeEngine::~ImeEngine() { delete p_; }

bool ImeEngine::Load(const std::string& dict_path, const std::string& user_path) {
    p_->userPath = user_path;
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
        bool ok = true;
        for (int k = 0; k < nsyll; ++k) {
            if (ids[k] >= p_->syllNames.size()) { ok = false; break; }
            w.letters += p_->syllNames[ids[k]];
        }
        if (!ok || w.letters.empty()) continue;
        w.freq = freq;
        p_->totalFreq += std::max(1.0, (double)freq);
        p_->words.push_back(std::move(w));
    }
    if (p_->words.empty()) return false;
    p_->logTotal = std::log(p_->totalFreq + 1.0);
    p_->BuildIndex();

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
            // 若主词典已有同词同拼音，则只记 userWeight
            bool merged = false;
            // 线性查找用户词库（通常几百条）
            for (auto& up : p_->userWords) {
                if (up->word_utf8 == word && up->letters == letters) { up->userWeight = (float)wgt; merged = true; break; }
            }
            if (merged) continue;
            auto up = std::make_unique<WordEntry>();
            up->word_utf8 = word; up->word = Utf8ToWide(word); up->letters = letters;
            up->freq = 200.0f; up->userWeight = (float)wgt; up->userWord = true;
            p_->userWords.push_back(std::move(up));
        }
    }
    p_->loaded = true;
    return true;
}

bool ImeEngine::SaveUser() {
    if (p_->userPath.empty() || !p_->loaded) return false;
    std::ofstream of(p_->userPath, std::ios::trunc);
    if (!of) return false;
    of << "# VoiceIME user dictionary: word<TAB>letters<TAB>weight\n";
    // 用户自造词
    for (auto& up : p_->userWords) {
        of << up->word_utf8 << "\t" << up->letters << "\t" << up->userWeight << "\n";
    }
    // 提权过的主词典词
    for (auto& w : p_->words) {
        if (w.userWeight > 0.001f) of << w.word_utf8 << "\t" << w.letters << "\t" << w.userWeight << "\n";
    }
    p_->userDirty = false;
    return true;
}

void ImeEngine::Clear() {
    raw_.clear(); display_.clear(); cands_.clear();
}

bool ImeEngine::Append(char c) {
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    if (c == '\'') {
        // 分隔符：仅当前面是字母且不重复时接受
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
    // 1) 每段词条提权
    for (int wid : c.wordIds) {
        p_->WordAt(wid).userWeight += (float)kLearnDelta;
    }
    // 2) 多段整句且不太长：记成用户词（下次整词优先）
    if (c.wordIds.size() >= 2 && c.letters.size() <= 16 && c.text.size() <= 12) {
        bool exists = false;
        for (auto& up : p_->userWords) {
            if (up->letters == c.letters && up->word == c.text) {
                up->userWeight += 1.0f; exists = true; break;
            }
        }
        for (auto& w : p_->words) {
            if (w.letters == c.letters && w.word == c.text) {
                w.userWeight += 1.0f; exists = true; break;
            }
        }
        if (!exists && p_->userWords.size() < 4000) {
            auto up = std::make_unique<WordEntry>();
            up->word_utf8 = WideToUtf8(c.text); up->word = c.text; up->letters = c.letters;
            up->freq = 200.0f; up->userWeight = 0.8f; up->userWord = true;
            p_->userWords.push_back(std::move(up));
        }
    }
    p_->userDirty = true;
    SaveUser();
    Clear();
    return c.text;
}

size_t ImeEngine::wordCount() const { return p_->words.size(); }
size_t ImeEngine::userWordCount() const { return p_->userWords.size(); }
double ImeEngine::meanWordFreq() const { return p_->words.empty() ? 0 : p_->totalFreq / p_->words.size(); }

} // namespace voiceime