#pragma once

#include <string>

namespace pipeline {

struct CandidateInput {
    std::string process;
    std::string pid;
    std::string hkcuPath;
    std::string dllPath;
};

} // namespace pipeline
