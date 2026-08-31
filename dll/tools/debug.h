#pragma once

#include <windows.h>
#include <cstdio>

inline void DbgLog(const char* component, const char* msg) {
    char line[1024];
    snprintf(line, sizeof(line), "[%lu][%s] %s\n", GetTickCount(), component, msg);
    OutputDebugStringA(line);

    FILE* f = fopen("proxy_log.txt", "a");
    if (f) {
        fputs(line, f);
        fclose(f);
    }
}
