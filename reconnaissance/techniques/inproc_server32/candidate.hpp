#pragma once

#include <string>

struct InprocServer32Candidate {
    std::string process;
    std::string pid;
    std::string hkcuPath;
    std::string dllPath;
};
