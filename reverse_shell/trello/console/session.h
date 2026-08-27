#pragma once
#include <string>

void RunInteractiveSession(const std::string& deviceKey,
                           const std::string& cmdListId,
                           const std::string& resListId,
                           int pollIntervalSecs);
