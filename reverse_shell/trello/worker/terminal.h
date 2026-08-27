#pragma once
#include <string>
#include <windows.h>

extern HANDLE g_hShellStdinWrite;
extern HANDLE g_hShellStdoutRead;
extern HANDLE g_hShellProcess;
extern bool   g_sessionActive;

bool StartSession();
void StopSession();
std::string FeedCommand(const std::string& cmd);
