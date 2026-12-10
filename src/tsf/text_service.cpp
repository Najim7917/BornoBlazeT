#include "text_service.h"
#include <new>

// ---------------------------------------------------------------------------
// Edit session helper
// ---------------------------------------------------------------------------
namespace {
class EditSession final : public ITfEditSession {
public:
    explicit EditSession(std::function<HRESULT(TfEditCookie)> fn) : fn_(std::move(fn)) {}
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) {
            *ppv = static_cast<ITfEditSession*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref_); }
    STDMETHODIMP_(ULONG) Release() override {
        ULONG r = InterlockedDecrement(&ref_);
        if (!r) delete this;
        return r;
    }
    STDMETHODIMP DoEditSession(TfEditCookie ec) override { return fn_(ec); }
private:
    LONG ref_ = 1;
    std::function<HRESULT(TfEditCookie)> fn_;
};

// ---------------------------------------------------------------------------
// Display attribute (underline while composing)
// ---------------------------------------------------------------------------
TF_DISPLAYATTRIBUTE MakeAttr() {
    TF_DISPLAYATTRIBUTE da{};
    da.crText.type = TF_CT_NONE;
    da.crBk.type = TF_CT_NONE;
    da.lsStyle = TF_LS_SOLID;
    da.fBoldLine = FALSE;
    da.crLine.type = TF_CT_COLORREF;
    da.crLine.cr = RGB(0xEE, 0x8F, 0x85);
    da.bAttr = TF_ATTR_INPUT;
    return da;
}

class DisplayAttrInfo final : public ITfDisplayAttributeInfo {
public:
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfDisplayAttributeInfo)) {
            *ppv = static_cast<ITfDisplayAttributeInfo*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref_); }
    STDMETHODIMP_(ULONG) Release() override {
        ULONG r = InterlockedDecrement(&ref_);
        if (!r) delete this;
        return r;
    }
    STDMETHODIMP GetGUID(GUID* pguid) override { *pguid = GUID_BornoDisplayInput; return S_OK; }
    STDMETHODIMP GetDescription(BSTR* pbstr) override {
        *pbstr = SysAllocString(L"BornoBlazeT Input");
        return *pbstr ? S_OK : E_OUTOFMEMORY;
    }
    STDMETHODIMP GetAttributeInfo(TF_DISPLAYATTRIBUTE* p) override { *p = MakeAttr(); return S_OK; }
    STDMETHODIMP SetAttributeInfo(const TF_DISPLAYATTRIBUTE*) override { return E_NOTIMPL; }
    STDMETHODIMP Reset() override { return S_OK; }
private:
    LONG ref_ = 1;
};

class EnumDisplayAttrInfo final : public IEnumTfDisplayAttributeInfo {
public:
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IEnumTfDisplayAttributeInfo)) {
            *ppv = static_cast<IEnumTfDisplayAttributeInfo*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref_); }
    STDMETHODIMP_(ULONG) Release() override {
        ULONG r = InterlockedDecrement(&ref_);
        if (!r) delete this;
        return r;
    }
    STDMETHODIMP Clone(IEnumTfDisplayAttributeInfo** pp) override {
        auto* e = new (std::nothrow) EnumDisplayAttrInfo();
        if (!e) return E_OUTOFMEMORY;
        e->idx_ = idx_;
        *pp = e;
        return S_OK;
    }
    STDMETHODIMP Next(ULONG count, ITfDisplayAttributeInfo** rgInfo, ULONG* fetched) override {
        ULONG n = 0;
        while (n < count && idx_ < 1) {
            rgInfo[n] = new (std::nothrow) DisplayAttrInfo();
            if (!rgInfo[n]) break;
            ++n; ++idx_;
        }
        if (fetched) *fetched = n;
        return n == count ? S_OK : S_FALSE;
    }
    STDMETHODIMP Reset() override { idx_ = 0; return S_OK; }
    STDMETHODIMP Skip(ULONG count) override { idx_ = (idx_ + count > 1) ? 1 : idx_ + count; return S_OK; }
private:
    LONG ref_ = 1;
    ULONG idx_ = 0;
};

// ---------------------------------------------------------------------------
// Virtual key -> ASCII (US physical layout, the same keys the Qt version accepted)
// ---------------------------------------------------------------------------
bool VkToAscii(WPARAM vk, bool shift, char& out) {
    if (vk >= 'A' && vk <= 'Z') { out = static_cast<char>('a' + (vk - 'A')); return true; }   // case set by ImeCore
    if (vk >= '0' && vk <= '9') {
        static const char shifted[] = ")!@#$%^&*(";
        out = shift ? shifted[vk - '0'] : static_cast<char>(vk);
        return true;
    }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) { out = static_cast<char>('0' + (vk - VK_NUMPAD0)); return true; }
    switch (vk) {
    case VK_MULTIPLY: out = '*'; return true;
    case VK_ADD:      out = '+'; return true;
    case VK_SUBTRACT: out = '-'; return true;
    case VK_DECIMAL:  out = '.'; return true;
    case VK_DIVIDE:   out = '/'; return true;
    case VK_OEM_1:      out = shift ? ':' : ';'; return true;
    case VK_OEM_PLUS:   out = shift ? '+' : '='; return true;
    case VK_OEM_COMMA:  out = shift ? '<' : ','; return true;
    case VK_OEM_MINUS:  out = shift ? '_' : '-'; return true;
    case VK_OEM_PERIOD: out = shift ? '>' : '.'; return true;
    case VK_OEM_2:      out = shift ? '?' : '/'; return true;
    case VK_OEM_3:      out = shift ? '~' : '`'; return true;
    case VK_OEM_4:      out = shift ? '{' : '['; return true;
    case VK_OEM_5:      out = shift ? '|' : '\\'; return true;
    case VK_OEM_6:      out = shift ? '}' : ']'; return true;
    case VK_OEM_7:      out = shift ? '"' : '\''; return true;
    }
    return false;
}

bool IsPureModifier(WPARAM vk) {
    switch (vk) {
    case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT:
    case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL:
    case VK_MENU: case VK_LMENU: case VK_RMENU:
    case VK_CAPITAL: case VK_NUMLOCK: case VK_SCROLL:
    case VK_LWIN: case VK_RWIN:
        return true;
    }
    return false;
}

inline bool Down(int vk) { return (GetKeyState(vk) & 0x8000) != 0; }
} // namespace

// ---------------------------------------------------------------------------
BornoTextService::BornoTextService() { DllAddRef(); }
BornoTextService::~BornoTextService() { DllRelease(); }

STDMETHODIMP BornoTextService::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfTextInputProcessor))
        *ppv = static_cast<ITfTextInputProcessor*>(this);
    else if (IsEqualIID(riid, IID_ITfTextInputProcessorEx))
        *ppv = static_cast<ITfTextInputProcessorEx*>(this);
    else if (IsEqualIID(riid, IID_ITfThreadMgrEventSink))
        *ppv = static_cast<ITfThreadMgrEventSink*>(this);
    else if (IsEqualIID(riid, IID_ITfKeyEventSink))
        *ppv = static_cast<ITfKeyEventSink*>(this);
    else if (IsEqualIID(riid, IID_ITfCompositionSink))
        *ppv = static_cast<ITfCompositionSink*>(this);
    else if (IsEqualIID(riid, IID_ITfDisplayAttributeProvider))
        *ppv = static_cast<ITfDisplayAttributeProvider*>(this);
    if (!*ppv) return E_NOINTERFACE;
    AddRef();
    return S_OK;
}
STDMETHODIMP_(ULONG) BornoTextService::AddRef() { return InterlockedIncrement(&ref_); }
STDMETHODIMP_(ULONG) BornoTextService::Release() {
    ULONG r = InterlockedDecrement(&ref_);
    if (!r) delete this;
    return r;
}

ImeCore& BornoTextService::Core() {
    if (!core_) core_ = std::make_unique<ImeCore>();
    return *core_;
}

// ---------------------------------------------------------------------------
// Activate / Deactivate
// ---------------------------------------------------------------------------
STDMETHODIMP BornoTextService::Activate(ITfThreadMgr* ptim, TfClientId tid) {
    return ActivateEx(ptim, tid, 0);
}

STDMETHODIMP BornoTextService::ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD) {
    threadMgr_ = ptim;
    clientId_ = tid;

    ComPtr<ITfSource> source;
    if (SUCCEEDED(threadMgr_.As(&source)))
        source->AdviseSink(IID_ITfThreadMgrEventSink, static_cast<ITfThreadMgrEventSink*>(this), &threadMgrCookie_);

    ComPtr<ITfKeystrokeMgr> km;
    if (FAILED(threadMgr_.As(&km)) ||
        FAILED(km->AdviseKeyEventSink(clientId_, static_cast<ITfKeyEventSink*>(this), TRUE))) {
        Deactivate();
        return E_FAIL;
    }

    ComPtr<ITfCategoryMgr> cat;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&cat))))
        cat->RegisterGUID(GUID_BornoDisplayInput, &attrAtom_);
    return S_OK;
}

STDMETHODIMP BornoTextService::Deactivate() {
    candidate_.Destroy();
    composition_.Reset();
    compCtx_.Reset();
    if (threadMgr_) {
        ComPtr<ITfKeystrokeMgr> km;
        if (SUCCEEDED(threadMgr_.As(&km))) km->UnadviseKeyEventSink(clientId_);
        if (threadMgrCookie_ != TF_INVALID_COOKIE) {
            ComPtr<ITfSource> source;
            if (SUCCEEDED(threadMgr_.As(&source))) source->UnadviseSink(threadMgrCookie_);
            threadMgrCookie_ = TF_INVALID_COOKIE;
        }
    }
    core_.reset();      // joins worker threads - done here, never in DllMain
    threadMgr_.Reset();
    clientId_ = TF_CLIENTID_NULL;
    return S_OK;
}

STDMETHODIMP BornoTextService::OnSetFocus(ITfDocumentMgr*, ITfDocumentMgr*) {
    TerminateStale();
    return S_OK;
}

// App moved focus while composing: close the old composition, drop state.
void BornoTextService::TerminateStale() {
    if (composition_ && compCtx_) {
        ComPtr<ITfContext> ctx = compCtx_;
        RunEdit(ctx.Get(), [this, ctx](TfEditCookie ec) {
            EndCompositionNow(ec, ctx.Get(), true);
            return S_OK;
        });
    }
    composition_.Reset();
    compCtx_.Reset();
    if (core_) core_->reset();
    candidate_.Hide();
}

STDMETHODIMP BornoTextService::OnCompositionTerminated(TfEditCookie, ITfComposition* pComposition) {
    if (composition_.Get() == pComposition) {
        composition_.Reset();
        compCtx_.Reset();
        if (core_) core_->reset();
        candidate_.Hide();
    }
    return S_OK;
}

// ---------------------------------------------------------------------------
// Keys
// ---------------------------------------------------------------------------
STDMETHODIMP BornoTextService::OnTestKeyDown(ITfContext* c, WPARAM w, LPARAM, BOOL* eaten) {
    *eaten = FALSE;
    return HandleKey(c, w, true, eaten);
}
STDMETHODIMP BornoTextService::OnKeyDown(ITfContext* c, WPARAM w, LPARAM, BOOL* eaten) {
    *eaten = FALSE;
    return HandleKey(c, w, false, eaten);
}

HRESULT BornoTextService::HandleKey(ITfContext* ctx, WPARAM vk, bool isTest, BOOL* eaten) {
    if (!ctx || IsPureModifier(vk)) return S_OK;

    const bool ctrl = Down(VK_CONTROL), alt = Down(VK_MENU), shift = Down(VK_SHIFT);
    const bool composing = core_ && core_->composing();

    char ch = 0;
    if (!ctrl && !alt && VkToAscii(vk, shift, ch)) {
        *eaten = TRUE;
        if (!isTest) {
            Core().typeChar(ch, shift);      // Caps Lock is ignored on purpose
            UpdateComposition(ctx);
        }
        return S_OK;
    }
    if (!composing) return S_OK;             // nothing to do: let the app have the key

    switch (vk) {
    case VK_TAB:
        *eaten = TRUE;
        if (!isTest) { shift ? core_->prev() : core_->next(); UpdateComposition(ctx); }
        return S_OK;
    case VK_DOWN: case VK_UP:
        if (ctrl || alt) break;
        *eaten = TRUE;
        if (!isTest) { vk == VK_DOWN ? core_->next() : core_->prev(); UpdateComposition(ctx); }
        return S_OK;
    case VK_BACK:
        if (ctrl || alt) break;
        *eaten = TRUE;
        if (!isTest) {
            core_->backspace();
            if (core_->composing()) UpdateComposition(ctx); else CancelComposition(ctx);
        }
        return S_OK;
    case VK_ESCAPE:
        *eaten = TRUE;
        if (!isTest) CancelComposition(ctx);
        return S_OK;
    }
    // Space, Enter, arrows, Ctrl+X, F-keys ...: commit the word, then let the app handle the key
    // (so Space inserts a real space and Enter makes a new line, exactly like the Qt version).
    *eaten = TRUE;
    if (!isTest) {
        CommitComposition(ctx);
        *eaten = FALSE;
    }
    return S_OK;
}

// ---------------------------------------------------------------------------
// Composition handling
// ---------------------------------------------------------------------------
HRESULT BornoTextService::RunEdit(ITfContext* ctx, std::function<HRESULT(TfEditCookie)> fn) {
    auto* session = new (std::nothrow) EditSession(std::move(fn));
    if (!session) return E_OUTOFMEMORY;
    HRESULT hrSession = E_FAIL;
    HRESULT hr = ctx->RequestEditSession(clientId_, session, TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
    if (hr == TF_E_SYNCHRONOUS || hrSession == TF_E_SYNCHRONOUS)
        hr = ctx->RequestEditSession(clientId_, session, TF_ES_ASYNC | TF_ES_READWRITE, &hrSession);
    session->Release();
    return FAILED(hr) ? hr : hrSession;
}

void BornoTextService::SetAttribute(TfEditCookie ec, ITfContext* ctx, ITfRange* range, bool set) {
    ComPtr<ITfProperty> prop;
    if (FAILED(ctx->GetProperty(GUID_PROP_ATTRIBUTE, &prop))) return;
    if (set && attrAtom_ != TF_INVALID_GUIDATOM) {
        VARIANT v;
        VariantInit(&v);
        v.vt = VT_I4;
        v.lVal = static_cast<LONG>(attrAtom_);
        prop->SetValue(ec, range, &v);
    } else {
        prop->Clear(ec, range);
    }
}

HRESULT BornoTextService::SetCompositionText(TfEditCookie ec, ITfContext* ctx, const std::u16string& text) {
    ComPtr<ITfRange> range;
    if (!composition_) {
        ComPtr<ITfInsertAtSelection> ias;
        ComPtr<ITfContextComposition> cc;
        if (FAILED(ctx->QueryInterface(IID_PPV_ARGS(&ias))) || FAILED(ctx->QueryInterface(IID_PPV_ARGS(&cc))))
            return E_FAIL;
        HRESULT hr = ias->InsertTextAtSelection(ec, TF_IAS_QUERYONLY, nullptr, 0, &range);
        if (FAILED(hr) || !range) return FAILED(hr) ? hr : E_FAIL;
        hr = cc->StartComposition(ec, range.Get(), static_cast<ITfCompositionSink*>(this), &composition_);
        if (FAILED(hr) || !composition_) return FAILED(hr) ? hr : E_FAIL;
        compCtx_ = ctx;
    } else if (FAILED(composition_->GetRange(&range)) || !range) {
        return E_FAIL;
    }

    range->SetText(ec, 0, reinterpret_cast<const WCHAR*>(text.c_str()), static_cast<LONG>(text.size()));
    SetAttribute(ec, ctx, range.Get(), true);

    // caret at the end of the composing text
    ComPtr<ITfRange> caret;
    if (SUCCEEDED(range->Clone(&caret))) {
        caret->Collapse(ec, TF_ANCHOR_END);
        TF_SELECTION sel{};
        sel.range = caret.Get();
        sel.style.ase = TF_AE_NONE;
        sel.style.fInterimChar = FALSE;
        ctx->SetSelection(ec, 1, &sel);
    }

    // candidate window position
    RECT rc{};
    ComPtr<ITfContextView> view;
    BOOL clipped = FALSE;
    const RECT* anchor = nullptr;
    if (SUCCEEDED(ctx->GetActiveView(&view)) && view && SUCCEEDED(view->GetTextExt(ec, range.Get(), &rc, &clipped)))
        anchor = &rc;
    candidate_.Update(core_->items(), core_->sel(), anchor);
    return S_OK;
}

void BornoTextService::EndCompositionNow(TfEditCookie ec, ITfContext* ctx, bool clearAttr) {
    if (!composition_) return;
    if (clearAttr) {
        ComPtr<ITfRange> range;
        if (SUCCEEDED(composition_->GetRange(&range)) && range) SetAttribute(ec, ctx, range.Get(), false);
    }
    composition_->EndComposition(ec);
    composition_.Reset();
    compCtx_.Reset();
}

HRESULT BornoTextService::UpdateComposition(ITfContext* ctx) {
    if (!core_ || !core_->composing()) return S_OK;
    ComPtr<ITfContext> keep(ctx);
    const std::u16string text = core_->current();
    return RunEdit(ctx, [this, keep, text](TfEditCookie ec) { return SetCompositionText(ec, keep.Get(), text); });
}

HRESULT BornoTextService::CommitComposition(ITfContext* ctx) {
    ComPtr<ITfContext> keep(ctx);
    const std::u16string text = (core_ && core_->composing()) ? core_->current() : std::u16string();
    HRESULT hr = S_OK;
    if (!text.empty()) {
        hr = RunEdit(ctx, [this, keep, text](TfEditCookie ec) {
            HRESULT h = SetCompositionText(ec, keep.Get(), text);
            EndCompositionNow(ec, keep.Get(), true);
            return h;
        });
    }
    composition_.Reset();
    compCtx_.Reset();
    if (core_) core_->reset();
    candidate_.Hide();
    return hr;
}

HRESULT BornoTextService::CancelComposition(ITfContext* ctx) {
    ComPtr<ITfContext> keep(ctx);
    HRESULT hr = S_OK;
    if (composition_) {
        hr = RunEdit(ctx, [this, keep](TfEditCookie ec) {
            ComPtr<ITfRange> range;
            if (composition_ && SUCCEEDED(composition_->GetRange(&range)) && range) {
                SetAttribute(ec, keep.Get(), range.Get(), false);
                range->SetText(ec, 0, L"", 0);
            }
            EndCompositionNow(ec, keep.Get(), false);
            return S_OK;
        });
    }
    composition_.Reset();
    compCtx_.Reset();
    if (core_) core_->reset();
    candidate_.Hide();
    return hr;
}

// ---------------------------------------------------------------------------
// Display attribute provider
// ---------------------------------------------------------------------------
STDMETHODIMP BornoTextService::EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** ppEnum) {
    if (!ppEnum) return E_INVALIDARG;
    *ppEnum = new (std::nothrow) EnumDisplayAttrInfo();
    return *ppEnum ? S_OK : E_OUTOFMEMORY;
}
STDMETHODIMP BornoTextService::GetDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo** ppInfo) {
    if (!ppInfo) return E_INVALIDARG;
    *ppInfo = nullptr;
    if (!IsEqualGUID(guid, GUID_BornoDisplayInput)) return E_INVALIDARG;
    *ppInfo = new (std::nothrow) DisplayAttrInfo();
    return *ppInfo ? S_OK : E_OUTOFMEMORY;
}
