// VoiceIME 设置界面（Win32 原生 GUI，无第三方依赖）
// 写入 %APPDATA%\VoiceIME\settings.ini；输入法 DLL 检测到文件变化后毫秒级热加载，无需重装/重启。
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <cstdio>

static const wchar_t* kTitle = L"VoiceIME 设置 — 全自研纯本地拼音输入法";

enum {
    IDC_CHK_BASE = 1000,   // 1000..1008 模糊音复选框
    IDC_ABBREV = 1020,
    IDC_PREFIX = 1021,
    IDC_LM = 1024,
    IDC_PAGESIZE = 1022,
    IDC_FONTSIZE = 1023,
    IDC_SAVE = 1030,
    IDC_ALL_ON = 1031,
    IDC_ONLY_ZH = 1032,
    IDC_ALL_OFF = 1033,
    IDC_OPEN_USER = 1034,
    IDC_CLEAR_USER = 1035,
    IDC_OPEN_DIR = 1036,
    IDC_STATUS = 1037,
};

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

static std::wstring AppDir() {
    wchar_t appdata[MAX_PATH] = {0};
    GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    std::wstring dir = std::wstring(appdata) + L"\\VoiceIME";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}
static std::wstring IniPath() { return AppDir() + L"\\settings.ini"; }
static std::wstring UserDictPath() { return AppDir() + L"\\user_dict.tsv"; }

static int IniInt(const wchar_t* key, int def) {
    return (int)GetPrivateProfileIntW(L"general", key, def, IniPath().c_str());
}
static void IniSetInt(const wchar_t* key, int v) {
    wchar_t buf[32];
    wsprintfW(buf, L"%d", v);
    WritePrivateProfileStringW(L"general", key, buf, IniPath().c_str());
}

static HWND g_hwnd;
static HWND g_chk[9];
static HWND g_abbrev, g_prefix, g_lm, g_page, g_font, g_status;
static HFONT g_fontUI;

static HWND Make(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, g_hwnd,
                             (HMENU)(intptr_t)id, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_fontUI, TRUE);
    return c;
}

static void LoadIntoUi() {
    int mask = IniInt(L"fuzzy_mask", 0);
    for (int i = 0; i < 9; ++i)
        SendMessageW(g_chk[i], BM_SETCHECK, (mask & kFuzzyBits[i]) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_abbrev, BM_SETCHECK, IniInt(L"abbrev", 1) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_prefix, BM_SETCHECK, IniInt(L"prefix", 1) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_lm, BM_SETCHECK, IniInt(L"lm", 1) ? BST_CHECKED : BST_UNCHECKED, 0);
    int ps = IniInt(L"page_size", 5);
    SendMessageW(g_page, CB_SETCURSEL, ps == 7 ? 1 : (ps == 9 ? 2 : 0), 0);
    int fs = IniInt(L"font_size", 20);
    SendMessageW(g_font, CB_SETCURSEL, fs == 16 ? 0 : (fs == 24 ? 2 : (fs == 28 ? 3 : 1)), 0);
}

static void SetFuzzyMask(int mask) {
    for (int i = 0; i < 9; ++i)
        SendMessageW(g_chk[i], BM_SETCHECK, (mask & kFuzzyBits[i]) ? BST_CHECKED : BST_UNCHECKED, 0);
}

static std::wstring ReadFileAll(const std::wstring& path) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return L"";
    DWORD sz = GetFileSize(h, nullptr);
    if (sz == INVALID_FILE_SIZE || sz > (16u << 20)) { CloseHandle(h); return L""; }
    std::string buf(sz, '\0');
    DWORD rd = 0;
    ReadFile(h, &buf[0], sz, &rd, nullptr);
    CloseHandle(h);
    buf.resize(rd);
    // 转宽字符
    int wn = MultiByteToWideChar(CP_UTF8, 0, buf.c_str(), (int)buf.size(), nullptr, 0);
    std::wstring ws(wn, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, buf.c_str(), (int)buf.size(), &ws[0], wn);
    return ws;
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_hwnd = hwnd;
        g_fontUI = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                               OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                               DEFAULT_PITCH, L"Microsoft YaHei UI");
        Make(L"STATIC", L"模糊音（勾选后，同音近似拼音也能打出字）", 0, 24, 16, 480, 24, -1);
        for (int i = 0; i < 9; ++i) {
            int col = i / 5, row = i % 5;
            g_chk[i] = Make(L"BUTTON", kFuzzyLabels[i], BS_AUTOCHECKBOX, 28 + col * 300, 48 + row * 32, 290, 28, IDC_CHK_BASE + i);
        }
        Make(L"BUTTON", L"全开", BS_PUSHBUTTON, 28, 218, 90, 30, IDC_ALL_ON);
        Make(L"BUTTON", L"仅平翘舌（zh/ch/sh）", BS_PUSHBUTTON, 126, 218, 190, 30, IDC_ONLY_ZH);
        Make(L"BUTTON", L"全部关闭", BS_PUSHBUTTON, 324, 218, 100, 30, IDC_ALL_OFF);

        Make(L"STATIC", L"输入选项", 0, 24, 268, 300, 24, -1);
        g_lm = Make(L"BUTTON", L"上下文语言模型：整句按词搭配选词，长句更通顺（需要 dict\\bigram.bin）", BS_AUTOCHECKBOX, 28, 296, 560, 28, IDC_LM);
        g_abbrev = Make(L"BUTTON", L"简拼：nh → 你好（每个字只打首字母）", BS_AUTOCHECKBOX, 28, 326, 420, 28, IDC_ABBREV);
        g_prefix = Make(L"BUTTON", L"渐进补全：没打完拼音也先出候选（nih → 你好）", BS_AUTOCHECKBOX, 28, 356, 480, 28, IDC_PREFIX);
        Make(L"STATIC", L"每页候选数：", 0, 28, 396, 110, 26, -1);
        g_page = Make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 140, 392, 80, 120, IDC_PAGESIZE);
        SendMessageW(g_page, CB_ADDSTRING, 0, (LPARAM)L"5");
        SendMessageW(g_page, CB_ADDSTRING, 0, (LPARAM)L"7");
        SendMessageW(g_page, CB_ADDSTRING, 0, (LPARAM)L"9");
        Make(L"STATIC", L"候选字号：", 0, 250, 396, 100, 26, -1);
        g_font = Make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 352, 392, 80, 120, IDC_FONTSIZE);
        SendMessageW(g_font, CB_ADDSTRING, 0, (LPARAM)L"16");
        SendMessageW(g_font, CB_ADDSTRING, 0, (LPARAM)L"20");
        SendMessageW(g_font, CB_ADDSTRING, 0, (LPARAM)L"24");
        SendMessageW(g_font, CB_ADDSTRING, 0, (LPARAM)L"28");

        Make(L"BUTTON", L"保存并立即生效", BS_PUSHBUTTON, 28, 438, 160, 38, IDC_SAVE);
        Make(L"BUTTON", L"打开用户词库", BS_PUSHBUTTON, 200, 438, 130, 38, IDC_OPEN_USER);
        Make(L"BUTTON", L"清空用户词库", BS_PUSHBUTTON, 342, 438, 130, 38, IDC_CLEAR_USER);
        Make(L"BUTTON", L"打开数据目录", BS_PUSHBUTTON, 484, 438, 130, 38, IDC_OPEN_DIR);

        g_status = Make(L"STATIC", L"", SS_LEFT, 28, 488, 600, 40, IDC_STATUS);
        LoadIntoUi();
        std::wstring st = L"配置保存在 " + IniPath() + L"（点保存后输入法自动热加载）";
        SetWindowTextW(g_status, st.c_str());
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDC_ALL_ON) { SetFuzzyMask(0x1FF); return 0; }
        if (id == IDC_ONLY_ZH) { SetFuzzyMask(kFuzzyBits[0] | kFuzzyBits[1] | kFuzzyBits[2]); return 0; }
        if (id == IDC_ALL_OFF) { SetFuzzyMask(0); return 0; }
        if (id == IDC_SAVE) {
            int mask = 0;
            for (int i = 0; i < 9; ++i)
                if (SendMessageW(g_chk[i], BM_GETCHECK, 0, 0) == BST_CHECKED) mask |= kFuzzyBits[i];
            IniSetInt(L"fuzzy_mask", mask);
            IniSetInt(L"abbrev", SendMessageW(g_abbrev, BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
            IniSetInt(L"prefix", SendMessageW(g_prefix, BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
            IniSetInt(L"lm", SendMessageW(g_lm, BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
            static const int kPages[3] = {5, 7, 9};
            static const int kFonts[4] = {16, 20, 24, 28};
            int pi = (int)SendMessageW(g_page, CB_GETCURSEL, 0, 0); if (pi < 0 || pi > 2) pi = 0;
            int fi = (int)SendMessageW(g_font, CB_GETCURSEL, 0, 0); if (fi < 0 || fi > 3) fi = 1;
            IniSetInt(L"page_size", kPages[pi]);
            IniSetInt(L"font_size", kFonts[fi]);
            // 强制刷新 ini 时间戳
            WritePrivateProfileStringW(L"general", nullptr, nullptr, IniPath().c_str());
            SetWindowTextW(g_status, L"已保存 ✅ 输入法会在下一次按键时自动热加载，无需重启。");
            return 0;
        }
        if (id == IDC_OPEN_USER) {
            if (GetFileAttributesW(UserDictPath().c_str()) == INVALID_FILE_ATTRIBUTES)
                MessageBoxW(hwnd, L"还没有用户词库文件。先用输入法打几个字并选词后会自动生成。", L"VoiceIME", MB_OK | MB_ICONINFORMATION);
            else
                ShellExecuteW(hwnd, L"open", L"notepad.exe", UserDictPath().c_str(), nullptr, SW_SHOWNORMAL);
            return 0;
        }
        if (id == IDC_CLEAR_USER) {
            if (MessageBoxW(hwnd, L"确定清空用户词库吗？\n（只清自学习记录，不动主词典）", L"VoiceIME", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                FILE* f = _wfopen(UserDictPath().c_str(), L"w");
                if (f) { std::fputs("# VoiceIME user dictionary: word<TAB>letters<TAB>weight\n", f); std::fclose(f); }
                SetWindowTextW(g_status, L"用户词库已清空，重新切换输入法后生效。");
            }
            return 0;
        }
        if (id == IDC_OPEN_DIR) {
            ShellExecuteW(hwnd, L"open", AppDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return 0;
        }
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (g_fontUI) DeleteObject(g_fontUI);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nShow) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"VoiceIMESettingsWindow";
    RegisterClassExW(&wc);
    RECT rc{0, 0, 660, 560};
    AdjustWindowRect(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, kTitle, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
                                nullptr, nullptr, hInst, nullptr);
    ShowWindow(hwnd, nShow ? nShow : SW_SHOWNORMAL);
    UpdateWindow(hwnd);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}