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

    // Helper flag to quickly identify if this is a Registry event
    bool isRegistryEvent() const {
        return operation.rfind("Reg", 0) == 0; // Starts with "Reg"
    }
};