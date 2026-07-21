#pragma once
#include <string>
#include <vector>

struct ProcmonEvent {
    std::string timeOfDay;
    std::string processName;
    int pid;
    std::string operation;
    std::string path;
    std::string result;
    std::string detail;

};