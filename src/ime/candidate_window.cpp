// VoiceIME 自绘候选窗实现
#include "candidate_window.h"
#include <algorithm>

namespace voiceime {

static void (*g_clickHandler)(int) = nullptr;
static void (*g_wheelHandler)(int) = nullptr;
static int g_pageSize = 5;
static int g_fontSize = 20;

void CandidateWindow::SetClickHandler(void (*fn)(int)) { g_clickHandler = fn; }
void CandidateWindow::SetWheelHandler(void (*fn)(int)) { g_wheelHandler = fn; }
void CandidateWindow::SetPageSize(int n) { if (n >= 3 && n <= 9) g_pageSize = n; }
void CandidateWindow::SetFontSize(int px) { if (px >= 12 && px <= 40) g_fontSize = px; }

CandidateWindow::CandidateWindow() {}
CandidateWindow::~CandidateWindow() { Destroy(); }

int CandidateWindow::Scale(int v) {
    static int dpi = 0;
    if (dpi == 0) {
        dpi = 96;
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        if (u32) {
            typedef UINT(WINAPI *PFN_GetDpiForSystem)();
            auto fn = (PFN_GetDpiForSystem)GetProcAddress(u32, "GetDpiForSystem");
            if (fn) { UINT d = fn(); if (d >= 96 && d <= 480) dpi = (int)d; }
        }
    }
    return MulDiv(v, dpi, 96);
}

static const wchar_t* kWndClass = L"VoiceIMECandidateWindow";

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

void CandidateWindow::Show(const std::vector<std::wstring>& items, int page, int pageCount,
                           bool hasPrev, bool hasNext, POINT anchor) {
    HINSTANCE hInst = (HINSTANCE)(intptr_t)GetWindowLongPtrW(GetDesktopWindow(), GWLP_HINSTANCE);
    // 用模块句柄注册类（TextService 在 Activate 前会 SetModuleInstance）
    extern HINSTANCE g_imeModule;
    hInst = g_imeModule ? g_imeModule : hInst;
    EnsureClass(hInst);

    if (!hwnd_) {
        hwnd_ = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            kWndClass, L"VoiceIME Candidates", WS_POPUP,
            0, 0, 10, 10, nullptr, nullptr, hInst, nullptr);
        if (!hwnd_) return;
        SetWindowLongPtrW(hwnd_, GWLP_USERDATA, (LONG_PTR)this);
    }
    items_ = items;
    page_ = page; pageCount_ = pageCount; hasPrev_ = hasPrev; hasNext_ = hasNext;

    // 量尺寸
    HDC hdc = GetDC(hwnd_);
    HGDIOBJ old = nullptr;
    HFONT fontItem = CreateFontW(-Scale(g_fontSize), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
    HFONT fontIdx = CreateFontW(-Scale(g_fontSize * 3 / 5 > 11 ? g_fontSize * 3 / 5 : 11), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    int padX = Scale(14), padY = Scale(8), gap = Scale(18);
    int x = padX;
    rects_.clear();
    for (size_t i = 0; i < items_.size(); ++i) {
        old = SelectObject(hdc, fontItem);
        SIZE si{}; GetTextExtentPoint32W(hdc, items_[i].c_str(), (int)items_[i].size(), &si);
        SelectObject(hdc, fontIdx);
        wchar_t idx[8];
        int num = (int)(page * 5 + i + 1);
        wsprintfW(idx, L"%d", num);
        SIZE sn{}; GetTextExtentPoint32W(hdc, idx, (int)wcslen(idx), &sn);
        int w = sn.cx + Scale(4) + si.cx;
        int h = Scale(g_fontSize + 10);
        RECT rc{ x, padY, x + w, padY + h };
        rects_.push_back(rc);
        x += w + gap;
    }
    // 翻页指示区
    int tailW = (pageCount > 1) ? Scale(56) : 0;
    width_ = x - gap + padX + tailW;
    height_ = Scale(g_fontSize + 26);
    SelectObject(hdc, old);
    DeleteObject(fontItem); DeleteObject(fontIdx);
    ReleaseDC(hwnd_, hdc);

    // 定位（anchor 为光标底部屏幕坐标）
    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sx = anchor.x;
    int sy = anchor.y + Scale(6);
    if (sx + width_ > sw - 4) sx = sw - 4 - width_;
    if (sx < 0) sx = 0;
    SetWindowPos(hwnd_, HWND_TOPMOST, sx, sy, width_, height_, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(hwnd_, nullptr, TRUE);
    UpdateWindow(hwnd_);
}

void CandidateWindow::Hide() {
    if (hwnd_) ShowWindow(hwnd_, SW_HIDE);
}

void CandidateWindow::Destroy() {
    if (hwnd_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }
}

int CandidateWindow::HitTest(int x, int y) const {
    for (size_t i = 0; i < rects_.size(); ++i) {
        if (x >= rects_[i].left && x <= rects_[i].right && y >= rects_[i].top && y <= rects_[i].bottom)
            return page_ * g_pageSize + (int)i;
    }
    return -1;
}

void CandidateWindow::Paint(HDC hdc) {
    RECT rc{}; GetClientRect(hwnd_, &rc);
    // 双缓冲
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    HBRUSH bg = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(mem, &rc, bg);
    DeleteObject(bg);
    // 边框
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(208, 213, 221));
    HGDIOBJ oldPen = SelectObject(mem, pen);
    HGDIOBJ oldBrush = SelectObject(mem, GetStockObject(NULL_BRUSH));
    RoundRect(mem, 0, 0, rc.right - 1, rc.bottom - 1, Scale(10), Scale(10));
    SelectObject(mem, oldPen); SelectObject(mem, oldBrush); DeleteObject(pen);

    // 首个候选高亮
    if (!rects_.empty()) {
        HBRUSH hl = CreateSolidBrush(RGB(232, 240, 254));
        HPEN hlp = CreatePen(PS_SOLID, 1, RGB(232, 240, 254));
        HGDIOBJ ob = SelectObject(mem, hl);
        HGDIOBJ op = SelectObject(mem, hlp);
        RECT r = rects_[0];
        InflateRect(&r, Scale(4), Scale(2));
        RoundRect(mem, r.left, r.top, r.right, r.bottom, Scale(6), Scale(6));
        SelectObject(mem, ob); SelectObject(mem, op);
        DeleteObject(hl); DeleteObject(hlp);
    }

    SetBkMode(mem, TRANSPARENT);
    HFONT fontItem = CreateFontW(-Scale(g_fontSize), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
    HFONT fontIdx = CreateFontW(-Scale(g_fontSize * 3 / 5 > 11 ? g_fontSize * 3 / 5 : 11), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    for (size_t i = 0; i < items_.size() && i < rects_.size(); ++i) {
        const RECT& r = rects_[i];
        wchar_t idx[8];
        int num = (int)(page_ * g_pageSize + i + 1);
        wsprintfW(idx, L"%d", num);
        HGDIOBJ of = SelectObject(mem, fontIdx);
        SIZE sn{}; GetTextExtentPoint32W(mem, idx, (int)wcslen(idx), &sn);
        SetTextColor(mem, (i == 0) ? RGB(26, 115, 232) : RGB(102, 112, 133));
        TextOutW(mem, r.left, r.top + Scale((g_fontSize - 12) / 2 + 4), idx, (int)wcslen(idx));
        SelectObject(mem, fontItem);
        SetTextColor(mem, RGB(16, 24, 40));
        TextOutW(mem, r.left + sn.cx + Scale(4), r.top, items_[i].c_str(), (int)items_[i].size());
        SelectObject(mem, of);
    }
    // 翻页指示
    if (pageCount_ > 1) {
        SetTextColor(mem, RGB(102, 112, 133));
        HGDIOBJ of = SelectObject(mem, fontIdx);
        wchar_t pg[32];
        wsprintfW(pg, L"%s %d/%d %s", hasPrev_ ? L"◀" : L" ", page_ + 1, pageCount_, hasNext_ ? L"▶" : L" ");
        SIZE sp{}; GetTextExtentPoint32W(mem, pg, (int)wcslen(pg), &sp);
        TextOutW(mem, rc.right - sp.cx - Scale(10), (rc.bottom - sp.cy) / 2, pg, (int)wcslen(pg));
        SelectObject(mem, of);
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
    case WM_LBUTTONDOWN: {
        if (self) {
            int x = (short)LOWORD(lParam), y = (short)HIWORD(lParam);
            int idx = self->HitTest(x, y);
            if (idx >= 0 && g_clickHandler) g_clickHandler(idx);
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

} // namespace voiceime