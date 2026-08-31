#pragma once

#include <atomic>

void RunWorker();

extern std::atomic<int> g_commandPollIntervalSecs;
