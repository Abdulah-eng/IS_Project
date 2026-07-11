import pefile
import os
import sys

if len(sys.argv) != 3:
    print(r"Usage: python generate_proxy.py C:\Windows\System32\oleaut32.dll oleaut32")
    sys.exit(1)

real_dll_path = os.path.abspath(sys.argv[1])
dll_name = sys.argv[2]

if not os.path.exists(real_dll_path):
    print(f"[-] DLL not found: {real_dll_path}")
    sys.exit(1)

escaped_real_dll_path = real_dll_path.replace("\\", "\\\\")

pe = pefile.PE(real_dll_path)

if not hasattr(pe, "DIRECTORY_ENTRY_EXPORT"):
    print("[-] This DLL has no export table.")
    sys.exit(1)

exports = []

for exp in pe.DIRECTORY_ENTRY_EXPORT.symbols:
    if exp.name:
        name = exp.name.decode(errors="ignore")
        exports.append((name, exp.ordinal))

if not exports:
    print("[-] No named exports found.")
    sys.exit(1)

# Generate DEF file
with open(f"{dll_name}.def", "w") as f:
    f.write(f"LIBRARY {dll_name}\n")
    f.write("EXPORTS\n")

    for name, ordinal in exports:
        f.write(f"    {name} @{ordinal}\n")

# Generate proxy.cpp
with open("proxy.cpp", "w") as f:
    f.write(r'''#include <windows.h>

extern "C" FARPROC proxy_fns[''' + str(len(exports)) + r'''];

FARPROC proxy_fns[''' + str(len(exports)) + r'''] = { 0 };

static HMODULE realDll = NULL;

DWORD WINAPI LabThread(LPVOID)
{
    MessageBoxA(NULL, "Proxy DLL loaded successfully", "Proxy Lab", MB_OK);
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hModule);

        realDll = LoadLibraryA("''' + escaped_real_dll_path + r'''");

        if (!realDll)
        {
            return FALSE;
        }

''')

    for i, (name, ordinal) in enumerate(exports):
        f.write(f'        proxy_fns[{i}] = GetProcAddress(realDll, "{name}");\n')

    f.write(r'''
        CreateThread(NULL, 0, LabThread, NULL, 0, NULL);
    }

    if (reason == DLL_PROCESS_DETACH)
    {
        if (realDll)
        {
            FreeLibrary(realDll);
        }
    }

    return TRUE;
}
''')

# Generate x64 MASM stubs
with open("stubs.asm", "w") as f:
    f.write("EXTERN proxy_fns:QWORD\n")
    f.write(".code\n\n")

    for i, (name, ordinal) in enumerate(exports):
        offset = i * 8
        f.write(f"PUBLIC {name}\n")
        f.write(f"{name} PROC\n")
        f.write(f"    jmp QWORD PTR [proxy_fns + {offset}]\n")
        f.write(f"{name} ENDP\n\n")

    f.write("END\n")

print("[+] Generated proxy.cpp")
print("[+] Generated stubs.asm")
print(f"[+] Generated {dll_name}.def")
print(f"[+] Total exports: {len(exports)}")
print(f"[+] Real DLL path embedded: {real_dll_path}")