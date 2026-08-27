#include <iostream>
#include <string>
#include <sstream>
#include <iomanip>
#include <windows.h>
#include <tlhelp32.h>

std::string get_task_list() {
    std::ostringstream output;

    // Take a snapshot of all active processes
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) {
        return "Error: Unable to create process snapshot.\n";
    }

    PROCESSENTRY32 pe32;
    pe32.dwSize = sizeof(PROCESSENTRY32);

    // Get the first process in the snapshot
    if (!Process32First(hSnapshot, &pe32)) {
        CloseHandle(hSnapshot);
        return "Error: Unable to retrieve process information.\n";
    }

    // Header alignment matching command prompt output style
    output << std::left << std::setw(35) << "Image Name" 
           << std::right << std::setw(10) << "PID" << '\n';
    output << std::string(47, '=') << '\n';

    // Loop through all remaining processes
    do {
        // Support both ANSI and Unicode build configurations
        #ifdef UNICODE
        std::wstring wName(pe32.szExeFile);
        std::string exeName(wName.begin(), wName.end());
        #else
        std::string exeName = pe32.szExeFile;
        #endif

        output << std::left << std::setw(35) << exeName 
               << std::right << std::setw(10) << pe32.th32ProcessID << '\n';

    } while (Process32Next(hSnapshot, &pe32));

    // Clean up snapshot handle
    CloseHandle(hSnapshot);

    return output.str();
}

int main() {
    std::string task_output = get_task_list();
    std::cout << task_output;

    return 0;
}