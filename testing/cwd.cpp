#include <iostream>
#include <string>
#include <sstream>
#include <filesystem>

namespace fs = std::filesystem;

std::string get_directory_info() {
    std::ostringstream output;

    try {
        fs::path cwd = fs::current_path();
        
        // Streaming a fs::path directly wraps it in quotation marks
        output << "Current working directory: " << cwd << "\n\nContents:\n";

        for (const auto& entry : fs::directory_iterator(cwd)) {
            std::string type = entry.is_directory() ? "[DIR] " : "[FILE] ";
            output << type << entry.path().filename().string() << '\n';
        }
    } catch (const fs::filesystem_error& e) {
        output << "Error: " << e.what() << '\n';
    }

    return output.str();
}

int main() {
    // Store the returned string in a variable
    std::string dir_contents = get_directory_info();

    // Print or process the result
    std::cout << dir_contents;

    return 0;
}