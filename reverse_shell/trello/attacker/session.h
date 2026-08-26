#pragma once
#include <string>

void RunInteractiveSession(const std::string& targetKey,
                           const std::string& cmdListId,
                           const std::string& resListId,
                           int pollIntervalSecs);
