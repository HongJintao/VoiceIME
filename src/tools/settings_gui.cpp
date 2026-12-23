// 许愿输入法（XuyuanIME）设置界面 v3.0 —— Win32 原生 GUI，无第三方依赖
// 多页：输入 / 外观(DIY) / 词库(导入导出+热梗更新) / 语音 / 高级(换模型·专业参数) / 关于
// 输入法引擎设置写入 %APPDATA%\XuyuanIME\settings.ini（DLL 检测修改时间后毫秒级热加载）
// 语音条设置写入 XuyuanIME\config.ini（语音条下次启动 / 托盘退出重开后生效）
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <urlmon.h>

#include <string>
#include <cstdarg>
#include <cstdio>
#include <vector>
#include <map>
#include <algorithm>
#include <cstdio>
#include <cwchar>

static const wchar_t* kTitle      = L"许愿输入法 · 设置";
static const wchar_t* kVersion    = L"3.0.0";
static const wchar_t* kBuildDate  = L"2026-12-23";
static const wchar_t* kRepoUrl    = L"https://github.com/HongJintao/VoiceIME";
static const wchar_t* kReleasesUrl = L"https://github.com/HongJintao/VoiceIME/releases";
static const wchar_t* kDefaultFeedUrl =
    L"https://raw.githubusercontent.com/HongJintao/VoiceIME/main/dicts/hotwords_feed.txt";

// ---------------------------------------------------------------- ids
enum {
    IDC_TAB = 1000,
    IDC_SAVE = 1400,
    IDC_CLOSE = 1401,
    IDC_STATUS = 1402,

    // 输入页
    IDC_CHK_BASE = 1100,   // 1100..1108 模糊音
    IDC_ALL_ON = 1110, IDC_ONLY_ZH = 1111, IDC_ALL_OFF = 1112,
    IDC_LM = 1120, IDC_ABBREV = 1121, IDC_PREFIX = 1122, IDC_ASSOC = 1123, IDC_PAGESIZE = 1124,

    // 外观页（候选框）
    IDC_UI_PRESET = 1200, IDC_UI_FONTFACE = 1201, IDC_UI_FONTSIZE = 1202, IDC_UI_IDXFACE = 1203,
    IDC_UI_CORNER = 1204, IDC_UI_PADX = 1205, IDC_UI_PADY = 1206, IDC_UI_GAP = 1207,
    IDC_UI_EXTRAH = 1208, IDC_UI_OPACITY = 1209,
    IDC_UI_BG = 1210, IDC_UI_FG = 1211, IDC_UI_HIBG = 1212, IDC_UI_HIFG = 1213,
    IDC_UI_IDXFG = 1214, IDC_UI_BORDER = 1215,
    // 外观页（语音条）
    IDC_BAR_PRESET = 1230, IDC_BAR_FONTFACE = 1231, IDC_BAR_FONTSIZE = 1232, IDC_BAR_RADIUS = 1233,
    IDC_BAR_OPACITY = 1234, IDC_BAR_BG = 1235, IDC_BAR_FG = 1236, IDC_BAR_ACCENT = 1237,
    IDC_UI_DEFAULTS = 1250,

    // 词库页
    IDC_WB_INFO = 1300, IDC_WB_EXPORT = 1301, IDC_WB_IMPORT = 1302, IDC_WB_OPEN = 1303,
    IDC_WB_CLEAR = 1304, IDC_WB_OPENDIR = 1305, IDC_WB_URL = 1310, IDC_WB_UPDATE = 1311,
    IDC_WB_RESETURL = 1312, IDC_WB_AUTO = 1313, IDC_WB_STATUS = 1314,

    // 语音页
    IDC_V_POINTKEY = 1320, IDC_V_CONTKEY = 1321, IDC_V_THREADS = 1322, IDC_V_PASTE = 1323,
    IDC_V_AUTOPUNCT = 1324, IDC_V_SPACE = 1325, IDC_V_SILENCE = 1326, IDC_V_DEVICE = 1327,
    IDC_V_WINH = 1328, IDC_V_MODELDIR = 1329, IDC_V_BROWSE = 1330,

    // 高级页
    IDC_A_MAXCANDS = 1340, IDC_A_LAMBDA = 1341, IDC_A_DECODE = 1342, IDC_A_PATHS = 1343,
    IDC_A_PROVIDER = 1344, IDC_A_RULE3 = 1345, IDC_A_MODELDIR = 1346,
    IDC_A_ENCODER = 1347, IDC_A_DECODER = 1348, IDC_A_JOINER = 1349, IDC_A_TOKENS = 1350,
    IDC_A_OPEN_SETTINGS = 1351, IDC_A_OPEN_VOICE = 1352, IDC_A_OPEN_DATA = 1353, IDC_A_OPEN_MODELS = 1354,

    // 关于页
    IDC_AB_INFO = 1360, IDC_AB_REPO = 1361, IDC_AB_RELEASES = 1362, IDC_AB_CHANGELOG = 1363,
    IDC_AB_LOG = 1365,
};

static const int kPageCount = 6;
static const wchar_t* kPageTitles[6] = { L"输入", L"外观", L"词库", L"语音", L"高级", L"关于" };

static const wchar_t* kFuzzyLabels[9] = {
    L"zh = z（知道 / 资道）",
    L"ch = c（吃饭 / 次饭）",
    L"sh = s（时间 / 四间）",
    L"n = l（你好 / 里好）",
    L"f = h（飞机 / 灰机）",
    L"r = l（人民 / 林民）",
    L"an = ang（西安 / 想安）",
    L"en = eng（陈 / 成）",
    L"in = ing（新 / 星）",
};
static const uint32_t kFuzzyBits[9] = {
    1u << 0, 1u << 1, 1u << 2, 1u << 3, 1u << 4, 1u << 5, 1u << 6, 1u << 7, 1u << 8,
};

// 预设主题（与 candidate_window.cpp 默认值一致）
struct UiTheme { const wchar_t* name; const wchar_t* bg, *fg, *hiBg, *hiFg, *idxFg, *border; };
static const UiTheme kThemes[5] = {
    { L"默认浅色", L"FFFFFF", L"101828", L"E8F0FE", L"1A73E8", L"667085", L"D0D5DD" },
    { L"深邃暗夜", L"1F2229", L"E8EAED", L"30415F", L"8AB4F8", L"9AA0A6", L"3C4043" },
    { L"护眼青绿", L"F1F8F2", L"1F3B2C", L"D8EFD9", L"1E7B45", L"5B7F6A", L"BBD9C2" },
    { L"樱花粉",   L"FFF5F7", L"4A2B36", L"FFE0E8", L"C2477A", L"A67C8B", L"F0C6D2" },
    { L"深蓝夜航", L"10243A", L"E6F1FF", L"1D4E79", L"7CC4FF", L"7F9BB5", L"2A4A6B" },
};
struct BarTheme { const wchar_t* name; const wchar_t* bg, *fg, *accent; };
static const BarTheme kBarThemes[3] = {
    { L"暗夜（默认）", L"1C1D22", L"E4E7EE", L"2C66DE" },
    { L"浅色",         L"F5F6F8", L"1B1F2A", L"2C66DE" },
    { L"墨绿",         L"14251F", L"E3F4EC", L"2E9E6B" },
};
static const int kFontSizes[] = { 12, 14, 16, 18, 20, 22, 24, 26, 28, 32 };
static const int kBarFontSizes[] = { 12, 13, 14, 15, 16, 18, 20 };
static const int kPageSizes[] = { 5, 7, 9 };

// ---------------------------------------------------------------- paths & ini
static std::wstring ExeDir() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH * 2);
    std::wstring p(buf, n);
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? L"." : p.substr(0, s);
}

static std::wstring AppDir() {
    wchar_t appdata[MAX_PATH] = {0};
    GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    std::wstring dir = std::wstring(appdata) + L"\\XuyuanIME";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}
static std::wstring IniPath() { return AppDir() + L"\\settings.ini"; }
static std::wstring UserDictPath() { return AppDir() + L"\\user_dict.tsv"; }

// 语音条目录：安装版在 %LOCALAPPDATA%\Programs\XuyuanIME\XuyuanIME；绿色包在 <exeDir>\XuyuanIME
static std::wstring VoiceDir() {
    wchar_t la[MAX_PATH] = {0};
    GetEnvironmentVariableW(L"LOCALAPPDATA", la, MAX_PATH);
    std::wstring c1 = std::wstring(la) + L"\\Programs\\XuyuanIME\\XuyuanIME";
    std::wstring c2 = ExeDir() + L"\\XuyuanIME";
    std::wstring c3 = ExeDir() + L"\\..\\XuyuanIME";
    const std::wstring cands[3] = { c1, c2, c3 };
    for (const auto& d : cands)
        if (GetFileAttributesW((d + L"\\config.ini").c_str()) != INVALID_FILE_ATTRIBUTES) return d;
    if (GetFileAttributesW(c2.c_str()) != INVALID_FILE_ATTRIBUTES) return c2;
    return c1;
}
static std::wstring VoiceIniPath() { return VoiceDir() + L"\\config.ini"; }

static int ReadIniInt(const std::wstring& file, const wchar_t* sec, const wchar_t* key, int def) {
    return (int)GetPrivateProfileIntW(sec, key, def, file.c_str());
}
static std::wstring ReadIniStr(const std::wstring& file, const wchar_t* sec, const wchar_t* key, const wchar_t* def) {
    wchar_t buf[1024];
    buf[0] = 0;
    GetPrivateProfileStringW(sec, key, def, buf, 1023, file.c_str());
    return std::wstring(buf);
}
static void WriteIniStr(const std::wstring& file, const wchar_t* sec, const wchar_t* key, const std::wstring& val) {
    WritePrivateProfileStringW(sec, key, val.c_str(), file.c_str());
}
static void WriteIniInt(const std::wstring& file, const wchar_t* sec, const wchar_t* key, int val) {
    wchar_t buf[32];
    wsprintfW(buf, L"%d", val);
    WritePrivateProfileStringW(sec, key, buf, file.c_str());
}

// 读取 UTF-8 文本文件（自动去 BOM）
static std::string ReadFileBytes(const std::wstring& path, size_t maxBytes = 8u << 20) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return std::string();
    DWORD sz = GetFileSize(h, nullptr);
    if (sz == INVALID_FILE_SIZE || sz > maxBytes) { CloseHandle(h); return std::string(); }
    std::string buf(sz, '\0');
    DWORD rd = 0;
    ReadFile(h, buf.data(), sz, &rd, nullptr);
    CloseHandle(h);
    buf.resize(rd);
    if (buf.size() >= 3 && (unsigned char)buf[0] == 0xEF && (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF)
        buf.erase(0, 3);
    return buf;
}
static std::wstring U8ToW(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
static std::string WToU8(const std::wstring& w) {
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static std::wstring ReadFileW(const std::wstring& path, size_t maxBytes = 8u << 20) {
    return U8ToW(ReadFileBytes(path, maxBytes));
}
static bool WriteFileUtf8(const std::wstring& path, const std::wstring& text, bool bom = false) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    if (bom) fwrite("\xEF\xBB\xBF", 1, 3, f);
    std::string u = WToU8(text);
    fwrite(u.data(), 1, u.size(), f);
    fclose(f);
    return true;
}

static std::wstring Trim(const std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) a++;
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) b--;
    return s.substr(a, b - a);
}
static bool IsHexColorText(const std::wstring& s) {
    std::wstring t = Trim(s);
    if (!t.empty() && t[0] == L'#') t.erase(0, 1);
    if (t.size() != 6) return false;
    for (wchar_t c : t) {
        bool ok = (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f') || (c >= L'A' && c <= L'F');
        if (!ok) return false;
    }
    return true;
}
static std::wstring CleanHex(const std::wstring& s, const wchar_t* def) {
    std::wstring t = Trim(s);
    if (!t.empty() && t[0] == L'#') t.erase(0, 1);
    for (auto& c : t) if (c >= L'a' && c <= L'f') c = (wchar_t)(c - L'a' + L'A');
    return IsHexColorText(t) ? t : std::wstring(def);
}
static int ClampInt(const std::wstring& s, int def, int lo, int hi) {
    if (Trim(s).empty()) return def;
    int v = _wtoi(s.c_str());
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    return v;
}
static double ClampDouble(const std::wstring& s, double def, double lo, double hi) {
    if (Trim(s).empty()) return def;
    double v = _wtof(s.c_str());
    if (!(v >= lo)) v = lo;   // 同时挡 NaN
    if (v > hi) v = hi;
    return v;
}
static std::wstring FmtDouble(double v, int digits) {
    wchar_t buf[64];
    wchar_t fmt[16];
    wsprintfW(fmt, L"%%.%df", digits);
    _snwprintf(buf, 63, fmt, v);
    buf[63] = 0;
    return buf;
}

// ---------------------------------------------------------------- controls
static HWND g_hwnd = nullptr;
static HWND g_tab = nullptr;
static HFONT g_fontUI = nullptr;
static HFONT g_fontBig = nullptr;
static std::vector<HWND> g_pageCtl[kPageCount];
static int g_curPage = 0;
static bool g_loading = false;

static HWND g_chk[9] = {0};
static HWND g_abbrev = nullptr, g_prefix = nullptr, g_lm = nullptr, g_assoc = nullptr, g_pageSize = nullptr;
static HWND g_status = nullptr, g_wbInfo = nullptr, g_wbStatus = nullptr;

// 高 DPI：所有逻辑像素经 Sc() 换算为物理像素，避免系统位图拉伸导致发虚
static int g_dpi = 96;
static HWND g_bigLabel = nullptr;
static inline int Sc(int v) { return MulDiv(v, g_dpi, 96); }

static HWND Make(const wchar_t* cls, const std::wstring& text, DWORD style, int x, int y, int w, int h, int id, int page) {
    HWND c = CreateWindowExW(0, cls, text.c_str(), WS_CHILD | WS_VISIBLE | style, Sc(x), Sc(y), Sc(w), Sc(h), g_hwnd,
                             (HMENU)(intptr_t)id, GetModuleHandleW(nullptr), nullptr);
    if (g_fontUI) SendMessageW(c, WM_SETFONT, (WPARAM)g_fontUI, TRUE);
    if (page >= 0 && page < kPageCount) g_pageCtl[page].push_back(c);
    return c;
}
static HWND Lbl(const wchar_t* t, int x, int y, int w, int h, int page) {
    return Make(L"STATIC", t, SS_LEFT, x, y, w, h, -1, page);
}
static HWND LblR(const wchar_t* t, int x, int y, int w, int h, int page) {   // 右对齐标签
    return Make(L"STATIC", t, SS_RIGHT, x, y, w, h, -1, page);
}
static HWND Edt(int id, const wchar_t* t, int x, int y, int w, int h, int page) {
    return Make(L"EDIT", t, WS_BORDER | ES_AUTOHSCROLL, x, y, w, h, id, page);
}
static HWND Cmb(int id, int x, int y, int w, int page) {
    return Make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_BORDER, x, y, w, 240, id, page);
}
static HWND Chk(const wchar_t* t, int id, int x, int y, int w, int page) {
    return Make(L"BUTTON", t, BS_AUTOCHECKBOX, x, y, w, 24, id, page);
}
static HWND Btn(const wchar_t* t, int id, int x, int y, int w, int h, int page) {
    return Make(L"BUTTON", t, BS_PUSHBUTTON | WS_TABSTOP, x, y, w, h, id, page);
}
static std::wstring GetText(HWND h) {
    int n = GetWindowTextLengthW(h);
    std::wstring s((size_t)n + 1, L'\0');
    GetWindowTextW(h, &s[0], n + 1);
    s.resize((size_t)n);
    return s;
}
static void SetText(HWND h, const std::wstring& s) { SetWindowTextW(h, s.c_str()); }
static bool IsChecked(HWND h) { return SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED; }

static int EnumFontProc(const LOGFONTW* lf, const TEXTMETRICW*, DWORD, LPARAM lp) {
    auto* v = (std::vector<std::wstring>*)lp;
    if (!lf || !lf->lfFaceName[0] || lf->lfFaceName[0] == L'@') return 1;
    std::wstring name = lf->lfFaceName;
    for (const auto& e : *v) if (e == name) return 1;
    if (v->size() < 400) v->push_back(name);
    return 1;
}
static void FillFontCombo(HWND cb) {
    std::vector<std::wstring> names;
    names.push_back(L"Microsoft YaHei UI");
    names.push_back(L"Microsoft YaHei");
    names.push_back(L"SimSun");
    names.push_back(L"SimHei");
    names.push_back(L"KaiTi");
    names.push_back(L"FangSong");
    names.push_back(L"Segoe UI");
    names.push_back(L"Consolas");
    LOGFONTW lf{};
    lf.lfCharSet = DEFAULT_CHARSET;
    HDC dc = GetDC(nullptr);
    if (dc) { EnumFontFamiliesExW(dc, &lf, EnumFontProc, (LPARAM)&names, 0); ReleaseDC(nullptr, dc); }
    g_loading = true;
    for (const auto& n : names) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)n.c_str());
    g_loading = false;
}
static void SelectComboText(HWND cb, const std::wstring& text) {
    int n = (int)SendMessageW(cb, CB_GETCOUNT, 0, 0);
    int sel = -1;
    for (int i = 0; i < n; ++i) {
        wchar_t buf[256];
        buf[0] = 0;
        SendMessageW(cb, CB_GETLBTEXT, (WPARAM)i, (LPARAM)buf);
        if (text == buf) { sel = i; break; }
    }
    if (sel < 0 && !text.empty()) sel = (int)SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)text.c_str());
    SendMessageW(cb, CB_SETCURSEL, (WPARAM)(sel < 0 ? 0 : sel), 0);
}
static std::wstring ComboText(HWND cb) {
    int i = (int)SendMessageW(cb, CB_GETCURSEL, 0, 0);
    if (i < 0) return L"";
    wchar_t buf[256];
    buf[0] = 0;
    SendMessageW(cb, CB_GETLBTEXT, (WPARAM)i, (LPARAM)buf);
    return buf;
}
static int ComboInt(HWND cb, const int* values, int n, int def) {
    int i = (int)SendMessageW(cb, CB_GETCURSEL, 0, 0);
    if (i < 0 || i >= n) return def;
    return values[i];
}
static int ComboIndexForInt(HWND cb, const int* values, int n, int cur) {
    for (int i = 0; i < n; ++i) if (values[i] == cur) return i;
    return -1;
}

// ---------------------------------------------------------------- wordbook
struct DictEntry { std::wstring word, letters; double weight; };

static std::vector<DictEntry> ParseWordbook(const std::wstring& text) {
    std::vector<DictEntry> out;
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t nl = text.find(L'\n', pos);
        std::wstring line = Trim(nl == std::wstring::npos ? text.substr(pos) : text.substr(pos, nl - pos));
        pos = (nl == std::wstring::npos) ? text.size() + 1 : nl + 1;
        if (line.empty() || line[0] == L'#') continue;
        std::vector<std::wstring> cells;
        if (line.find(L'|') != std::wstring::npos) {
            size_t p = 0;
            if (!line.empty() && line[0] == L'|') p = 1;
            while (p <= line.size()) {
                size_t q = line.find(L'|', p);
                cells.push_back(Trim(q == std::wstring::npos ? line.substr(p) : line.substr(p, q - p)));
                if (q == std::wstring::npos) break;
                p = q + 1;
            }
            // 去掉表格首尾空单元格
            while (!cells.empty() && cells.front().empty()) cells.erase(cells.begin());
            while (!cells.empty() && cells.back().empty()) cells.pop_back();
        } else {
            size_t p = 0;
            while (p <= line.size()) {
                size_t q = line.find(L'\t', p);
                cells.push_back(Trim(q == std::wstring::npos ? line.substr(p) : line.substr(p, q - p)));
                if (q == std::wstring::npos) break;
                p = q + 1;
            }
        }
        if (cells.size() < 2) continue;
        // 跳过表头 / 分隔行
        bool sep = true;
        for (wchar_t c : cells[0]) if (c != L'-' && c != L':' && c != L' ') { sep = false; break; }
        if (sep) continue;
        if (cells[0] == L"词语" || cells[0] == L"词" || cells[0].empty()) continue;
        std::wstring word = cells[0];
        std::wstring letters;
        double weight = 1.5;
        for (wchar_t c : cells[1]) if (c != L'\'') letters.push_back(c);
        if (letters.empty()) continue;
        bool ok = true;
        for (wchar_t c : letters) if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'))) { ok = false; break; }
        if (!ok) continue;
        for (auto& c : letters) if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
        if (cells.size() >= 3 && !cells[2].empty()) {
            double w = _wtof(cells[2].c_str());
            if (w > 0.0 && w < 1000.0) weight = w;
        }
        if (word.size() > 32 || letters.size() > 64) continue;
        out.push_back(DictEntry{ word, letters, weight });
    }
    return out;
}

static int CountUserEntries() {
    std::wstring t = ReadFileW(UserDictPath());
    int n = 0;
    size_t pos = 0;
    while (pos < t.size()) {
        size_t nl = t.find(L'\n', pos);
        std::wstring line = Trim(nl == std::wstring::npos ? t.substr(pos) : t.substr(pos, nl - pos));
        pos = (nl == std::wstring::npos) ? t.size() : nl + 1;
        if (!line.empty() && line[0] != L'#') n++;
    }
    return n;
}

// 合并写入 user_dict.tsv：返回 (新增数, 更新数)
static void MergeIntoUserDict(const std::vector<DictEntry>& entries, int* added, int* updated) {
    std::map<std::wstring, double> existing;
    std::vector<std::wstring> order;
    std::wstring cur = ReadFileW(UserDictPath());
    size_t pos = 0;
    while (pos < cur.size()) {
        size_t nl = cur.find(L'\n', pos);
        std::wstring line = Trim(nl == std::wstring::npos ? cur.substr(pos) : cur.substr(pos, nl - pos));
        pos = (nl == std::wstring::npos) ? cur.size() : nl + 1;
        if (line.empty() || line[0] == L'#') continue;
        size_t t1 = line.find(L'\t'), t2 = t1 == std::wstring::npos ? std::wstring::npos : line.find(L'\t', t1 + 1);
        if (t1 == std::wstring::npos || t2 == std::wstring::npos) continue;
        std::wstring key = line.substr(0, t1) + L"\t" + line.substr(t1 + 1, t2 - t1 - 1);
        double w = _wtof(line.substr(t2 + 1).c_str());
        if (w <= 0) w = 0.5;
        if (existing.find(key) == existing.end()) order.push_back(key);
        if (existing[key] < w) existing[key] = w;
    }
    *added = *updated = 0;
    for (const auto& e : entries) {
        std::wstring key = e.word + L"\t" + e.letters;
        auto it = existing.find(key);
        if (it == existing.end()) {
            existing[key] = e.weight;
            order.push_back(key);
            ++*added;
        } else {
            if (e.weight > it->second) { it->second = e.weight; ++*updated; }
        }
    }
    std::wstring out = L"# XuyuanIME user dictionary: word<TAB>letters<TAB>weight\r\n";
    for (const auto& key : order) {
        auto it = existing.find(key);
        if (it == existing.end()) continue;
        wchar_t wbuf[32];
        _snwprintf(wbuf, 31, L"%.3f", it->second);
        wbuf[31] = 0;
        out += key + L"\t" + wbuf + L"\r\n";
    }
    WriteFileUtf8(UserDictPath(), out, false);
}

static std::wstring MakeWordbookMd(const std::vector<DictEntry>& entries) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t head[256];
    _snwprintf(head, 255, L"# 许愿输入法 · 自定义词库\r\n\r\n> 导出时间：%04d-%02d-%02d %02d:%02d · 共 %zu 条\r\n>\r\n> 导入方式：许愿输入法设置 → 词库 → 导入词库（支持 .md / .zip / .tsv）\r\n\r\n| 词语 | 全拼 | 权重 |\r\n| --- | --- | --- |\r\n",
               st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, entries.size());
    std::wstring s = head;
    for (const auto& e : entries) {
        wchar_t wbuf[32];
        _snwprintf(wbuf, 31, L"%.2f", e.weight);
        wbuf[31] = 0;
        s += L"| " + e.word + L" | " + e.letters + L" | " + wbuf + L" |\r\n";
    }
    return s;
}

static int RunHidden(const std::wstring& cmd) {
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::wstring c = cmd;
    if (!CreateProcessW(nullptr, &c[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return -1;
    WaitForSingleObject(pi.hProcess, 60000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return (int)code;
}
static std::wstring PsQuote(const std::wstring& s) {
    std::wstring r;
    for (wchar_t c : s) { if (c == L'\'') r += L"''"; else r += c; }
    return r;
}
static std::wstring TempDir(const wchar_t* tag) {
    wchar_t tmp[MAX_PATH] = {0};
    GetTempPathW(MAX_PATH, tmp);
    wchar_t buf[64];
    wsprintfW(buf, L"xuyuan_%s_%lu", tag, (unsigned long)GetCurrentProcessId());
    std::wstring d = std::wstring(tmp) + buf;
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}
static void RemoveTree(const std::wstring& dir) {
    std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"Remove-Item -LiteralPath '" +
                       PsQuote(dir) + L"' -Recurse -Force -ErrorAction SilentlyContinue\"";
    RunHidden(cmd);
}

static void RefreshWbInfo() {
    if (!g_wbInfo) return;
    wchar_t buf[512];
    const std::wstring p = UserDictPath();
    _snwprintf(buf, 511, L"当前用户词库：%d 条\n文件：%s", CountUserEntries(), p.c_str());
    buf[511] = 0;
    SetText(g_wbInfo, buf);
}

// 导出：zip（词库.md + user_dict.tsv + hotwords.txt）或 md
static bool ExportWordbook(HWND hwnd, const std::wstring& path, bool asZip) {
    // 用户词库 → entries
    std::vector<DictEntry> entries;
    std::wstring cur = ReadFileW(UserDictPath());
    size_t pos = 0;
    while (pos < cur.size()) {
        size_t nl = cur.find(L'\n', pos);
        std::wstring line = Trim(nl == std::wstring::npos ? cur.substr(pos) : cur.substr(pos, nl - pos));
        pos = (nl == std::wstring::npos) ? cur.size() : nl + 1;
        if (line.empty() || line[0] == L'#') continue;
        size_t t1 = line.find(L'\t'), t2 = t1 == std::wstring::npos ? std::wstring::npos : line.find(L'\t', t1 + 1);
        if (t1 == std::wstring::npos || t2 == std::wstring::npos) continue;
        DictEntry e;
        e.word = line.substr(0, t1);
        e.letters = line.substr(t1 + 1, t2 - t1 - 1);
        e.weight = _wtof(line.substr(t2 + 1).c_str());
        if (e.weight <= 0) e.weight = 0.5;
        entries.push_back(e);
    }
    std::wstring md = MakeWordbookMd(entries);
    if (!asZip) {
        return WriteFileUtf8(path, md, true);
    }
    std::wstring tmp = TempDir(L"exp");
    CreateDirectoryW(tmp.c_str(), nullptr);
    WriteFileUtf8(tmp + L"\\词库.md", md, true);
    std::wstring ud = ReadFileW(UserDictPath());
    if (ud.empty()) ud = L"# XuyuanIME user dictionary: word<TAB>letters<TAB>weight\r\n";
    WriteFileUtf8(tmp + L"\\user_dict.tsv", ud, false);
    std::wstring hw = tmp + L"\\hotwords.txt";
    std::wstring hwSrc = VoiceDir() + L"\\hotwords.txt";
    if (CopyFileW(hwSrc.c_str(), hw.c_str(), FALSE)) {
        // 已复制语音热词替换表
    } else {
        WriteFileUtf8(hw, L"# 每行：原文=>替换成\r\n", true);
    }
    DeleteFileW(path.c_str());
    std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"Compress-Archive -Path '" +
                       PsQuote(tmp) + L"\\*' -DestinationPath '" + PsQuote(path) + L"' -Force\"";
    int rc = RunHidden(cmd);
    RemoveTree(tmp);
    if (rc != 0) {
        MessageBoxW(hwnd, L"压缩失败（在系统里用 PowerShell Compress-Archive 打包时出错）。\n可改用 .md 格式导出。", kTitle, MB_OK | MB_ICONWARNING);
        return false;
    }
    return true;
}

// 导入：.md/.txt/.tsv 直接解析；.zip 先解压到临时目录再找 词库.md / user_dict.tsv
static void DoImport(HWND hwnd) {
    wchar_t file[MAX_PATH * 2];
    file[0] = 0;
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"许愿词库 (*.zip;*.md;*.txt;*.tsv)\0*.zip;*.md;*.txt;*.tsv\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrTitle = L"导入词库（.zip / .md / .txt / .tsv）";
    if (!GetOpenFileNameW(&ofn)) return;
    std::wstring path = file;
    std::wstring lower = path;
    for (auto& c : lower) if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
    std::vector<DictEntry> entries;
    std::wstring tmp;
    if (lower.size() > 4 && lower.substr(lower.size() - 4) == L".zip") {
        tmp = TempDir(L"imp");
        std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"Expand-Archive -LiteralPath '" +
                           PsQuote(path) + L"' -DestinationPath '" + PsQuote(tmp) + L"' -Force\"";
        if (RunHidden(cmd) != 0) {
            RemoveTree(tmp);
            MessageBoxW(hwnd, L"解压 zip 失败。请确认它是标准 zip（可用系统自带「压缩文件夹」重新打包）。", kTitle, MB_OK | MB_ICONERROR);
            return;
        }
        WIN32_FIND_DATAW fd{};
        HANDLE hf = FindFirstFileW((tmp + L"\\*").c_str(), &fd);
        std::vector<std::wstring> files;
        if (hf != INVALID_HANDLE_VALUE) {
            do {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                std::wstring fn = fd.cFileName;
                std::wstring fl = fn;
                for (auto& c : fl) if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
                if (fl.size() > 3 && (fl.substr(fl.size() - 3) == L".md" || fl.substr(fl.size() - 4) == L".tsv" ||
                                      (fl.size() > 4 && fl.substr(fl.size() - 4) == L".txt")))
                    files.push_back(tmp + L"\\" + fn);
            } while (FindNextFileW(hf, &fd));
            FindClose(hf);
        }
        // 先读 .md（人读版），再读 .tsv（机器版）补全
        std::sort(files.begin(), files.end(), [](const std::wstring& a, const std::wstring& b) {
            auto ends = [](const std::wstring& s, const wchar_t* e) {
                size_t n = wcslen(e);
                return s.size() >= n && _wcsicmp(s.c_str() + s.size() - n, e) == 0;
            };
            return ends(a, L".md") > ends(b, L".md");
        });
        for (const auto& f : files) {
            auto e = ParseWordbook(ReadFileW(f));
            entries.insert(entries.end(), e.begin(), e.end());
        }
        RemoveTree(tmp);
    } else {
        entries = ParseWordbook(ReadFileW(path));
    }
    if (entries.empty()) {
        MessageBoxW(hwnd, L"没有从文件里解析到有效词条。\n支持 Markdown 表格（词语 | 全拼 | 权重）或 TSV（词语<TAB>全拼<TAB>权重）。", kTitle, MB_OK | MB_ICONWARNING);
        return;
    }
    // 去重（同词同音取较大权重）
    std::map<std::wstring, DictEntry> uniq;
    for (const auto& e : entries) {
        std::wstring key = e.word + L"\t" + e.letters;
        auto it = uniq.find(key);
        if (it == uniq.end() || it->second.weight < e.weight) uniq[key] = e;
    }
    std::vector<DictEntry> merged;
    for (const auto& kv : uniq) merged.push_back(kv.second);
    int added = 0, updated = 0;
    MergeIntoUserDict(merged, &added, &updated);
    RefreshWbInfo();
    wchar_t buf[256];
    _snwprintf(buf, 255, L"导入完成：解析 %zu 条（新增 %d，更新 %d）。\n已写入 user_dict.tsv，输入法下一次按键热加载生效。", merged.size(), added, updated);
    buf[255] = 0;
    if (g_wbStatus) SetText(g_wbStatus, buf);
}

static void DoUpdateFeed(HWND hwnd) {
    std::wstring url = Trim(GetText(GetDlgItem(hwnd, IDC_WB_URL)));
    if (url.empty() || url.find(L"http") != 0) {
        MessageBoxW(hwnd, L"更新源 URL 需以 http:// 或 https:// 开头。", kTitle, MB_OK | MB_ICONWARNING);
        return;
    }
    std::wstring feedLocal = AppDir() + L"\\feed_hotwords.txt";
    DeleteFileW(feedLocal.c_str());
    if (g_wbStatus) SetText(g_wbStatus, L"正在下载热梗词库…");
    UpdateWindow(hwnd);
    HRESULT hr = URLDownloadToFileW(nullptr, url.c_str(), feedLocal.c_str(), 0, nullptr);
    if (FAILED(hr)) {
        wchar_t buf[256];
        _snwprintf(buf, 255, L"下载失败（0x%08lx）。\n请检查网络，或在浏览器里打开该 URL 确认它存在。", (unsigned long)hr);
        buf[255] = 0;
        if (g_wbStatus) SetText(g_wbStatus, buf);
        return;
    }
    auto entries = ParseWordbook(ReadFileW(feedLocal));
    if (entries.empty()) {
        if (g_wbStatus) SetText(g_wbStatus, L"下载成功但解析到 0 条（期望格式：词语<TAB>全拼<TAB>权重）。");
        return;
    }
    std::map<std::wstring, DictEntry> uniq;
    for (const auto& e : entries) {
        std::wstring key = e.word + L"\t" + e.letters;
        auto it = uniq.find(key);
        if (it == uniq.end() || it->second.weight < e.weight) uniq[key] = e;
    }
    std::vector<DictEntry> merged;
    for (const auto& kv : uniq) merged.push_back(kv.second);
    int added = 0, updated = 0;
    MergeIntoUserDict(merged, &added, &updated);
    RefreshWbInfo();
    wchar_t buf[512];
    _snwprintf(buf, 511, L"热梗词库更新成功：解析 %zu 条（新增 %d，更新 %d）。\n已合并进 user_dict.tsv，输入法下一次按键热加载生效。", merged.size(), added, updated);
    buf[511] = 0;
    if (g_wbStatus) SetText(g_wbStatus, buf);
}

// ---------------------------------------------------------------- UI load / save
static void LoadIntoUi();
static void SaveAll();
static void ApplyThemeToUi(int idx);
static void ApplyBarThemeToUi(int idx);

static void BuildPages() {
    // ===== 页 0：输入 =====
    Lbl(L"模糊音（勾选后，同音近似拼音也能打出字）", 34, 54, 500, 22, 0);
    for (int i = 0; i < 9; ++i) {
        int col = i / 5, row = i % 5;
        g_chk[i] = Chk(kFuzzyLabels[i], IDC_CHK_BASE + i, 38 + col * 320, 82 + row * 30, 300, 0);
    }
    Btn(L"全部开启", IDC_ALL_ON, 38, 238, 100, 30, 0);
    Btn(L"仅平翘舌（zh/ch/sh）", IDC_ONLY_ZH, 146, 238, 190, 30, 0);
    Btn(L"全部关闭", IDC_ALL_OFF, 344, 238, 100, 30, 0);
    Lbl(L"输入选项", 34, 286, 200, 22, 0);
    g_lm = Chk(L"上下文语言模型：整句按词搭配选词，长句更通顺（需要 dict\\bigram.bin）", IDC_LM, 38, 314, 600, 0);
    g_abbrev = Chk(L"简拼：nh → 你好（每个字只打首字母）", IDC_ABBREV, 38, 344, 460, 0);
    g_prefix = Chk(L"渐进补全：没打完拼音也先出候选（nih → 你好）", IDC_PREFIX, 38, 374, 480, 0);
    g_assoc = Chk(L"智能联想：上屏后预测下一个词（1-9 选择，可链式连续联想，需要 bigram.bin）", IDC_ASSOC, 38, 404, 600, 0);
    Lbl(L"每页候选数：", 38, 444, 110, 24, 0);
    g_pageSize = Cmb(IDC_PAGESIZE, 152, 440, 80, 0);
    for (int v : kPageSizes) {
        wchar_t b[8];
        wsprintfW(b, L"%d", v);
        SendMessageW(g_pageSize, CB_ADDSTRING, 0, (LPARAM)b);
    }
    Lbl(L"小提示：候选框字体/配色/圆角/透明度在「外观」页；词库导入导出与热梗更新在「词库」页。", 38, 486, 600, 40, 0);

    // ===== 页 1：外观 DIY =====
    Lbl(L"候选框外观 · 字体 / 配色 / 圆角 / 间距 / 透明度全部可 DIY（下次按键生效）", 34, 50, 620, 22, 1);
    Lbl(L"预设主题", 34, 86, 80, 22, 1);
    HWND preset = Cmb(IDC_UI_PRESET, 124, 82, 150, 1);
    for (const auto& t : kThemes) SendMessageW(preset, CB_ADDSTRING, 0, (LPARAM)t.name);
    Lbl(L"候选字体", 330, 86, 76, 22, 1);
    HWND f1 = Cmb(IDC_UI_FONTFACE, 414, 82, 220, 1);
    FillFontCombo(f1);
    Lbl(L"候选字号", 34, 116, 80, 22, 1);
    HWND fs = Cmb(IDC_UI_FONTSIZE, 124, 112, 70, 1);
    for (int v : kFontSizes) { wchar_t b[8]; wsprintfW(b, L"%d", v); SendMessageW(fs, CB_ADDSTRING, 0, (LPARAM)b); }
    Lbl(L"序号字体", 330, 116, 76, 22, 1);
    HWND f2 = Cmb(IDC_UI_IDXFACE, 414, 112, 220, 1);
    FillFontCombo(f2);
    Lbl(L"圆角 (px)", 34, 146, 80, 22, 1);
    Edt(IDC_UI_CORNER, L"", 124, 142, 70, 24, 1);
    Lbl(L"条目间距", 330, 146, 76, 22, 1);
    Edt(IDC_UI_GAP, L"", 414, 142, 70, 24, 1);
    Lbl(L"左右内边距", 34, 176, 82, 22, 1);
    Edt(IDC_UI_PADX, L"", 124, 172, 70, 24, 1);
    Lbl(L"上下内边距", 330, 176, 76, 22, 1);
    Edt(IDC_UI_PADY, L"", 414, 172, 70, 24, 1);
    Lbl(L"条目加高", 34, 206, 80, 22, 1);
    Edt(IDC_UI_EXTRAH, L"", 124, 202, 70, 24, 1);
    Lbl(L"不透明度 %", 330, 206, 76, 22, 1);
    Edt(IDC_UI_OPACITY, L"", 414, 202, 70, 24, 1);
    Lbl(L"背景色", 34, 236, 80, 22, 1);
    Edt(IDC_UI_BG, L"", 124, 232, 70, 24, 1);
    Lbl(L"文字色", 330, 236, 76, 22, 1);
    Edt(IDC_UI_FG, L"", 414, 232, 70, 24, 1);
    Lbl(L"高亮背景", 34, 266, 80, 22, 1);
    Edt(IDC_UI_HIBG, L"", 124, 262, 70, 24, 1);
    Lbl(L"高亮文字", 330, 266, 76, 22, 1);
    Edt(IDC_UI_HIFG, L"", 414, 262, 70, 24, 1);
    Lbl(L"序号颜色", 34, 296, 80, 22, 1);
    Edt(IDC_UI_IDXFG, L"", 124, 292, 70, 24, 1);
    Lbl(L"边框颜色", 330, 296, 76, 22, 1);
    Edt(IDC_UI_BORDER, L"", 414, 292, 70, 24, 1);
    Lbl(L"颜色填 6 位十六进制 RRGGBB（如 E8F0FE）；不透明度 30~100，100 = 不透明（零分层开销）", 34, 322, 620, 22, 1);

    Lbl(L"语音条外观（悬浮语音输入条）", 34, 354, 400, 22, 1);
    Lbl(L"预设", 34, 388, 80, 22, 1);
    HWND bpreset = Cmb(IDC_BAR_PRESET, 124, 384, 150, 1);
    for (const auto& t : kBarThemes) SendMessageW(bpreset, CB_ADDSTRING, 0, (LPARAM)t.name);
    Lbl(L"语音条字体", 330, 388, 76, 22, 1);
    HWND f3 = Cmb(IDC_BAR_FONTFACE, 414, 384, 220, 1);
    FillFontCombo(f3);
    Lbl(L"语音条字号", 34, 418, 82, 22, 1);
    HWND bfs = Cmb(IDC_BAR_FONTSIZE, 124, 414, 70, 1);
    for (int v : kBarFontSizes) { wchar_t b[8]; wsprintfW(b, L"%d", v); SendMessageW(bfs, CB_ADDSTRING, 0, (LPARAM)b); }
    Lbl(L"语音条圆角", 330, 418, 76, 22, 1);
    Edt(IDC_BAR_RADIUS, L"", 414, 414, 70, 24, 1);
    Lbl(L"透明度 %", 34, 448, 82, 22, 1);
    Edt(IDC_BAR_OPACITY, L"", 124, 444, 70, 24, 1);
    Lbl(L"语音条背景色", 330, 448, 80, 22, 1);
    Edt(IDC_BAR_BG, L"", 414, 444, 70, 24, 1);
    Lbl(L"语音条文字色", 34, 478, 82, 22, 1);
    Edt(IDC_BAR_FG, L"", 124, 474, 70, 24, 1);
    Lbl(L"语音条强调色", 330, 478, 80, 22, 1);
    Edt(IDC_BAR_ACCENT, L"", 414, 474, 70, 24, 1);
    Btn(L"外观恢复默认", IDC_UI_DEFAULTS, 34, 506, 140, 30, 1);

    // ===== 页 2：词库 =====
    Lbl(L"用户词库 = 自学习选词权重 + 自造词 + 导入词 + 热梗词，保存在 %APPDATA%\\XuyuanIME\\user_dict.tsv", 34, 50, 640, 22, 2);
    g_wbInfo = Make(L"STATIC", L"", SS_LEFT, 34, 78, 630, 44, IDC_WB_INFO, 2);
    Btn(L"导出词库 (.zip / .md)…", IDC_WB_EXPORT, 34, 128, 190, 32, 2);
    Btn(L"导入词库 (.zip / .md / .txt)…", IDC_WB_IMPORT, 234, 128, 230, 32, 2);
    Btn(L"打开用户词库", IDC_WB_OPEN, 474, 128, 130, 32, 2);
    Btn(L"清空用户词库", IDC_WB_CLEAR, 34, 168, 150, 32, 2);
    Btn(L"打开数据目录", IDC_WB_OPENDIR, 194, 168, 130, 32, 2);

    Lbl(L"词库 / 热梗在线更新", 34, 218, 300, 22, 2);
    LblR(L"更新源 URL", 34, 252, 92, 22, 2);
    Edt(IDC_WB_URL, L"", 132, 248, 480, 24, 2);
    Btn(L"立即更新词库", IDC_WB_UPDATE, 34, 280, 150, 32, 2);
    Btn(L"恢复默认源", IDC_WB_RESETURL, 194, 280, 110, 32, 2);
    Chk(L"启动时自动检查更新（预留）", IDC_WB_AUTO, 320, 284, 260, 2);
    g_wbStatus = Make(L"STATIC", L"", SS_LEFT, 34, 320, 630, 46, IDC_WB_STATUS, 2);
    Lbl(L"· 词条格式：每行「词语<TAB>全拼<TAB>权重」，以 # 开头的行是注释；权重越大越靠前。\r\n"
        L"· 默认更新源：许愿输入法 GitHub 仓库的 dicts/hotwords_feed.txt（持续维护的网络热梗 / 年度流行语 / 常用新词表），也可以换成任意 HTTP(S) URL。\r\n"
        L"· 导入会把词条合并进 user_dict.tsv（同词同音只升权重），不会清掉你的自学习记录。\r\n"
        L"· 导出的 zip 内含：词库.md（人可读、可分享） + user_dict.tsv（机器可读） + hotwords.txt（语音热词替换表）。",
        34, 374, 640, 120, 2);

    // ===== 页 3：语音 =====
    Lbl(L"语音条配置（config.ini）：热键 / 上屏方式 / 断句 / 模型目录；保存后托盘退出重开 XuyuanIME.exe 生效", 34, 50, 640, 22, 3);
    LblR(L"点按说话热键", 34, 88, 96, 22, 3);
    Edt(IDC_V_POINTKEY, L"", 136, 84, 130, 24, 3);
    LblR(L"持续监听热键", 300, 88, 96, 22, 3);
    Edt(IDC_V_CONTKEY, L"", 402, 84, 130, 24, 3);
    LblR(L"识别线程数", 34, 120, 96, 22, 3);
    HWND th = Cmb(IDC_V_THREADS, 136, 116, 70, 3);
    SendMessageW(th, CB_ADDSTRING, 0, (LPARAM)L"1");
    SendMessageW(th, CB_ADDSTRING, 0, (LPARAM)L"2");
    SendMessageW(th, CB_ADDSTRING, 0, (LPARAM)L"3");
    SendMessageW(th, CB_ADDSTRING, 0, (LPARAM)L"4");
    LblR(L"上屏方式", 300, 120, 96, 22, 3);
    HWND pm = Cmb(IDC_V_PASTE, 402, 116, 190, 3);
    SendMessageW(pm, CB_ADDSTRING, 0, (LPARAM)L"直接键入（SendInput，推荐）");
    SendMessageW(pm, CB_ADDSTRING, 0, (LPARAM)L"剪贴板粘贴（部分老程序兼容）");
    Chk(L"句末自动补「。」", IDC_V_AUTOPUNCT, 38, 154, 180, 3);
    Chk(L"上屏后追加空格", IDC_V_SPACE, 300, 154, 180, 3);
    LblR(L"断句静音(秒)", 34, 192, 96, 22, 3);
    Edt(IDC_V_SILENCE, L"", 136, 188, 70, 24, 3);
    LblR(L"录音设备索引", 300, 192, 96, 22, 3);
    Edt(IDC_V_DEVICE, L"", 402, 188, 70, 24, 3);
    Chk(L"拦截 Win+H：按 Win+H（或触摸键盘麦克风若发送 Win+H）时，直接打开许愿语音条", IDC_V_WINH, 38, 226, 620, 3);
    LblR(L"语音模型目录", 34, 264, 96, 22, 3);
    Edt(IDC_V_MODELDIR, L"", 136, 260, 360, 24, 3);
    Btn(L"浏览…", IDC_V_BROWSE, 506, 258, 70, 28, 3);
    Lbl(L"· 默认模型：sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30（本地离线流式中文识别，16k 单声道）。\r\n"
        L"· 换模型：把任意 sherpa-onnx 流式模型文件夹放进语音条目录的 models\\ 下，这里填文件夹名（如 models\\你的模型），\r\n"
        L"  再到「高级」页核对 encoder / decoder / joiner / tokens 四个文件名。\r\n"
        L"· 录音设备索引 -1 = 系统默认麦克风；填 0/1/2… 可指定具体设备（语音条日志会列出可用设备）。",
        34, 302, 640, 110, 3);

    // ===== 页 4：高级（专业用户接口）=====
    Lbl(L"专业用户接口：引擎参数 → settings.ini；语音 / ASR 参数 → config.ini（也可直接手改文件）", 34, 50, 640, 22, 4);
    LblR(L"最大候选数 10-60", 34, 88, 110, 22, 4);
    Edt(IDC_A_MAXCANDS, L"", 152, 84, 70, 24, 4);
    LblR(L"LM 权重 λ 0.05-0.99", 300, 88, 110, 22, 4);
    Edt(IDC_A_LAMBDA, L"", 418, 84, 70, 24, 4);
    LblR(L"解码方式", 34, 120, 110, 22, 4);
    HWND dm = Cmb(IDC_A_DECODE, 152, 116, 180, 4);
    SendMessageW(dm, CB_ADDSTRING, 0, (LPARAM)L"greedy_search");
    SendMessageW(dm, CB_ADDSTRING, 0, (LPARAM)L"modified_beam_search");
    SendMessageW(dm, CB_ADDSTRING, 0, (LPARAM)L"beam_search");
    LblR(L"max_active_paths", 300, 120, 110, 22, 4);
    Edt(IDC_A_PATHS, L"", 418, 116, 70, 24, 4);
    LblR(L"provider", 34, 152, 110, 22, 4);
    HWND pv = Cmb(IDC_A_PROVIDER, 152, 148, 120, 4);
    SendMessageW(pv, CB_ADDSTRING, 0, (LPARAM)L"cpu");
    SendMessageW(pv, CB_ADDSTRING, 0, (LPARAM)L"cuda");
    SendMessageW(pv, CB_ADDSTRING, 0, (LPARAM)L"directml");
    LblR(L"rule3 最长句(秒)", 300, 152, 110, 22, 4);
    Edt(IDC_A_RULE3, L"", 418, 148, 70, 24, 4);
    LblR(L"模型目录 model_dir", 34, 192, 110, 22, 4);
    Edt(IDC_A_MODELDIR, L"", 152, 188, 420, 24, 4);
    LblR(L"encoder 文件", 34, 224, 110, 22, 4);
    Edt(IDC_A_ENCODER, L"", 152, 220, 170, 24, 4);
    LblR(L"decoder 文件", 380, 224, 86, 22, 4);
    Edt(IDC_A_DECODER, L"", 472, 220, 170, 24, 4);
    LblR(L"joiner 文件", 34, 256, 110, 22, 4);
    Edt(IDC_A_JOINER, L"", 152, 252, 170, 24, 4);
    LblR(L"tokens 文件", 380, 256, 86, 22, 4);
    Edt(IDC_A_TOKENS, L"", 472, 252, 170, 24, 4);
    Btn(L"打开 settings.ini", IDC_A_OPEN_SETTINGS, 34, 296, 150, 30, 4);
    Btn(L"打开 config.ini", IDC_A_OPEN_VOICE, 194, 296, 150, 30, 4);
    Btn(L"打开数据目录", IDC_A_OPEN_DATA, 354, 296, 130, 30, 4);
    Btn(L"打开模型目录", IDC_A_OPEN_MODELS, 494, 296, 130, 30, 4);
    Lbl(L"· 引擎：LM 权重 λ 越接近 1 越依赖上下文搭配（默认 0.8）；最大候选数 10~60。\r\n"
        L"· 语音识别：解码方式 / beam / provider / 四个模型文件名 / 模型目录全部可换，适配任意 sherpa-onnx 流式模型。\r\n"
        L"· 语音热词：语音条目录 hotwords.txt，每行「原文=>替换成」，保存即热加载。\r\n"
        L"· 所有配置均为纯文本 ini，可纳入版本管理或脚本批量下发。",
        34, 342, 640, 110, 4);

    // ===== 页 5：关于 =====
    {
        HWND big = Make(L"STATIC", L"许愿输入法  XuyuanIME", 0, 34, 52, 500, 34, -1, 5);
        g_bigLabel = big;
        if (g_fontBig) SendMessageW(big, WM_SETFONT, (WPARAM)g_fontBig, TRUE);
    }
    std::wstring info;
    info = L"版本：v" + std::wstring(kVersion) + L"（" + kBuildDate + L"）\r\n"
           L"定位：全自研 · 纯本地离线的 Windows 拼音 + 语音输入法\r\n"
           L"引擎：TSF 文本服务 + 自研拼音引擎 + sherpa-onnx 离线语音\r\n"
           L"协议：MIT License（第三方组件与数据来源见 THIRD_PARTY_NOTICES.md）\r\n"
           L"仓库：" + std::wstring(kRepoUrl) + L"\r\n"
           L"致谢：Rime / rime-ice、sherpa-onnx、Nova 星语";
    Make(L"STATIC", info, SS_LEFT, 34, 96, 630, 140, IDC_AB_INFO, 5);
    Btn(L"打开 GitHub 仓库", IDC_AB_REPO, 34, 244, 150, 30, 5);
    Btn(L"查看 Releases / 更新", IDC_AB_RELEASES, 194, 244, 170, 30, 5);
    Btn(L"打开 CHANGELOG.md", IDC_AB_CHANGELOG, 374, 244, 160, 30, 5);
    Lbl(L"更新记录（CHANGELOG）", 34, 284, 300, 22, 5);
    HWND logBox = Make(L"EDIT", L"", WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 34, 310, 630, 208, IDC_AB_LOG, 5);
    // 读 CHANGELOG.md（exe 同目录、上级目录或 appdata）；读不到就用内置摘要
    std::wstring cl;
    const std::wstring clCands[3] = { ExeDir() + L"\\CHANGELOG.md", ExeDir() + L"\\..\\CHANGELOG.md", AppDir() + L"\\CHANGELOG.md" };
    for (const auto& p : clCands) {
        if (GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        cl = ReadFileW(p, 512u << 10);
        if (!cl.empty()) break;
    }
    if (cl.empty()) {
        cl = L"# 更新记录\r\n\r\n## v3.0.0（2026-12-23）「许愿成真」\r\n"
             L"- 正式更名「许愿输入法 / XuyuanIME」\r\n"
             L"- 新增智能联想：上屏后按 bigram 预测下一个词，1-9 选词可链式联想\r\n"
             L"- 新增外观 DIY：候选框与语音条的字体、字号、配色、圆角、间距、透明度可调，内置 5 套候选主题 + 3 套语音条主题\r\n"
             L"- 新增词库系统：用户词库导入导出（.zip / .md / .tsv）、热梗词库在线更新\r\n"
             L"- 新增专业接口：换模型目录与四个模型文件、解码方式、provider、LM 权重 λ、最大候选数\r\n"
             L"- 新增关于页：版本 / 协议 / 仓库 / 更新记录\r\n"
             L"- 新增 Win+H 拦截开关：按 Win+H 直接唤起许愿语音条\r\n"
             L"- 语音识别体验：音量电平条、[asr] 模型参数化、热词热加载\r\n"
             L"\r\n## v2.2.0（未单独发布，并入 v3.0.0）\r\n"
             L"- 上下文 bigram 语言模型（整句按词搭配选词 + 跨句上下文）\r\n"
             L"- Win10/11 触摸键盘触控优化布局 + 触屏加大候选 + 翻页按钮 + 键盘避让\r\n"
             L"\r\n## v2.1.0\r\n- 模糊音 / 简拼 / 渐进补全\r\n";
    }
    // 换行统一成 \r\n 给 EDIT 用
    std::wstring clNl;
    for (size_t i = 0; i < cl.size(); ++i) {
        if (cl[i] == L'\r') continue;
        if (cl[i] == L'\n') clNl += L"\r\n"; else clNl.push_back(cl[i]);
    }
    if (clNl.size() > 30000) clNl.resize(30000);
    SetText(logBox, clNl);
    Lbl(L"© 2026 XuyuanIME contributors · 用代码许愿，祝你打出的每句话都顺心。", 34, 526, 620, 22, 5);

    // ===== 底部（所有页共用）=====
    Btn(L"保存并立即生效", IDC_SAVE, 24, 562, 170, 34, -1);
    Btn(L"关闭", IDC_CLOSE, 596, 562, 80, 34, -1);
    g_status = Make(L"STATIC", L"", SS_LEFT, 206, 562, 380, 36, IDC_STATUS, -1);
    SetText(g_status, L"配置保存在 %APPDATA%\\XuyuanIME\\settings.ini");
}

static void ShowPage(int idx) {
    if (idx < 0 || idx >= kPageCount) return;
    g_curPage = idx;
    for (int p = 0; p < kPageCount; ++p)
        for (HWND h : g_pageCtl[p]) ShowWindow(h, p == idx ? SW_SHOW : SW_HIDE);
}

static void SetFuzzyMask(int mask) {
    for (int i = 0; i < 9; ++i)
        SendMessageW(g_chk[i], BM_SETCHECK, (mask & kFuzzyBits[i]) ? BST_CHECKED : BST_UNCHECKED, 0);
}

static void ApplyThemeToUi(int idx) {
    if (idx < 0 || idx >= 5) idx = 0;
    const UiTheme& t = kThemes[idx];
    SetText(GetDlgItem(g_hwnd, IDC_UI_BG), t.bg);
    SetText(GetDlgItem(g_hwnd, IDC_UI_FG), t.fg);
    SetText(GetDlgItem(g_hwnd, IDC_UI_HIBG), t.hiBg);
    SetText(GetDlgItem(g_hwnd, IDC_UI_HIFG), t.hiFg);
    SetText(GetDlgItem(g_hwnd, IDC_UI_IDXFG), t.idxFg);
    SetText(GetDlgItem(g_hwnd, IDC_UI_BORDER), t.border);
}
static void ApplyBarThemeToUi(int idx) {
    if (idx < 0 || idx >= 3) idx = 0;
    const BarTheme& t = kBarThemes[idx];
    SetText(GetDlgItem(g_hwnd, IDC_BAR_BG), t.bg);
    SetText(GetDlgItem(g_hwnd, IDC_BAR_FG), t.fg);
    SetText(GetDlgItem(g_hwnd, IDC_BAR_ACCENT), t.accent);
}

static void LoadIntoUi() {
    g_loading = true;
    const std::wstring ini = IniPath();
    int mask = ReadIniInt(ini, L"general", L"fuzzy_mask", 0);
    SetFuzzyMask(mask);
    SendMessageW(g_abbrev, BM_SETCHECK, ReadIniInt(ini, L"general", L"abbrev", 1) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_prefix, BM_SETCHECK, ReadIniInt(ini, L"general", L"prefix", 1) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_lm, BM_SETCHECK, ReadIniInt(ini, L"general", L"lm", 1) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_assoc, BM_SETCHECK, ReadIniInt(ini, L"general", L"assoc", 1) ? BST_CHECKED : BST_UNCHECKED, 0);
    int ps = ReadIniInt(ini, L"general", L"page_size", 5);
    int psi = ComboIndexForInt(g_pageSize, kPageSizes, 3, ps);
    SendMessageW(g_pageSize, CB_SETCURSEL, (WPARAM)(psi < 0 ? 0 : psi), 0);

    // 外观
    int fs = ReadIniInt(ini, L"ui", L"font_size", ReadIniInt(ini, L"general", L"font_size", 20));
    SelectComboText(GetDlgItem(g_hwnd, IDC_UI_FONTFACE), ReadIniStr(ini, L"ui", L"font_face", L"Microsoft YaHei UI"));
    SelectComboText(GetDlgItem(g_hwnd, IDC_UI_IDXFACE), ReadIniStr(ini, L"ui", L"idx_font_face", L"Segoe UI"));
    wchar_t b[32];
    wsprintfW(b, L"%d", fs);
    SelectComboText(GetDlgItem(g_hwnd, IDC_UI_FONTSIZE), b);
    SetText(GetDlgItem(g_hwnd, IDC_UI_CORNER), ReadIniStr(ini, L"ui", L"corner", L"10"));
    SetText(GetDlgItem(g_hwnd, IDC_UI_PADX), ReadIniStr(ini, L"ui", L"pad_x", L"14"));
    SetText(GetDlgItem(g_hwnd, IDC_UI_PADY), ReadIniStr(ini, L"ui", L"pad_y", L"8"));
    SetText(GetDlgItem(g_hwnd, IDC_UI_GAP), ReadIniStr(ini, L"ui", L"gap", L"20"));
    SetText(GetDlgItem(g_hwnd, IDC_UI_EXTRAH), ReadIniStr(ini, L"ui", L"item_extra_h", L"14"));
    SetText(GetDlgItem(g_hwnd, IDC_UI_OPACITY), ReadIniStr(ini, L"ui", L"opacity", L"100"));
    SetText(GetDlgItem(g_hwnd, IDC_UI_BG), ReadIniStr(ini, L"ui", L"bg", L"FFFFFF"));
    SetText(GetDlgItem(g_hwnd, IDC_UI_FG), ReadIniStr(ini, L"ui", L"fg", L"101828"));
    SetText(GetDlgItem(g_hwnd, IDC_UI_HIBG), ReadIniStr(ini, L"ui", L"hi_bg", L"E8F0FE"));
    SetText(GetDlgItem(g_hwnd, IDC_UI_HIFG), ReadIniStr(ini, L"ui", L"hi_fg", L"1A73E8"));
    SetText(GetDlgItem(g_hwnd, IDC_UI_IDXFG), ReadIniStr(ini, L"ui", L"idx_fg", L"667085"));
    SetText(GetDlgItem(g_hwnd, IDC_UI_BORDER), ReadIniStr(ini, L"ui", L"border", L"D0D5DD"));
    SendMessageW(GetDlgItem(g_hwnd, IDC_UI_PRESET), CB_SETCURSEL, 0, 0);

    // 语音条外观
    const std::wstring vinc = VoiceIniPath();
    SelectComboText(GetDlgItem(g_hwnd, IDC_BAR_FONTFACE), ReadIniStr(vinc, L"ui", L"bar_font", L"Microsoft YaHei UI"));
    wsprintfW(b, L"%d", ReadIniInt(vinc, L"ui", L"bar_font_size", 15));
    SelectComboText(GetDlgItem(g_hwnd, IDC_BAR_FONTSIZE), b);
    SetText(GetDlgItem(g_hwnd, IDC_BAR_RADIUS), ReadIniStr(vinc, L"ui", L"bar_radius", L"14"));
    SetText(GetDlgItem(g_hwnd, IDC_BAR_OPACITY), ReadIniStr(vinc, L"ui", L"bar_opacity", L"98"));
    SetText(GetDlgItem(g_hwnd, IDC_BAR_BG), ReadIniStr(vinc, L"ui", L"bar_bg", L"1C1D22"));
    SetText(GetDlgItem(g_hwnd, IDC_BAR_FG), ReadIniStr(vinc, L"ui", L"bar_fg", L"E4E7EE"));
    SetText(GetDlgItem(g_hwnd, IDC_BAR_ACCENT), ReadIniStr(vinc, L"ui", L"bar_accent", L"2C66DE"));
    SendMessageW(GetDlgItem(g_hwnd, IDC_BAR_PRESET), CB_SETCURSEL, 0, 0);

    // 词库
    SetText(GetDlgItem(g_hwnd, IDC_WB_URL), ReadIniStr(ini, L"feed", L"url", kDefaultFeedUrl));
    SendMessageW(GetDlgItem(g_hwnd, IDC_WB_AUTO), BM_SETCHECK, ReadIniInt(ini, L"feed", L"auto", 0) ? BST_CHECKED : BST_UNCHECKED, 0);
    RefreshWbInfo();
    SetText(g_wbStatus, L"点「立即更新词库」可拉取最新的网络热梗词条（合并进用户词库）。");

    // 语音
    SetText(GetDlgItem(g_hwnd, IDC_V_POINTKEY), ReadIniStr(vinc, L"general", L"point_hotkey", L"Ctrl+Alt+S"));
    SetText(GetDlgItem(g_hwnd, IDC_V_CONTKEY), ReadIniStr(vinc, L"general", L"continuous_hotkey", L"Ctrl+Alt+C"));
    int th = ReadIniInt(vinc, L"general", L"threads", 2);
    if (th < 1) th = 1; if (th > 4) th = 4;
    SendMessageW(GetDlgItem(g_hwnd, IDC_V_THREADS), CB_SETCURSEL, (WPARAM)(th - 1), 0);
    std::wstring pmm = ReadIniStr(vinc, L"general", L"paste_mode", L"sendinput");
    SendMessageW(GetDlgItem(g_hwnd, IDC_V_PASTE), CB_SETCURSEL, pmm == L"clipboard" ? 1 : 0, 0);
    SendMessageW(GetDlgItem(g_hwnd, IDC_V_AUTOPUNCT), BM_SETCHECK, ReadIniInt(vinc, L"general", L"auto_punct", 1) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(GetDlgItem(g_hwnd, IDC_V_SPACE), BM_SETCHECK, ReadIniInt(vinc, L"general", L"append_space", 0) ? BST_CHECKED : BST_UNCHECKED, 0);
    SetText(GetDlgItem(g_hwnd, IDC_V_SILENCE), ReadIniStr(vinc, L"general", L"endpoint_silence", L"0.8"));
    wsprintfW(b, L"%d", ReadIniInt(vinc, L"general", L"input_device", -1));
    SetText(GetDlgItem(g_hwnd, IDC_V_DEVICE), b);
    SendMessageW(GetDlgItem(g_hwnd, IDC_V_WINH), BM_SETCHECK, ReadIniInt(vinc, L"general", L"intercept_win_h", 0) ? BST_CHECKED : BST_UNCHECKED, 0);
    SetText(GetDlgItem(g_hwnd, IDC_V_MODELDIR), ReadIniStr(vinc, L"asr", L"model_dir",
            L"models\\sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30"));

    // 高级
    wsprintfW(b, L"%d", ReadIniInt(ini, L"general", L"max_cands", 60));
    SetText(GetDlgItem(g_hwnd, IDC_A_MAXCANDS), b);
    SetText(GetDlgItem(g_hwnd, IDC_A_LAMBDA), ReadIniStr(ini, L"general", L"lm_lambda", L"0.8"));
    SelectComboText(GetDlgItem(g_hwnd, IDC_A_DECODE), ReadIniStr(vinc, L"asr", L"decoding_method", L"greedy_search"));
    wsprintfW(b, L"%d", ReadIniInt(vinc, L"asr", L"max_active_paths", 4));
    SetText(GetDlgItem(g_hwnd, IDC_A_PATHS), b);
    SelectComboText(GetDlgItem(g_hwnd, IDC_A_PROVIDER), ReadIniStr(vinc, L"asr", L"provider", L"cpu"));
    SetText(GetDlgItem(g_hwnd, IDC_A_RULE3), ReadIniStr(vinc, L"asr", L"rule3_min_utterance_length", L"15"));
    SetText(GetDlgItem(g_hwnd, IDC_A_MODELDIR), ReadIniStr(vinc, L"asr", L"model_dir",
            L"models\\sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30"));
    SetText(GetDlgItem(g_hwnd, IDC_A_ENCODER), ReadIniStr(vinc, L"asr", L"encoder", L"encoder.int8.onnx"));
    SetText(GetDlgItem(g_hwnd, IDC_A_DECODER), ReadIniStr(vinc, L"asr", L"decoder", L"decoder.onnx"));
    SetText(GetDlgItem(g_hwnd, IDC_A_JOINER), ReadIniStr(vinc, L"asr", L"joiner", L"joiner.int8.onnx"));
    SetText(GetDlgItem(g_hwnd, IDC_A_TOKENS), ReadIniStr(vinc, L"asr", L"tokens", L"tokens.txt"));
    g_loading = false;
}

static void SaveAll() {
    const std::wstring ini = IniPath();
    const std::wstring vinc = VoiceIniPath();

    // ---- [general] 引擎 ----
    int mask = 0;
    for (int i = 0; i < 9; ++i)
        if (IsChecked(g_chk[i])) mask |= (int)kFuzzyBits[i];
    WriteIniInt(ini, L"general", L"fuzzy_mask", mask);
    WriteIniInt(ini, L"general", L"abbrev", IsChecked(g_abbrev) ? 1 : 0);
    WriteIniInt(ini, L"general", L"prefix", IsChecked(g_prefix) ? 1 : 0);
    WriteIniInt(ini, L"general", L"lm", IsChecked(g_lm) ? 1 : 0);
    WriteIniInt(ini, L"general", L"assoc", IsChecked(g_assoc) ? 1 : 0);
    int pagesize = ComboInt(g_pageSize, kPageSizes, 3, 5);
    WriteIniInt(ini, L"general", L"page_size", pagesize);
    int maxCands = ClampInt(GetText(GetDlgItem(g_hwnd, IDC_A_MAXCANDS)), 60, 10, 60);
    WriteIniInt(ini, L"general", L"max_cands", maxCands);
    double lam = ClampDouble(GetText(GetDlgItem(g_hwnd, IDC_A_LAMBDA)), 0.8, 0.05, 0.99);
    WriteIniStr(ini, L"general", L"lm_lambda", FmtDouble(lam, 2));

    // ---- [ui] 候选框 DIY ----
    int fs = ComboInt(GetDlgItem(g_hwnd, IDC_UI_FONTSIZE), kFontSizes, 10, 20);
    WriteIniStr(ini, L"ui", L"font_face", Trim(ComboText(GetDlgItem(g_hwnd, IDC_UI_FONTFACE))));
    WriteIniStr(ini, L"ui", L"idx_font_face", Trim(ComboText(GetDlgItem(g_hwnd, IDC_UI_IDXFACE))));
    WriteIniInt(ini, L"ui", L"font_size", fs);
    WriteIniInt(ini, L"general", L"font_size", fs);   // 兼容 v2 旧字段
    int corner = ClampInt(GetText(GetDlgItem(g_hwnd, IDC_UI_CORNER)), 10, 0, 28);
    int padx = ClampInt(GetText(GetDlgItem(g_hwnd, IDC_UI_PADX)), 14, 2, 40);
    int pady = ClampInt(GetText(GetDlgItem(g_hwnd, IDC_UI_PADY)), 8, 2, 30);
    int gap = ClampInt(GetText(GetDlgItem(g_hwnd, IDC_UI_GAP)), 20, 4, 60);
    int exh = ClampInt(GetText(GetDlgItem(g_hwnd, IDC_UI_EXTRAH)), 14, 4, 40);
    int opac = ClampInt(GetText(GetDlgItem(g_hwnd, IDC_UI_OPACITY)), 100, 30, 100);
    WriteIniInt(ini, L"ui", L"corner", corner);
    WriteIniInt(ini, L"ui", L"pad_x", padx);
    WriteIniInt(ini, L"ui", L"pad_y", pady);
    WriteIniInt(ini, L"ui", L"gap", gap);
    WriteIniInt(ini, L"ui", L"item_extra_h", exh);
    WriteIniInt(ini, L"ui", L"opacity", opac);
    WriteIniStr(ini, L"ui", L"bg", CleanHex(GetText(GetDlgItem(g_hwnd, IDC_UI_BG)), L"FFFFFF"));
    WriteIniStr(ini, L"ui", L"fg", CleanHex(GetText(GetDlgItem(g_hwnd, IDC_UI_FG)), L"101828"));
    WriteIniStr(ini, L"ui", L"hi_bg", CleanHex(GetText(GetDlgItem(g_hwnd, IDC_UI_HIBG)), L"E8F0FE"));
    WriteIniStr(ini, L"ui", L"hi_fg", CleanHex(GetText(GetDlgItem(g_hwnd, IDC_UI_HIFG)), L"1A73E8"));
    WriteIniStr(ini, L"ui", L"idx_fg", CleanHex(GetText(GetDlgItem(g_hwnd, IDC_UI_IDXFG)), L"667085"));
    WriteIniStr(ini, L"ui", L"border", CleanHex(GetText(GetDlgItem(g_hwnd, IDC_UI_BORDER)), L"D0D5DD"));

    // ---- [feed] 词库更新 ----
    WriteIniStr(ini, L"feed", L"url", Trim(GetText(GetDlgItem(g_hwnd, IDC_WB_URL))));
    WriteIniInt(ini, L"feed", L"auto", IsChecked(GetDlgItem(g_hwnd, IDC_WB_AUTO)) ? 1 : 0);
    // 强制把 ini 缓存刷到磁盘（全 NULL = flush）
    WritePrivateProfileStringW(nullptr, nullptr, nullptr, ini.c_str());

    // ---- 语音条 config.ini ----
    WriteIniStr(vinc, L"general", L"point_hotkey", Trim(GetText(GetDlgItem(g_hwnd, IDC_V_POINTKEY))));
    WriteIniStr(vinc, L"general", L"continuous_hotkey", Trim(GetText(GetDlgItem(g_hwnd, IDC_V_CONTKEY))));
    int th = (int)SendMessageW(GetDlgItem(g_hwnd, IDC_V_THREADS), CB_GETCURSEL, 0, 0);
    WriteIniInt(vinc, L"general", L"threads", th < 0 ? 2 : th + 1);
    int pm = (int)SendMessageW(GetDlgItem(g_hwnd, IDC_V_PASTE), CB_GETCURSEL, 0, 0);
    WriteIniStr(vinc, L"general", L"paste_mode", pm == 1 ? L"clipboard" : L"sendinput");
    WriteIniInt(vinc, L"general", L"auto_punct", IsChecked(GetDlgItem(g_hwnd, IDC_V_AUTOPUNCT)) ? 1 : 0);
    WriteIniInt(vinc, L"general", L"append_space", IsChecked(GetDlgItem(g_hwnd, IDC_V_SPACE)) ? 1 : 0);
    double sil = ClampDouble(GetText(GetDlgItem(g_hwnd, IDC_V_SILENCE)), 0.8, 0.3, 5.0);
    WriteIniStr(vinc, L"general", L"endpoint_silence", FmtDouble(sil, 2));
    WriteIniInt(vinc, L"general", L"input_device", ClampInt(GetText(GetDlgItem(g_hwnd, IDC_V_DEVICE)), -1, -1, 64));
    WriteIniInt(vinc, L"general", L"intercept_win_h", IsChecked(GetDlgItem(g_hwnd, IDC_V_WINH)) ? 1 : 0);

    WriteIniStr(vinc, L"asr", L"model_dir", Trim(GetText(GetDlgItem(g_hwnd, IDC_A_MODELDIR))));
    WriteIniStr(vinc, L"asr", L"encoder", Trim(GetText(GetDlgItem(g_hwnd, IDC_A_ENCODER))));
    WriteIniStr(vinc, L"asr", L"decoder", Trim(GetText(GetDlgItem(g_hwnd, IDC_A_DECODER))));
    WriteIniStr(vinc, L"asr", L"joiner", Trim(GetText(GetDlgItem(g_hwnd, IDC_A_JOINER))));
    WriteIniStr(vinc, L"asr", L"tokens", Trim(GetText(GetDlgItem(g_hwnd, IDC_A_TOKENS))));
    WriteIniStr(vinc, L"asr", L"decoding_method", Trim(ComboText(GetDlgItem(g_hwnd, IDC_A_DECODE))));
    WriteIniInt(vinc, L"asr", L"max_active_paths", ClampInt(GetText(GetDlgItem(g_hwnd, IDC_A_PATHS)), 4, 1, 32));
    WriteIniStr(vinc, L"asr", L"provider", Trim(ComboText(GetDlgItem(g_hwnd, IDC_A_PROVIDER))));
    double r3 = ClampDouble(GetText(GetDlgItem(g_hwnd, IDC_A_RULE3)), 15.0, 5.0, 60.0);
    WriteIniStr(vinc, L"asr", L"rule3_min_utterance_length", FmtDouble(r3, 1));

    // [ui] 语音条外观
    WriteIniStr(vinc, L"ui", L"bar_font", Trim(ComboText(GetDlgItem(g_hwnd, IDC_BAR_FONTFACE))));
    WriteIniInt(vinc, L"ui", L"bar_font_size", ComboInt(GetDlgItem(g_hwnd, IDC_BAR_FONTSIZE), kBarFontSizes, 7, 15));
    WriteIniInt(vinc, L"ui", L"bar_radius", ClampInt(GetText(GetDlgItem(g_hwnd, IDC_BAR_RADIUS)), 14, 0, 30));
    WriteIniInt(vinc, L"ui", L"bar_opacity", ClampInt(GetText(GetDlgItem(g_hwnd, IDC_BAR_OPACITY)), 98, 30, 100));
    WriteIniStr(vinc, L"ui", L"bar_bg", CleanHex(GetText(GetDlgItem(g_hwnd, IDC_BAR_BG)), L"1C1D22"));
    WriteIniStr(vinc, L"ui", L"bar_fg", CleanHex(GetText(GetDlgItem(g_hwnd, IDC_BAR_FG)), L"E4E7EE"));
    WriteIniStr(vinc, L"ui", L"bar_accent", CleanHex(GetText(GetDlgItem(g_hwnd, IDC_BAR_ACCENT)), L"2C66DE"));
    WritePrivateProfileStringW(nullptr, nullptr, nullptr, vinc.c_str());

    // 回填清洗后的值，让用户看到实际生效的参数
    LoadIntoUi();
    if (g_status) SetText(g_status, L"已保存 ✅ 输入法下一次按键自动热加载；语音条重开 XuyuanIME.exe 后生效。");
}

// ---------------------------------------------------------------- wndproc
static void OpenUrl(HWND hwnd, const wchar_t* url) { ShellExecuteW(hwnd, L"open", url, nullptr, nullptr, SW_SHOWNORMAL); }

static void DoExport(HWND hwnd) {
    wchar_t file[MAX_PATH * 2] = L"许愿输入法-词库.zip";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"ZIP 压缩包 (*.zip)\0*.zip\0Markdown 表格 (*.md)\0*.md\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrDefExt = L"zip";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = L"导出词库";
    if (!GetSaveFileNameW(&ofn)) return;
    std::wstring path = file;
    std::wstring lower = path;
    for (auto& c : lower) if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
    bool asZip = !(lower.size() > 3 && lower.substr(lower.size() - 3) == L".md");
    bool ok = ExportWordbook(hwnd, path, asZip);
    if (ok) {
        if (g_wbStatus) SetText(g_wbStatus, L"已导出：" + path);
        MessageBoxW(hwnd, (L"词库已导出：\n" + path).c_str(), kTitle, MB_OK | MB_ICONINFORMATION);
    }
}

static void CreateUiFonts() {
    if (g_fontUI) { DeleteObject(g_fontUI); g_fontUI = nullptr; }
    if (g_fontBig) { DeleteObject(g_fontBig); g_fontBig = nullptr; }
    g_fontUI = CreateFontW(-Sc(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                           L"Microsoft YaHei UI");
    g_fontBig = CreateFontW(-Sc(24), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                            L"Microsoft YaHei UI");
}

struct DpiRescaleCtx { int oldDpi, newDpi; };
static BOOL CALLBACK RescaleChildProc(HWND c, LPARAM lp) {
    auto* ctx = (DpiRescaleCtx*)lp;
    RECT r{};
    GetWindowRect(c, &r);
    HWND parent = GetParent(c);
    if (parent) MapWindowPoints(nullptr, parent, (POINT*)&r, 2);
    SetWindowPos(c, nullptr, MulDiv(r.left, ctx->newDpi, ctx->oldDpi), MulDiv(r.top, ctx->newDpi, ctx->oldDpi),
                 MulDiv(r.right - r.left, ctx->newDpi, ctx->oldDpi), MulDiv(r.bottom - r.top, ctx->newDpi, ctx->oldDpi),
                 SWP_NOZORDER | SWP_NOACTIVATE);
    return TRUE;
}
static BOOL CALLBACK ApplyUiFontProc(HWND c, LPARAM) {
    if (g_fontUI) SendMessageW(c, WM_SETFONT, (WPARAM)g_fontUI, TRUE);
    return TRUE;
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_DPICHANGED: {
        // 窗口被拖到不同缩放比例的显示器：按比例重排所有子控件并重建字体，保持清晰
        int nd = HIWORD(wp);
        if (nd >= 96 && nd != g_dpi) {
            DpiRescaleCtx ctx{g_dpi, nd};
            EnumChildWindows(hwnd, RescaleChildProc, (LPARAM)&ctx);
            g_dpi = nd;
            CreateUiFonts();
            EnumChildWindows(hwnd, ApplyUiFontProc, 0);
            if (g_bigLabel && g_fontBig) SendMessageW(g_bigLabel, WM_SETFONT, (WPARAM)g_fontBig, TRUE);
        }
        const RECT* sr = (const RECT*)lp;
        if (sr) SetWindowPos(hwnd, nullptr, sr->left, sr->top, sr->right - sr->left, sr->bottom - sr->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_CREATE: {
        g_hwnd = hwnd;
        {
            typedef UINT (WINAPI *PFN_GetDpiForWindow)(HWND);
            auto pG = (PFN_GetDpiForWindow)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
            UINT d = pG ? pG(hwnd) : 0;
            if (d < 96) {
                HDC dc = GetDC(nullptr);
                d = (UINT)(dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96);
                if (dc) ReleaseDC(nullptr, dc);
            }
            if (d >= 96) g_dpi = (int)d;
        }
        CreateUiFonts();
        g_tab = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                                Sc(12), Sc(12), Sc(676), Sc(540), hwnd, (HMENU)(intptr_t)IDC_TAB, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(g_tab, WM_SETFONT, (WPARAM)g_fontUI, TRUE);
        for (int i = 0; i < kPageCount; ++i) {
            TCITEMW ti{};
            ti.mask = TCIF_TEXT;
            ti.pszText = (LPWSTR)kPageTitles[i];
            SendMessageW(g_tab, TCM_INSERTITEMW, (WPARAM)i, (LPARAM)&ti);
        }
        BuildPages();
        LoadIntoUi();
        ShowPage(0);
        SendMessageW(g_tab, TCM_SETCURSEL, 0, 0);
        SetFocus(g_tab);
        {
            // 按窗口实际 DPI 调整外框：客户区 700x610（逻辑像素）
            RECT rc{0, 0, Sc(700), Sc(610)};
            AdjustWindowRect(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
            SetWindowPos(hwnd, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
                         SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    }
    case WM_NOTIFY: {
        LPNMHDR nm = (LPNMHDR)lp;
        if (nm && nm->hwndFrom == g_tab && nm->code == TCN_SELCHANGE) {
            int idx = (int)SendMessageW(g_tab, TCM_GETCURSEL, 0, 0);
            ShowPage(idx);
            return 0;
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        if (code == CBN_SELCHANGE && !g_loading) {
            if (id == IDC_UI_PRESET) {
                ApplyThemeToUi((int)SendMessageW(GetDlgItem(hwnd, IDC_UI_PRESET), CB_GETCURSEL, 0, 0));
                return 0;
            }
            if (id == IDC_BAR_PRESET) {
                ApplyBarThemeToUi((int)SendMessageW(GetDlgItem(hwnd, IDC_BAR_PRESET), CB_GETCURSEL, 0, 0));
                return 0;
            }
        }
        switch (id) {
        case IDC_ALL_ON: SetFuzzyMask(0x1FF); return 0;
        case IDC_ONLY_ZH: SetFuzzyMask((int)(kFuzzyBits[0] | kFuzzyBits[1] | kFuzzyBits[2])); return 0;
        case IDC_ALL_OFF: SetFuzzyMask(0); return 0;
        case IDC_UI_DEFAULTS: {
            const std::wstring ini = IniPath();
            const std::wstring vinc = VoiceIniPath();
            // 删掉自定外观，回到内置默认（只清理 [ui] 段与语音条 [ui] 段）
            WritePrivateProfileStringW(L"ui", nullptr, nullptr, ini.c_str());
            WritePrivateProfileStringW(L"ui", nullptr, nullptr, vinc.c_str());
            WritePrivateProfileStringW(nullptr, nullptr, nullptr, ini.c_str());
            WritePrivateProfileStringW(nullptr, nullptr, nullptr, vinc.c_str());
            LoadIntoUi();
            if (g_status) SetText(g_status, L"外观已恢复默认（尚未保存其它页的修改也不会丢，点保存可再写入）。");
            return 0;
        }
        case IDC_SAVE: SaveAll(); return 0;
        case IDC_CLOSE: DestroyWindow(hwnd); return 0;

        // 词库页
        case IDC_WB_EXPORT: DoExport(hwnd); return 0;
        case IDC_WB_IMPORT: DoImport(hwnd); return 0;
        case IDC_WB_OPEN:
            if (GetFileAttributesW(UserDictPath().c_str()) == INVALID_FILE_ATTRIBUTES)
                MessageBoxW(hwnd, L"还没有用户词库文件。先用输入法打几个字并选词后会自动生成。", kTitle, MB_OK | MB_ICONINFORMATION);
            else
                ShellExecuteW(hwnd, L"open", L"notepad.exe", UserDictPath().c_str(), nullptr, SW_SHOWNORMAL);
            return 0;
        case IDC_WB_CLEAR:
            if (MessageBoxW(hwnd, L"确定清空用户词库吗？\n（只清自学习/导入/热梗记录，不动主词典）", kTitle, MB_YESNO | MB_ICONQUESTION) == IDYES) {
                WriteFileUtf8(UserDictPath(), L"# XuyuanIME user dictionary: word<TAB>letters<TAB>weight\r\n", false);
                RefreshWbInfo();
                if (g_wbStatus) SetText(g_wbStatus, L"用户词库已清空，输入法下一次按键生效。");
            }
            return 0;
        case IDC_WB_OPENDIR:
        case IDC_A_OPEN_DATA:
            ShellExecuteW(hwnd, L"open", AppDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return 0;
        case IDC_WB_UPDATE: DoUpdateFeed(hwnd); return 0;
        case IDC_WB_RESETURL: SetText(GetDlgItem(hwnd, IDC_WB_URL), kDefaultFeedUrl); return 0;

        // 语音页
        case IDC_V_BROWSE: {
            BROWSEINFOW bi{};
            bi.hwndOwner = hwnd;
            bi.lpszTitle = L"选择语音模型文件夹（位于 语音条目录\\models 下）";
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
            if (pidl) {
                wchar_t buf[MAX_PATH * 2] = {0};
                if (SHGetPathFromIDListW(pidl, buf)) {
                    std::wstring d = buf;
                    std::wstring root = VoiceDir();
                    // 若在 VoiceDir 下，转为相对路径（保留 models\ 前缀）
                    if (d.size() > root.size() && _wcsnicmp(d.c_str(), root.c_str(), root.size()) == 0 && d[root.size()] == L'\\')
                        d = d.substr(root.size() + 1);
                    SetText(GetDlgItem(hwnd, IDC_V_MODELDIR), d);
                    SetText(GetDlgItem(hwnd, IDC_A_MODELDIR), d);
                }
                CoTaskMemFree(pidl);
            }
            return 0;
        }

        // 高级页
        case IDC_A_OPEN_SETTINGS:
            ShellExecuteW(hwnd, L"open", L"notepad.exe", IniPath().c_str(), nullptr, SW_SHOWNORMAL);
            return 0;
        case IDC_A_OPEN_VOICE:
            if (GetFileAttributesW(VoiceIniPath().c_str()) == INVALID_FILE_ATTRIBUTES)
                MessageBoxW(hwnd, L"还没找到语音条配置文件 config.ini。\n请先安装/解压完整包并启动过一次 XuyuanIME.exe。", kTitle, MB_OK | MB_ICONINFORMATION);
            else
                ShellExecuteW(hwnd, L"open", L"notepad.exe", VoiceIniPath().c_str(), nullptr, SW_SHOWNORMAL);
            return 0;
        case IDC_A_OPEN_MODELS: {
            std::wstring d = VoiceDir() + L"\\models";
            if (GetFileAttributesW(d.c_str()) == INVALID_FILE_ATTRIBUTES)
                MessageBoxW(hwnd, L"还没有 models 目录（语音条未安装或模型未解压）。", kTitle, MB_OK | MB_ICONINFORMATION);
            else
                ShellExecuteW(hwnd, L"open", d.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return 0;
        }

        // 关于页
        case IDC_AB_REPO: OpenUrl(hwnd, kRepoUrl); return 0;
        case IDC_AB_RELEASES: OpenUrl(hwnd, kReleasesUrl); return 0;
        case IDC_AB_CHANGELOG: {
            const std::wstring clCands[2] = { ExeDir() + L"\\CHANGELOG.md", ExeDir() + L"\\..\\CHANGELOG.md" };
            for (const auto& p : clCands)
                if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) {
                    ShellExecuteW(hwnd, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    return 0;
                }
            OpenUrl(hwnd, L"https://github.com/HongJintao/VoiceIME/blob/main/CHANGELOG.md");
            return 0;
        }
        }
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (g_fontUI) DeleteObject(g_fontUI);
        if (g_fontBig) DeleteObject(g_fontBig);
        g_fontUI = g_fontBig = nullptr;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nShow) {
    // 高 DPI：Per-Monitor V2（Win10 1703+）；旧系统退回系统级 DPI 感知。
    // 真实 DPI 在窗口创建后（WM_CREATE 里 GetDpiForWindow）再取：无清单进程里 GetDeviceCaps 会受 DPI 虚拟化影响。
    {
        typedef BOOL (WINAPI *PFN_SetCtx)(HANDLE);
        PFN_SetCtx pSetCtx = (PFN_SetCtx)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext");
        if (!(pSetCtx && pSetCtx((HANDLE)(intptr_t)-4))) SetProcessDPIAware();
    }
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_TAB_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"XuyuanIMESettingsWindow";
    RegisterClassExW(&wc);

    // 初始尺寸先给逻辑值，WM_CREATE 里拿到真实 DPI 后再精确调整外框
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, kTitle, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                CW_USEDEFAULT, CW_USEDEFAULT, 700, 610,
                                nullptr, nullptr, hInst, nullptr);
    ShowWindow(hwnd, nShow ? nShow : SW_SHOWNORMAL);
    UpdateWindow(hwnd);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}