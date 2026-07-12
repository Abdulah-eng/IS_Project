from __future__ import annotations


def write_def_file(path: str, dll_name: str, exports: list[tuple[str, int]]) -> None:
    with open(path, "w", encoding="utf-8") as file:
        file.write(f"LIBRARY {dll_name}\n")
        file.write("EXPORTS\n")
        for name, ordinal in exports:
            file.write(f"    {name} @{ordinal}\n")


def write_proxy_cpp(path: str, real_dll_path: str, exports: list[tuple[str, int]]) -> None:
    escaped_real_dll_path = real_dll_path.replace("\\", "\\\\")
    export_count = len(exports)

    with open(path, "w", encoding="utf-8") as file:
        file.write(
            f'''#include <windows.h>

extern "C" FARPROC proxy_fns[{export_count}];

FARPROC proxy_fns[{export_count}] = {{ 0 }};

static HMODULE realDll = NULL;

DWORD WINAPI LabThread(LPVOID)
{{
    MessageBoxA(NULL, "Proxy DLL loaded successfully", "Proxy Lab", MB_OK);
    return 0;
}}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved)
{{
    if (reason == DLL_PROCESS_ATTACH)
    {{
        DisableThreadLibraryCalls(hModule);

        realDll = LoadLibraryA("{escaped_real_dll_path}");

        if (!realDll)
        {{
            return FALSE;
        }}

'''
        )

        for index, (name, _ordinal) in enumerate(exports):
            file.write(f'        proxy_fns[{index}] = GetProcAddress(realDll, "{name}");\n')

        file.write(
            '''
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
'''
        )


def write_stubs_asm(path: str, exports: list[tuple[str, int]]) -> None:
    with open(path, "w", encoding="utf-8") as file:
        file.write("EXTERN proxy_fns:QWORD\n")
        file.write(".code\n\n")

        for index, (name, _ordinal) in enumerate(exports):
            offset = index * 8
            file.write(f"PUBLIC {name}\n")
            file.write(f"{name} PROC\n")
            file.write(f"    jmp QWORD PTR [proxy_fns + {offset}]\n")
            file.write(f"{name} ENDP\n\n")

        file.write("END\n")


def write_proxy_sources(
    dll_name: str,
    real_dll_path: str,
    exports: list[tuple[str, int]],
    output_dir: str = ".",
) -> None:
    write_def_file(f"{output_dir}/{dll_name}.def", dll_name, exports)
    write_proxy_cpp(f"{output_dir}/proxy.cpp", real_dll_path, exports)
    write_stubs_asm(f"{output_dir}/stubs.asm", exports)

    print("[+] Generated proxy.cpp")
    print("[+] Generated stubs.asm")
    print(f"[+] Generated {dll_name}.def")
    print(f"[+] Total exports: {len(exports)}")
    print(f"[+] Real DLL path embedded: {real_dll_path}")
