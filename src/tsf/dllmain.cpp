#include "common.h"
#include "text_service.h"
#include <new>
#include <string>

HINSTANCE g_hInst = nullptr;
static LONG g_dllRefs = 0;
void DllAddRef() { InterlockedIncrement(&g_dllRefs); }
void DllRelease() { InterlockedDecrement(&g_dllRefs); }

BOOL APIENTRY DllMain(HINSTANCE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_hInst = h;
        DisableThreadLibraryCalls(h);
    }
    return TRUE;
}

// ---------------------------------------------------------------------------
class ClassFactory final : public IClassFactory {
public:
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) {
            *ppv = static_cast<IClassFactory*>(this);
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
    STDMETHODIMP CreateInstance(IUnknown* outer, REFIID riid, void** ppv) override {
        if (!ppv) return E_INVALIDARG;
        *ppv = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        auto* svc = new (std::nothrow) BornoTextService();
        if (!svc) return E_OUTOFMEMORY;
        HRESULT hr = svc->QueryInterface(riid, ppv);
        svc->Release();
        return hr;
    }
    STDMETHODIMP LockServer(BOOL lock) override {
        lock ? DllAddRef() : DllRelease();
        return S_OK;
    }
private:
    LONG ref_ = 1;
};

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void** ppv) {
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (!IsEqualCLSID(rclsid, CLSID_BornoBlazeT)) return CLASS_E_CLASSNOTAVAILABLE;
    auto* f = new (std::nothrow) ClassFactory();
    if (!f) return E_OUTOFMEMORY;
    HRESULT hr = f->QueryInterface(riid, ppv);
    f->Release();
    return hr;
}

STDAPI DllCanUnloadNow() { return g_dllRefs == 0 ? S_OK : S_FALSE; }

// ---------------------------------------------------------------------------
// Registration (regsvr32 BornoBlazeT.dll, needs Administrator)
// ---------------------------------------------------------------------------
static std::wstring ClsidString() {
    wchar_t buf[64];
    StringFromGUID2(CLSID_BornoBlazeT, buf, 64);
    return buf;
}

static HRESULT RegisterComServer() {
    wchar_t path[MAX_PATH];
    if (!GetModuleFileNameW(g_hInst, path, MAX_PATH)) return E_FAIL;
    const std::wstring key = L"Software\\Classes\\CLSID\\" + ClsidString();
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, key.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) != ERROR_SUCCESS)
        return SELFREG_E_CLASS;
    RegSetValueExW(k, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(BORNO_NAME), sizeof(BORNO_NAME));
    HKEY ks = nullptr;
    if (RegCreateKeyExW(k, L"InprocServer32", 0, nullptr, 0, KEY_WRITE, nullptr, &ks, nullptr) != ERROR_SUCCESS) {
        RegCloseKey(k);
        return SELFREG_E_CLASS;
    }
    RegSetValueExW(ks, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(path),
                   static_cast<DWORD>((wcslen(path) + 1) * sizeof(wchar_t)));
    const wchar_t model[] = L"Apartment";
    RegSetValueExW(ks, L"ThreadingModel", 0, REG_SZ, reinterpret_cast<const BYTE*>(model), sizeof(model));
    RegCloseKey(ks);
    RegCloseKey(k);
    return S_OK;
}

static HRESULT RegisterProfiles() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(g_hInst, path, MAX_PATH);

    ComPtr<ITfInputProcessorProfileMgr> mgr;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&mgr));
    if (FAILED(hr)) return hr;

    struct P { LANGID lang; const GUID* guid; } profiles[] = {
        {LANGID_BN_BD, &GUID_ProfileBD},
        {LANGID_BN_IN, &GUID_ProfileIN},
    };
    for (auto& p : profiles) {
        hr = mgr->RegisterProfile(CLSID_BornoBlazeT, p.lang, *p.guid, BORNO_NAME,
                                  static_cast<ULONG>(wcslen(BORNO_NAME)), path,
                                  static_cast<ULONG>(wcslen(path)), 0 /*icon index*/,
                                  nullptr /*hklSubstitute*/, 0, TRUE, 0);
        if (FAILED(hr)) return hr;
    }

    ComPtr<ITfCategoryMgr> cat;
    hr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&cat));
    if (FAILED(hr)) return hr;
    const GUID* cats[] = {&GUID_TFCAT_TIP_KEYBOARD, &GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER,
                          &GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT, &GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT};
    for (auto* c : cats) {
        hr = cat->RegisterCategory(CLSID_BornoBlazeT, *c, CLSID_BornoBlazeT);
        if (FAILED(hr)) return hr;
    }
    return S_OK;
}

STDAPI DllRegisterServer() {
    HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    HRESULT hr = RegisterComServer();
    if (SUCCEEDED(hr)) hr = RegisterProfiles();
    if (SUCCEEDED(coHr)) CoUninitialize();
    if (FAILED(hr)) DllUnregisterServer();
    return hr;
}

STDAPI DllUnregisterServer() {
    HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    {
        ComPtr<ITfInputProcessorProfileMgr> mgr;
        if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&mgr)))) {
            mgr->UnregisterProfile(CLSID_BornoBlazeT, LANGID_BN_BD, GUID_ProfileBD, 0);
            mgr->UnregisterProfile(CLSID_BornoBlazeT, LANGID_BN_IN, GUID_ProfileIN, 0);
        }
        ComPtr<ITfInputProcessorProfiles> old;
        if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&old))))
            old->Unregister(CLSID_BornoBlazeT);
        ComPtr<ITfCategoryMgr> cat;
        if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&cat)))) {
            const GUID* cats[] = {&GUID_TFCAT_TIP_KEYBOARD, &GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER,
                                  &GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT, &GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT};
            for (auto* c : cats) cat->UnregisterCategory(CLSID_BornoBlazeT, *c, CLSID_BornoBlazeT);
        }
    }
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, (L"Software\\Classes\\CLSID\\" + ClsidString()).c_str());
    if (SUCCEEDED(coHr)) CoUninitialize();
    return S_OK;
}
