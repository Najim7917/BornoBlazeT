#pragma once
#include "common.h"
#include "candidate_window.h"
#include "../ime_core.h"
#include <functional>
#include <memory>

class BornoTextService final : public ITfTextInputProcessorEx,
                               public ITfThreadMgrEventSink,
                               public ITfKeyEventSink,
                               public ITfCompositionSink,
                               public ITfDisplayAttributeProvider {
public:
    BornoTextService();
    ~BornoTextService();

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    // ITfTextInputProcessor(Ex)
    STDMETHODIMP Activate(ITfThreadMgr* ptim, TfClientId tid) override;
    STDMETHODIMP ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD flags) override;
    STDMETHODIMP Deactivate() override;

    // ITfThreadMgrEventSink
    STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr*) override { return S_OK; }
    STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr*) override { return S_OK; }
    STDMETHODIMP OnSetFocus(ITfDocumentMgr* pFocus, ITfDocumentMgr* pPrev) override;
    STDMETHODIMP OnPushContext(ITfContext*) override { return S_OK; }
    STDMETHODIMP OnPopContext(ITfContext*) override { return S_OK; }

    // ITfKeyEventSink
    STDMETHODIMP OnSetFocus(BOOL) override { return S_OK; }
    STDMETHODIMP OnTestKeyDown(ITfContext* c, WPARAM w, LPARAM l, BOOL* eaten) override;
    STDMETHODIMP OnKeyDown(ITfContext* c, WPARAM w, LPARAM l, BOOL* eaten) override;
    STDMETHODIMP OnTestKeyUp(ITfContext*, WPARAM, LPARAM, BOOL* eaten) override { *eaten = FALSE; return S_OK; }
    STDMETHODIMP OnKeyUp(ITfContext*, WPARAM, LPARAM, BOOL* eaten) override { *eaten = FALSE; return S_OK; }
    STDMETHODIMP OnPreservedKey(ITfContext*, REFGUID, BOOL* eaten) override { *eaten = FALSE; return S_OK; }

    // ITfCompositionSink
    STDMETHODIMP OnCompositionTerminated(TfEditCookie ecWrite, ITfComposition* pComposition) override;

    // ITfDisplayAttributeProvider
    STDMETHODIMP EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** ppEnum) override;
    STDMETHODIMP GetDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo** ppInfo) override;

private:
    HRESULT HandleKey(ITfContext* ctx, WPARAM vk, bool isTest, BOOL* eaten);
    HRESULT RunEdit(ITfContext* ctx, std::function<HRESULT(TfEditCookie)> fn);
    HRESULT UpdateComposition(ITfContext* ctx);          // show selected candidate inline
    HRESULT CommitComposition(ITfContext* ctx);          // insert selected candidate, end
    HRESULT CancelComposition(ITfContext* ctx);          // remove composing text, end
    HRESULT SetCompositionText(TfEditCookie ec, ITfContext* ctx, const std::u16string& text);
    void EndCompositionNow(TfEditCookie ec, ITfContext* ctx, bool clearAttr);
    void SetAttribute(TfEditCookie ec, ITfContext* ctx, ITfRange* range, bool set);
    void TerminateStale();
    ImeCore& Core();

    LONG ref_ = 1;
    ComPtr<ITfThreadMgr> threadMgr_;
    TfClientId clientId_ = TF_CLIENTID_NULL;
    DWORD threadMgrCookie_ = TF_INVALID_COOKIE;
    TfGuidAtom attrAtom_ = TF_INVALID_GUIDATOM;
    ComPtr<ITfComposition> composition_;
    ComPtr<ITfContext> compCtx_;
    std::unique_ptr<ImeCore> core_;        // created lazily (never inside DllMain)
    CandidateWindow candidate_;
};
