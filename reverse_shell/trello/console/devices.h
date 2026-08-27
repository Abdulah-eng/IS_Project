#pragma once
#include <string>
#include <map>

struct Device {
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
extern std::map<std::string, Device> devices;

void NewMachineRegistrations();
void DiscoverExistingDevices();
bool DeleteDevice(const Device& t, const std::string& deviceKey);
