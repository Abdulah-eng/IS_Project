// g++ pipes.cpp -o pipes.exe -mconsole
#include <windows.h>
#include <iostream>
#include <string>

int main() {
    // ------------------------------------------------------------------
    // 1. Set up Security Attributes for handle inheritance
    // ------------------------------------------------------------------
    SECURITY_ATTRIBUTES saAttr;
    saAttr.nLength = sizeof(SECURITY_ATTRIBUTES);
    saAttr.bInheritHandle = TRUE; // Allow handles to be inherited by child
    saAttr.lpSecurityDescriptor = NULL;

    HANDLE hChildStd_IN_Rd = NULL;
    HANDLE hChildStd_IN_Wr = NULL;
    HANDLE hChildStd_OUT_Rd = NULL;
    HANDLE hChildStd_OUT_Wr = NULL;

    // ------------------------------------------------------------------
    // 2. Create stdout pipe (cmd.exe writes, Parent reads)
    // ------------------------------------------------------------------
    if (!CreatePipe(&hChildStd_OUT_Rd, &hChildStd_OUT_Wr, &saAttr, 0)) {
        std::cerr << "Failed to create stdout pipe\n";
        return 1;
    }
    // Prevent parent's read handle from being inherited by child
    SetHandleInformation(hChildStd_OUT_Rd, HANDLE_FLAG_INHERIT, 0);

    // ------------------------------------------------------------------
    // 3. Create stdin pipe (Parent writes, cmd.exe reads)
    // ------------------------------------------------------------------
    if (!CreatePipe(&hChildStd_IN_Rd, &hChildStd_IN_Wr, &saAttr, 0)) {
        std::cerr << "Failed to create stdin pipe\n";
        return 1;
    }
    // Prevent parent's write handle from being inherited by child
    SetHandleInformation(hChildStd_IN_Wr, HANDLE_FLAG_INHERIT, 0);

    // ------------------------------------------------------------------
    // 4. Configure Process Startup Info to redirect std handles
    // ------------------------------------------------------------------
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(STARTUPINFOA));
    si.cb = sizeof(STARTUPINFOA);
    
    // Direct child's handles to the write end of OUT pipe & read end of IN pipe
    si.hStdError  = hChildStd_OUT_Wr;
    si.hStdOutput = hChildStd_OUT_Wr;
    si.hStdInput  = hChildStd_IN_Rd;
    si.dwFlags   |= STARTF_USESTDHANDLES;

    ZeroMemory(&pi, sizeof(PROCESS_INFORMATION));

    // Command line buffer MUST be modifiable array for CreateProcessA
    char commandLine[] = "cmd.exe"; // /D disables AutoRun, /Q starts cmd in quiet mode

    // ------------------------------------------------------------------
    // 5. Create the Child Process (cmd.exe)
    // ------------------------------------------------------------------
    BOOL bSuccess = CreateProcessA(
        NULL,           // Application name
        commandLine,    // Command line
        NULL,           // Process security attributes
        NULL,           // Primary thread security attributes
        TRUE,           // INHERIT HANDLES is critical here!
        0,              // Creation flags
        NULL,           // Use parent's environment
        NULL,           // Use parent's current directory
        &si,            // STARTUPINFO pointer
        &pi             // PROCESS_INFORMATION pointer
    );

    if (!bSuccess) {
        std::cerr << "CreateProcess failed (" << GetLastError() << ").\n";
        return 1;
    }

    // ------------------------------------------------------------------
    // 6. Close parent's copies of unneeded child handles
    // ------------------------------------------------------------------
    // If the parent holds open the child's ends, ReadFile will deadlock 
    // waiting for EOF because the pipe will never truly close.
    CloseHandle(hChildStd_OUT_Wr);
    CloseHandle(hChildStd_IN_Rd);

    // ------------------------------------------------------------------
    // 7. Send input commands to cmd.exe STDIN
    // ------------------------------------------------------------------
    // Windows commands MUST end with \r\n (CRLF).
    std::string commands = "echo Hello from redirected C++ pipe!\r\n"
                           "dir\r\n"
                           "ipconfig\r\n"
                           "exit\r\n"; // Telling cmd to exit closes its stdout handle

    DWORD dwWritten;
    bSuccess = WriteFile(hChildStd_IN_Wr, commands.c_str(), static_cast<DWORD>(commands.length()), &dwWritten, NULL);

    // Close parent's write handle so cmd.exe knows no more commands are coming
    CloseHandle(hChildStd_IN_Wr);

    // ------------------------------------------------------------------
    // 8. Read stdout output back from cmd.exe
    // ------------------------------------------------------------------
    DWORD dwRead;
    CHAR chBuf[4096];
    std::string output = "";

    for (;;) {
        bSuccess = ReadFile(hChildStd_OUT_Rd, chBuf, sizeof(chBuf) - 1, &dwRead, NULL);
        if (!bSuccess || dwRead == 0) break; // End of pipe or process exited
        
        chBuf[dwRead] = '\0'; // Null-terminate
        output += chBuf;
    }

    // Display the result retrieved from cmd.exe
    std::cout << "--- Received Output From cmd.exe ---" << std::endl;
    std::cout << output << std::endl;

    // Cleanup process/thread handles
    CloseHandle(hChildStd_OUT_Rd);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    return 0;
}