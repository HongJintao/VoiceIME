// VoiceIME 自绘候选窗（GDI，分层无激活弹出窗）
#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace voiceime {

class CandidateWindow {
public:
    CandidateWindow();
    ~CandidateWindow();

    void Show(const std::vector<std::wstring>& items, int page, int pageCount,
              bool hasPrev, bool hasNext, POINT anchor);
    void Hide();
    void Destroy();

    // 由窗口过程转发；候选被点击时返回全局候选下标，否则 -1
    int HitTest(int x, int y) const;
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);

    static void SetClickHandler(void (*fn)(int));
    static void SetWheelHandler(void (*fn)(int));
    static void SetPageSize(int n);     // 每页候选数（3~9）
    static void SetFontSize(int px);    // 候选字号（96dpi 基准像素，12~40）

private:
    HWND hwnd_ = nullptr;
    std::vector<std::wstring> items_;
    std::vector<RECT> rects_;
    int page_ = 0, pageCount_ = 1;
    bool hasPrev_ = false, hasNext_ = false;
    int width_ = 0, height_ = 0;

    void Paint(HDC hdc);
    static int Scale(int v);
};

} // namespace voiceime