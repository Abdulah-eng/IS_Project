#pragma once
#include <string>
#include <map>

struct Target {
    std::string systemName;
    std::string userName;
    std::string pid;
    std::string cmdListId;
    std::string resListId;
    std::string activeStatus;
    std::string lastHeartbeat;
    int pollIntervalSecs = 5;
};

// key = "SystemName|UserName|PID"
extern std::map<std::string, Target> targets;

void NewMachineRegistrations();
void DiscoverExistingTargets();
bool DeleteTarget(const Target& t, const std::string& targetKey);
