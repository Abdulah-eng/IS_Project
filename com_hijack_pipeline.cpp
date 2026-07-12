#include "pipeline/options.h"
#include "pipeline/orchestrator.h"

#include <exception>
#include <iostream>

int main(int argc, char* argv[]) {
    try {
        const pipeline::PipelineOptions options = pipeline::parseArgs(argc, argv);
        return pipeline::runPipeline(options);
    } catch (const std::exception& ex) {
        std::cerr << "[-] Error: " << ex.what() << '\n';
        return 1;
    }
}
