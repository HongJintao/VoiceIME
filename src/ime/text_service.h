// VoiceIME 自研 TSF 文本服务（ITfTextInputProcessor + ITfKeyEventSink + ITfThreadMgrEventSink + ITfCompositionSink）
#pragma once
#include <windows.h>
#include <msctf.h>
#include <string>
#include <vector>
#include "../engine/engine.hpp"
#include "candidate_window.h"

namespace voiceime {

class TextService final : public ITfTextInputProcessor,
                          public ITfThreadMgrEventSink,
                          public ITfKeyEventSink,
                          public ITfCompositionSink {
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

    // 候选窗回调（鼠标点击 / 滚轮翻页）
    void OnCandidateClick(int index);
    void OnWheel(int dir);

    // edit session 回调
    enum EditOp { kOpUpdate = 1, kOpCommit = 2, kOpCancel = 3, kOpInsert = 4 };
    void DoEdit(int op, const std::wstring& text, ITfContext* ctx, TfEditCookie ec);

private:
    LONG ref_ = 1;
    bool activated_ = false;
    bool chineseMode_ = true;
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
    bool MapPunct(WPARAM vkey, wchar_t out[2]) const;
};

} // namespace voiceime