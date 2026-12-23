// XuyuanIME — 本地语音输入悬浮条（Win32 + sherpa-onnx 流式识别）
// 功能：
//   - 置顶悬浮条：点按说话 / 持续监听 两种模式 + 状态显示，可拖动
//   - 全局热键：点按说话 (默认 Ctrl+Alt+S)，持续监听开关 (默认 Ctrl+Alt+C)
//   - 本地离线流式识别（sherpa-onnx streaming zipformer 中文 int8 模型）
//   - SendInput Unicode 上屏（或剪贴板粘贴，可配置）
//   - 热词/替换表 hotwords.txt
//   - 托盘图标（显示 / 打开数据目录 / 退出）
//   - 单实例
//   - v1.1：热词表按修改时间缓存、句末自动补标点、断句静音可配置、点按模式实时预览
// 编译：见 build.sh（llvm-mingw 交叉编译）

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <shellapi.h>
#include <mmsystem.h>

#include <string>
#include <vector>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <thread>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cwchar>
#include <cmath>
#include <algorithm>

#include "sherpa-onnx/c-api/c-api.h"

// ---------------------------------------------------------------- constants
static const wchar_t* kWndClass  = L"XuyuanIME_FloatingBar";
static const wchar_t* kAppTitle  = L"许愿输入法 · 语音输入";

static const UINT WM_APP_UPDATE = WM_APP + 1;
static const UINT WM_APP_SHOW   = WM_APP + 2;
static const UINT WM_APP_WINH   = WM_APP + 3;
static const UINT WM_TRAYICON   = WM_APP + 20;

enum BarState { ST_IDLE = 0, ST_POINT = 1, ST_CONT = 2, ST_BUSY = 3 };
enum BarCmd   { CMD_POINT_START = 1, CMD_POINT_STOP = 2, CMD_CONT_START = 3, CMD_CONT_STOP = 4 };
enum HotkeyId { HK_POINT = 1, HK_CONT = 2 };
enum TimerId  { TIMER_TOPMOST = 2 };

// ---------------------------------------------------------------- globals
static HINSTANCE g_inst = nullptr;
static HWND      g_hwnd = nullptr;
static HICON     g_icon = nullptr;
static HANDLE    g_singleMutex = nullptr;
static UINT      g_wmTaskbarCreated = 0;

static std::wstring g_exeDir;
static std::wstring g_iniPath;
static std::wstring g_logPath;
static std::wstring g_hotwordsPath;

static float g_scale = 1.0f;
static HFONT g_font = nullptr;
static HFONT g_fontBold = nullptr;

static std::atomic<int>   g_state{ST_IDLE};
static std::atomic<bool>  g_modelReady{false};
static std::atomic<bool>  g_quit{false};

static std::mutex    g_uiMu;
static std::wstring  g_partial;      // 当前未上屏的识别文本（预览）
static std::wstring  g_errorText;    // 状态栏错误信息

// config
static std::wstring g_hotkeyPointStr = L"Ctrl+Alt+S";
static std::wstring g_hotkeyContStr  = L"Ctrl+Alt+C";
static UINT g_hotkeyPointMod = MOD_CONTROL | MOD_ALT, g_hotkeyPointVk = 'S';
static UINT g_hotkeyContMod  = MOD_CONTROL | MOD_ALT, g_hotkeyContVk  = 'C';
static int  g_threads = 2;
static int  g_inputDevice = -1;   // waveIn 设备索引；-1 = WAVE_MAPPER（系统默认录音设备）
static bool g_clipboardMode = false;
static bool g_appendSpace = false;
static bool g_autoPunct = true;          // 句末无标点时自动补「。」
static float g_endpointSilence = 0.8f;   // 持续监听：静音多少秒后自动断句
static bool g_interceptWinH = false;     // 1 = 拦截 Win+H 打开许愿语音条

// [asr] 语音模型参数（高级接口：可换模型 / 解码方式 / provider / 线程）
static std::wstring g_modelDirRel = L"models\\sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30";
static std::wstring g_encName = L"encoder.int8.onnx";
static std::wstring g_decName = L"decoder.onnx";
static std::wstring g_joiName = L"joiner.int8.onnx";
static std::wstring g_tokName = L"tokens.txt";
static std::wstring g_decodingMethod = L"greedy_search";
static int   g_maxActivePaths = 4;
static std::wstring g_provider = L"cpu";
static float g_rule3 = 15.0f;

// [ui] 语音条外观（DIY）
static std::wstring g_barFontFace = L"Microsoft YaHei UI";
static int    g_barFontSize = 15;
static int    g_barRadius = 14;
static int    g_barOpacity = 98;
static COLORREF g_barBg = RGB(28, 29, 34);
static COLORREF g_barFg = RGB(228, 231, 238);
static COLORREF g_barAccent = RGB(44, 102, 222);

// 录音电平（0..1，录音线程写、UI 线程读）
static std::atomic<float> g_level{0.0f};

// command / audio queues (worker <-> recorder / UI)
static std::mutex              g_mu;
static std::condition_variable g_cv;
static std::deque<int>         g_cmds;
static std::deque<std::vector<float>> g_audioQ;

// recorder state
static std::mutex              g_recMu;
static std::condition_variable g_recCv;
static bool g_recWant = false;
static bool g_recActive = false;

// recognizer (worker thread only)
static const SherpaOnnxOnlineRecognizer* g_recognizer = nullptr;
static const SherpaOnnxOnlineStream*     g_stream = nullptr;

// drag state (UI thread only)
static bool  g_dragging = false;
static POINT g_dragOffset = {0, 0};

// Win+H 拦截（WH_KEYBOARD_LL，仅当 config [general] intercept_win_h=1 时安装）
static HHOOK g_kbHook = nullptr;
static bool  g_swallowedWinH = false;

static LRESULT CALLBACK LowLevelKbProc(int nCode, WPARAM wp, LPARAM lp) {
    if (nCode == HC_ACTION && g_interceptWinH) {
        const KBDLLHOOKSTRUCT* k = (const KBDLLHOOKSTRUCT*)lp;
        {
            bool winDown = (GetAsyncKeyState(VK_LWIN) & 0x8000) != 0 || (GetAsyncKeyState(VK_RWIN) & 0x8000) != 0;
            if (wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN) {
                if (k->vkCode == 'H' && winDown) {
                    g_swallowedWinH = true;
                    if (g_hwnd) PostMessageW(g_hwnd, WM_APP_WINH, 0, 0);
                    return 1;   // 吃掉 Win+H，不让系统语音键入接管
                }
            } else if (wp == WM_KEYUP || wp == WM_SYSKEYUP) {
                if (g_swallowedWinH && (k->vkCode == 'H' || k->vkCode == VK_LWIN || k->vkCode == VK_RWIN)) {
                    if (k->vkCode == VK_LWIN || k->vkCode == VK_RWIN) g_swallowedWinH = false;
                    return 1;   // 吃掉配对的 H 抬起 / Win 抬起，避免开始菜单被激活
                }
            }
        }
    }
    return CallNextHookEx(nullptr, nCode, wp, lp);
}

static std::wstring FindSettingsExe() {
    std::wstring cands[3];
    cands[0] = g_exeDir + L"\\XuyuanIME-Settings.exe";
    cands[1] = g_exeDir + L"\\..\\XuyuanIME-Settings.exe";
    wchar_t la[MAX_PATH] = {0};
    GetEnvironmentVariableW(L"LOCALAPPDATA", la, MAX_PATH);
    cands[2] = std::wstring(la) + L"\\Programs\\XuyuanIME\\XuyuanIME-Settings.exe";
    for (const auto& c : cands)
        if (GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES) return c;
    return L"";
}

// ---------------------------------------------------------------- utils
static std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

static std::wstring Utf8ToWide(const char* p, int len = -1) {
    if (!p) return std::wstring();
    if (len < 0) len = (int)strlen(p);
    if (len == 0) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, p, len, nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, p, len, w.data(), n);
    return w;
}

static void TrimInPlace(std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) a++;
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) b--;
    s = s.substr(a, b - a);
}

static inline int S(int v) { return (int)(v * g_scale + 0.5f); }

static void Log(const wchar_t* fmt, ...) {
    wchar_t buf[2048];
    buf[0] = 0;
    va_list ap;
    va_start(ap, fmt);
    vswprintf(buf, 2047, fmt, ap);
    buf[2047] = 0;
    va_end(ap);
    SYSTEMTIME st;
    GetLocalTime(&st);
    std::string u = WideToUtf8(buf);
    FILE* f = _wfopen(g_logPath.c_str(), L"ab");
    if (f) {
        fprintf(f, "[%04d-%02d-%02d %02d:%02d:%02d] %s\n",
                st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, u.c_str());
        fclose(f);
    }
}

// ---------------------------------------------------------------- config
static std::wstring IniStr(const wchar_t* sec, const wchar_t* key, const wchar_t* def) {
    wchar_t buf[512];
    buf[0] = 0;
    GetPrivateProfileStringW(sec, key, def, buf, 511, g_iniPath.c_str());
    return std::wstring(buf);
}

static int IniInt(const wchar_t* sec, const wchar_t* key, int def) {
    return (int)GetPrivateProfileIntW(sec, key, def, g_iniPath.c_str());
}

static void IniWriteStr(const wchar_t* sec, const wchar_t* key, const wchar_t* val) {
    WritePrivateProfileStringW(sec, key, val, g_iniPath.c_str());
}

static void IniWriteInt(const wchar_t* sec, const wchar_t* key, int val) {
    wchar_t buf[32];
    swprintf(buf, 32, L"%d", val);
    WritePrivateProfileStringW(sec, key, buf, g_iniPath.c_str());
}

static void EnsureDefaultConfig() {
    if (GetFileAttributesW(g_iniPath.c_str()) != INVALID_FILE_ATTRIBUTES) return;
    IniWriteStr(L"general", L"point_hotkey", L"Ctrl+Alt+S");
    IniWriteStr(L"general", L"continuous_hotkey", L"Ctrl+Alt+C");
    IniWriteInt(L"general", L"threads", 2);
    IniWriteStr(L"general", L"paste_mode", L"sendinput");   // sendinput | clipboard
    IniWriteInt(L"general", L"append_space", 0);
    IniWriteInt(L"general", L"auto_punct", 1);             // 1 = 句末没标点时自动补「。」；0 = 关闭
    IniWriteStr(L"general", L"endpoint_silence", L"0.8"); // 持续监听：静音多少秒后自动断句
    IniWriteInt(L"general", L"input_device", -1);        // -1 = 系统默认录音设备；启动日志会列出可用索引
    IniWriteInt(L"general", L"intercept_win_h", 0);      // 1 = 拦截 Win+H 打开许愿语音条
    IniWriteStr(L"asr", L"model_dir", L"models\\sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30");
    IniWriteStr(L"asr", L"encoder", L"encoder.int8.onnx");
    IniWriteStr(L"asr", L"decoder", L"decoder.onnx");
    IniWriteStr(L"asr", L"joiner", L"joiner.int8.onnx");
    IniWriteStr(L"asr", L"tokens", L"tokens.txt");
    IniWriteStr(L"asr", L"decoding_method", L"greedy_search");
    IniWriteInt(L"asr", L"max_active_paths", 4);
    IniWriteStr(L"asr", L"provider", L"cpu");
    IniWriteStr(L"asr", L"rule3_min_utterance_length", L"15.0");
    IniWriteStr(L"ui", L"bar_font", L"Microsoft YaHei UI");
    IniWriteInt(L"ui", L"bar_font_size", 15);
    IniWriteInt(L"ui", L"bar_radius", 14);
    IniWriteInt(L"ui", L"bar_opacity", 98);
    IniWriteStr(L"ui", L"bar_bg", L"1C1D22");
    IniWriteStr(L"ui", L"bar_fg", L"E4E7EE");
    IniWriteStr(L"ui", L"bar_accent", L"2C66DE");
    IniWriteInt(L"window", L"x", -999999);
    IniWriteInt(L"window", L"y", -999999);
}

static COLORREF HexToColor(const std::wstring& hex, COLORREF def) {
    std::wstring t = hex;
    if (!t.empty() && t[0] == L'#') t.erase(0, 1);
    TrimInPlace(t);
    if (t.size() != 6) return def;
    for (wchar_t c : t) {
        bool ok = (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f') || (c >= L'A' && c <= L'F');
        if (!ok) return def;
    }
    unsigned int v = (unsigned int)wcstoul(t.c_str(), nullptr, 16);
    return RGB((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
}

// model_dir 解析：相对路径 → exeDir\model_dir；绝对路径原样
static std::wstring ModelDirFull() {
    std::wstring d = g_modelDirRel;
    TrimInPlace(d);
    while (!d.empty() && (d.back() == L'\\' || d.back() == L'/')) d.pop_back();
    bool absolute = (d.size() >= 2 && d[1] == L':') || (!d.empty() && (d[0] == L'\\' || d[0] == L'/'));
    if (absolute) return d;
    return g_exeDir + L"\\" + d;
}

static bool ParseHotkey(const std::wstring& spec, UINT& mods, UINT& vk) {
    mods = 0;
    vk = 0;
    std::wstring s = spec;
    TrimInPlace(s);
    size_t start = 0;
    while (start <= s.size()) {
        size_t pos = s.find(L'+', start);
        std::wstring tok = (pos == std::wstring::npos) ? s.substr(start) : s.substr(start, pos - start);
        TrimInPlace(tok);
        std::wstring up;
        for (wchar_t c : tok) up.push_back((wchar_t)towupper(c));
        if (up == L"CTRL" || up == L"CONTROL") mods |= MOD_CONTROL;
        else if (up == L"ALT") mods |= MOD_ALT;
        else if (up == L"SHIFT") mods |= MOD_SHIFT;
        else if (up == L"WIN") mods |= MOD_WIN;
        else if (up == L"SPACE") vk = VK_SPACE;
        else if (up.size() == 1) vk = (UINT)up[0];
        else if (up.size() >= 2 && up[0] == L'F') {
            int n = _wtoi(up.c_str() + 1);
            if (n >= 1 && n <= 24) vk = VK_F1 + (UINT)(n - 1);
        }
        if (pos == std::wstring::npos) break;
        start = pos + 1;
    }
    return vk != 0;
}

// ---------------------------------------------------------------- recorder thread
static void FlushAudioQueue() {
    std::lock_guard<std::mutex> l(g_mu);
    g_audioQ.clear();
}

static void RecorderStart() {
    {
        std::lock_guard<std::mutex> l(g_recMu);
        g_recWant = true;
    }
    g_recCv.notify_one();
}

static void RecorderStop() {
    {
        std::lock_guard<std::mutex> l(g_recMu);
        g_recWant = false;
    }
    // 等录音线程真正停掉（最多 ~400ms），避免上一句的尾巴混进下一句
    for (int i = 0; i < 40; i++) {
        bool active;
        {
            std::lock_guard<std::mutex> l(g_recMu);
            active = g_recActive;
        }
        if (!active) break;
        Sleep(10);
    }
    FlushAudioQueue();
}

static void RecorderThread() {
    const int BUF_SAMPLES = 960;  // 60ms @16k
    const int NBUF = 4;

    for (;;) {
        {
            std::unique_lock<std::mutex> lk(g_recMu);
            g_recCv.wait(lk, [] { return g_recWant || g_quit.load(); });
            if (g_quit.load()) break;
        }

        WAVEFORMATEX wfx;
        memset(&wfx, 0, sizeof(wfx));
        wfx.wFormatTag = WAVE_FORMAT_PCM;
        wfx.nChannels = 1;
        wfx.nSamplesPerSec = 16000;
        wfx.wBitsPerSample = 16;
        wfx.nBlockAlign = 2;
        wfx.nAvgBytesPerSec = 32000;
        wfx.cbSize = 0;

        HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        HWAVEIN hwi = nullptr;
        UINT devId = (g_inputDevice < 0) ? (UINT)WAVE_MAPPER : (UINT)g_inputDevice;
        MMRESULT mr = waveInOpen(&hwi, devId, &wfx, (DWORD_PTR)ev, 0, CALLBACK_EVENT);
        if (mr != MMSYSERR_NOERROR || !hwi) {
            Log(L"waveInOpen failed: %u", (unsigned)mr);
            {
                std::lock_guard<std::mutex> l(g_uiMu);
                g_errorText = L"无法打开麦克风（无录音设备或被占用）";
            }
            if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
            if (ev) CloseHandle(ev);
            {
                std::lock_guard<std::mutex> l(g_recMu);
                g_recWant = false;
                g_recActive = false;
            }
            continue;
        }

        std::vector<WAVEHDR> hdrs(NBUF);
        std::vector<std::vector<short>> bufs(NBUF, std::vector<short>(BUF_SAMPLES));
        for (int i = 0; i < NBUF; i++) {
            memset(&hdrs[i], 0, sizeof(WAVEHDR));
            hdrs[i].lpData = (LPSTR)bufs[i].data();
            hdrs[i].dwBufferLength = (DWORD)(BUF_SAMPLES * 2);
            waveInPrepareHeader(hwi, &hdrs[i], sizeof(WAVEHDR));
            waveInAddBuffer(hwi, &hdrs[i], sizeof(WAVEHDR));
        }

        {
            std::lock_guard<std::mutex> l(g_recMu);
            g_recActive = true;
        }
        // 清除“麦克风不可用”类错误
        {
            std::lock_guard<std::mutex> l(g_uiMu);
            if (g_errorText.find(L"麦克风") != std::wstring::npos) g_errorText.clear();
        }

        waveInStart(hwi);

        bool running = true;
        while (running) {
            {
                std::lock_guard<std::mutex> l(g_recMu);
                if (!g_recWant) running = false;
            }
            if (!running) break;

            DWORD w = WaitForSingleObject(ev, 30);
            if (w == WAIT_OBJECT_0) {
                for (int i = 0; i < NBUF; i++) {
                    WAVEHDR& h = hdrs[i];
                    if ((h.dwFlags & WHDR_DONE) && h.dwBytesRecorded > 0) {
                        int n = (int)(h.dwBytesRecorded / 2);
                        std::vector<float> f((size_t)n);
                        const short* p = (const short*)h.lpData;
                        float sum = 0.0f;
                        for (int k = 0; k < n; k++) {
                            f[(size_t)k] = (float)p[k] / 32768.0f;
                            sum += f[(size_t)k] * f[(size_t)k];
                        }
                        // 录音电平：RMS → 0..1（平滑），驱动语音条电平条
                        {
                            float rms = (n > 0) ? sqrtf(sum / (float)n) : 0.0f;
                            float lv = std::min(1.0f, rms * 12.0f);
                            float prev = g_level.load();
                            g_level.store(prev * 0.55f + lv * 0.45f);
                            if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
                        }
                        {
                            std::lock_guard<std::mutex> l(g_mu);
                            if (g_audioQ.size() < 64) g_audioQ.push_back(std::move(f));
                        }
                        g_cv.notify_one();
                        h.dwFlags &= ~WHDR_DONE;
                        h.dwBytesRecorded = 0;
                        waveInAddBuffer(hwi, &h, sizeof(WAVEHDR));
                    }
                }
            }
        }

        waveInStop(hwi);
        waveInReset(hwi);
        for (int i = 0; i < NBUF; i++) waveInUnprepareHeader(hwi, &hdrs[i], sizeof(WAVEHDR));
        waveInClose(hwi);
        if (ev) CloseHandle(ev);
        g_level.store(0.0f);
        {
            std::lock_guard<std::mutex> l(g_recMu);
            g_recActive = false;
            if (g_recWant) g_recWant = false;
        }
    }
}

// ---------------------------------------------------------------- text output
// 热词表按「修改时间 + 大小」缓存：文件没变就不重复读盘，改完保存立即生效
static uint64_t  g_hwStamp = 0;
static std::vector<std::pair<std::wstring, std::wstring>> g_hwPairs;

static uint64_t HotwordsFileStamp() {
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(g_hotwordsPath.c_str(), GetFileExInfoStandard, &fad)) return 0;
    uint64_t t = ((uint64_t)fad.ftLastWriteTime.dwHighDateTime << 32) | fad.ftLastWriteTime.dwLowDateTime;
    uint64_t sz = ((uint64_t)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
    return t ^ (sz + 0x9E3779B97F4A7C15ULL);
}

static void ReloadHotwords() {
    g_hwPairs.clear();
    HANDLE hf = CreateFileW(g_hotwordsPath.c_str(), GENERIC_READ,
                            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hf == INVALID_HANDLE_VALUE) return;
    DWORD sz = GetFileSize(hf, nullptr);
    if (sz == INVALID_FILE_SIZE || sz > 1024 * 1024) {
        CloseHandle(hf);
        return;
    }
    std::string data(sz, '\0');
    DWORD got = 0;
    ReadFile(hf, data.data(), sz, &got, nullptr);
    CloseHandle(hf);
    data.resize(got);
    if (data.size() >= 3 && (unsigned char)data[0] == 0xEF && (unsigned char)data[1] == 0xBB &&
        (unsigned char)data[2] == 0xBF) {
        data.erase(0, 3);
    }
    std::wstring w = Utf8ToWide(data.data(), (int)data.size());
    size_t pos = 0;
    while (pos <= w.size()) {
        size_t nl = w.find(L'\n', pos);
        std::wstring line = (nl == std::wstring::npos) ? w.substr(pos) : w.substr(pos, nl - pos);
        pos = (nl == std::wstring::npos) ? w.size() + 1 : nl + 1;
        TrimInPlace(line);
        if (line.empty() || line[0] == L'#') continue;
        size_t arrow = line.find(L"=>");
        if (arrow == std::wstring::npos) continue;
        std::wstring from = line.substr(0, arrow);
        std::wstring to = line.substr(arrow + 2);
        TrimInPlace(from);
        TrimInPlace(to);
        if (!from.empty()) g_hwPairs.emplace_back(std::move(from), std::move(to));
    }
}

static std::wstring ApplyHotwords(std::wstring text) {
    uint64_t st = HotwordsFileStamp();
    if (st != g_hwStamp) {
        g_hwStamp = st;
        ReloadHotwords();
    }
    for (const auto& kv : g_hwPairs) {
        size_t p = 0;
        while ((p = text.find(kv.first, p)) != std::wstring::npos) {
            text.replace(p, kv.first.size(), kv.second);
            p += kv.second.size();
        }
    }
    return text;
}

static void SendKeyTap(WORD vk) {
    INPUT in[2];
    memset(in, 0, sizeof(in));
    in[0].type = INPUT_KEYBOARD;
    in[0].ki.wVk = vk;
    in[1].type = INPUT_KEYBOARD;
    in[1].ki.wVk = vk;
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
}

static void SendUnicodeText(const std::wstring& s) {
    size_t i = 0;
    while (i < s.size()) {
        std::vector<INPUT> in;
        in.reserve(256);
        while (i < s.size() && in.size() < 240) {
            wchar_t ch = s[i++];
            if (ch == L'\r') continue;
            if (ch == L'\n') {
                INPUT a;
                memset(&a, 0, sizeof(a));
                a.type = INPUT_KEYBOARD;
                a.ki.wVk = VK_RETURN;
                in.push_back(a);
                a.ki.dwFlags = KEYEVENTF_KEYUP;
                in.push_back(a);
                continue;
            }
            INPUT a;
            memset(&a, 0, sizeof(a));
            a.type = INPUT_KEYBOARD;
            a.ki.wVk = 0;
            a.ki.wScan = (WORD)ch;
            a.ki.dwFlags = KEYEVENTF_UNICODE;
            in.push_back(a);
            a.ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
            in.push_back(a);
        }
        if (!in.empty()) SendInput((UINT)in.size(), in.data(), sizeof(INPUT));
        Sleep(5);
    }
}

static void SendViaClipboard(const std::wstring& s) {
    for (int retry = 0; retry < 5; retry++) {
        if (OpenClipboard(nullptr)) {
            EmptyClipboard();
            size_t bytes = (s.size() + 1) * sizeof(wchar_t);
            HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, bytes);
            if (h) {
                void* p = GlobalLock(h);
                if (p) {
                    memcpy(p, s.c_str(), bytes);
                    GlobalUnlock(h);
                    SetClipboardData(CF_UNICODETEXT, h);
                } else {
                    GlobalFree(h);
                }
            }
            CloseClipboard();
            break;
        }
        Sleep(10);
    }
    // Ctrl+V
    INPUT in[4];
    memset(in, 0, sizeof(in));
    in[0].type = INPUT_KEYBOARD;
    in[0].ki.wVk = VK_CONTROL;
    in[1].type = INPUT_KEYBOARD;
    in[1].ki.wVk = 'V';
    in[2].type = INPUT_KEYBOARD;
    in[2].ki.wVk = 'V';
    in[2].ki.dwFlags = KEYEVENTF_KEYUP;
    in[3].type = INPUT_KEYBOARD;
    in[3].ki.wVk = VK_CONTROL;
    in[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, in, sizeof(INPUT));
}

static bool EndsWithSentencePunct(const std::wstring& s) {
    if (s.empty()) return true;
    static const wchar_t* kEnds = L"。！？!?…，,、；;：:.";
    return wcschr(kEnds, s.back()) != nullptr;
}

static void EmitText(std::wstring text) {
    TrimInPlace(text);
    if (text.empty()) return;
    text = ApplyHotwords(text);
    if (g_autoPunct && !EndsWithSentencePunct(text)) text += L'。';
    if (g_appendSpace) text += L' ';
    Log(L"EMIT: %s", text.c_str());
    if (g_clipboardMode) {
        SendViaClipboard(text);
    } else {
        SendUnicodeText(text);
    }
}

// ---------------------------------------------------------------- recognizer (worker thread)
static std::wstring GetStreamText() {
    std::wstring out;
    if (!g_recognizer || !g_stream) return out;
    const SherpaOnnxOnlineRecognizerResult* r = SherpaOnnxGetOnlineStreamResult(g_recognizer, g_stream);
    if (r) {
        if (r->text && r->text[0]) out = Utf8ToWide(r->text);
        SherpaOnnxDestroyOnlineRecognizerResult(r);
    }
    return out;
}

static void UpdatePartial(const std::wstring& t) {
    bool changed = false;
    {
        std::lock_guard<std::mutex> l(g_uiMu);
        if (g_partial != t) {
            g_partial = t;
            changed = true;
        }
    }
    if (changed && g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void SetState(int s) {
    g_state.store(s);
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void FlushDecoder() {
    if (!g_recognizer || !g_stream) return;
    std::vector<float> pad(16000 * 66 / 100, 0.0f);  // 0.66s 尾静音
    SherpaOnnxOnlineStreamAcceptWaveform(g_stream, 16000, pad.data(), (int32_t)pad.size());
    while (SherpaOnnxIsOnlineStreamReady(g_recognizer, g_stream)) {
        SherpaOnnxDecodeOnlineStream(g_recognizer, g_stream);
    }
}

static bool InitRecognizer() {
    std::wstring dir = ModelDirFull() + L"\\";
    std::wstring wenc = dir + g_encName;
    std::wstring wdec = dir + g_decName;
    std::wstring wjoi = dir + g_joiName;
    std::wstring wtok = dir + g_tokName;
    if (GetFileAttributesW(wenc.c_str()) == INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW(wdec.c_str()) == INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW(wjoi.c_str()) == INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW(wtok.c_str()) == INVALID_FILE_ATTRIBUTES) {
        Log(L"model files missing under %s", dir.c_str());
        return false;
    }
    std::string enc = WideToUtf8(wenc);
    std::string dec = WideToUtf8(wdec);
    std::string joi = WideToUtf8(wjoi);
    std::string tok = WideToUtf8(wtok);
    std::string dm = WideToUtf8(g_decodingMethod);
    std::string pv = WideToUtf8(g_provider);

    SherpaOnnxOnlineRecognizerConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.feat_config.sample_rate = 16000;
    cfg.feat_config.feature_dim = 80;
    cfg.model_config.transducer.encoder = enc.c_str();
    cfg.model_config.transducer.decoder = dec.c_str();
    cfg.model_config.transducer.joiner = joi.c_str();
    cfg.model_config.tokens = tok.c_str();
    cfg.model_config.num_threads = g_threads;
    cfg.model_config.provider = pv.c_str();
    cfg.model_config.debug = 0;
    cfg.decoding_method = dm.c_str();
    cfg.max_active_paths = g_maxActivePaths;
    cfg.enable_endpoint = 1;
    cfg.rule1_min_trailing_silence = g_endpointSilence;
    cfg.rule2_min_trailing_silence = g_endpointSilence + 0.2f;
    cfg.rule3_min_utterance_length = g_rule3;
    Log(L"ASR init dir=%s decode=%s paths=%d provider=%s threads=%d rule3=%.1f",
        dir.c_str(), g_decodingMethod.c_str(), g_maxActivePaths, g_provider.c_str(), g_threads, (double)g_rule3);

    g_recognizer = SherpaOnnxCreateOnlineRecognizer(&cfg);
    if (!g_recognizer) {
        Log(L"SherpaOnnxCreateOnlineRecognizer returned null");
        return false;
    }
    g_stream = SherpaOnnxCreateOnlineStream(g_recognizer);
    if (!g_stream) {
        SherpaOnnxDestroyOnlineRecognizer(g_recognizer);
        g_recognizer = nullptr;
        return false;
    }
    return true;
}

static void HandleAudio(const std::vector<float>& chunk) {
    int st = g_state.load();
    if (st != ST_POINT && st != ST_CONT) return;
    if (!g_recognizer || !g_stream) return;

    SherpaOnnxOnlineStreamAcceptWaveform(g_stream, 16000, chunk.data(), (int32_t)chunk.size());
    while (SherpaOnnxIsOnlineStreamReady(g_recognizer, g_stream)) {
        SherpaOnnxDecodeOnlineStream(g_recognizer, g_stream);
    }
    std::wstring t = GetStreamText();
    UpdatePartial(t);
    if (st == ST_CONT && SherpaOnnxOnlineStreamIsEndpoint(g_recognizer, g_stream)) {
        if (!t.empty()) EmitText(t);
        SherpaOnnxOnlineStreamReset(g_recognizer, g_stream);
        UpdatePartial(L"");
    }
}

static void HandleCmd(int cmd) {
    if (!g_recognizer || !g_stream) return;

    if (cmd == CMD_POINT_START) {
        if (g_state.load() == ST_CONT) {
            // 从持续监听切到点按：先把当前未上屏的文本收尾
            RecorderStop();
            FlushDecoder();
            std::wstring t = GetStreamText();
            SherpaOnnxOnlineStreamReset(g_recognizer, g_stream);
            UpdatePartial(L"");
            EmitText(t);
        }
        if (g_state.load() == ST_POINT) return;
        FlushAudioQueue();
        SherpaOnnxOnlineStreamReset(g_recognizer, g_stream);
        UpdatePartial(L"");
        SetState(ST_POINT);
        RecorderStart();
    } else if (cmd == CMD_POINT_STOP) {
        if (g_state.load() != ST_POINT) return;
        RecorderStop();
        SetState(ST_BUSY);
        FlushDecoder();
        std::wstring t = GetStreamText();
        SherpaOnnxOnlineStreamReset(g_recognizer, g_stream);
        UpdatePartial(L"");
        SetState(ST_IDLE);
        EmitText(t);
    } else if (cmd == CMD_CONT_START) {
        if (g_state.load() == ST_POINT) {
            RecorderStop();
            FlushDecoder();
            std::wstring t = GetStreamText();
            SherpaOnnxOnlineStreamReset(g_recognizer, g_stream);
            UpdatePartial(L"");
            EmitText(t);
        }
        if (g_state.load() == ST_CONT) return;
        FlushAudioQueue();
        SherpaOnnxOnlineStreamReset(g_recognizer, g_stream);
        UpdatePartial(L"");
        SetState(ST_CONT);
        RecorderStart();
    } else if (cmd == CMD_CONT_STOP) {
        if (g_state.load() != ST_CONT) return;
        RecorderStop();
        SetState(ST_BUSY);
        FlushDecoder();
        std::wstring t = GetStreamText();
        SherpaOnnxOnlineStreamReset(g_recognizer, g_stream);
        UpdatePartial(L"");
        SetState(ST_IDLE);
        EmitText(t);
    }
}

static void WorkerThread() {
    if (!InitRecognizer()) {
        {
            std::lock_guard<std::mutex> l(g_uiMu);
            g_errorText = L"语音模型加载失败（检查 models 目录）";
        }
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    g_modelReady.store(true);
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);

    for (;;) {
        int cmd = 0;
        std::vector<float> chunk;
        {
            std::unique_lock<std::mutex> lk(g_mu);
            g_cv.wait(lk, [] { return !g_cmds.empty() || !g_audioQ.empty(); });
            if (!g_cmds.empty()) {
                cmd = g_cmds.front();
                g_cmds.pop_front();
            } else {
                chunk = std::move(g_audioQ.front());
                g_audioQ.pop_front();
            }
        }
        if (cmd) HandleCmd(cmd);
        else if (!chunk.empty()) HandleAudio(chunk);
    }
}

static void PostCmd(int c) {
    {
        std::lock_guard<std::mutex> l(g_mu);
        g_cmds.push_back(c);
    }
    g_cv.notify_one();
}

// ---------------------------------------------------------------- UI helpers
static RECT BtnPointRect() { return RECT{S(238), S(12), S(350), S(48)}; }
static RECT BtnContRect()  { return RECT{S(358), S(12), S(476), S(48)}; }
static RECT BtnCloseRect() { return RECT{S(486), S(16), S(516), S(44)}; }

static void TogglePoint() {
    int st = g_state.load();
    if (!g_modelReady.load()) return;
    if (st == ST_POINT) PostCmd(CMD_POINT_STOP);
    else if (st == ST_IDLE || st == ST_CONT) PostCmd(CMD_POINT_START);
}

static void ToggleCont() {
    int st = g_state.load();
    if (!g_modelReady.load()) return;
    if (st == ST_CONT) PostCmd(CMD_CONT_STOP);
    else if (st == ST_IDLE || st == ST_POINT) PostCmd(CMD_CONT_START);
}

static std::wstring GetStatusText() {
    std::lock_guard<std::mutex> l(g_uiMu);
    if (!g_errorText.empty()) return g_errorText;
    if (!g_modelReady.load()) return L"正在加载语音模型…";
    int st = g_state.load();
    if (st == ST_POINT) {
        if (!g_partial.empty()) return L"正在听… " + g_partial;
        return L"正在听… 再按一次结束";
    }
    if (st == ST_CONT) {
        if (!g_partial.empty()) return g_partial;
        return L"持续监听中 · 停顿自动上屏";
    }
    if (st == ST_BUSY) return L"识别中…";
    if (!g_partial.empty()) return g_partial;
    return L"待机 · " + g_hotkeyPointStr + L" 说一句";
}

static void DrawButton(HDC dc, const RECT& r, const wchar_t* text, COLORREF bg, COLORREF fg) {
    HBRUSH b = CreateSolidBrush(bg);
    HPEN p = CreatePen(PS_SOLID, 1, bg);
    HGDIOBJ ob = SelectObject(dc, b);
    HGDIOBJ op = SelectObject(dc, p);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, S(10), S(10));
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(b);
    DeleteObject(p);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, fg);
    SelectObject(dc, g_fontBold);
    RECT t = r;
    DrawTextW(dc, text, -1, &t, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS);
}

static void PaintBar(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    if (w <= 0 || h <= 0) {
        EndPaint(hwnd, &ps);
        return;
    }

    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    HBRUSH bg = CreateSolidBrush(g_barBg);
    FillRect(mem, &rc, bg);
    DeleteObject(bg);

    int st = g_state.load();
    COLORREF dotC = RGB(110, 118, 132);
    if (!g_modelReady.load()) dotC = RGB(229, 185, 60);
    else if (st == ST_POINT) dotC = RGB(224, 83, 61);
    else if (st == ST_CONT) dotC = RGB(60, 203, 127);
    else if (st == ST_BUSY) dotC = RGB(229, 185, 60);
    {
        HBRUSH db = CreateSolidBrush(dotC);
        HPEN dp = CreatePen(PS_SOLID, 1, dotC);
        HGDIOBJ ob = SelectObject(mem, db);
        HGDIOBJ op = SelectObject(mem, dp);
        Ellipse(mem, S(16), S(24), S(28), S(36));
        SelectObject(mem, ob);
        SelectObject(mem, op);
        DeleteObject(db);
        DeleteObject(dp);
    }

    SetBkMode(mem, TRANSPARENT);
    SetTextColor(mem, g_barFg);
    SelectObject(mem, g_font);
    std::wstring status = GetStatusText();
    bool active = (st == ST_POINT || st == ST_CONT);
    RECT tr = {S(36), S(0), S(230), active ? h - S(8) : h};
    DrawTextW(mem, status.c_str(), -1, &tr,
              DT_SINGLELINE | (active ? DT_VCENTER : DT_VCENTER) | DT_END_ELLIPSIS | DT_LEFT);

    // 录音电平条（活跃时显示在状态文字下方）
    if (active) {
        float lv = g_level.load();
        if (lv < 0.0f) lv = 0.0f;
        if (lv > 1.0f) lv = 1.0f;
        RECT lb = {S(36), S(47), S(230), S(51)};
        HBRUSH tb = CreateSolidBrush(RGB(GetRValue(g_barBg) / 2 + 40, GetGValue(g_barBg) / 2 + 40, GetBValue(g_barBg) / 2 + 40));
        FillRect(mem, &lb, tb);
        DeleteObject(tb);
        int fillW = (int)((lb.right - lb.left) * lv);
        if (fillW > 0) {
            RECT lf = {lb.left, lb.top, lb.left + fillW, lb.bottom};
            HBRUSH fb = CreateSolidBrush(st == ST_POINT ? RGB(224, 83, 61) : RGB(60, 203, 127));
            FillRect(mem, &lf, fb);
            DeleteObject(fb);
        }
    }
    SetTextColor(mem, RGB(150, 156, 168));

    // 点按按钮
    {
        bool rec = (st == ST_POINT);
        DrawButton(mem, BtnPointRect(), rec ? L"停止并上屏" : L"点按说话",
                   rec ? RGB(205, 64, 52) : g_barAccent, RGB(255, 255, 255));
    }
    // 持续监听按钮
    {
        bool on = (st == ST_CONT);
        DrawButton(mem, BtnContRect(), on ? L"监听中 ●" : L"持续监听",
                   on ? RGB(24, 140, 86) : RGB(58, 62, 72), RGB(255, 255, 255));
    }
    // 关闭按钮
    {
        SetTextColor(mem, RGB(150, 156, 168));
        SelectObject(mem, g_fontBold);
        RECT cr = BtnCloseRect();
        DrawTextW(mem, L"×", -1, &cr, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    }

    BitBlt(dc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

// ---------------------------------------------------------------- tray
static void AddTrayIcon(HWND hwnd) {
    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_TRAYICON;
    nid.hIcon = g_icon ? g_icon : LoadIconW(nullptr, IDI_APPLICATION);
    lstrcpynW(nid.szTip, L"许愿输入法 · 语音输入", 128);
    Shell_NotifyIconW(NIM_ADD, &nid);
}

static void RemoveTrayIcon(HWND hwnd) {
    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
}

static void ShowTrayMenu(HWND hwnd) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, 1, L"显示语音条");
    AppendMenuW(menu, MF_STRING, 11, L"显示/隐藏状态栏");
    AppendMenuW(menu, MF_STRING, 10, L"打开设置…");
    AppendMenuW(menu, MF_STRING, 2, L"打开数据文件夹");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 3, L"退出许愿输入法");
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

// ---------------------------------------------------------------- 状态栏（输入法界面）
// 置顶小工具条：中/英、中文标点/英文标点、设置入口；左键点击切换，右键菜单，可拖动。
// 与 TSF 输入法 DLL 通过 %APPDATA%\XuyuanIME\settings.ini 的 [general] chinese / punct_cn 共享状态。
static const wchar_t* kStatusClass = L"XuyuanIME_StatusBar";
static const UINT WM_SB_TICK = WM_APP + 31;
enum { SB_M_SETTINGS = 401, SB_M_CN = 402, SB_M_PUNCT = 403, SB_M_HIDE = 404, SB_M_ABOUT = 405, SB_M_SYM = 500 };

static HWND  g_sb = nullptr;
static HFONT g_sbfont = nullptr;
static bool  g_sbChinese = true;
static bool  g_sbPunct = true;
static bool  g_sbDown = false, g_sbMoved = false;
static int   g_sbDownCell = -1;
static POINT g_sbDragOff = {0, 0};
static POINT g_sbDownPos = {0, 0};
static const wchar_t* kSbSyms[] = {
    L"，", L"。", L"？", L"！", L"、", L"；", L"：", L"“”", L"‘’", L"（）", L"《》", L"【】",
    L"……", L"——", L"￥", L"·", L"😀", L"👍", L"❤️", L"🎉"
};

static std::wstring AppSettingsIni() {
    wchar_t ad[MAX_PATH] = {0};
    GetEnvironmentVariableW(L"APPDATA", ad, MAX_PATH);
    std::wstring dir = std::wstring(ad) + L"\\XuyuanIME";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\settings.ini";
}
static void SbLoadState() {
    std::wstring p = AppSettingsIni();
    g_sbChinese = GetPrivateProfileIntW(L"general", L"chinese", 1, p.c_str()) != 0;
    g_sbPunct   = GetPrivateProfileIntW(L"general", L"punct_cn", 1, p.c_str()) != 0;
}
static void SbSaveState() {
    std::wstring p = AppSettingsIni();
    WritePrivateProfileStringW(L"general", L"chinese", g_sbChinese ? L"1" : L"0", p.c_str());
    WritePrivateProfileStringW(L"general", L"punct_cn", g_sbPunct ? L"1" : L"0", p.c_str());
}
static void SbOpenSettings() {
    std::wstring setExe = FindSettingsExe();
    if (!setExe.empty()) ShellExecuteW(nullptr, L"open", setExe.c_str(), nullptr, g_exeDir.c_str(), SW_SHOWNORMAL);
    else MessageBoxW(g_sb, L"没找到 XuyuanIME-Settings.exe。\n请确认完整包已解压（设置程序与语音条在同一安装目录）。",
                     kAppTitle, MB_OK | MB_ICONINFORMATION);
}
static RECT SbCellRect(int i) {
    int w = S(132), h = S(30);
    int edges[4] = {0, S(46), S(92), w};
    return RECT{edges[i], 0, edges[i + 1], h};
}

static void SbPaint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);
    HBRUSH bg = CreateSolidBrush(RGB(246, 247, 249));
    FillRect(mem, &rc, bg);
    DeleteObject(bg);
    HPEN sepPen = CreatePen(PS_SOLID, 1, RGB(214, 218, 224));
    HGDIOBJ oldPen = SelectObject(mem, sepPen);
    for (int i = 1; i < 3; ++i) {
        int x = SbCellRect(i).left;
        MoveToEx(mem, x, S(6), nullptr);
        LineTo(mem, x, S(30) - S(6));
    }
    SelectObject(mem, oldPen);
    DeleteObject(sepPen);

    HFONT oldFont = (HFONT)SelectObject(mem, g_sbfont ? g_sbfont : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(mem, TRANSPARENT);
    const wchar_t* labels[3] = { g_sbChinese ? L"中" : L"英", g_sbPunct ? L"。，" : L",.", L"设置" };
    COLORREF cols[3] = {
        g_sbChinese ? g_barAccent : RGB(142, 148, 160),
        g_sbPunct ? g_barAccent : RGB(142, 148, 160),
        RGB(31, 35, 41)
    };
    for (int i = 0; i < 3; ++i) {
        RECT r = SbCellRect(i);
        SetTextColor(mem, cols[i]);
        DrawTextW(mem, labels[i], -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldFont);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

static void SbShowMenu(HWND hwnd) {
    SbLoadState();
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, SB_M_SETTINGS, L"设置中心…");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (g_sbChinese ? MF_CHECKED : 0), SB_M_CN, L"中文输入");
    AppendMenuW(menu, MF_STRING | (g_sbPunct ? MF_CHECKED : 0), SB_M_PUNCT, L"中文标点（，。）");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    HMENU sym = CreatePopupMenu();
    int nSym = (int)(sizeof(kSbSyms) / sizeof(kSbSyms[0]));
    for (int i = 0; i < nSym; ++i) AppendMenuW(sym, MF_STRING, SB_M_SYM + i, kSbSyms[i]);
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)sym, L"符号输入");
    AppendMenuW(menu, MF_STRING, SB_M_HIDE, L"隐藏状态栏");
    AppendMenuW(menu, MF_STRING, SB_M_ABOUT, L"关于许愿输入法");
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

static LRESULT CALLBACK SbWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT:
            SbPaint(hwnd);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_TIMER:
            if (wp == WM_SB_TICK) {
                bool a = g_sbChinese, b = g_sbPunct;
                SbLoadState();
                if (a != g_sbChinese || b != g_sbPunct) InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONDOWN: {
            POINT pt{(short)LOWORD(lp), (short)HIWORD(lp)};
            g_sbDownCell = -1;
            for (int i = 0; i < 3; ++i) {
                RECT r = SbCellRect(i);
                if (PtInRect(&r, pt)) g_sbDownCell = i;
            }
            RECT wr;
            GetWindowRect(hwnd, &wr);
            POINT cur;
            GetCursorPos(&cur);
            g_sbDragOff.x = cur.x - wr.left;
            g_sbDragOff.y = cur.y - wr.top;
            g_sbDown = true;
            g_sbMoved = false;
            g_sbDownPos = cur;
            SetCapture(hwnd);
            return 0;
        }
        case WM_MOUSEMOVE:
            if (g_sbDown) {
                POINT cur;
                GetCursorPos(&cur);
                if (!g_sbMoved && (abs(cur.x - g_sbDownPos.x) > 4 || abs(cur.y - g_sbDownPos.y) > 4)) g_sbMoved = true;
                if (g_sbMoved)
                    SetWindowPos(hwnd, HWND_TOPMOST, cur.x - g_sbDragOff.x, cur.y - g_sbDragOff.y, 0, 0,
                                 SWP_NOSIZE | SWP_NOACTIVATE);
            }
            return 0;
        case WM_LBUTTONUP:
            if (g_sbDown) {
                g_sbDown = false;
                ReleaseCapture();
                if (g_sbMoved) {
                    RECT wr;
                    GetWindowRect(hwnd, &wr);
                    IniWriteInt(L"statusbar", L"x", wr.left);
                    IniWriteInt(L"statusbar", L"y", wr.top);
                } else if (g_sbDownCell == 0) {
                    g_sbChinese = !g_sbChinese;
                    SbSaveState();
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (g_sbDownCell == 1) {
                    g_sbPunct = !g_sbPunct;
                    SbSaveState();
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (g_sbDownCell == 2) {
                    SbOpenSettings();
                }
                g_sbDownCell = -1;
            }
            return 0;
        case WM_RBUTTONUP:
            SbShowMenu(hwnd);
            return 0;
        case WM_COMMAND: {
            int id = LOWORD(wp);
            int nSym = (int)(sizeof(kSbSyms) / sizeof(kSbSyms[0]));
            if (id == SB_M_SETTINGS) {
                SbOpenSettings();
            } else if (id == SB_M_CN) {
                g_sbChinese = !g_sbChinese;
                SbSaveState();
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (id == SB_M_PUNCT) {
                g_sbPunct = !g_sbPunct;
                SbSaveState();
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (id == SB_M_HIDE) {
                IniWriteInt(L"statusbar", L"visible", 0);
                ShowWindow(hwnd, SW_HIDE);
            } else if (id == SB_M_ABOUT) {
                MessageBoxW(hwnd,
                            L"许愿输入法 XuyuanIME  v3.0.0\n"
                            L"全自研 · 纯本地离线的 Windows 拼音 + 语音输入法\n\n"
                            L"开源仓库：https://github.com/HongJintao/VoiceIME",
                            L"关于许愿输入法", MB_OK | MB_ICONINFORMATION);
            } else if (id >= SB_M_SYM && id < SB_M_SYM + nSym) {
                SendUnicodeText(kSbSyms[id - SB_M_SYM]);
            }
            return 0;
        }
        case WM_DESTROY:
            KillTimer(hwnd, WM_SB_TICK);
            if (g_sbfont) { DeleteObject(g_sbfont); g_sbfont = nullptr; }
            g_sb = nullptr;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void CreateStatusBar(HINSTANCE hInst) {
    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = SbWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kStatusClass;
    RegisterClassW(&wc);

    g_sbfont = CreateFontW(-S(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                           DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
    SbLoadState();
    int w = S(132), h = S(30);
    int x = IniInt(L"statusbar", L"x", -999999);
    int y = IniInt(L"statusbar", L"y", -999999);
    bool posOk = false;
    if (x != -999999 && y != -999999) {
        POINT c = {x + w / 2, y + h / 2};
        posOk = MonitorFromPoint(c, MONITOR_DEFAULTTONULL) != nullptr;
    }
    if (!posOk) {
        RECT wa;
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        x = wa.right - w - S(10);
        y = wa.bottom - h - S(10);
    }
    g_sb = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kStatusClass, L"许愿输入法状态栏",
                           WS_POPUP, x, y, w, h, nullptr, nullptr, hInst, nullptr);
    if (!g_sb) return;
    int r = S(8);
    SetWindowRgn(g_sb, CreateRoundRectRgn(0, 0, w + 1, h + 1, r, r), TRUE);
    SetTimer(g_sb, WM_SB_TICK, 400, nullptr);
    if (IniInt(L"statusbar", L"visible", 1)) ShowWindow(g_sb, SW_SHOWNOACTIVATE);
    Log(L"statusbar created visible=%d cn=%d punct=%d", IniInt(L"statusbar", L"visible", 1), (int)g_sbChinese, (int)g_sbPunct);
}

// ---------------------------------------------------------------- window proc
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (g_wmTaskbarCreated && msg == g_wmTaskbarCreated) {
        AddTrayIcon(hwnd);
        return 0;
    }
    switch (msg) {
        case WM_CREATE: {
            HDC dc = GetDC(nullptr);
            int dpi = GetDeviceCaps(dc, LOGPIXELSX);
            ReleaseDC(nullptr, dc);
            if (dpi > 0) g_scale = (float)dpi / 96.0f;
            int fsz = g_barFontSize < 8 ? 8 : (g_barFontSize > 36 ? 36 : g_barFontSize);
            g_font = CreateFontW(-S(fsz), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                 DEFAULT_PITCH | FF_DONTCARE, g_barFontFace.c_str());
            g_fontBold = CreateFontW(-S(fsz), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                     OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                     DEFAULT_PITCH | FF_DONTCARE, g_barFontFace.c_str());
            SetTimer(hwnd, TIMER_TOPMOST, 2000, nullptr);
            AddTrayIcon(hwnd);
            return 0;
        }
        case WM_APP_WINH: {
            // Win+H 被我们拦截：复位开始菜单状态 + 显示语音条 + 切换点按说话
            {
                INPUT in[2];
                memset(in, 0, sizeof(in));
                in[0].type = INPUT_KEYBOARD;
                in[0].ki.wVk = VK_LCONTROL;
                in[1].type = INPUT_KEYBOARD;
                in[1].ki.wVk = VK_LCONTROL;
                in[1].ki.dwFlags = KEYEVENTF_KEYUP;
                SendInput(2, in, sizeof(INPUT));
            }
            ShowWindow(hwnd, SW_SHOWNOACTIVATE);
            SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            Log(L"WIN+H intercepted -> TogglePoint (state=%d)", g_state.load());
            TogglePoint();
            return 0;
        }
        case WM_TIMER:
            if (wp == TIMER_TOPMOST) {
                SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
            return 0;
        case WM_PAINT:
            PaintBar(hwnd);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_APP_UPDATE:
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_APP_SHOW:
            ShowWindow(hwnd, SW_SHOWNOACTIVATE);
            SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_HOTKEY:
            if ((int)wp == HK_POINT) TogglePoint();
            else if ((int)wp == HK_CONT) ToggleCont();
            return 0;
        case WM_LBUTTONDOWN: {
            POINT pt;
            pt.x = (short)LOWORD(lp);
            pt.y = (short)HIWORD(lp);
            RECT rp = BtnPointRect(), rc = BtnContRect(), rx = BtnCloseRect();
            if (PtInRect(&rp, pt)) {
                TogglePoint();
            } else if (PtInRect(&rc, pt)) {
                ToggleCont();
            } else if (PtInRect(&rx, pt)) {
                ShowWindow(hwnd, SW_HIDE);
            } else {
                RECT wr;
                GetWindowRect(hwnd, &wr);
                POINT cur;
                GetCursorPos(&cur);
                g_dragOffset.x = cur.x - wr.left;
                g_dragOffset.y = cur.y - wr.top;
                g_dragging = true;
                SetCapture(hwnd);
            }
            return 0;
        }
        case WM_MOUSEMOVE:
            if (g_dragging) {
                POINT cur;
                GetCursorPos(&cur);
                SetWindowPos(hwnd, HWND_TOPMOST, cur.x - g_dragOffset.x, cur.y - g_dragOffset.y, 0, 0,
                             SWP_NOSIZE | SWP_NOACTIVATE);
            }
            return 0;
        case WM_LBUTTONUP:
            if (g_dragging) {
                g_dragging = false;
                ReleaseCapture();
                RECT wr;
                GetWindowRect(hwnd, &wr);
                IniWriteInt(L"window", L"x", wr.left);
                IniWriteInt(L"window", L"y", wr.top);
            }
            return 0;
        case WM_TRAYICON:
            if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
                ShowTrayMenu(hwnd);
            } else if (lp == WM_LBUTTONDBLCLK) {
                ShowWindow(hwnd, SW_SHOWNOACTIVATE);
                SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
            return 0;
        case WM_COMMAND: {
            int id = LOWORD(wp);
            if (id == 1) {
                ShowWindow(hwnd, SW_SHOWNOACTIVATE);
                SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            } else if (id == 2) {
                ShellExecuteW(nullptr, L"open", g_exeDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            } else if (id == 11) {
                if (g_sb) {
                    bool vis = IsWindowVisible(g_sb) != FALSE;
                    IniWriteInt(L"statusbar", L"visible", vis ? 0 : 1);
                    if (vis) ShowWindow(g_sb, SW_HIDE);
                    else { SbLoadState(); ShowWindow(g_sb, SW_SHOWNOACTIVATE); InvalidateRect(g_sb, nullptr, FALSE); }
                }
            } else if (id == 10) {
                std::wstring setExe = FindSettingsExe();
                if (!setExe.empty()) {
                    ShellExecuteW(nullptr, L"open", setExe.c_str(), nullptr, g_exeDir.c_str(), SW_SHOWNORMAL);
                } else {
                    MessageBoxW(hwnd, L"没找到 XuyuanIME-Settings.exe。\n请确认完整包已解压（设置程序与语音条在同一安装目录）。",
                                kAppTitle, MB_OK | MB_ICONINFORMATION);
                }
            } else if (id == 3) {
                DestroyWindow(hwnd);
            }
            return 0;
        }
        case WM_CLOSE:
            ShowWindow(hwnd, SW_HIDE);
            return 0;
        case WM_DESTROY:
            if (g_sb) DestroyWindow(g_sb);
            RemoveTrayIcon(hwnd);
            KillTimer(hwnd, TIMER_TOPMOST);
            if (g_kbHook) { UnhookWindowsHookEx(g_kbHook); g_kbHook = nullptr; }
            UnregisterHotKey(hwnd, HK_POINT);
            UnregisterHotKey(hwnd, HK_CONT);
            if (g_font) DeleteObject(g_font);
            if (g_fontBold) DeleteObject(g_fontBold);
            g_font = g_fontBold = nullptr;
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------- self test
// 命令行：XuyuanIME.exe --selftest <wav路径>
// 不建窗口、不录音，直接跑识别管线，把结果写到 exe 目录的 selftest_result.txt
static int RunSelfTest(const std::wstring& wavPath) {
    std::wstring outPath = g_exeDir + L"\\selftest_result.txt";
    auto writeResult = [&](const std::wstring& s) {
        FILE* f = _wfopen(outPath.c_str(), L"wb");
        if (f) {
            fwrite("\xEF\xBB\xBF", 1, 3, f);
            std::string u = WideToUtf8(s);
            fwrite(u.data(), 1, u.size(), f);
            fclose(f);
        }
    };
    if (!InitRecognizer()) {
        writeResult(L"FAIL: recognizer init (models missing or invalid)\n");
        return 2;
    }
    std::string wavU8 = WideToUtf8(wavPath);
    const SherpaOnnxWave* wave = SherpaOnnxReadWave(wavU8.c_str());
    if (!wave) {
        writeResult(L"FAIL: cannot read wav: " + wavPath + L"\n");
        return 3;
    }
    int sr = wave->sample_rate;
    int n = wave->num_samples;
    for (int i = 0; i < n; i += 960) {
        int k = (n - i < 960) ? (n - i) : 960;
        SherpaOnnxOnlineStreamAcceptWaveform(g_stream, sr, wave->samples + i, k);
        while (SherpaOnnxIsOnlineStreamReady(g_recognizer, g_stream)) {
            SherpaOnnxDecodeOnlineStream(g_recognizer, g_stream);
        }
    }
    std::vector<float> pad(16000 * 66 / 100, 0.0f);
    SherpaOnnxOnlineStreamAcceptWaveform(g_stream, 16000, pad.data(), (int32_t)pad.size());
    while (SherpaOnnxIsOnlineStreamReady(g_recognizer, g_stream)) {
        SherpaOnnxDecodeOnlineStream(g_recognizer, g_stream);
    }
    std::wstring t = GetStreamText();
    SherpaOnnxFreeWave(wave);
    writeResult(L"OK\nRESULT: " + t + L"\n");
    return 0;
}

// ---------------------------------------------------------------- input devices
static void LogInputDevices() {
    UINT n = waveInGetNumDevs();
    Log(L"waveIn devices=%u selected=%d", n, g_inputDevice);
    for (UINT i = 0; i < n; i++) {
        WAVEINCAPSW caps;
        memset(&caps, 0, sizeof(caps));
        if (waveInGetDevCapsW(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
            Log(L"  input[%u] %ls", i, caps.szPname);
        }
    }
}

// ---------------------------------------------------------------- entry point
int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    SetProcessDPIAware();
    g_inst = hInst;

    // 命令行：--selftest <wav>
    bool selftest = false;
    std::wstring selftestWav;
    {
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (argv) {
            for (int i = 1; i + 1 < argc; i++) {
                if (wcscmp(argv[i], L"--selftest") == 0) {
                    selftest = true;
                    selftestWav = argv[i + 1];
                    break;
                }
            }
            LocalFree(argv);
        }
    }

    // paths
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return 1;
    std::wstring exePath(path, n);
    size_t slash = exePath.find_last_of(L"\\/");
    g_exeDir = (slash == std::wstring::npos) ? L"." : exePath.substr(0, slash);
    g_iniPath = g_exeDir + L"\\config.ini";
    g_logPath = g_exeDir + L"\\xuyuan.log";
    g_hotwordsPath = g_exeDir + L"\\hotwords.txt";

    EnsureDefaultConfig();
    g_hotkeyPointStr = IniStr(L"general", L"point_hotkey", L"Ctrl+Alt+S");
    g_hotkeyContStr = IniStr(L"general", L"continuous_hotkey", L"Ctrl+Alt+C");
    g_threads = IniInt(L"general", L"threads", 2);
    if (g_threads < 1) g_threads = 1;
    if (g_threads > 8) g_threads = 8;
    {
        std::wstring pm = IniStr(L"general", L"paste_mode", L"sendinput");
        g_clipboardMode = (pm == L"clipboard");
    }
    g_appendSpace = IniInt(L"general", L"append_space", 0) != 0;
    g_autoPunct = IniInt(L"general", L"auto_punct", 1) != 0;
    {
        std::wstring es = IniStr(L"general", L"endpoint_silence", L"0.8");
        g_endpointSilence = (float)_wtof(es.c_str());
        if (!(g_endpointSilence >= 0.3f)) g_endpointSilence = 0.3f;   // 顺手挡住 0 与 NaN
        if (g_endpointSilence > 5.0f) g_endpointSilence = 5.0f;
    }
    g_inputDevice = IniInt(L"general", L"input_device", -1);
    g_interceptWinH = IniInt(L"general", L"intercept_win_h", 0) != 0;

    // [asr] 语音模型参数（高级接口）
    g_modelDirRel = IniStr(L"asr", L"model_dir", L"models\\sherpa-onnx-streaming-zipformer-zh-int8-2025-06-30");
    g_encName = IniStr(L"asr", L"encoder", L"encoder.int8.onnx");
    g_decName = IniStr(L"asr", L"decoder", L"decoder.onnx");
    g_joiName = IniStr(L"asr", L"joiner", L"joiner.int8.onnx");
    g_tokName = IniStr(L"asr", L"tokens", L"tokens.txt");
    g_decodingMethod = IniStr(L"asr", L"decoding_method", L"greedy_search");
    g_maxActivePaths = IniInt(L"asr", L"max_active_paths", 4);
    if (g_maxActivePaths < 1) g_maxActivePaths = 1;
    if (g_maxActivePaths > 32) g_maxActivePaths = 32;
    g_provider = IniStr(L"asr", L"provider", L"cpu");
    {
        std::wstring r3 = IniStr(L"asr", L"rule3_min_utterance_length", L"15.0");
        g_rule3 = (float)_wtof(r3.c_str());
        if (!(g_rule3 >= 5.0f)) g_rule3 = 5.0f;
        if (g_rule3 > 60.0f) g_rule3 = 60.0f;
    }

    // [ui] 语音条外观 DIY
    g_barFontFace = IniStr(L"ui", L"bar_font", L"Microsoft YaHei UI");
    g_barFontSize = IniInt(L"ui", L"bar_font_size", 15);
    if (g_barFontSize < 8) g_barFontSize = 8;
    if (g_barFontSize > 36) g_barFontSize = 36;
    g_barRadius = IniInt(L"ui", L"bar_radius", 14);
    if (g_barRadius < 0) g_barRadius = 0;
    if (g_barRadius > 30) g_barRadius = 30;
    g_barOpacity = IniInt(L"ui", L"bar_opacity", 98);
    if (g_barOpacity < 30) g_barOpacity = 30;
    if (g_barOpacity > 100) g_barOpacity = 100;
    g_barBg = HexToColor(IniStr(L"ui", L"bar_bg", L"1C1D22"), RGB(28, 29, 34));
    g_barFg = HexToColor(IniStr(L"ui", L"bar_fg", L"E4E7EE"), RGB(228, 231, 238));
    g_barAccent = HexToColor(IniStr(L"ui", L"bar_accent", L"2C66DE"), RGB(44, 102, 222));

    ParseHotkey(g_hotkeyPointStr, g_hotkeyPointMod, g_hotkeyPointVk);
    ParseHotkey(g_hotkeyContStr, g_hotkeyContMod, g_hotkeyContVk);

    // 自检模式：不建窗口、不抢单实例锁（主程序已开着时也能跑）
    if (selftest) return RunSelfTest(selftestWav);

    // 单实例（重复启动时唤起已有窗口）
    g_singleMutex = CreateMutexW(nullptr, TRUE, L"Local\\XuyuanIME_SingleInstance_v1");
    if (g_singleMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND ex = FindWindowW(kWndClass, nullptr);
        if (ex) PostMessageW(ex, WM_APP_SHOW, 0, 0);
        return 0;
    }

    // 模型缺失：直接报错退出
    {
        std::wstring dir = ModelDirFull();
        std::wstring f = dir + L"\\" + g_encName;
        if (GetFileAttributesW(f.c_str()) == INVALID_FILE_ATTRIBUTES) {
            std::wstring msg = L"找不到语音模型文件：\n" + f +
                               L"\n\n请确认 XuyuanIME 文件夹完整解压/复制（models 目录不要缺），\n"
                               L"或在「设置 → 语音 / 高级」里核对模型目录与文件名。";
            MessageBoxW(nullptr, msg.c_str(), kAppTitle, MB_ICONERROR | MB_OK);
            return 1;
        }
    }

    g_icon = LoadIconW(hInst, MAKEINTRESOURCEW(101));
    g_wmTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kWndClass;
    wc.hIcon = g_icon;
    if (!RegisterClassW(&wc)) {
        MessageBoxW(nullptr, L"RegisterClass 失败", kAppTitle, MB_ICONERROR);
        return 1;
    }

    // 初始位置
    float sc = 1.0f;
    {
        HDC dc = GetDC(nullptr);
        int dpi = GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(nullptr, dc);
        if (dpi > 0) sc = (float)dpi / 96.0f;
    }
    int w = (int)(524 * sc + 0.5f), h = (int)(60 * sc + 0.5f);
    int wx = IniInt(L"window", L"x", -999999);
    int wy = IniInt(L"window", L"y", -999999);
    bool posOk = false;
    if (wx != -999999 && wy != -999999) {
        POINT c = {wx + w / 2, wy + h / 2};
        posOk = MonitorFromPoint(c, MONITOR_DEFAULTTONULL) != nullptr;
    }
    if (!posOk) {
        RECT wa;
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        wx = wa.left + ((wa.right - wa.left) - w) / 2;
        wy = wa.top + (int)(6 * sc);
    }

    g_hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kWndClass, kAppTitle,
                             WS_POPUP, wx, wy, w, h, nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd) {
        MessageBoxW(nullptr, L"创建窗口失败", kAppTitle, MB_ICONERROR);
        return 1;
    }
    {
        int r = (int)(g_barRadius * sc + 0.5f);
        if (r < 0) r = 0;
        if (r > h / 2) r = h / 2; // 防止超过高度一半
        SetWindowRgn(g_hwnd, CreateRoundRectRgn(0, 0, w + 1, h + 1, r > 0 ? r : 1, r > 0 ? r : 1), TRUE);
        // 不透明度 < 100 时才启用分层窗口（100 = 不透明，零额外开销）
        if (g_barOpacity < 100) {
            LONG_PTR ex = GetWindowLongPtrW(g_hwnd, GWL_EXSTYLE);
            SetWindowLongPtrW(g_hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED);
            SetLayeredWindowAttributes(g_hwnd, 0, (BYTE)(g_barOpacity * 255 / 100), LWA_ALPHA);
        }
    }
    // Win+H 拦截（默认关闭；config intercept_win_h=1 开启）
    if (g_interceptWinH) {
        g_kbHook = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKbProc, hInst, 0);
        Log(L"Win+H hook installed=%d", g_kbHook ? 1 : 0);
    }
    Log(L"bar ui font=%s size=%d radius=%d opacity=%d bg=%02X%02X%02X fg=%02X%02X%02X accent=%02X%02X%02X",
        g_barFontFace.c_str(), g_barFontSize, g_barRadius, g_barOpacity,
        GetRValue(g_barBg), GetGValue(g_barBg), GetBValue(g_barBg),
        GetRValue(g_barFg), GetGValue(g_barFg), GetBValue(g_barFg),
        GetRValue(g_barAccent), GetGValue(g_barAccent), GetBValue(g_barAccent));
    ShowWindow(g_hwnd, SW_SHOWNOACTIVATE);
    UpdateWindow(g_hwnd);
    CreateStatusBar(hInst);

    // 热键
    bool hkP = false, hkC = false;
    if (g_hotkeyPointVk) hkP = RegisterHotKey(g_hwnd, HK_POINT, g_hotkeyPointMod, g_hotkeyPointVk) != 0;
    if (g_hotkeyContVk) hkC = RegisterHotKey(g_hwnd, HK_CONT, g_hotkeyContMod, g_hotkeyContVk) != 0;
    LogInputDevices();
    Log(L"start hotkey point=%s ok=%d cont=%s ok=%d threads=%d clipboard=%d auto_punct=%d silence=%.2f",
        g_hotkeyPointStr.c_str(), (int)hkP, g_hotkeyContStr.c_str(), (int)hkC, g_threads, (int)g_clipboardMode,
        (int)g_autoPunct, (double)g_endpointSilence);

    std::thread(WorkerThread).detach();
    std::thread(RecorderThread).detach();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_quit.store(true);
    g_recCv.notify_all();
    g_cv.notify_all();
    return 0;
}