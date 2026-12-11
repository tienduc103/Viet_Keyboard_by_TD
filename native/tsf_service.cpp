// SPDX-License-Identifier: GPL-2.0-or-later
// Experimental TSF text service. The hook host remains the tested fallback.
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "windows_core.hpp"
#include <msctf.h>
#include <atomic>
#include <mutex>
#include <new>

using namespace viet_keyboard;

namespace {
const CLSID ClsidVietKeyboardTsf = {0x6f5e8d68,0xe62a,0x45be,{0x99,0x70,0x51,0xd4,0xc7,0xef,0xa4,0x3b}};
const GUID ProfileVietKeyboardTsf = {0x34c801f4,0x9185,0x4e99,{0x8b,0x4b,0x74,0xb0,0x94,0x90,0x2b,0xac}};
constexpr wchar_t ServiceName[] = L"Viet Keyboard by TD (TSF thử nghiệm)";
constexpr LANGID VietnameseLanguage = MAKELANGID(LANG_VIETNAMESE, SUBLANG_DEFAULT);

HINSTANCE moduleInstance{};
std::atomic<long> objectCount{0}, serverLocks{0};
std::mutex engineMutex;

template<class T> void release(T*& value) { if (value) { value->Release(); value = nullptr; } }

bool compartmentFlag(ITfContext* context, REFGUID id) {
    ITfCompartmentMgr* manager{};
    ITfCompartment* compartment{};
    VARIANT value; VariantInit(&value);
    bool result = false;
    if (context && SUCCEEDED(context->QueryInterface(IID_ITfCompartmentMgr, reinterpret_cast<void**>(&manager))) &&
        SUCCEEDED(manager->GetCompartment(id, &compartment)) && SUCCEEDED(compartment->GetValue(&value))) {
        result = (value.vt == VT_I4 && value.lVal != 0) || (value.vt == VT_BOOL && value.boolVal != VARIANT_FALSE);
    }
    VariantClear(&value); release(compartment); release(manager);
    return result;
}

class TextService;

class KeyEditSession final : public ITfEditSession {
    std::atomic<ULONG> refs{1};
    TextService* service;
    ITfContext* context;
    wchar_t character;
    bool backspace;
public:
    KeyEditSession(TextService* owner, ITfContext* target, wchar_t c, bool back);
    ~KeyEditSession();
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override;
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { auto count = --refs; if (!count) delete this; return count; }
    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie cookie) override;
};

class TextService final : public ITfTextInputProcessor, public ITfKeyEventSink,
                          public ITfThreadMgrEventSink, public ITfCompositionSink {
    std::atomic<ULONG> refs{1};
    ITfThreadMgr* threadManager{};
    TfClientId clientId{0};
    DWORD threadSinkCookie{TF_INVALID_COOKIE};
    ITfComposition* activeComposition{};
    ITfContext* activeContext{};
    ITfRange* undoRange{};
    Composition state;
    bool keySinkAdvised = false;

    void clearTracked(bool keepUndo = false) {
        state.leftContext.clear();
        release(activeComposition); release(activeContext);
        if (!keepUndo) release(undoRange);
        state.engine.reset(); state.raw.clear(); state.word.clear(); state.literal = false;
        if (!keepUndo) { state.undoBefore.clear(); state.undoAfter.clear(); }
    }
    bool disabled(ITfContext* context) const {
        return compartmentFlag(context, GUID_COMPARTMENT_KEYBOARD_DISABLED) ||
               compartmentFlag(context, GUID_COMPARTMENT_EMPTYCONTEXT);
    }
    bool translate(WPARAM key, LPARAM parameter, wchar_t& character) const {
        if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0 ||
            GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0) return false;
        BYTE keyboard[256]{};
        if (!GetKeyboardState(keyboard)) return false;
        wchar_t output[4]{};
        UINT scan = (UINT(parameter) >> 16) & 0xff;
        int count = ToUnicodeEx(UINT(key), scan, keyboard, output, 4, 4, GetKeyboardLayout(0));
        if (count != 1 || output[0] < 32 || output[0] > 126) return false;
        character = output[0]; return true;
    }
    bool wantsKey(ITfContext* context, WPARAM key, LPARAM parameter) const {
        if (!context || disabled(context)) return false;
        if (key == VK_BACK) return activeComposition || undoRange;
        wchar_t c{};
        if (!translate(key, parameter, c)) return false;
        const bool boundary = c == L' ' || wcschr(L".,!?;:()[]{}\"'", c);
        return !boundary || !state.raw.empty();
    }
    bool selectionAtRangeEnd(TfEditCookie cookie, ITfContext* context, ITfRange* range) {
        TF_SELECTION selection{}; ULONG fetched = 0;
        if (FAILED(context->GetSelection(cookie, TF_DEFAULT_SELECTION, 1, &selection, &fetched)) || fetched != 1)
            return false;
        ITfRange* end{}; LONG start = 1, finish = 1;
        HRESULT hr = range->Clone(&end);
        if (SUCCEEDED(hr)) hr = end->Collapse(cookie, TF_ANCHOR_END);
        if (SUCCEEDED(hr)) hr = selection.range->CompareStart(cookie, end, TF_ANCHOR_START, &start);
        if (SUCCEEDED(hr)) hr = selection.range->CompareEnd(cookie, end, TF_ANCHOR_START, &finish);
        selection.range->Release(); release(end);
        return SUCCEEDED(hr) && start == 0 && finish == 0;
    }
    HRESULT setSelectionToEnd(TfEditCookie cookie, ITfContext* context, ITfRange* range) {
        ITfRange* caret{};
        HRESULT hr = range->Clone(&caret);
        if (SUCCEEDED(hr)) hr = caret->Collapse(cookie, TF_ANCHOR_END);
        if (SUCCEEDED(hr)) {
            TF_SELECTION selection{caret, {TF_AE_NONE, FALSE}};
            hr = context->SetSelection(cookie, 1, &selection);
        }
        release(caret); return hr;
    }
    HRESULT replaceRange(TfEditCookie cookie, ITfContext* context, ITfRange* range,
                         const std::wstring& text) {
        HRESULT hr = range->SetText(cookie, 0, text.data(), LONG(text.size()));
        return SUCCEEDED(hr) ? setSelectionToEnd(cookie, context, range) : hr;
    }
    HRESULT startComposition(TfEditCookie cookie, ITfContext* context, const std::wstring& text) {
        TF_SELECTION selection{}; ULONG fetched = 0;
        HRESULT hr = context->GetSelection(cookie, TF_DEFAULT_SELECTION, 1, &selection, &fetched);
        if (FAILED(hr) || fetched != 1) return FAILED(hr) ? hr : E_FAIL;
        LONG collapsed = 1;
        hr = selection.range->CompareStart(cookie, selection.range, TF_ANCHOR_END, &collapsed);
        if (SUCCEEDED(hr) && collapsed != 0) hr = selection.range->SetText(cookie, 0, L"", 0);
        if (SUCCEEDED(hr)) hr = selection.range->SetText(cookie, 0, text.data(), LONG(text.size()));
        ITfContextComposition* manager{};
        if (SUCCEEDED(hr)) hr = context->QueryInterface(IID_ITfContextComposition, reinterpret_cast<void**>(&manager));
        if (SUCCEEDED(hr)) hr = manager->StartComposition(cookie, selection.range,
            static_cast<ITfCompositionSink*>(this), &activeComposition);
        if (SUCCEEDED(hr)) {
            activeContext = context; activeContext->AddRef();
            hr = setSelectionToEnd(cookie, context, selection.range);
        }
        release(manager); selection.range->Release();
        if (FAILED(hr)) clearTracked();
        return hr;
    }
    HRESULT finishComposition(TfEditCookie cookie, ITfContext* context, const std::wstring& text) {
        ITfRange* range{};
        HRESULT hr = activeComposition ? activeComposition->GetRange(&range) : E_UNEXPECTED;
        if (SUCCEEDED(hr)) hr = replaceRange(cookie, context, range, text);
        if (SUCCEEDED(hr)) {
            release(undoRange); range->Clone(&undoRange);
            hr = activeComposition->EndComposition(cookie);
        }
        release(range);
        release(activeComposition); release(activeContext);
        state.engine.reset(); state.raw.clear(); state.word.clear(); state.literal = false;
        if (state.undoAfter.empty()) release(undoRange);
        return hr;
    }
public:
    TextService() {
        ++objectCount; state.engine.configure(0); state.contextual = false;
        state.corrector.novelInference = false; // TSF preview does not load the opt-in personal setting.
    }
    ~TextService() { Deactivate(); --objectCount; }
    HRESULT applyKey(TfEditCookie cookie, ITfContext* context, wchar_t c, bool backspace) {
        std::lock_guard<std::mutex> lock(engineMutex);
        if (disabled(context)) { clearTracked(); return TF_E_READONLY; }
        if (activeComposition && activeContext != context) clearTracked();
        if (activeComposition) {
            ITfRange* range{};
            HRESULT hr = activeComposition->GetRange(&range);
            bool aligned = SUCCEEDED(hr) && selectionAtRangeEnd(cookie, context, range);
            if (!aligned) {
                if (SUCCEEDED(hr)) activeComposition->EndComposition(cookie);
                release(range); clearTracked();
            } else release(range);
        }
        if (backspace && !activeComposition && undoRange && !state.undoAfter.empty()) {
            if (!selectionAtRangeEnd(cookie, context, undoRange)) { clearTracked(); return S_FALSE; }
            const auto before = state.undoBefore;
            HRESULT hr = replaceRange(cookie, context, undoRange, before);
            if (SUCCEEDED(hr)) state.rememberUndo();
            clearTracked(); return hr;
        }
        if (backspace) {
            if (!activeComposition) return S_FALSE;
            auto after = state.backspace();
            ITfRange* range{}; HRESULT hr = activeComposition->GetRange(&range);
            if (SUCCEEDED(hr)) hr = replaceRange(cookie, context, range, after);
            if (SUCCEEDED(hr) && after.empty()) hr = activeComposition->EndComposition(cookie);
            release(range);
            if (after.empty()) clearTracked();
            return hr;
        }
        release(undoRange);
        const bool boundary = c == L' ' || wcschr(L".,!?;:()[]{}\"'", c);
        if (boundary) {
            if (!activeComposition || state.raw.empty()) return S_FALSE;
            return finishComposition(cookie, context, state.boundary(c));
        }
        auto after = state.key(c);
        if (!activeComposition) return startComposition(cookie, context, after);
        ITfRange* range{}; HRESULT hr = activeComposition->GetRange(&range);
        if (SUCCEEDED(hr)) hr = replaceRange(cookie, context, range, after);
        release(range); return hr;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override {
        if (!object) return E_POINTER; *object = nullptr;
        if (iid == IID_IUnknown || iid == IID_ITfTextInputProcessor)
            *object = static_cast<ITfTextInputProcessor*>(this);
        else if (iid == IID_ITfKeyEventSink) *object = static_cast<ITfKeyEventSink*>(this);
        else if (iid == IID_ITfThreadMgrEventSink) *object = static_cast<ITfThreadMgrEventSink*>(this);
        else if (iid == IID_ITfCompositionSink) *object = static_cast<ITfCompositionSink*>(this);
        else return E_NOINTERFACE;
        AddRef(); return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { auto count = --refs; if (!count) delete this; return count; }

    HRESULT STDMETHODCALLTYPE Activate(ITfThreadMgr* manager, TfClientId id) override {
        if (!manager || threadManager) return E_INVALIDARG;
        threadManager = manager; threadManager->AddRef(); clientId = id;
        ITfKeystrokeMgr* keys{};
        HRESULT hr = manager->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&keys));
        if (SUCCEEDED(hr)) hr = keys->AdviseKeyEventSink(id, static_cast<ITfKeyEventSink*>(this), TRUE);
        if (SUCCEEDED(hr)) keySinkAdvised = true;
        release(keys);
        ITfSource* source{};
        if (SUCCEEDED(hr)) hr = manager->QueryInterface(IID_ITfSource, reinterpret_cast<void**>(&source));
        if (SUCCEEDED(hr)) hr = source->AdviseSink(IID_ITfThreadMgrEventSink,
            static_cast<ITfThreadMgrEventSink*>(this), &threadSinkCookie);
        release(source);
        if (FAILED(hr)) Deactivate();
        return hr;
    }
    HRESULT STDMETHODCALLTYPE Deactivate() override {
        if (threadManager) {
            if (threadSinkCookie != TF_INVALID_COOKIE) {
                ITfSource* source{};
                if (SUCCEEDED(threadManager->QueryInterface(IID_ITfSource, reinterpret_cast<void**>(&source))))
                    source->UnadviseSink(threadSinkCookie);
                release(source); threadSinkCookie = TF_INVALID_COOKIE;
            }
            if (keySinkAdvised) {
                ITfKeystrokeMgr* keys{};
                if (SUCCEEDED(threadManager->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&keys))))
                    keys->UnadviseKeyEventSink(clientId);
                release(keys); keySinkAdvised = false;
            }
        }
        clearTracked(); release(threadManager); clientId = 0; return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnSetFocus(WINBOOL foreground) override {
        if (!foreground) clearTracked(); return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnTestKeyDown(ITfContext* context, WPARAM key, LPARAM parameter, WINBOOL* eaten) override {
        if (!eaten) return E_POINTER; *eaten = wantsKey(context, key, parameter); return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnTestKeyUp(ITfContext* context, WPARAM key, LPARAM parameter, WINBOOL* eaten) override {
        if (!eaten) return E_POINTER; *eaten = wantsKey(context, key, parameter); return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnKeyDown(ITfContext* context, WPARAM key, LPARAM parameter, WINBOOL* eaten) override {
        if (!eaten) return E_POINTER; *eaten = wantsKey(context, key, parameter);
        if (!*eaten) return S_OK;
        wchar_t c{}; bool back = key == VK_BACK;
        if (!back && !translate(key, parameter, c)) { *eaten = FALSE; return S_OK; }
        auto* session = new(std::nothrow) KeyEditSession(this, context, c, back);
        if (!session) { *eaten = FALSE; return E_OUTOFMEMORY; }
        HRESULT sessionResult = E_FAIL;
        // Queue the edit request. Some TSF hosts, including Word, do not grant a
        // synchronous read/write session from a key-event callback.
        HRESULT hr = context->RequestEditSession(
            clientId, session, TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &sessionResult);
        session->Release();
        if (FAILED(hr) || FAILED(sessionResult)) { *eaten = FALSE; clearTracked(); return FAILED(hr) ? hr : sessionResult; }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnKeyUp(ITfContext* context, WPARAM key, LPARAM parameter, WINBOOL* eaten) override {
        if (!eaten) return E_POINTER; *eaten = wantsKey(context, key, parameter); return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnPreservedKey(ITfContext*, REFGUID, WINBOOL* eaten) override {
        if (!eaten) return E_POINTER; *eaten = FALSE; return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnInitDocumentMgr(ITfDocumentMgr*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnUninitDocumentMgr(ITfDocumentMgr*) override { clearTracked(); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnSetFocus(ITfDocumentMgr*, ITfDocumentMgr*) override { clearTracked(); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPushContext(ITfContext*) override { clearTracked(); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPopContext(ITfContext*) override { clearTracked(); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnCompositionTerminated(TfEditCookie, ITfComposition* composition) override {
        if (!activeComposition || composition == activeComposition) clearTracked(); return S_OK;
    }
};

KeyEditSession::KeyEditSession(TextService* owner, ITfContext* target, wchar_t c, bool back)
    : service(owner), context(target), character(c), backspace(back) {
    service->AddRef(); context->AddRef(); ++objectCount;
}
KeyEditSession::~KeyEditSession() { context->Release(); service->Release(); --objectCount; }
HRESULT KeyEditSession::QueryInterface(REFIID iid, void** object) {
    if (!object) return E_POINTER; *object = nullptr;
    if (iid != IID_IUnknown && iid != IID_ITfEditSession) return E_NOINTERFACE;
    *object = static_cast<ITfEditSession*>(this); AddRef(); return S_OK;
}
HRESULT KeyEditSession::DoEditSession(TfEditCookie cookie) {
    return service->applyKey(cookie, context, character, backspace);
}

class ClassFactory final : public IClassFactory {
    std::atomic<ULONG> refs{1};
public:
    ClassFactory() { ++objectCount; }
    ~ClassFactory() { --objectCount; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override {
        if (!object) return E_POINTER; *object = nullptr;
        if (iid != IID_IUnknown && iid != IID_IClassFactory) return E_NOINTERFACE;
        *object = static_cast<IClassFactory*>(this); AddRef(); return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { auto count = --refs; if (!count) delete this; return count; }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer, REFIID iid, void** object) override {
        if (outer) return CLASS_E_NOAGGREGATION;
        auto* service = new(std::nothrow) TextService;
        if (!service) return E_OUTOFMEMORY;
        HRESULT hr = service->QueryInterface(iid, object); service->Release(); return hr;
    }
    HRESULT STDMETHODCALLTYPE LockServer(WINBOOL lock) override { lock ? ++serverLocks : --serverLocks; return S_OK; }
};

HRESULT registerComServer(bool install) {
    wchar_t guid[64]{}, path[32768]{};
    if (!StringFromGUID2(ClsidVietKeyboardTsf, guid, 64)) return E_FAIL;
    if (!GetModuleFileNameW(moduleInstance, path, 32768)) return HRESULT_FROM_WIN32(GetLastError());
    std::wstring key = L"Software\\Classes\\CLSID\\" + std::wstring(guid);
    if (!install) {
        LONG result = RegDeleteTreeW(HKEY_LOCAL_MACHINE, key.c_str());
        return result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND ? S_OK : HRESULT_FROM_WIN32(result);
    }
    HKEY clsidKey{}, serverKey{};
    LONG result = RegCreateKeyExW(HKEY_LOCAL_MACHINE, key.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &clsidKey, nullptr);
    if (result == ERROR_SUCCESS) result = RegSetValueExW(clsidKey, nullptr, 0, REG_SZ,
        reinterpret_cast<const BYTE*>(ServiceName), DWORD(sizeof(ServiceName)));
    if (result == ERROR_SUCCESS) result = RegCreateKeyExW(clsidKey, L"InprocServer32", 0, nullptr, 0,
        KEY_WRITE, nullptr, &serverKey, nullptr);
    if (result == ERROR_SUCCESS) result = RegSetValueExW(serverKey, nullptr, 0, REG_SZ,
        reinterpret_cast<const BYTE*>(path), DWORD((wcslen(path) + 1) * sizeof(wchar_t)));
    constexpr wchar_t apartment[] = L"Apartment";
    if (result == ERROR_SUCCESS) result = RegSetValueExW(serverKey, L"ThreadingModel", 0, REG_SZ,
        reinterpret_cast<const BYTE*>(apartment), sizeof(apartment));
    if (serverKey) RegCloseKey(serverKey); if (clsidKey) RegCloseKey(clsidKey);
    return result == ERROR_SUCCESS ? S_OK : HRESULT_FROM_WIN32(result);
}

HRESULT registerTsf(bool install) {
    ITfInputProcessorProfileMgr* profiles{};
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
        IID_ITfInputProcessorProfileMgr, reinterpret_cast<void**>(&profiles));
    wchar_t path[32768]{}; GetModuleFileNameW(moduleInstance, path, 32768);
    if (SUCCEEDED(hr) && install) hr = profiles->RegisterProfile(ClsidVietKeyboardTsf, VietnameseLanguage,
        ProfileVietKeyboardTsf, ServiceName, ULONG(wcslen(ServiceName)), path, ULONG(wcslen(path)), 0,
        nullptr, 0, FALSE, 0);
    if (profiles && !install) hr = profiles->UnregisterProfile(ClsidVietKeyboardTsf,
        VietnameseLanguage, ProfileVietKeyboardTsf, 0);
    release(profiles);
    ITfCategoryMgr* categories{};
    HRESULT categoryHr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
        IID_ITfCategoryMgr, reinterpret_cast<void**>(&categories));
    if (SUCCEEDED(categoryHr)) categoryHr = install
        ? categories->RegisterCategory(ClsidVietKeyboardTsf, GUID_TFCAT_TIP_KEYBOARD, ClsidVietKeyboardTsf)
        : categories->UnregisterCategory(ClsidVietKeyboardTsf, GUID_TFCAT_TIP_KEYBOARD, ClsidVietKeyboardTsf);
    release(categories);
    return FAILED(hr) ? hr : categoryHr;
}
}

extern "C" BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) { moduleInstance = instance; DisableThreadLibraryCalls(instance); }
    return TRUE;
}
extern "C" HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void** object) {
    if (clsid != ClsidVietKeyboardTsf) return CLASS_E_CLASSNOTAVAILABLE;
    auto* factory = new(std::nothrow) ClassFactory;
    if (!factory) return E_OUTOFMEMORY;
    HRESULT hr = factory->QueryInterface(iid, object); factory->Release(); return hr;
}
extern "C" HRESULT WINAPI DllCanUnloadNow() {
    return objectCount.load() == 0 && serverLocks.load() == 0 ? S_OK : S_FALSE;
}
extern "C" HRESULT WINAPI DllRegisterServer() {
    HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE) return initialized;
    HRESULT hr = registerComServer(true); if (FAILED(hr)) { if (SUCCEEDED(initialized)) CoUninitialize(); return hr; }
    hr = registerTsf(true); if (FAILED(hr)) { registerTsf(false); registerComServer(false); }
    if (SUCCEEDED(initialized)) CoUninitialize();
    return hr;
}
extern "C" HRESULT WINAPI DllUnregisterServer() {
    HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE) return initialized;
    HRESULT tsf = registerTsf(false), com = registerComServer(false);
    if (SUCCEEDED(initialized)) CoUninitialize();
    return FAILED(tsf) ? tsf : com;
}
extern "C" __declspec(dllexport) int vg_tsf_self_test(int* checks) {
    int count = 0; auto require = [&](bool ok) { ++count; if (!ok) throw 1; };
    try {
        IClassFactory* factory{};
        require(DllGetClassObject(ClsidVietKeyboardTsf, IID_IClassFactory, reinterpret_cast<void**>(&factory)) == S_OK);
        ITfTextInputProcessor* service{};
        require(factory->CreateInstance(nullptr, IID_ITfTextInputProcessor, reinterpret_cast<void**>(&service)) == S_OK);
        ITfKeyEventSink* keys{}; ITfThreadMgrEventSink* events{}; ITfCompositionSink* composition{};
        require(service->QueryInterface(IID_ITfKeyEventSink, reinterpret_cast<void**>(&keys)) == S_OK);
        require(service->QueryInterface(IID_ITfThreadMgrEventSink, reinterpret_cast<void**>(&events)) == S_OK);
        require(service->QueryInterface(IID_ITfCompositionSink, reinterpret_cast<void**>(&composition)) == S_OK);
        release(composition); release(events); release(keys); release(service); release(factory);
        Engine engine; engine.configure(0); require(engine.compose(L"tooi") == L"t\u00f4i");
        Corrector corrector; require(corrector.correct(L"t\u00f4ii") == L"t\u00f4i");
        require(DllCanUnloadNow() == S_OK);
        if (checks) *checks = count; return 0;
    } catch (...) { if (checks) *checks = count; return 1; }
}
