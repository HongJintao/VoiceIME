// VoiceIME 触摸键盘（Win10/11 触控优化布局）相关的补充定义
// llvm-mingw 的 windows 头里没有 ctffunc.h，这里按 Windows SDK 原样补出所需接口。
#pragma once
#include <windows.h>
#include <msctf.h>

namespace voiceime {

// 与 SDK 的 TKBLayoutType 一致
typedef enum TKBLayoutType {
    TKBLT_UNDEFINED = 0,
    TKBLT_CLASSIC = 1,
    TKBLT_OPTIMIZED = 2
} TKBLayoutType;

// TKBL_OPT_SIMPLIFIED_CHINESE_PINYIN
const WORD kTkbSimplifiedChinesePinyin = 0x0804;

// 触摸优化布局里「候选翻页键」由触摸键盘用 SendInput 发出的 Unicode 专用区字符
const wchar_t kTkbNextPage = 0xF003;  // 下一页
const wchar_t kTkbPrevPage = 0xF004;  // 上一页（Shift + 候选页键）

// 轻量消除（light dismissal）约定的 WinEvent
#ifndef EVENT_OBJECT_IME_SHOW
#define EVENT_OBJECT_IME_SHOW 0x8027
#endif
#ifndef EVENT_OBJECT_IME_HIDE
#define EVENT_OBJECT_IME_HIDE 0x8028
#endif
#ifndef EVENT_OBJECT_IME_CHANGE
#define EVENT_OBJECT_IME_CHANGE 0x8029
#endif

// IID_ITfFnGetPreferredTouchKeyboardLayout（不从 __uuidof 取，保证 mingw / clang 都可用）
// {5F309A41-590A-4ACC-A97F-D8EFFF13FDFC}
inline const GUID IID_ITfFnGetPreferredTouchKeyboardLayout_ = {
    0x5f309a41, 0x590a, 0x4acc, {0xa9, 0x7f, 0xd8, 0xef, 0xff, 0x13, 0xfd, 0xfc}};

// IFrameworkInputPane / IFrameworkInputPaneHandler：触摸键盘（InputPane）占用的屏幕区域与显隐通知。
// mingw 的 shobjidl.h 在默认 _WIN32_WINNT=0x601 下不展开这两个接口，这里按 Windows SDK 原样补出。
// IFrameworkInputPaneHandler {226c537b-1e76-4d9e-a760-33db29922f18}
inline const GUID IID_IFrameworkInputPaneHandler_ = {
    0x226c537b, 0x1e76, 0x4d9e, {0xa7, 0x60, 0x33, 0xdb, 0x29, 0x92, 0x2f, 0x18}};
// IFrameworkInputPane {5752238b-24f0-495a-82f1-2fd593056796}
inline const GUID IID_IFrameworkInputPane_ = {
    0x5752238b, 0x24f0, 0x495a, {0x82, 0xf1, 0x2f, 0xd5, 0x93, 0x05, 0x67, 0x96}};
// CLSID_FrameworkInputPane {D5120AA3-46BA-44C5-822D-CA8092C1FC72}
inline const GUID CLSID_FrameworkInputPane_ = {
    0xd5120aa3, 0x46ba, 0x44c5, {0x82, 0x2d, 0xca, 0x80, 0x92, 0xc1, 0xfc, 0x72}};

} // namespace voiceime

MIDL_INTERFACE("226c537b-1e76-4d9e-a760-33db29922f18")
IFrameworkInputPaneHandler : public IUnknown
{
public:
    virtual HRESULT STDMETHODCALLTYPE Showing(RECT* prcInputPaneScreenLocation, WINBOOL fEnsureFocusedElementInView) = 0;
    virtual HRESULT STDMETHODCALLTYPE Hiding(WINBOOL fEnsureFocusedElementInView) = 0;
};

MIDL_INTERFACE("5752238b-24f0-495a-82f1-2fd593056796")
IFrameworkInputPane : public IUnknown
{
public:
    virtual HRESULT STDMETHODCALLTYPE Advise(IUnknown* pWindow, IFrameworkInputPaneHandler* pHandler, DWORD* pdwCookie) = 0;
    virtual HRESULT STDMETHODCALLTYPE AdviseWithHWND(HWND hwnd, IFrameworkInputPaneHandler* pHandler, DWORD* pdwCookie) = 0;
    virtual HRESULT STDMETHODCALLTYPE Unadvise(DWORD dwCookie) = 0;
    virtual HRESULT STDMETHODCALLTYPE Location(RECT* prcInputPaneScreenLocation) = 0;
};

// ITfFnGetPreferredTouchKeyboardLayout : ITfFunction（见 ctffunc.h）
// {5F309A41-590A-4ACC-A97F-D8EFFF13FDFC}
MIDL_INTERFACE("5F309A41-590A-4ACC-A97F-D8EFFF13FDFC")
ITfFnGetPreferredTouchKeyboardLayout : public ITfFunction
{
public:
    virtual HRESULT STDMETHODCALLTYPE GetLayout(
        voiceime::TKBLayoutType* pTKBLayoutType,
        WORD* pwPreferredLayoutId) = 0;
};