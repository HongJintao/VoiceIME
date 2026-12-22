// 许愿输入法（XuyuanIME）自研拼音引擎（纯 C++17，无平台依赖，可在 Linux 单测 / Windows 交叉编译）
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace xuyuan {

struct Candidate {
    std::wstring text;          // 上屏文本
    std::string letters;        // 用户实际敲的拼音字母（无分隔）
    double score = 0;
    std::vector<int> wordIds;   // 组成该候选的词条 id（整句=多段）
};

// 模糊音开关（位掩码）
enum FuzzyBits : uint32_t {
    kFuzzZhZ   = 1u << 0,   // zh = z
    kFuzzChC   = 1u << 1,   // ch = c
    kFuzzShS   = 1u << 2,   // sh = s
    kFuzzNL    = 1u << 3,   // n = l
    kFuzzFH    = 1u << 4,   // f = h
    kFuzzRL    = 1u << 5,   // r = l
    kFuzzAnAng = 1u << 6,   // an = ang（含 ian/iang、uan/uang）
    kFuzzEnEng = 1u << 7,   // en = eng
    kFuzzInIng = 1u << 8,   // in = ing
};

// 输入法引擎设置（由设置界面写入 settings.ini，DLL 热读取）
struct EngineSettings {
    uint32_t fuzzyMask = 0;   // 0 = 关闭模糊音
    bool abbrev = true;       // 简拼：nh -> 你好
    bool prefix = true;       // 渐进：未打完整音节 / 只打前缀也出候选
    bool lm = true;           // 上下文语言模型（词 bigram），需已加载 bigram.bin
    int maxCands = 60;
    double lmLambda = 0.8;    // v3.0：bigram 插值权重 P = λ·P(w|prev) + (1-λ)·P(w)（0.05~0.99）
};

// 智能联想候选（v3.0）：由已上屏上下文按 bigram 预测的「下一个词」
struct Prediction {
    std::wstring text;
    int wordId = -1;
    double score = 0;    // ln P(w | prev)
};

class ImeEngine {
public:
    ImeEngine();
    ~ImeEngine();

    // dict_path: dictionary.bin（UTF-8 路径）；user_path: 用户词库 TSV（可为空串=不持久化）
    bool Load(const std::string& dict_path, const std::string& user_path = "");
    bool SaveUser();

    // 上下文语言模型：bigram.bin（词 id 与 dictionary.bin 一一对应）。可在 Load() 之后调用。
    bool LoadBigram(const std::string& path);
    bool hasBigram() const;
    size_t bigramEntries() const;   // bigram 条目数（未加载=0）

    // 运行期修改设置：已加载词典时立即重建索引并刷新当前候选
    void SetSettings(const EngineSettings& s);
    const EngineSettings& settings() const;

    // ---- 输入编辑 ----
    void Clear();
    bool Append(char c);           // 'a'-'z' / '\'' 有效；其余忽略。返回 raw 是否变化
    bool Backspace();
    bool CommitRaw();              // 直接上屏当前拼音字母（Enter）

    const std::string& raw() const { return raw_; }       // 词库匹配用（去分隔符、小写）
    const std::string& display() const { return display_; } // 组合串显示用（带分隔符）

    // ---- 候选 ----
    int candidateCount() const { return (int)cands_.size(); }
    const Candidate& candidate(int i) const { return cands_[i]; }
    // 选中第 i 个候选上屏：学习 + 保存；返回上屏文本。idx 越界返回空串。
    std::wstring Commit(int idx);

    // ---- 智能联想（v3.0，需要 bigram.bin）----
    // 根据上下文（上一句上屏的最后一个词）预测下一个词，按条件概率从高到低
    std::vector<Prediction> Predict(int n = 9) const;
    // 选中联想词上屏：学习 + 保存 + 把上下文推进到该词（可连续链式联想）
    std::wstring CommitPrediction(int wordId);
    // 直接设定/读取上下文词 id（-1 = 无上下文）
    void SetContextWord(int wordId);
    int contextWord() const;

    // 词库统计（自检/诊断）
    size_t wordCount() const;
    size_t userWordCount() const;
    double meanWordFreq() const;

private:
    struct Impl;
    Impl* p_;
    std::string raw_, display_;
    std::vector<Candidate> cands_;
    void Rebuild();
};

// UTF-8 <-> UTF-16 helpers（跨平台）
std::wstring Utf8ToWide(const std::string& s);
std::string WideToUtf8(const std::wstring& s);

// 模糊音折叠：把拼音字母串按 mask 归并到同一规范形（对词典与输入使用同一函数）
std::string FoldFuzzy(const std::string& letters, uint32_t mask);

} // namespace xuyuan