#pragma once

#include <string>

struct ProcmonEvent {
    std::string timeOfDay;
    std::string processName;
    int pid{};
    std::string operation;
    std::string path;
    std::string result;
    std::string detail;
};
