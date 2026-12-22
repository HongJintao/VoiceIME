// VoiceIME 自绘候选窗（GDI，无激活弹出窗；面向鼠标 / 触屏 / 手写笔）
#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace voiceime {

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

} // namespace voiceime