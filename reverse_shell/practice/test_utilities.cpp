// g++ test_utilities.cpp -o test_utilities.exe -ladvapi32
#include <iostream>
#include <string>
#include <windows.h>

// Undefine the Win32 macro so it doesn't rename your function
#ifdef GetUserName
#undef GetUserName
#endif

std::string GetSystemName() {   
    char buf[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD size = sizeof(buf);
    if (GetComputerNameA(buf, &size)) {
        return std::string(buf);
    }
    return "Unknown";
}

std::string GetUserName() {
    char buf[256];
    DWORD size = sizeof(buf);
    if (GetUserNameA(buf, &size)) {
        return std::string(buf);
    }
    return "Unknown";
}

std::string GetPID() {
    return std::to_string(GetCurrentProcessId());
}

int main() {
    std::cout << "===========================" << std::endl;
    std::cout << "   System Utilities Test   " << std::endl;
    std::cout << "===========================" << std::endl;
    
    std::cout << "System Name : " << GetSystemName() << std::endl;
    std::cout << "User Name   : " << GetUserName()   << std::endl;
    std::cout << "Process ID  : " << GetPID()        << std::endl;

    return 0;
}