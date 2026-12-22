// XuyuanIME 自绘候选窗实现（GDI 双缓冲；支持鼠标 / 触屏点选 / 翻页按钮 / 触摸键盘避让）
#include "candidate_window.h"
#include "touch_keyboard.h"
#include <algorithm>

namespace xuyuan {

static void (*g_clickHandler)(int) = nullptr;
static void (*g_wheelHandler)(int) = nullptr;
static int g_pageSize = 5;
static CandidateStyle g_style;   // v3.0：DIY 外观（含字号，默认 20）
static bool g_kbVisible = false;
static RECT g_kbRect{};

void CandidateWindow::SetClickHandler(void (*fn)(int)) { g_clickHandler = fn; }
void CandidateWindow::SetWheelHandler(void (*fn)(int)) { g_wheelHandler = fn; }
void CandidateWindow::SetPageSize(int n) { if (n >= 3 && n <= 9) g_pageSize = n; }
void CandidateWindow::SetFontSize(int px) { if (px >= 12 && px <= 40) g_style.fontSize = px; }
void CandidateWindow::SetStyle(const CandidateStyle& s) {
    g_style = s;
    if (g_style.fontSize < 12) g_style.fontSize = 12;
    if (g_style.fontSize > 40) g_style.fontSize = 40;
    if (g_style.corner < 0) g_style.corner = 0;
    if (g_style.corner > 28) g_style.corner = 28;
    if (g_style.padX < 2) g_style.padX = 2;
    if (g_style.padX > 40) g_style.padX = 40;
    if (g_style.padY < 2) g_style.padY = 2;
    if (g_style.padY > 30) g_style.padY = 30;
    if (g_style.gap < 4) g_style.gap = 4;
    if (g_style.gap > 60) g_style.gap = 60;
    if (g_style.itemExtraH < 4) g_style.itemExtraH = 4;
    if (g_style.itemExtraH > 40) g_style.itemExtraH = 40;
    if (g_style.opacity < 30) g_style.opacity = 30;
    if (g_style.opacity > 100) g_style.opacity = 100;
    if (g_style.fontFace.empty()) g_style.fontFace = L"Microsoft YaHei UI";
    if (g_style.idxFontFace.empty()) g_style.idxFontFace = L"Segoe UI";
}
void CandidateWindow::SetKeyboardRect(bool visible, const RECT& rc) { g_kbVisible = visible; g_kbRect = rc; }

CandidateWindow::CandidateWindow() {}
CandidateWindow::~CandidateWindow() { Destroy(); }

int CandidateWindow::Scale(int v) const { return MulDiv(v, dpi_, 96); }

void CandidateWindow::UpdateDpi() {
    HINSTANCE u32 = GetModuleHandleW(L"user32.dll");
    UINT d = 0;
    if (u32 && hwnd_) {
        typedef UINT(WINAPI *PFN_GetDpiForWindow)(HWND);
        auto fn = (PFN_GetDpiForWindow)GetProcAddress(u32, "GetDpiForWindow");
        if (fn) d = fn(hwnd_);
    }
    if (d == 0 && u32) {
        typedef UINT(WINAPI *PFN_GetDpiForSystem)();
        auto fn = (PFN_GetDpiForSystem)GetProcAddress(u32, "GetDpiForSystem");
        if (fn) d = fn();
    }
    if (d == 0) {
        HDC dc = GetDC(nullptr);
        if (dc) { d = (UINT)GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(nullptr, dc); }
    }
    if (d >= 96 && d <= 480) dpi_ = (int)d; else if (dpi_ == 0) dpi_ = 96;
}

static const wchar_t* kWndClass = L"XuyuanIMECandidateWindow";

static void EnsureClass(HINSTANCE hInst) {
    static bool done = false;
    if (done) return;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = CandidateWindow::WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kWndClass;
    RegisterClassExW(&wc);
    done = true;
}

static HFONT MakeFont(int px, const wchar_t* face) {
    return CreateFontW(-px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
}

void CandidateWindow::Show(const std::vector<std::wstring>& items, int page, int pageCount,
                           bool hasPrev, bool hasNext, POINT anchor, HWND owner) {
    HINSTANCE hInst = (HINSTANCE)(intptr_t)GetWindowLongPtrW(GetDesktopWindow(), GWLP_HINSTANCE);
    extern HINSTANCE g_imeModule;
    hInst = g_imeModule ? g_imeModule : hInst;
    EnsureClass(hInst);

    if (!hwnd_) {
        hwnd_ = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            kWndClass, L"XuyuanIME Candidates", WS_POPUP,
            0, 0, 10, 10, nullptr, nullptr, hInst, nullptr);
        if (!hwnd_) return;
        SetWindowLongPtrW(hwnd_, GWLP_USERDATA, (LONG_PTR)this);
    }
    // 作为宿主应用窗口的 owned window：始终浮在宿主之上，宿主最小化时一起隐藏
    if (owner && IsWindow(owner) && owner != owner_) {
        SetWindowLongPtrW(hwnd_, GWLP_HWNDPARENT, (LONG_PTR)owner);
        owner_ = owner;
    }
    UpdateDpi();

    items_ = items;
    page_ = page; pageCount_ = pageCount; hasPrev_ = hasPrev; hasNext_ = hasNext;

    // v3.0：透明度（<100 时才启用分层窗口；100 则保持普通窗口，零额外开销）
    {
        LONG_PTR ex = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
        if (g_style.opacity < 100) {
            if (!(ex & WS_EX_LAYERED)) SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ex | WS_EX_LAYERED);
            SetLayeredWindowAttributes(hwnd_, 0, (BYTE)(g_style.opacity * 255 / 100), LWA_ALPHA);
        } else if (ex & WS_EX_LAYERED) {
            SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ex & ~WS_EX_LAYERED);
        }
    }

    // 量尺寸（样式来自 [ui]：字体、字号、内边距、条目间距均可 DIY；翻页区仍是独立可点按钮）
    HDC hdc = GetDC(hwnd_);
    HFONT fontItem = MakeFont(Scale(g_style.fontSize), g_style.fontFace.c_str());
    int fontIdxPx = g_style.fontSize * 3 / 5 > 12 ? g_style.fontSize * 3 / 5 : 12;
    HFONT fontIdx = MakeFont(Scale(fontIdxPx), g_style.idxFontFace.c_str());
    const int padX = Scale(g_style.padX), padY = Scale(g_style.padY), gap = Scale(g_style.gap);
    const int itemH = Scale(g_style.fontSize + g_style.itemExtraH);
    int x = padX;
    rects_.clear();
    for (size_t i = 0; i < items_.size(); ++i) {
        HGDIOBJ old = SelectObject(hdc, fontItem);
        SIZE si{}; GetTextExtentPoint32W(hdc, items_[i].c_str(), (int)items_[i].size(), &si);
        SelectObject(hdc, fontIdx);
        wchar_t idx[8];
        int num = (int)(page * g_pageSize + i + 1);
        wsprintfW(idx, L"%d", num);
        SIZE sn{}; GetTextExtentPoint32W(hdc, idx, (int)wcslen(idx), &sn);
        int w = sn.cx + Scale(4) + si.cx + Scale(10);
        RECT rc{ x - Scale(5), padY - Scale(2), x + w - Scale(5), padY - Scale(2) + itemH };
        rects_.push_back(rc);
        x += w + gap;
        SelectObject(hdc, old);
    }
    const int tailW = (pageCount > 1) ? Scale(112) : 0;
    width_ = x - gap + padX + tailW;
    height_ = itemH + padY * 2;
    if (pageCount > 1) {
        int btn = Scale(44);
        int bx = width_ - padX - tailW;
        prevRect_ = { bx, padY, bx + btn, padY + itemH };
        nextRect_ = { width_ - padX - btn, padY, width_ - padX, padY + itemH };
        pageTextRect_ = { prevRect_.right, padY, nextRect_.left, padY + itemH };
    } else {
        prevRect_ = nextRect_ = pageTextRect_ = RECT{0, 0, 0, 0};
    }
    DeleteObject(fontItem); DeleteObject(fontIdx);
    ReleaseDC(hwnd_, hdc);

    // 定位：光标下方；若落进触摸键盘区域 / 超出工作区，则翻到光标行上方并避开键盘
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    HMONITOR mon = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
    RECT work{};
    if (GetMonitorInfoW(mon, &mi)) work = mi.rcWork;
    else { work.left = 0; work.top = 0; work.right = GetSystemMetrics(SM_CXSCREEN); work.bottom = GetSystemMetrics(SM_CYSCREEN); }

    int sx = anchor.x;
    int sy = anchor.y + Scale(6);
    const int margin = Scale(4);
    if (sx + width_ > work.right - margin) sx = work.right - margin - width_;
    if (sx < work.left + margin) sx = work.left + margin;

    auto hitsKb = [&](int y) {
        return g_kbVisible && sx < g_kbRect.right && sx + width_ > g_kbRect.left &&
               y + height_ > g_kbRect.top && y < g_kbRect.bottom;
    };
    if (hitsKb(sy) || sy + height_ > work.bottom - margin) {
        int above = anchor.y - Scale(38) - height_;   // 光标所在行上方
        if (above < work.top + margin) above = work.bottom - margin - height_;
        if (g_kbVisible && hitsKb(above)) above = g_kbRect.top - height_ - margin;
        if (above < work.top + margin) above = work.top + margin;
        sy = above;
    }
    if (sy + height_ > work.bottom - margin) sy = work.bottom - margin - height_;
    if (sy < work.top + margin) sy = work.top + margin;

    bool wasVisible = IsWindowVisible(hwnd_) != FALSE;
    SetWindowPos(hwnd_, HWND_TOPMOST, sx, sy, width_, height_, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(hwnd_, nullptr, TRUE);
    UpdateWindow(hwnd_);
    // 轻量消除（light dismissal）约定事件：让系统/宿主知道 IME 窗口显隐与变化
    NotifyWinEvent(wasVisible ? EVENT_OBJECT_IME_CHANGE : EVENT_OBJECT_IME_SHOW, hwnd_, OBJID_CLIENT, CHILDID_SELF);
}

void CandidateWindow::Hide() {
    if (!hwnd_) return;
    bool was = IsWindowVisible(hwnd_) != FALSE;
    ShowWindow(hwnd_, SW_HIDE);
    if (was) NotifyWinEvent(EVENT_OBJECT_IME_HIDE, hwnd_, OBJID_CLIENT, CHILDID_SELF);
}

bool CandidateWindow::IsVisible() const { return hwnd_ && IsWindowVisible(hwnd_); }

void CandidateWindow::Destroy() {
    if (hwnd_) { DestroyWindow(hwnd_); hwnd_ = nullptr; owner_ = nullptr; }
}

int CandidateWindow::HitTest(int x, int y) const {
    for (size_t i = 0; i < rects_.size(); ++i) {
        if (x >= rects_[i].left && x <= rects_[i].right && y >= rects_[i].top && y <= rects_[i].bottom)
            return page_ * g_pageSize + (int)i;
    }
    if (pageCount_ > 1) {
        if (hasPrev_ && x >= prevRect_.left && x <= prevRect_.right && y >= prevRect_.top && y <= prevRect_.bottom)
            return kHitPrevPage;
        if (hasNext_ && x >= nextRect_.left && x <= nextRect_.right && y >= nextRect_.top && y <= nextRect_.bottom)
            return kHitNextPage;
    }
    return -1;
}

void CandidateWindow::Paint(HDC hdc) {
    RECT rc{}; GetClientRect(hwnd_, &rc);
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    // v3.0 DIY 配色：背景 / 边框 / 高亮 / 文字 / 序号均可配置
    HBRUSH bg = CreateSolidBrush(g_style.bg);
    FillRect(mem, &rc, bg);
    DeleteObject(bg);
    HPEN pen = CreatePen(PS_SOLID, 1, g_style.border);
    HGDIOBJ oldPen = SelectObject(mem, pen);
    HGDIOBJ oldBrush = SelectObject(mem, GetStockObject(NULL_BRUSH));
    RoundRect(mem, 0, 0, rc.right - 1, rc.bottom - 1, Scale(g_style.corner), Scale(g_style.corner));
    SelectObject(mem, oldPen); SelectObject(mem, oldBrush); DeleteObject(pen);

    HFONT fontItem = MakeFont(Scale(g_style.fontSize), g_style.fontFace.c_str());
    int fontIdxPx = g_style.fontSize * 3 / 5 > 12 ? g_style.fontSize * 3 / 5 : 12;
    HFONT fontIdx = MakeFont(Scale(fontIdxPx), g_style.idxFontFace.c_str());

    // 首个候选高亮
    if (!rects_.empty()) {
        HBRUSH hl = CreateSolidBrush(g_style.hiBg);
        HPEN hlp = CreatePen(PS_SOLID, 1, g_style.hiBg);
        HGDIOBJ ob = SelectObject(mem, hl);
        HGDIOBJ op = SelectObject(mem, hlp);
        RECT r = rects_[0];
        int hr = Scale(g_style.corner * 3 / 5);
        if (hr < 2) hr = 2;
        RoundRect(mem, r.left, r.top, r.right, r.bottom, hr, hr);
        SelectObject(mem, ob); SelectObject(mem, op);
        DeleteObject(hl); DeleteObject(hlp);
    }

    SetBkMode(mem, TRANSPARENT);
    for (size_t i = 0; i < items_.size() && i < rects_.size(); ++i) {
        const RECT& r = rects_[i];
        wchar_t idx[8];
        int num = (int)(page_ * g_pageSize + i + 1);
        wsprintfW(idx, L"%d", num);
        HGDIOBJ of = SelectObject(mem, fontIdx);
        SIZE sn{}; GetTextExtentPoint32W(mem, idx, (int)wcslen(idx), &sn);
        int th = Scale(g_style.fontSize) + Scale(fontIdxPx);  // 近似行高
        int ty = r.top + (r.bottom - r.top - th) / 2;
        SetTextColor(mem, (i == 0) ? g_style.hiFg : g_style.idxFg);
        TextOutW(mem, r.left + Scale(5), ty, idx, (int)wcslen(idx));
        SelectObject(mem, fontItem);
        SetTextColor(mem, g_style.fg);
        TextOutW(mem, r.left + Scale(5) + sn.cx + Scale(4), ty, items_[i].c_str(), (int)items_[i].size());
        SelectObject(mem, of);
    }

    // 翻页按钮（可点）+ 页码
    if (pageCount_ > 1) {
        auto centerText = [&](const RECT& r, const wchar_t* s, COLORREF col, HFONT f) {
            HGDIOBJ of = SelectObject(mem, f);
            SetTextColor(mem, col);
            SIZE sz{}; GetTextExtentPoint32W(mem, s, (int)wcslen(s), &sz);
            TextOutW(mem, r.left + (r.right - r.left - sz.cx) / 2, r.top + (r.bottom - r.top - sz.cy) / 2, s, (int)wcslen(s));
            SelectObject(mem, of);
        };
        centerText(prevRect_, L"\u25C0", hasPrev_ ? g_style.hiFg : g_style.border, fontIdx);
        centerText(nextRect_, L"\u25B6", hasNext_ ? g_style.hiFg : g_style.border, fontIdx);
        wchar_t pg[32];
        wsprintfW(pg, L"%d/%d", page_ + 1, pageCount_);
        centerText(pageTextRect_, pg, g_style.idxFg, fontIdx);
    }
    DeleteObject(fontItem); DeleteObject(fontIdx);

    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp); DeleteDC(mem);
}

LRESULT CALLBACK CandidateWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = (CandidateWindow*)(intptr_t)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        if (self) self->Paint(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_DPICHANGED:
        if (self) { self->dpi_ = HIWORD(wParam); InvalidateRect(hwnd, nullptr, TRUE); }
        return 0;
    case WM_LBUTTONDOWN: {
        if (self) {
            int x = (short)LOWORD(lParam), y = (short)HIWORD(lParam);
            int idx = self->HitTest(x, y);
            if (idx >= 0 && g_clickHandler) g_clickHandler(idx);
            else if (idx == kHitPrevPage && g_wheelHandler) g_wheelHandler(-1);
            else if (idx == kHitNextPage && g_wheelHandler) g_wheelHandler(+1);
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        if (g_wheelHandler) g_wheelHandler(GET_WHEEL_DELTA_WPARAM(wParam) > 0 ? -1 : 1);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace xuyuan