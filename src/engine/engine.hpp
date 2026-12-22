// VoiceIME 自研拼音引擎（纯 C++17，无平台依赖，可在 Linux 单测 / Windows 交叉编译）
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace voiceime {

struct Candidate {
    std::wstring text;          // 上屏文本
    std::string letters;        // 该候选覆盖的拼音字母（无分隔）
    double score = 0;
    std::vector<int> wordIds;   // 组成该候选的词条 id（整句=多段）
};

class ImeEngine {
public:
    ImeEngine();
    ~ImeEngine();

    // dict_path: dictionary.bin（UTF-8 路径）；user_path: 用户词库 TSV（可为空串=不持久化）
    bool Load(const std::string& dict_path, const std::string& user_path = "");
    bool SaveUser();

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

} // namespace voiceime