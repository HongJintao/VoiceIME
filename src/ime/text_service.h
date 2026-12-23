// XuyuanIME 自研 TSF 文本服务
// ITfTextInputProcessor + ITfThreadMgrEventSink + ITfKeyEventSink + ITfCompositionSink
// + ITfFunctionProvider / ITfFnGetPreferredTouchKeyboardLayout（Win10/11 触摸键盘触控优化布局）
#pragma once
#include <windows.h>
#include <msctf.h>
#include <string>
#include <vector>
#include "../engine/engine.hpp"
#include "candidate_window.h"
#include "touch_keyboard.h"

namespace xuyuan {

struct InputPaneHandler;

class TextService final : public ITfTextInputProcessor,
                          public ITfThreadMgrEventSink,
                          public ITfKeyEventSink,
                          public ITfCompositionSink,
                          public ITfFunctionProvider,
                          public ITfFnGetPreferredTouchKeyboardLayout {
public:
    TextService();

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    // ITfTextInputProcessor
    STDMETHODIMP Activate(ITfThreadMgr* ptim, TfClientId tid) override;
    STDMETHODIMP Deactivate() override;

    // ITfThreadMgrEventSink
    STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr*) override { return S_OK; }
    STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr*) override { return S_OK; }
    STDMETHODIMP OnSetFocus(ITfDocumentMgr* pdimFocus, ITfDocumentMgr* pdimPrevFocus) override;
    STDMETHODIMP OnPushContext(ITfContext*) override { return S_OK; }
    STDMETHODIMP OnPopContext(ITfContext*) override { return S_OK; }

    // ITfKeyEventSink
    STDMETHODIMP OnSetFocus(WINBOOL fForeground) override { return S_OK; }
    STDMETHODIMP OnTestKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, WINBOOL* pfEaten) override;
    STDMETHODIMP OnTestKeyUp(ITfContext* pic, WPARAM wParam, LPARAM lParam, WINBOOL* pfEaten) override {
        *pfEaten = FALSE; return S_OK;
    }
    STDMETHODIMP OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, WINBOOL* pfEaten) override;
    STDMETHODIMP OnKeyUp(ITfContext* pic, WPARAM wParam, LPARAM lParam, WINBOOL* pfEaten) override;
    STDMETHODIMP OnPreservedKey(ITfContext* pic, REFGUID rguid, WINBOOL* pfEaten) override {
        *pfEaten = FALSE; return S_OK;
    }

    // ITfCompositionSink
    STDMETHODIMP OnCompositionTerminated(TfEditCookie ecWrite, ITfComposition* pComposition) override;

    // ITfFunctionProvider（触摸键盘通过它查询 ITfFnGetPreferredTouchKeyboardLayout）
    STDMETHODIMP GetType(GUID* guid) override;
    STDMETHODIMP GetDescription(BSTR* desc) override;
    STDMETHODIMP GetFunction(REFGUID rguid, REFIID riid, IUnknown** ppunk) override;

    // ITfFunction（ITfFnGetPreferredTouchKeyboardLayout 的基接口）
    STDMETHODIMP GetDisplayName(BSTR* name) override;

    // ITfFnGetPreferredTouchKeyboardLayout：告诉 Win10/11 触摸键盘用「简体中文拼音触控优化布局」
    STDMETHODIMP GetLayout(TKBLayoutType* pTKBLayoutType, WORD* pwPreferredLayoutId) override;

    // 候选窗回调（鼠标 / 触屏点击、滚轮 / 翻页按钮）
    void OnCandidateClick(int index);
    void OnWheel(int dir);

    // 触摸键盘（InputPane）显隐回调
    void OnKeyboardChanged(bool shown, const RECT* rc);

    // edit session 回调
    enum EditOp { kOpUpdate = 1, kOpCommit = 2, kOpCancel = 3, kOpInsert = 4 };
    void DoEdit(int op, const std::wstring& text, ITfContext* ctx, TfEditCookie ec);

private:
    LONG ref_ = 1;
    bool activated_ = false;
    bool chineseMode_ = true;
    bool punctChinese_ = true;   // 中文标点（false = 英文标点）
    bool shiftDown_ = false, shiftAlone_ = false;
    bool composing_ = false;
    int page_ = 0;
    EngineSettings settings_;
    int pageSize_ = 5;
    int fontSize_ = 20;
    long long settingsStamp_ = -1;

    ITfThreadMgr* tm_ = nullptr;
    ITfSource* tmSource_ = nullptr;
    TfClientId tid_ = 0;
    DWORD tmSinkCookie_ = TF_INVALID_COOKIE;
    ITfContext* ctx_ = nullptr;       // 当前焦点 context（AddRef）
    ITfComposition* composition_ = nullptr;
    ITfRange* range_ = nullptr;

    // 触摸键盘（IFrameworkInputPane，延迟创建；老系统上没有则为空）
    IUnknown* inputPane_ = nullptr;
    InputPaneHandler* paneHandler_ = nullptr;
    DWORD paneCookie_ = 0;
    HWND paneHwnd_ = nullptr;
    RECT kbRect_{};
    bool kbVisible_ = false;

    ImeEngine engine_;
    bool engineLoaded_ = false;
    CandidateWindow candWnd_;

    void EnsureEngine();
    void LoadSettings();
    void CheckSettings();
    void SetContext(ITfContext* pic);
    POINT CaretPoint() const;
    void RequestEdit(int op, const std::wstring& text, ITfContext* pic);
    void ApplyUpdate(ITfContext* pic);
    void ApplyCommit(ITfContext* pic, const std::wstring& text);
    void ApplyInsert(ITfContext* pic, const std::wstring& text);
    void CancelComposition(ITfContext* pic);
    void CommitIndex(ITfContext* pic, int idx);
    void ShowCandidates();
    bool MapPunct(WPARAM vkey, wchar_t out[2], bool advance = false) const;
    mutable bool dqOpen_ = false;   // 双引号配对状态（“ / ”）

    // ---- 智能联想（v3.0：上屏后按 bigram 预测下一个词，可链式选词）----
    bool assocEnabled_ = true;
    std::vector<Prediction> assoc_;
    void StartAssoc(ITfContext* pic);
    void ClearAssoc();
    void ShowAssoc();
    void CommitAssocIndex(ITfContext* pic, int idx);

    // ---- 触摸键盘 / 触屏输入 ----
    void UpdateKeyboardState();
    bool HandlePacketChar(ITfContext* pic, wchar_t c, WINBOOL* pfEaten);
    bool PacketEaten(wchar_t c) const;
};

} // namespace xuyuan