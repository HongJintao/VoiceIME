// XuyuanIME 自研 TSF 文本服务实现
#include "text_service.h"
#include "guids.h"
#include <oleauto.h>    // SysAllocString
#include <algorithm>
#include <cstdio>

namespace xuyuan {

HINSTANCE g_imeModule = nullptr;

static TextService* g_service = nullptr;  // 供候选窗 / 触摸键盘回调（同一线程）

// ---------- 触摸键盘（InputPane）事件接收器 ----------
struct InputPaneHandler final : public IFrameworkInputPaneHandler {
    LONG ref_ = 1;
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IFrameworkInputPaneHandler_)) {
            *ppv = static_cast<IFrameworkInputPaneHandler*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return (ULONG)InterlockedIncrement(&ref_); }
    STDMETHODIMP_(ULONG) Release() override {
        LONG r = InterlockedDecrement(&ref_);
        if (r == 0) delete this;
        return (ULONG)r;
    }
    STDMETHODIMP Showing(RECT* rc, WINBOOL /*ensureFocusedInView*/) override {
        if (g_service) g_service->OnKeyboardChanged(true, rc);
        return S_OK;
    }
    STDMETHODIMP Hiding(WINBOOL /*ensureFocusedInView*/) override {
        if (g_service) g_service->OnKeyboardChanged(false, nullptr);
        return S_OK;
    }
};

// VK_PACKET（触摸键盘 / SendInput KEYEVENTF_UNICODE）里取出 Unicode 字符：
// 微软 IME 要求文档的标准姿势：GetKeyboardState + ToUnicode(VK_PACKET, 0, ...)
static bool DecodePacketChar(WPARAM wParam, LPARAM lParam, wchar_t* out) {
    if (LOWORD(wParam) != VK_PACKET) return false;
    BYTE ks[256];
    if (GetKeyboardState(ks)) {
        wchar_t wch = 0;
        if (ToUnicode(VK_PACKET, 0, ks, &wch, 1, 0) == 1) { *out = wch; return true; }
    }
    wchar_t c = (wchar_t)(lParam & 0xFFFF);   // 兜底：lParam 低 16 位即字符
    if (c != 0) { *out = c; return true; }
    return false;
}

static bool IsCnPunct(wchar_t c) {
    switch (c) {
    case 0xFF0C: case 0x3002: case 0x3001: case 0xFF1F: case 0xFF01: case 0xFF1B: case 0xFF1A:
    case 0x201C: case 0x201D: case 0x2018: case 0x2019: case 0xFF08: case 0xFF09:
    case 0x3010: case 0x3011: case 0x300A: case 0x300B: case 0x300C: case 0x300D:
    case 0x2014: case 0x2026: case 0xFF5E: case 0x00B7:
        return true;
    default: return false;
    }
}

// 触摸键盘中文模式下直接发来的半角标点 -> 全角；已是全角中文标点原样返回；其它返回 0
static wchar_t TouchPunct(wchar_t c) {
    switch (c) {
    case ',': return 0xFF0C; case '.': return 0x3002; case '?': return 0xFF1F; case '!': return 0xFF01;
    case ':': return 0xFF1A; case ';': return 0xFF1B; case '(': return 0xFF08; case ')': return 0xFF09;
    case '~': return 0xFF5E; case '`': return 0x00B7;
    default: return IsCnPunct(c) ? c : 0;
    }
}

// ---------- 简单的同步编辑会话 ----------
class CEditSession final : public ITfEditSession {
public:
    CEditSession(TextService* svc, int op, std::wstring text, ITfContext* ctx)
        : svc_(svc), op_(op), text_(std::move(text)) {
        ctx_ = ctx;
        if (ctx_) ctx_->AddRef();
    }
    ~CEditSession() { if (ctx_) ctx_->Release(); }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) {
            *ppv = static_cast<ITfEditSession*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return (ULONG)InterlockedIncrement(&ref_); }
    STDMETHODIMP_(ULONG) Release() override {
        LONG r = InterlockedDecrement(&ref_);
        if (r == 0) delete this;
        return (ULONG)r;
    }
    STDMETHODIMP DoEditSession(TfEditCookie ec) override {
        svc_->DoEdit(op_, text_, ctx_, ec);
        return S_OK;
    }

private:
    LONG ref_ = 1;
    TextService* svc_;
    int op_;
    std::wstring text_;
    ITfContext* ctx_;
};

static void LogLine(const char* msg) {
    wchar_t tmp[MAX_PATH];
    DWORD n = GetTempPathW(MAX_PATH, tmp);
    if (n == 0) return;
    std::wstring path(tmp);
    path += L"xuyuan_ime.log";
    FILE* f = _wfopen(path.c_str(), L"a");
    if (f) { std::fprintf(f, "%s\n", msg); std::fclose(f); }
}

TextService::TextService() { g_service = this; }

// ---------- IUnknown ----------
STDMETHODIMP TextService::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfTextInputProcessor)) {
        *ppv = static_cast<ITfTextInputProcessor*>(this);
    } else if (IsEqualIID(riid, IID_ITfThreadMgrEventSink)) {
        *ppv = static_cast<ITfThreadMgrEventSink*>(this);
    } else if (IsEqualIID(riid, IID_ITfKeyEventSink)) {
        *ppv = static_cast<ITfKeyEventSink*>(this);
    } else if (IsEqualIID(riid, IID_ITfCompositionSink)) {
        *ppv = static_cast<ITfCompositionSink*>(this);
    } else if (IsEqualIID(riid, IID_ITfFunctionProvider)) {
        *ppv = static_cast<ITfFunctionProvider*>(this);
    } else if (IsEqualIID(riid, IID_ITfFunction)) {
        *ppv = static_cast<ITfFunction*>(this);
    } else if (IsEqualGUID(riid, IID_ITfFnGetPreferredTouchKeyboardLayout_)) {
        *ppv = static_cast<ITfFnGetPreferredTouchKeyboardLayout*>(this);
    } else {
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
}
STDMETHODIMP_(ULONG) TextService::AddRef() { return (ULONG)InterlockedIncrement(&ref_); }
STDMETHODIMP_(ULONG) TextService::Release() {
    LONG r = InterlockedDecrement(&ref_);
    if (r == 0) {
        if (g_service == this) g_service = nullptr;
        delete this;
    }
    return (ULONG)r;
}

// ---------- 激活 / 停用 ----------
STDMETHODIMP TextService::Activate(ITfThreadMgr* ptim, TfClientId tid) {
    if (!ptim) return E_INVALIDARG;
    tm_ = ptim;
    tm_->AddRef();
    tid_ = tid;
    if (SUCCEEDED(tm_->QueryInterface(IID_ITfSource, (void**)&tmSource_)) && tmSource_) {
        tmSource_->AdviseSink(IID_ITfThreadMgrEventSink, static_cast<ITfThreadMgrEventSink*>(this), &tmSinkCookie_);
    }
    ITfKeystrokeMgr* km = nullptr;
    if (SUCCEEDED(tm_->QueryInterface(IID_ITfKeystrokeMgr, (void**)&km)) && km) {
        km->AdviseKeyEventSink(tid_, static_cast<ITfKeyEventSink*>(this), TRUE);
        km->Release();
    }
    // 注册 ITfFunctionProvider：触摸键盘靠它拿到 ITfFnGetPreferredTouchKeyboardLayout
    ITfSourceSingle* ss = nullptr;
    if (SUCCEEDED(tm_->QueryInterface(IID_ITfSourceSingle, (void**)&ss)) && ss) {
        HRESULT hrFn = ss->AdviseSingleSink(tid_, IID_ITfFunctionProvider, static_cast<ITfFunctionProvider*>(this));
        LogLine(SUCCEEDED(hrFn) ? "AdviseSingleSink(ITfFunctionProvider) ok" : "AdviseSingleSink(ITfFunctionProvider) FAIL");
        ss->Release();
    }
    CandidateWindow::SetClickHandler([](int idx) { if (g_service) g_service->OnCandidateClick(idx); });
    CandidateWindow::SetWheelHandler([](int dir) { if (g_service) g_service->OnWheel(dir); });
    activated_ = true;
    EnsureEngine();
    LogLine("Activate ok");
    return S_OK;
}

STDMETHODIMP TextService::Deactivate() {
    if (!activated_) return S_OK;
    if (composing_) CancelComposition(ctx_);
    if (tm_) {
        ITfKeystrokeMgr* km = nullptr;
        if (SUCCEEDED(tm_->QueryInterface(IID_ITfKeystrokeMgr, (void**)&km)) && km) {
            km->UnadviseKeyEventSink(tid_);
            km->Release();
        }
        ITfSourceSingle* ss = nullptr;
        if (SUCCEEDED(tm_->QueryInterface(IID_ITfSourceSingle, (void**)&ss)) && ss) {
            ss->UnadviseSingleSink(tid_, IID_ITfFunctionProvider);
            ss->Release();
        }
        if (tmSource_) {
            if (tmSinkCookie_ != TF_INVALID_COOKIE) {
                tmSource_->UnadviseSink(tmSinkCookie_);
                tmSinkCookie_ = TF_INVALID_COOKIE;
            }
            tmSource_->Release();
            tmSource_ = nullptr;
        }
        tm_->Release();
        tm_ = nullptr;
    }
    if (inputPane_) {
        IFrameworkInputPane* pane = static_cast<IFrameworkInputPane*>(inputPane_);
        if (paneCookie_) { pane->Unadvise(paneCookie_); paneCookie_ = 0; }
        pane->Release();
        inputPane_ = nullptr;
        paneHwnd_ = nullptr;
    }
    if (paneHandler_) { paneHandler_->Release(); paneHandler_ = nullptr; }
    kbVisible_ = false;
    CandidateWindow::SetKeyboardRect(false, kbRect_);
    if (ctx_) { ctx_->Release(); ctx_ = nullptr; }
    candWnd_.Destroy();
    engine_.SaveUser();
    activated_ = false;
    LogLine("Deactivate");
    return S_OK;
}

STDMETHODIMP TextService::OnSetFocus(ITfDocumentMgr* pdimFocus, ITfDocumentMgr* /*pdimPrevFocus*/) {
    if (composing_) CancelComposition(ctx_);
    ITfContext* ctx = nullptr;
    if (pdimFocus && SUCCEEDED(pdimFocus->GetTop(&ctx)) && ctx) {
        SetContext(ctx);
        ctx->Release();
    } else {
        SetContext(nullptr);
    }
    return S_OK;
}

void TextService::SetContext(ITfContext* pic) {
    if (pic) pic->AddRef();
    if (ctx_) ctx_->Release();
    ctx_ = pic;
}

// ---------- 引擎 ----------
static std::wstring GetExeDir() {
    wchar_t buf[MAX_PATH];
    DWORD n = GetModuleFileNameW(g_imeModule, buf, MAX_PATH);
    std::wstring p(buf, n);
    size_t slash = p.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : p.substr(0, slash);
}

static std::string W2U8(const std::wstring& w) { return WideToUtf8(w); }

static std::wstring SettingsPath() {
    wchar_t appdata[MAX_PATH] = {0};
    GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    std::wstring dir = std::wstring(appdata) + L"\\XuyuanIME";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\settings.ini";
}

static int IniInt(const wchar_t* key, int def, const std::wstring& path) {
    return (int)GetPrivateProfileIntW(L"general", key, def, path.c_str());
}

static int IniIntSec(const wchar_t* sec, const wchar_t* key, int def, const std::wstring& path) {
    return (int)GetPrivateProfileIntW(sec, key, def, path.c_str());
}

static std::wstring IniStrSec(const wchar_t* sec, const wchar_t* key, const wchar_t* def, const std::wstring& path) {
    wchar_t buf[512];
    buf[0] = 0;
    GetPrivateProfileStringW(sec, key, def, buf, 511, path.c_str());
    return std::wstring(buf);
}

// "RRGGBB" / "#RRGGBB" -> COLORREF（解析失败返回 def）
static COLORREF HexColor(const std::wstring& s, COLORREF def) {
    std::wstring t = s;
    if (!t.empty() && t[0] == L'#') t.erase(0, 1);
    if (t.size() != 6) return def;
    unsigned v = 0;
    for (wchar_t c : t) {
        v <<= 4;
        if (c >= L'0' && c <= L'9') v |= (unsigned)(c - L'0');
        else if (c >= L'a' && c <= L'f') v |= (unsigned)(c - L'a' + 10);
        else if (c >= L'A' && c <= L'F') v |= (unsigned)(c - L'A' + 10);
        else return def;
    }
    return RGB((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
}

void TextService::LoadSettings() {
    std::wstring path = SettingsPath();
    EngineSettings st;
    st.fuzzyMask = (uint32_t)(IniInt(L"fuzzy_mask", 0, path) & 0x1FF);
    st.abbrev = IniInt(L"abbrev", 1, path) != 0;
    st.prefix = IniInt(L"prefix", 1, path) != 0;
    st.lm = IniInt(L"lm", 1, path) != 0;      // 上下文语言模型（bigram.bin 存在时生效）
    st.maxCands = IniInt(L"max_cands", 60, path);
    if (st.maxCands < 10 || st.maxCands > 60) st.maxCands = 60;
    {
        std::wstring lam = IniStrSec(L"general", L"lm_lambda", L"0.8", path);
        st.lmLambda = _wtof(lam.c_str());
        if (!(st.lmLambda >= 0.05 && st.lmLambda <= 0.99)) st.lmLambda = 0.8;
    }
    settings_ = st;
    int ps = IniInt(L"page_size", 5, path);
    if (ps < 3 || ps > 9) ps = 5;
    pageSize_ = ps;
    int fs = IniInt(L"font_size", 20, path);
    if (fs < 12 || fs > 40) fs = 20;
    fontSize_ = fs;
    assocEnabled_ = IniInt(L"assoc", 1, path) != 0;   // 智能联想（上屏后预测下一个词）
    chineseMode_ = IniInt(L"chinese", 1, path) != 0;  // 中/英模式（状态栏与 Shift 单击共享）
    punctChinese_ = IniInt(L"punct_cn", 1, path) != 0; // 中文标点 / 英文标点（状态栏共享）

    // v3.0 DIY 外观：[ui] 段（设置界面「外观」页写入；缺省值 = v2 浅色主题）
    CandidateStyle cs;
    cs.fontFace = IniStrSec(L"ui", L"font_face", L"Microsoft YaHei UI", path);
    cs.idxFontFace = IniStrSec(L"ui", L"idx_font_face", L"Segoe UI", path);
    cs.fontSize = IniIntSec(L"ui", L"font_size", fs, path);
    cs.corner = IniIntSec(L"ui", L"corner", cs.corner, path);
    cs.padX = IniIntSec(L"ui", L"pad_x", cs.padX, path);
    cs.padY = IniIntSec(L"ui", L"pad_y", cs.padY, path);
    cs.gap = IniIntSec(L"ui", L"gap", cs.gap, path);
    cs.itemExtraH = IniIntSec(L"ui", L"item_extra_h", cs.itemExtraH, path);
    cs.opacity = IniIntSec(L"ui", L"opacity", cs.opacity, path);
    cs.bg = HexColor(IniStrSec(L"ui", L"bg", L"FFFFFF", path), cs.bg);
    cs.fg = HexColor(IniStrSec(L"ui", L"fg", L"101828", path), cs.fg);
    cs.hiBg = HexColor(IniStrSec(L"ui", L"hi_bg", L"E8F0FE", path), cs.hiBg);
    cs.hiFg = HexColor(IniStrSec(L"ui", L"hi_fg", L"1A73E8", path), cs.hiFg);
    cs.idxFg = HexColor(IniStrSec(L"ui", L"idx_fg", L"667085", path), cs.idxFg);
    cs.border = HexColor(IniStrSec(L"ui", L"border", L"D0D5DD", path), cs.border);
    fontSize_ = cs.fontSize;
    CandidateWindow::SetPageSize(pageSize_);
    CandidateWindow::SetStyle(cs);
    if (engineLoaded_) engine_.SetSettings(settings_);
}

// 设置界面保存 settings.ini 后无需重装/重启：每次按键比对文件修改时间，变了就热加载
void TextService::CheckSettings() {
    std::wstring path = SettingsPath();
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    long long stamp = 0;
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad))
        stamp = ((long long)fad.ftLastWriteTime.dwHighDateTime << 32) | fad.ftLastWriteTime.dwLowDateTime;
    if (stamp == settingsStamp_) return;
    settingsStamp_ = stamp;
    LoadSettings();
    if (composing_ && !engine_.display().empty()) ShowCandidates();
    else if (!composing_ && !assoc_.empty()) { if (assocEnabled_) ShowAssoc(); else ClearAssoc(); }
}

void TextService::EnsureEngine() {
    LoadSettings();
    if (engineLoaded_) return;
    wchar_t appdata[MAX_PATH] = {0};
    GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    std::wstring userPath = std::wstring(appdata) + L"\\XuyuanIME\\user_dict.tsv";
    CreateDirectoryW((std::wstring(appdata) + L"\\XuyuanIME").c_str(), nullptr);

    std::wstring dir = GetExeDir();
    std::wstring candidates[] = {
        dir + L"\\dict\\dictionary.bin",
        dir + L"\\..\\dict\\dictionary.bin",
    };
    for (auto& d : candidates) {
        if (GetFileAttributesW(d.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        if (engine_.Load(W2U8(d), W2U8(userPath))) {
            engineLoaded_ = true;
            // 上下文语言模型（可选）：dict\bigram.bin 与 dictionary.bin 放一起
            std::wstring bgCandidates[] = { dir + L"\\dict\\bigram.bin", dir + L"\\..\\dict\\bigram.bin" };
            for (auto& b : bgCandidates) {
                if (GetFileAttributesW(b.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
                if (engine_.LoadBigram(W2U8(b))) break;
            }
            char buf[512];
            std::snprintf(buf, sizeof(buf), "engine loaded: %s words=%zu bigram=%zu", W2U8(d).c_str(),
                          engine_.wordCount(), engine_.bigramEntries());
            LogLine(buf);
            return;
        }
    }
    LogLine("engine load FAILED: dictionary.bin not found");
}

// ---------- 编辑会话 ----------
void TextService::RequestEdit(int op, const std::wstring& text, ITfContext* pic) {
    if (!pic) pic = ctx_;
    if (!pic) return;
    auto* sess = new CEditSession(this, op, text, pic);
    HRESULT hrSession = S_OK;
    HRESULT hr = pic->RequestEditSession(tid_, sess, TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
    sess->Release();
    if (FAILED(hr) || FAILED(hrSession)) {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "RequestEdit op=%d hr=0x%08lx hrSession=0x%08lx", op, (unsigned long)hr, (unsigned long)hrSession);
        LogLine(buf);
    }
}

static HRESULT InsertAtSelection(ITfContext* ctx, TfEditCookie ec, const std::wstring& text) {
    if (!ctx || text.empty()) return E_INVALIDARG;
    ITfInsertAtSelection* ins = nullptr;
    HRESULT hr = ctx->QueryInterface(IID_ITfInsertAtSelection, (void**)&ins);
    if (SUCCEEDED(hr) && ins) {
        hr = ins->InsertTextAtSelection(ec, 0, text.c_str(), (LONG)text.size(), nullptr);
        ins->Release();
        if (SUCCEEDED(hr)) return hr;
    }
    // 兜底：替换当前 selection
    TF_SELECTION sel{};
    ULONG fetched = 0;
    hr = ctx->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &fetched);
    if (SUCCEEDED(hr) && fetched == 1 && sel.range) {
        hr = sel.range->SetText(ec, 0, text.c_str(), (LONG)text.size());
        if (SUCCEEDED(hr)) {
            sel.range->Collapse(ec, TF_ANCHOR_END);
            ctx->SetSelection(ec, 1, &sel);
        }
        sel.range->Release();
        return hr;
    }
    return E_FAIL;
}

void TextService::DoEdit(int op, const std::wstring& text, ITfContext* ctx, TfEditCookie ec) {
    switch (op) {
    case kOpUpdate: {
        if (!composition_) {
            if (!ctx) return;
            TF_SELECTION sel{};
            ULONG fetched = 0;
            if (FAILED(ctx->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &fetched)) || fetched == 0 || !sel.range) return;
            ITfContextComposition* cc = nullptr;
            if (SUCCEEDED(ctx->QueryInterface(IID_ITfContextComposition, (void**)&cc)) && cc) {
                ITfComposition* comp = nullptr;
                HRESULT hr = cc->StartComposition(ec, sel.range, static_cast<ITfCompositionSink*>(this), &comp);
                cc->Release();
                if (SUCCEEDED(hr) && comp) {
                    composition_ = comp;  // 持有引用
                    ITfRange* range = nullptr;
                    if (SUCCEEDED(comp->GetRange(&range)) && range) range_ = range;
                }
            }
            sel.range->Release();
        }
        if (composition_ && range_) {
            range_->SetText(ec, 0, text.c_str(), (LONG)text.size());
        }
        break;
    }
    case kOpCommit: {
        if (composition_ && range_) {
            range_->SetText(ec, 0, text.c_str(), (LONG)text.size());
            // 上屏后把光标显式移到文本末尾：否则宿主（记事本等）可能把光标留在插入点之前，
            // 下一次组字就会插到刚上屏的文字前面（多词连打时顺序颠倒）。
            range_->Collapse(ec, TF_ANCHOR_END);
            if (ctx) {
                TF_SELECTION sel{};
                sel.range = range_;
                ctx->SetSelection(ec, 1, &sel);
            }
            ITfComposition* comp = composition_;
            composition_ = nullptr;
            range_->Release();
            range_ = nullptr;
            comp->EndComposition(ec);
            comp->Release();
        } else {
            HRESULT ihr = InsertAtSelection(ctx, ec, text);
            if (FAILED(ihr)) {
                char buf[128];
                std::snprintf(buf, sizeof(buf), "commit-insert FAIL hr=0x%08lx len=%zu", (unsigned long)ihr, text.size());
                LogLine(buf);
            }
        }
        break;
    }
    case kOpCancel: {
        if (composition_ && range_) {
            range_->SetText(ec, 0, L"", 0);
            ITfComposition* comp = composition_;
            composition_ = nullptr;
            range_->Release();
            range_ = nullptr;
            comp->EndComposition(ec);
            comp->Release();
        }
        break;
    }
    case kOpInsert: {
        HRESULT ihr = InsertAtSelection(ctx, ec, text);
        if (FAILED(ihr)) {
            char buf[128];
            std::snprintf(buf, sizeof(buf), "insert FAIL hr=0x%08lx len=%zu", (unsigned long)ihr, text.size());
            LogLine(buf);
        }
        break;
    }
    }
}

void TextService::ApplyUpdate(ITfContext* pic) {
    RequestEdit(kOpUpdate, Utf8ToWide(engine_.display()), pic);
}

void TextService::ApplyCommit(ITfContext* pic, const std::wstring& text) {
    RequestEdit(kOpCommit, text, pic);
}

void TextService::ApplyInsert(ITfContext* pic, const std::wstring& text) {
    RequestEdit(kOpInsert, text, pic);
}

void TextService::CancelComposition(ITfContext* pic) {
    if (composition_) RequestEdit(kOpCancel, L"", pic);
    composing_ = false;
    page_ = 0;
    engine_.Clear();
    assoc_.clear();
    candWnd_.Hide();
}

STDMETHODIMP TextService::OnCompositionTerminated(TfEditCookie /*ecWrite*/, ITfComposition* pComposition) {
    if (pComposition == composition_) {
        if (range_) { range_->Release(); range_ = nullptr; }
        if (composition_) { composition_->Release(); composition_ = nullptr; }
        composing_ = false;
        page_ = 0;
        engine_.Clear();
        candWnd_.Hide();
    }
    return S_OK;
}

// ---------- 候选窗 ----------
POINT TextService::CaretPoint() const {
    POINT pt{0, 0};
    GUITHREADINFO gti{};
    gti.cbSize = sizeof(gti);
    if (GetGUIThreadInfo(0, &gti) && gti.hwndActive) {
        // 校验 rcCaret：Chromium/Electron 类宿主（豆包、VS Code、浏览器等）不向 TSF 暴露 caret，
        // rcCaret 全为 0。若直接采用会把候选窗钉在窗口左上角，必须走兜底。
        const RECT rc = gti.rcCaret;
        if (!IsRectEmpty(&rc) && (rc.left != 0 || rc.top != 0 || rc.right != 0 || rc.bottom != 0)) {
            pt.x = rc.left;
            pt.y = rc.bottom;
            if (ClientToScreen(gti.hwndActive, &pt)) return pt;
        }
        // 兜底 1：挂到前台线程输入队列读 GetCaretPos
        const DWORD tid = GetWindowThreadProcessId(gti.hwndActive, nullptr);
        const DWORD cur = GetCurrentThreadId();
        const bool attached = tid && tid != cur && AttachThreadInput(cur, tid, TRUE);
        POINT cp{0, 0};
        bool got = GetCaretPos(&cp) && (cp.x != 0 || cp.y != 0) && ClientToScreen(gti.hwndActive, &cp);
        if (attached) AttachThreadInput(cur, tid, FALSE);
        if (got) return cp;
    }
    // 兜底 2：用鼠标位置（打字时通常就在附近，总比钉在左上角好）
    GetCursorPos(&pt);
    return pt;
}

void TextService::ShowCandidates() {
    int total = engine_.candidateCount();
    if (total == 0) { candWnd_.Hide(); return; }
    int pageCount = (total + pageSize_ - 1) / pageSize_;
    if (page_ >= pageCount) page_ = pageCount - 1;
    if (page_ < 0) page_ = 0;
    std::vector<std::wstring> items;
    for (int i = page_ * pageSize_; i < total && i < (page_ + 1) * pageSize_; ++i)
        items.push_back(engine_.candidate(i).text);
    // 触摸键盘弹出时：查询其屏幕区域，候选窗会避让到键盘上方
    UpdateKeyboardState();
    HWND owner = GetForegroundWindow();
    candWnd_.Show(items, page_, pageCount, page_ > 0, page_ + 1 < pageCount, CaretPoint(), owner);
}

void TextService::CommitIndex(ITfContext* pic, int idx) {
    if (idx < 0 || idx >= engine_.candidateCount()) return;
    std::wstring text = engine_.Commit(idx);  // 内部已学习 + 保存 + Clear
    composing_ = false;
    page_ = 0;
    assoc_.clear();
    candWnd_.Hide();
    ApplyCommit(pic, text);
    StartAssoc(pic);   // v3.0：上屏后立刻给出「下一个词」联想（可连续链式选词）
}

// ---- 智能联想（v3.0）----
void TextService::StartAssoc(ITfContext* /*pic*/) {
    assoc_.clear();
    if (!assocEnabled_ || !engine_.hasBigram()) return;
    assoc_ = engine_.Predict(9);
    if (assoc_.empty()) return;
    ShowAssoc();
}

void TextService::ShowAssoc() {
    if (assoc_.empty()) return;
    std::vector<std::wstring> items;
    items.reserve(assoc_.size());
    for (const auto& pr : assoc_) items.push_back(pr.text);
    UpdateKeyboardState();
    candWnd_.Show(items, 0, 1, false, false, CaretPoint(), GetForegroundWindow());
}

void TextService::ClearAssoc() {
    if (assoc_.empty()) return;
    assoc_.clear();
    if (!composing_) candWnd_.Hide();
}

void TextService::CommitAssocIndex(ITfContext* pic, int idx) {
    if (idx < 0 || idx >= (int)assoc_.size()) return;
    const int wid = assoc_[(size_t)idx].wordId;
    std::wstring text = engine_.CommitPrediction(wid);   // 学习 + 上下文推进到该词
    if (text.empty()) { ClearAssoc(); return; }
    ApplyInsert(pic, text);
    assoc_ = engine_.Predict(9);                         // 继续链式联想
    if (assoc_.empty()) candWnd_.Hide();
    else ShowAssoc();
}

void TextService::OnCandidateClick(int index) {
    if (!composing_) {
        if (!assoc_.empty()) CommitAssocIndex(ctx_, index);
        return;
    }
    if (index < 0 || index >= engine_.candidateCount()) return;
    CommitIndex(ctx_, index);
}

void TextService::OnWheel(int dir) {
    if (!composing_) return;
    int total = engine_.candidateCount();
    int pageCount = (total + pageSize_ - 1) / pageSize_;
    int np = page_ + dir;
    if (np >= 0 && np < pageCount) { page_ = np; ShowCandidates(); }
}

// ---------- 标点映射 ----------
bool TextService::MapPunct(WPARAM vkey, wchar_t out[2], bool advance) const {
    if (!punctChinese_) return false;   // 英文标点模式：全部放行给宿主
    bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    out[1] = 0;
    switch (vkey) {
    case VK_OEM_COMMA:  out[0] = shift ? 0x300A : 0xFF0C; return true;   // ，《
    case VK_OEM_PERIOD: out[0] = shift ? 0x300B : 0x3002; return true;   // 。》
    case VK_OEM_1:      out[0] = shift ? 0xFF1A : 0xFF1B; return true;   // ；：
    case VK_OEM_2:      out[0] = shift ? 0xFF1F : 0x3001; return true;   // 、？
    case '1': if (shift) { out[0] = 0xFF01; return true; } return false; // ！
    case '9': if (shift) { out[0] = 0xFF08; return true; } return false; // （  (Shift+9)
    case '0': if (shift) { out[0] = 0xFF09; return true; } return false; // ）  (Shift+0)
    case VK_OEM_7:      // 双引号：Shift+' → “ ” 自动配对（无 Shift 的 ' 是拼音分隔符/英文单引号，不映射）
        if (shift) { out[0] = dqOpen_ ? 0x201D : 0x201C; if (advance) dqOpen_ = !dqOpen_; return true; }
        return false;
    case VK_OEM_3:      out[0] = shift ? 0xFF5E : 0x00B7; return true;   // ·～
    case VK_OEM_4:      out[0] = shift ? 0x300A : 0x300C; return true;   // 【「
    case VK_OEM_6:      out[0] = shift ? 0x300B : 0x300D; return true;   // 】」
    case VK_OEM_5:      out[0] = shift ? 0xFF5C : 0x3001; return true;   // 、｜
    default: return false;
    }
}

// ---------- 按键 ----------
STDMETHODIMP TextService::OnTestKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, WINBOOL* pfEaten) {
    *pfEaten = FALSE;
    if (!activated_ || !pic) return S_OK;
    const WPARAM k = wParam;
    if (LOWORD(k) == VK_PACKET) {   // 触摸键盘 / SendInput 的 Unicode 字符
        wchar_t c = 0;
        bool ok = DecodePacketChar(k, lParam, &c);
        if (ok) *pfEaten = PacketEaten(c) ? TRUE : FALSE;
        return S_OK;
    }
    if (k == VK_SHIFT || k == VK_CONTROL || k == VK_MENU) return S_OK;
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (ctrl || alt) return S_OK;
    if (!composing_ && !assoc_.empty()) {
        if ((k >= '1' && k <= '9') || k == VK_ESCAPE || k == VK_SPACE) { *pfEaten = TRUE; return S_OK; }
    }
    if (composing_) {
        if ((k >= 'A' && k <= 'Z') || k == VK_BACK || k == VK_SPACE || k == VK_RETURN || k == VK_ESCAPE ||
            (k >= '1' && k <= '9') || k == VK_LEFT || k == VK_RIGHT || k == VK_PRIOR || k == VK_NEXT ||
            k == VK_OEM_7 || k == VK_OEM_COMMA || k == VK_OEM_PERIOD) {
            *pfEaten = TRUE;
        }
        // - / = 翻页（与主流拼音一致）；按住 Shift 时放行给宿主输出 _ +
        if ((k == VK_OEM_MINUS || k == VK_OEM_PLUS) && !(GetKeyState(VK_SHIFT) & 0x8000)) *pfEaten = TRUE;
        wchar_t pp[2];
        if (MapPunct(k, pp)) *pfEaten = TRUE;   // 组合中按标点：提交首选 + 上屏标点
        return S_OK;
    }
    if (!chineseMode_) return S_OK;
    if (k >= 'A' && k <= 'Z') { *pfEaten = TRUE; return S_OK; }
    wchar_t p[2];
    if (MapPunct(k, p)) *pfEaten = TRUE;
    return S_OK;
}

STDMETHODIMP TextService::OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, WINBOOL* pfEaten) {
    *pfEaten = FALSE;
    if (!activated_) return S_OK;
    const WPARAM k = wParam;
    if (k == VK_SHIFT) {
        if (!(lParam & 0x40000000)) {
            shiftDown_ = true;
            // Ctrl/Alt 已按下（如 Ctrl+Shift 切键盘）不算「单独单击 Shift」
            bool held = (GetKeyState(VK_CONTROL) & 0x8000) != 0 || (GetKeyState(VK_MENU) & 0x8000) != 0;
            shiftAlone_ = !held;
        }
        return S_OK;
    }
    if (k == VK_CONTROL || k == VK_MENU) { shiftAlone_ = false; return S_OK; }
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (ctrl || alt) { shiftAlone_ = false; if (composing_) CancelComposition(pic); ClearAssoc(); return S_OK; }
    if (k != VK_SHIFT) shiftAlone_ = false;

    if (!pic) pic = ctx_;
    if (!pic) return S_OK;

    EnsureEngine();
    CheckSettings();

    // 联想状态：1-9 / 空格 选词（选中后继续链式联想）；Esc / 退格 收起；其它键收起联想后照常处理
    if (!composing_ && !assoc_.empty()) {
        if (k >= '1' && k <= '9') {
            int idx = (int)(k - '1');
            if (idx < (int)assoc_.size()) { SetContext(pic); CommitAssocIndex(pic, idx); }
            *pfEaten = TRUE;
            return S_OK;
        }
        if (k == VK_SPACE) { SetContext(pic); CommitAssocIndex(pic, 0); *pfEaten = TRUE; return S_OK; }
        if (k == VK_ESCAPE || k == VK_BACK) { ClearAssoc(); *pfEaten = TRUE; return S_OK; }
        ClearAssoc();
    }

    if (LOWORD(k) == VK_PACKET) {   // 触摸键盘 / SendInput 的 Unicode 字符
        wchar_t c = 0;
        bool ok = DecodePacketChar(k, lParam, &c);
        if (ok) HandlePacketChar(pic, c, pfEaten);
        return S_OK;
    }
    if (!composing_) {
        if (!chineseMode_) return S_OK;
        if (k >= 'A' && k <= 'Z') {
            SetContext(pic);
            engine_.Clear();
            engine_.Append((char)tolower((int)k));
            composing_ = true;
            page_ = 0;
            ApplyUpdate(pic);
            ShowCandidates();
            *pfEaten = TRUE;
            return S_OK;
        }
        wchar_t p[2];
        if (MapPunct(k, p, true)) {
            SetContext(pic);
            ApplyInsert(pic, std::wstring(p));
            *pfEaten = TRUE;
        }
        return S_OK;
    }

    // ---- 组合中 ----
    SetContext(pic);
    if (k >= 'A' && k <= 'Z') {
        engine_.Append((char)tolower((int)k));
        page_ = 0;
        ApplyUpdate(pic);
        ShowCandidates();
        *pfEaten = TRUE;
        return S_OK;
    }
    if (k == VK_OEM_7 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        engine_.Append('\'');
        ApplyUpdate(pic);
        ShowCandidates();
        *pfEaten = TRUE;
        return S_OK;
    }
    if (k == VK_BACK) {
        engine_.Backspace();
        page_ = 0;
        if (engine_.display().empty()) CancelComposition(pic);
        else { ApplyUpdate(pic); ShowCandidates(); }
        *pfEaten = TRUE;
        return S_OK;
    }
    bool shiftHeld = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    if (k == VK_SPACE) {
        if (engine_.candidateCount() > 0) {
            CommitIndex(pic, std::min(page_ * pageSize_, engine_.candidateCount() - 1));
        } else {
            // 无候选：把拼音字母原样上屏（与多数输入法一致）
            std::wstring raw = Utf8ToWide(engine_.display());
            engine_.Clear();
            composing_ = false;
            page_ = 0;
            candWnd_.Hide();
            ApplyCommit(pic, raw);
        }
        *pfEaten = TRUE;
        return S_OK;
    }
    if (k == VK_RETURN) {
        // 回车：把当前拼音字母原样上屏
        std::wstring raw = Utf8ToWide(engine_.display());
        engine_.Clear();
        composing_ = false;
        page_ = 0;
        candWnd_.Hide();
        ApplyCommit(pic, raw);
        *pfEaten = TRUE;
        return S_OK;
    }
    if (k == VK_ESCAPE) {
        CancelComposition(pic);
        *pfEaten = TRUE;
        return S_OK;
    }
    if (k >= '1' && k <= '9' && !shiftHeld) {
        int idx = page_ * pageSize_ + (int)(k - '1');
        if (idx < engine_.candidateCount()) CommitIndex(pic, idx);
        *pfEaten = TRUE;
        return S_OK;
    }
    if (k == VK_LEFT || k == VK_PRIOR || (k == VK_OEM_MINUS && !shiftHeld)) {
        if (page_ > 0) { --page_; ShowCandidates(); }
        *pfEaten = TRUE;
        return S_OK;
    }
    if (k == VK_RIGHT || k == VK_NEXT || (k == VK_OEM_PLUS && !shiftHeld)) {
        int total = engine_.candidateCount();
        if ((page_ + 1) * pageSize_ < total) { ++page_; ShowCandidates(); }
        *pfEaten = TRUE;
        return S_OK;
    }
    // 组合中按标点：提交当前首选候选 + 上屏中文标点
    {
        wchar_t pk[2];
        if (MapPunct(k, pk, true)) {
            std::wstring text;
            if (engine_.candidateCount() > 0) text = engine_.Commit(std::min(page_ * pageSize_, engine_.candidateCount() - 1));
            else text = Utf8ToWide(engine_.display());
            engine_.Clear();
            composing_ = false;
            page_ = 0;
            candWnd_.Hide();
            text += pk;
            ApplyCommit(pic, text);
            *pfEaten = TRUE;
            return S_OK;
        }
    }
    // 其它键：结束组合并把该键放行
    CancelComposition(pic);
    return S_OK;
}

STDMETHODIMP TextService::OnKeyUp(ITfContext* pic, WPARAM wParam, LPARAM /*lParam*/, WINBOOL* pfEaten) {
    *pfEaten = FALSE;
    if (!activated_) return S_OK;
    if (wParam == VK_SHIFT) {
        shiftDown_ = false;
        if (shiftAlone_) {
            shiftAlone_ = false;
            if (!composing_) {
                chineseMode_ = !chineseMode_;
                // 写回 settings.ini：状态栏与所有宿主窗口的输入法实例共享同一个模式
                WritePrivateProfileStringW(L"general", L"chinese", chineseMode_ ? L"1" : L"0", SettingsPath().c_str());
                char buf[64];
                std::snprintf(buf, sizeof(buf), "mode=%s", chineseMode_ ? "CN" : "EN");
                LogLine(buf);
            }
        }
    }
    return S_OK;
}

// ---------- ITfFunctionProvider / ITfFnGetPreferredTouchKeyboardLayout ----------
STDMETHODIMP TextService::GetType(GUID* guid) {
    if (!guid) return E_INVALIDARG;
    *guid = CLSID_TextService;
    return S_OK;
}
STDMETHODIMP TextService::GetDescription(BSTR* desc) {
    if (!desc) return E_INVALIDARG;
    *desc = SysAllocString(L"许愿输入法");
    return *desc ? S_OK : E_OUTOFMEMORY;
}
STDMETHODIMP TextService::GetFunction(REFGUID rguid, REFIID riid, IUnknown** ppunk) {
    if (!ppunk) return E_INVALIDARG;
    *ppunk = nullptr;
    if (IsEqualGUID(rguid, GUID_NULL)) return QueryInterface(riid, (void**)ppunk);
    return E_NOINTERFACE;
}
STDMETHODIMP TextService::GetDisplayName(BSTR* name) {
    if (!name) return E_INVALIDARG;
    *name = SysAllocString(L"许愿输入法 · 触屏优化布局");
    return *name ? S_OK : E_OUTOFMEMORY;
}
STDMETHODIMP TextService::GetLayout(TKBLayoutType* pTKBLayoutType, WORD* pwPreferredLayoutId) {
    if (!pTKBLayoutType || !pwPreferredLayoutId) return E_INVALIDARG;
    // 让 Win10/11 触摸键盘切到「简体中文拼音」触控优化布局（带候选翻页键的 9 宫格拼音）
    *pTKBLayoutType = TKBLT_OPTIMIZED;
    *pwPreferredLayoutId = kTkbSimplifiedChinesePinyin;  // 0x0804
    return S_OK;
}

// ---------- 触摸键盘避让（IFrameworkInputPane） ----------
void TextService::UpdateKeyboardState() {
    if (!inputPane_) {
        IFrameworkInputPane* pane = nullptr;
        HRESULT hr = CoCreateInstance(CLSID_FrameworkInputPane_, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_IFrameworkInputPane_, (void**)&pane);
        if (SUCCEEDED(hr) && pane) {
            inputPane_ = pane;
            if (!paneHandler_) paneHandler_ = new InputPaneHandler();
            LogLine("InputPane ready");
        }
    }
    if (!inputPane_) { kbVisible_ = false; return; }
    IFrameworkInputPane* pane = static_cast<IFrameworkInputPane*>(inputPane_);
    // 跟随前台窗口重新挂接显隐通知（切应用后 host hwnd 会变）
    HWND fg = GetForegroundWindow();
    if (fg && fg != paneHwnd_ && paneHandler_) {
        if (paneCookie_) { pane->Unadvise(paneCookie_); paneCookie_ = 0; }
        if (SUCCEEDED(pane->AdviseWithHWND(fg, paneHandler_, &paneCookie_))) paneHwnd_ = fg;
    }
    RECT rc{};
    if (SUCCEEDED(pane->Location(&rc)) && rc.bottom > rc.top && rc.right > rc.left) {
        kbRect_ = rc;
        kbVisible_ = true;
    } else {
        kbVisible_ = false;
    }
    CandidateWindow::SetKeyboardRect(kbVisible_, kbRect_);
}

void TextService::OnKeyboardChanged(bool shown, const RECT* rc) {
    if (shown && rc && rc->bottom > rc->top && rc->right > rc->left) {
        kbRect_ = *rc;
        kbVisible_ = true;
    } else if (!shown) {
        kbVisible_ = false;
    }
    CandidateWindow::SetKeyboardRect(kbVisible_, kbRect_);
    if (composing_ && !engine_.display().empty()) ShowCandidates();  // 键盘弹出/收起时重排候选窗
    else if (!composing_ && !assoc_.empty()) ShowAssoc();
}

// ---------- 触摸键盘 Unicode 字符（VK_PACKET） ----------
// OnTestKeyDown 与 OnKeyDown 必须给出一致的吃键判断
bool TextService::PacketEaten(wchar_t c) const {
    if (c == kTkbNextPage || c == kTkbPrevPage) return composing_;
    if (composing_) return true;   // 组合中触摸键盘发来的任何字符都先由输入法接管
    if (!assoc_.empty()) {
        if ((c >= '1' && c <= '9') || c == 0x1B || c == ' ') return true;
    }
    if (!chineseMode_) return false;
    wchar_t l = (c >= 'A' && c <= 'Z') ? (wchar_t)(c - 'A' + 'a') : c;
    return (l >= 'a' && l <= 'z') || TouchPunct(c) != 0;
}

bool TextService::HandlePacketChar(ITfContext* pic, wchar_t c, WINBOOL* pfEaten) {
    *pfEaten = FALSE;
    if (!pic) pic = ctx_;
    if (!pic) return false;
    EnsureEngine();
    CheckSettings();

    // 触摸优化布局的「候选页」键：0xF003 下一页 / 0xF004 上一页
    if (c == kTkbNextPage || c == kTkbPrevPage) {
        if (!composing_) return false;
        SetContext(pic);
        int total = engine_.candidateCount();
        int pageCount = (total + pageSize_ - 1) / pageSize_;
        int np = page_ + (c == kTkbNextPage ? 1 : -1);
        if (np >= 0 && np < pageCount) { page_ = np; ShowCandidates(); }
        *pfEaten = TRUE;
        return true;
    }

    wchar_t letter = (c >= 'A' && c <= 'Z') ? (wchar_t)(c - 'A' + 'a') : c;

    if (!composing_ && !assoc_.empty()) {
        if (c >= '1' && c <= '9') {
            SetContext(pic);
            CommitAssocIndex(pic, (int)(c - '1'));
            *pfEaten = TRUE;
            return true;
        }
        if (c == ' ') { SetContext(pic); CommitAssocIndex(pic, 0); *pfEaten = TRUE; return true; }
        if (c == 0x1B || c == '\b' || c == 0x7F) { ClearAssoc(); *pfEaten = TRUE; return true; }
        ClearAssoc();   // 其它字符：收起联想后走正常输入流程
    }

    if (!composing_) {
        if (!chineseMode_) return false;
        if (letter >= 'a' && letter <= 'z') {
            SetContext(pic);
            engine_.Clear();
            engine_.Append((char)letter);
            composing_ = true;
            page_ = 0;
            ApplyUpdate(pic);
            ShowCandidates();
            *pfEaten = TRUE;
            return true;
        }
        wchar_t mapped = TouchPunct(c);
        if (mapped) {
            SetContext(pic);
            ApplyInsert(pic, std::wstring(1, mapped));
            *pfEaten = TRUE;
            return true;
        }
        return false;
    }

    // ---- 组合中 ----
    SetContext(pic);
    if (letter >= 'a' && letter <= 'z') {
        engine_.Append((char)letter);
        page_ = 0;
        ApplyUpdate(pic);
        ShowCandidates();
        *pfEaten = TRUE;
        return true;
    }
    if (c == '\'' || c == 0x2019) {
        engine_.Append('\'');
        ApplyUpdate(pic);
        ShowCandidates();
        *pfEaten = TRUE;
        return true;
    }
    if (c == '\b' || c == 0x7F) {
        engine_.Backspace();
        page_ = 0;
        if (engine_.display().empty()) CancelComposition(pic);
        else { ApplyUpdate(pic); ShowCandidates(); }
        *pfEaten = TRUE;
        return true;
    }
    if (c == ' ') {
        if (engine_.candidateCount() > 0) {
            CommitIndex(pic, std::min(page_ * pageSize_, engine_.candidateCount() - 1));
        } else {
            std::wstring raw = Utf8ToWide(engine_.display());
            engine_.Clear();
            composing_ = false;
            page_ = 0;
            candWnd_.Hide();
            ApplyCommit(pic, raw);
        }
        *pfEaten = TRUE;
        return true;
    }
    if (c == '\r' || c == '\n') {
        std::wstring raw = Utf8ToWide(engine_.display());
        engine_.Clear();
        composing_ = false;
        page_ = 0;
        candWnd_.Hide();
        ApplyCommit(pic, raw);
        *pfEaten = TRUE;
        return true;
    }
    if (c == 0x1B) {
        CancelComposition(pic);
        *pfEaten = TRUE;
        return true;
    }
    if (c >= '1' && c <= '9') {
        int idx = page_ * pageSize_ + (int)(c - '1');
        if (idx < engine_.candidateCount()) CommitIndex(pic, idx);
        *pfEaten = TRUE;
        return true;
    }
    wchar_t mapped = TouchPunct(c);
    if (mapped) {
        std::wstring text;
        if (engine_.candidateCount() > 0) text = engine_.Commit(std::min(page_ * pageSize_, engine_.candidateCount() - 1));
        else text = Utf8ToWide(engine_.display());
        engine_.Clear();
        composing_ = false;
        page_ = 0;
        candWnd_.Hide();
        text.push_back(mapped);
        ApplyCommit(pic, text);
        *pfEaten = TRUE;
        return true;
    }
    // 其它可打印字符：结束组合并把字符原样上屏
    CancelComposition(pic);
    if (c >= 0x20) {
        ApplyInsert(pic, std::wstring(1, c));
        *pfEaten = TRUE;
        return true;
    }
    return false;
}

} // namespace xuyuan