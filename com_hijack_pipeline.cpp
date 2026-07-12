#include "pipeline/orchestrator.h"

#include <exception>
#include <iostream>

int main() {
    try {
        return pipeline::runPipeline();
    } catch (const std::exception& ex) {
        std::cerr << "[-] Error: " << ex.what() << '\n';
        return 1;
    }
}
