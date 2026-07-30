/*
 * DummyServer.cpp – Minimal out‑of‑process COM server for testing hijacks.
 *
 * Replace CLSID_DUMMY with your own generated GUID.
 *
 * Compile as Windows application (subsystem: WINDOWS), Unicode.
 */

#include <windows.h>
#include <combaseapi.h>
#include <string>
#include <cstdio>

// ============================================================================
// CONFIGURATION – Put your own GUID here
// ============================================================================
// {716f8ad7-eb70-4c02-8d0a-16209c448ec2}
static const CLSID CLSID_Dummy = 
    { 0x716f8ad7, 0xeb70, 0x4c02, { 0x8d, 0x0a, 0x16, 0x20, 0x9c, 0x44, 0x8e, 0xc2 } };

// ============================================================================
// A tiny COM object – only IUnknown, no interfaces
// ============================================================================
class CDummyObject : public IUnknown
{
private:
    volatile LONG m_refCount;
public:
    CDummyObject() : m_refCount(1) {}

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override
    {
        if (riid == IID_IUnknown)
        {
            *ppv = static_cast<IUnknown*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override
    {
        return InterlockedIncrement(&m_refCount);
    }
    STDMETHODIMP_(ULONG) Release() override
    {
        LONG c = InterlockedDecrement(&m_refCount);
        if (c == 0) delete this;
        return c;
    }
};

// ============================================================================
// Class Factory
// ============================================================================
class CClassFactory : public IClassFactory
{
private:
    volatile LONG m_refCount;
public:
    CClassFactory() : m_refCount(1) {}

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override
    {
        if (riid == IID_IUnknown || riid == IID_IClassFactory)
        {
            *ppv = static_cast<IClassFactory*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override
    {
        return InterlockedIncrement(&m_refCount);
    }
    STDMETHODIMP_(ULONG) Release() override
    {
        LONG c = InterlockedDecrement(&m_refCount);
        if (c == 0) delete this;
        return c;
    }

    // CreateInstance is called by COM when a client wants an instance of the COM object. It creates a new CDummyObject and returns it to the caller.
    STDMETHODIMP CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppv) override
    {
        if (pUnkOuter) return CLASS_E_NOAGGREGATION;

        // ---- This is where the legitimate server does its work ----
        MessageBoxW(nullptr,
                    L"Legitimate COM server: Object created!",
                    L"Dummy Server", MB_OK | MB_ICONINFORMATION);

        CDummyObject* pObj = new (std::nothrow) CDummyObject();
        if (!pObj) return E_OUTOFMEMORY;

        HRESULT hr = pObj->QueryInterface(riid, ppv);
        pObj->Release(); // QI added a ref, we can release our creation ref
        return hr;
    }

    STDMETHODIMP LockServer(BOOL) override { return S_OK; }
};

// ============================================================================
// Entry point
// ============================================================================
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int)
{
    // Only act when launched with -Embedding
    std::wstring cmdLine = GetCommandLineW();
    for (auto& c : cmdLine) c = towlower(c);
    bool isEmbedding = (cmdLine.find(L"-embedding") != std::wstring::npos) ||
                       (cmdLine.find(L"/embedding") != std::wstring::npos);
    if (!isEmbedding)
    {
        MessageBoxW(nullptr, L"Run this server with -Embedding (it is a COM server).",
                    L"Dummy COM Server", MB_OK);
        return 0;
    }

    // Initialise COM (multi‑threaded to allow concurrent clients)

    // This initializes COM for the server's main thread. You can think of it as telling Windows: This process is going to participate in COM operations.
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr))
    {
        MessageBoxW(nullptr, L"CoInitializeEx failed.", L"Error", MB_ICONERROR);
        return 1;
    }

    // Create and register the class factory

    // The class factory's job is essentially: If a client wants an instance of my COM class, I know how to create one.
    CClassFactory* pFactory = new (std::nothrow) CClassFactory();
    if (!pFactory)
    {
        CoUninitialize();
        return 2;
    }

    // CoRegisterClassObject connects the CLSID to the factory

    // CoRegisterClassObject(...): tells the running COM infrastructure: "The process that is currently running is ready to handle requests for this CLSID."
    DWORD dwCookie = 0;
    hr = CoRegisterClassObject(
        // The CLSID that clients will request. This is the identifier for our COM class.
        CLSID_Dummy,
        // The factory that knows how to create instances of our COM class.
        static_cast<IClassFactory*>(pFactory),
        // We are a local server (out-of-process), so we specify CLSCTX_LOCAL_SERVER.
        CLSCTX_LOCAL_SERVER,
        // REGCLS_MULTIPLEUSE means that multiple clients can use the same factory instance.
        REGCLS_MULTIPLEUSE,
        // This will receive a "cookie" that we can use later to revoke the registration.
        &dwCookie
    );
    if (FAILED(hr))
    {
        pFactory->Release();
        CoUninitialize();
        MessageBoxW(nullptr, L"CoRegisterClassObject failed.", L"Error", MB_ICONERROR);
        return 3;
    }

    // Message pump – keeps the server alive
    // without this, the server would exit immediately after registering the class factory. That would make it impossible for clients to use the COM server.
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // Cleanup (normally never reached unless we post quit)
    CoRevokeClassObject(dwCookie);
    pFactory->Release();
    CoUninitialize();

    return 0;
}