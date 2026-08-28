#pragma once

#include "devices.h"

#include <string>
#include <vector>

void PrintBanner();
void PrintRule();
void PrintSection(const std::string& title);
void CountdownWait(int seconds);
void SetWindowTitle(const std::string& title);

void PrintDeviceTableHeader();
void PrintDeviceLine(int index, const std::string& deviceKey, const Device& device);
void PrintDeviceSummary(int total, int online, int offline);

std::vector<std::string> SortDeviceKeys(const std::map<std::string, Device>& devices);

struct DeviceIdentity {
    std::string host;
    std::string user;
    std::string pid;
};

DeviceIdentity ParseDeviceKey(const std::string& deviceKey);
std::string FormatDeviceLabel(const DeviceIdentity& id);
std::string FormatSessionPrompt(const std::string& deviceKey);

void PrintSessionHelp();
