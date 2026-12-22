// VoiceIME 自研 TSF 文本服务实现
#include "text_service.h"
#include "guids.h"
#include <algorithm>
#include <cstdio>

namespace voiceime {

HINSTANCE g_imeModule = nullptr;

static TextService* g_service = nullptr;  // 供候选窗点击回调（同一线程）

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
    path += L"voiceime_ime.log";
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
    std::wstring dir = std::wstring(appdata) + L"\\VoiceIME";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\settings.ini";
}

static int IniInt(const wchar_t* key, int def, const std::wstring& path) {
    return (int)GetPrivateProfileIntW(L"general", key, def, path.c_str());
}

void TextService::LoadSettings() {
    std::wstring path = SettingsPath();
    EngineSettings st;
    st.fuzzyMask = (uint32_t)(IniInt(L"fuzzy_mask", 0, path) & 0x1FF);
    st.abbrev = IniInt(L"abbrev", 1, path) != 0;
    st.prefix = IniInt(L"prefix", 1, path) != 0;
    st.maxCands = 60;
    settings_ = st;
    int ps = IniInt(L"page_size", 5, path);
    if (ps < 3 || ps > 9) ps = 5;
    pageSize_ = ps;
    int fs = IniInt(L"font_size", 20, path);
    if (fs < 12 || fs > 40) fs = 20;
    fontSize_ = fs;
    CandidateWindow::SetPageSize(pageSize_);
    CandidateWindow::SetFontSize(fontSize_);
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
}

void TextService::EnsureEngine() {
    LoadSettings();
    if (engineLoaded_) return;
    wchar_t appdata[MAX_PATH] = {0};
    GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    std::wstring userPath = std::wstring(appdata) + L"\\VoiceIME\\user_dict.tsv";
    CreateDirectoryW((std::wstring(appdata) + L"\\VoiceIME").c_str(), nullptr);

    std::wstring dir = GetExeDir();
    std::wstring candidates[] = {
        dir + L"\\dict\\dictionary.bin",
        dir + L"\\..\\dict\\dictionary.bin",
    };
    for (auto& d : candidates) {
        if (GetFileAttributesW(d.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        if (engine_.Load(W2U8(d), W2U8(userPath))) {
            engineLoaded_ = true;
            char buf[512];
            std::snprintf(buf, sizeof(buf), "engine loaded: %s words=%zu", W2U8(d).c_str(), engine_.wordCount());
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
        pt.x = gti.rcCaret.left;
        pt.y = gti.rcCaret.bottom;
        ClientToScreen(gti.hwndActive, &pt);
    } else {
        GetCursorPos(&pt);
    }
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
    candWnd_.Show(items, page_, pageCount, page_ > 0, page_ + 1 < pageCount, CaretPoint());
}

void TextService::CommitIndex(ITfContext* pic, int idx) {
    if (idx < 0 || idx >= engine_.candidateCount()) return;
    std::wstring text = engine_.Commit(idx);  // 内部已学习 + 保存 + Clear
    composing_ = false;
    page_ = 0;
    candWnd_.Hide();
    ApplyCommit(pic, text);
}

void TextService::OnCandidateClick(int index) {
    if (!composing_ || index < 0 || index >= engine_.candidateCount()) return;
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
bool TextService::MapPunct(WPARAM vkey, wchar_t out[2]) const {
    bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    out[1] = 0;
    switch (vkey) {
    case VK_OEM_COMMA:  out[0] = shift ? 0x3001 : 0xFF0C; return true;   // ，、
    case VK_OEM_PERIOD: out[0] = shift ? 0x00B7 : 0x3002; return true;   // 。·
    case VK_OEM_1:      out[0] = shift ? 0xFF1A : 0xFF1B; return true;   // ；：
    case VK_OEM_2:      out[0] = shift ? 0xFF1F : 0x3001; return true;   // 、？
    case '1': if (shift) { out[0] = 0xFF01; return true; } return false; // ！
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
    if (k == VK_SHIFT || k == VK_CONTROL || k == VK_MENU) return S_OK;
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (ctrl || alt) return S_OK;
    if (composing_) {
        if ((k >= 'A' && k <= 'Z') || k == VK_BACK || k == VK_SPACE || k == VK_RETURN || k == VK_ESCAPE ||
            (k >= '1' && k <= '9') || k == VK_LEFT || k == VK_RIGHT || k == VK_PRIOR || k == VK_NEXT ||
            k == VK_OEM_7 || k == VK_OEM_COMMA || k == VK_OEM_PERIOD) {
            *pfEaten = TRUE;
        }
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
    if (ctrl || alt) { shiftAlone_ = false; if (composing_) CancelComposition(pic); return S_OK; }
    if (k != VK_SHIFT) shiftAlone_ = false;

    if (!pic) pic = ctx_;
    if (!pic) return S_OK;

    EnsureEngine();
    CheckSettings();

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
        if (MapPunct(k, p)) {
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
    if (k == VK_OEM_7) {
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
    if (k == VK_LEFT || k == VK_PRIOR) {
        if (page_ > 0) { --page_; ShowCandidates(); }
        *pfEaten = TRUE;
        return S_OK;
    }
    if (k == VK_RIGHT || k == VK_NEXT) {
        int total = engine_.candidateCount();
        if ((page_ + 1) * pageSize_ < total) { ++page_; ShowCandidates(); }
        *pfEaten = TRUE;
        return S_OK;
    }
    // 组合中按标点：提交当前首选候选 + 上屏中文标点
    {
        wchar_t pk[2];
        if (MapPunct(k, pk)) {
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
                char buf[64];
                std::snprintf(buf, sizeof(buf), "mode=%s", chineseMode_ ? "CN" : "EN");
                LogLine(buf);
            }
        }
    }
    return S_OK;
}

} // namespace voiceime