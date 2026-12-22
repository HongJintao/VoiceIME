// XuyuanIME 自绘候选窗（GDI，无激活弹出窗；面向鼠标 / 触屏 / 手写笔）
#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace xuyuan {

// 候选窗外观样式（v3.0 DIY）：TextService 从 %APPDATA%\XuyuanIME\settings.ini 的 [ui] 段读取后 SetStyle
struct CandidateStyle {
    std::wstring fontFace = L"Microsoft YaHei UI";   // 候选词字体
    std::wstring idxFontFace = L"Segoe UI";          // 序号 / 页码字体
    int fontSize = 20;        // 候选字号（96dpi 基准像素，12~40）
    int corner = 10;          // 窗口圆角
    int padX = 14, padY = 8, gap = 20, itemExtraH = 14;
    int opacity = 100;        // 0~100；100 = 不透明（不走分层窗口，零额外开销）
    COLORREF bg = RGB(255, 255, 255);
    COLORREF fg = RGB(16, 24, 40);
    COLORREF hiBg = RGB(232, 240, 254);
    COLORREF hiFg = RGB(26, 115, 232);       // 高亮序号 / 翻页可用箭头 / 页码强调
    COLORREF idxFg = RGB(102, 112, 133);
    COLORREF border = RGB(208, 213, 221);    // 边框 / 不可用箭头
};

class CandidateWindow {
public:
    CandidateWindow();
    ~CandidateWindow();

    // owner：宿主应用窗口（owned window，保证候选窗始终跟随应用 / 最小化一并隐藏）
    void Show(const std::vector<std::wstring>& items, int page, int pageCount,
              bool hasPrev, bool hasNext, POINT anchor, HWND owner = nullptr);
    void Hide();
    void Destroy();
    bool IsVisible() const;

    // 由窗口过程转发；返回候选下标（页内已换算为全局下标），或
    // kHitPrevPage / kHitNextPage 表示点了翻页按钮，-1 为未命中
    static constexpr int kHitPrevPage = -2;
    static constexpr int kHitNextPage = -3;
    int HitTest(int x, int y) const;
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);

    static void SetClickHandler(void (*fn)(int));
    static void SetWheelHandler(void (*fn)(int));   // 参数：-1=上一页，+1=下一页
    static void SetPageSize(int n);     // 每页候选数（3~9）
    static void SetFontSize(int px);    // 候选字号（96dpi 基准像素，12~40）
    static void SetStyle(const CandidateStyle& s);   // v3.0：DIY 外观（字体/配色/圆角/间距/透明度）
    // 触摸键盘（InputPane）当前占用的屏幕矩形；visible=false 表示未弹出
    static void SetKeyboardRect(bool visible, const RECT& rc);

private:
    HWND hwnd_ = nullptr;
    HWND owner_ = nullptr;
    std::vector<std::wstring> items_;
    std::vector<RECT> rects_;
    RECT prevRect_{}, nextRect_{}, pageTextRect_{};
    int page_ = 0, pageCount_ = 1;
    bool hasPrev_ = false, hasNext_ = false;
    int width_ = 0, height_ = 0;
    int dpi_ = 96;

    void Paint(HDC hdc);
    int Scale(int v) const;
    void UpdateDpi();
};

} // namespace xuyuan