#include <iostream>
#include <fstream>
#include <string>
#include <algorithm>

// Converts a string to lowercase for case-insensitive matching
std::string ToLower(std::string str) {
    std::transform(str.begin(), str.end(), str.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return str;
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <path_to_procmon.csv> <CLSID>" << std::endl;
        std::cerr << "Example: " << argv[0] << " Logfile.csv \"{00000000-0000-0000-0000-000000000000}\"" << std::endl;
        return 1;
    }

    std::string inputFilePath = argv[1];
    std::string targetClsid = argv[2];
    std::string targetClsidLower = ToLower(targetClsid);

    // Generate output filename based on the provided CLSID
    std::string outputFilePath = targetClsid + ".csv";

    // std::ifstream inFile creates an input file stream object in C++ used for reading data from files.
    std::ifstream inFile(inputFilePath, std::ios::binary);
    if (!inFile.is_open()) {
        std::cerr << "[!] Error: Could not open input file: " << inputFilePath << std::endl;
        return 1;
    }

    // std::ofstream outFile creates an output file stream object in C++ used for writing data to files.
    std::ofstream outFile(outputFilePath);
    if (!outFile.is_open()) {
        std::cerr << "[!] Error: Could not create output file: " << outputFilePath << std::endl;
        return 1;
    }

    std::string line;
    int matchCount = 0;
    int lineCount = 0;

    // Read and write the CSV header first

    // In C++, std::getline() is a standard library function used to read an entire line of text, including spaces, from an input stream
    // Syntax: std::getline(input_stream, string_variable);
    if (std::getline(inFile, line)) {
        outFile << line << "\n";
    }

    std::cout << "[*] Scanning for " << targetClsid << "..." << std::endl;

    // Process the file line by line
    while (std::getline(inFile, line)) {
        lineCount++;
        
        // Fast case-insensitive check
        std::string lowerLine = ToLower(line);
        
        //  Functions like std::string::find return std::string::npos to signal that a character or substring was not detected.
        if (lowerLine.find(targetClsidLower) != std::string::npos) {
            outFile << line << "\n";
            matchCount++;
        }
    }

    inFile.close();
    outFile.close();

    std::cout << "[+] Done. Processed " << lineCount << " total lines." << std::endl;
    std::cout << "[+] Found " << matchCount << " events matching the CLSID." << std::endl;
    std::cout << "[+] Results saved to: " << outputFilePath << std::endl;

    return 0;
}