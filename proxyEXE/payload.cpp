/*
 * payload.cpp – Minimal COM Hijack Payload
 * Educational use only.
 *
 * When launched by COM with -Embedding, it pops a MessageBox and exits.
 * No attempt is made to register a class factory or spawn the real server.
 * The calling application will see an error, but the payload executed.
 */

#include <windows.h>
#include <string>

bool HasEmbeddingFlag()
{
    std::wstring cmdLine = GetCommandLineW();
    for (auto& c : cmdLine) c = towlower(c);
    return (cmdLine.find(L"-embedding") != std::wstring::npos) ||
           (cmdLine.find(L"/embedding") != std::wstring::npos);
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int)
{
    // Only act when launched as a COM server
    if (!HasEmbeddingFlag())
    {
        // Optional: show a test message if run directly (can be removed)
        MessageBoxW(nullptr, L"Run me with -Embedding to simulate COM hijack.",
                    L"COM Payload", MB_OK | MB_ICONINFORMATION);
        return 0;
    }

    // ----- PAYLOAD -----
    MessageBoxW(nullptr,
                L"COM hijack successful!\nThis is a harmless educational payload.",
                L"COM Hijack – PoC", MB_OK | MB_ICONEXCLAMATION);

    // Do nothing else – just exit. The COM activation will fail.
    return 0;
}