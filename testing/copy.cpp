#include <iostream>
#include <string>
#include <filesystem>

namespace fs = std::filesystem;

std::string copy_item(const fs::path& source, fs::path destination, bool overwrite = true) {
    std::error_code ec;

    // Check if source exists
    if (!fs::exists(source, ec)) {
        return "The system cannot find the file specified.\n";
    }

    // If destination is a directory, append the source file's name
    if (fs::is_directory(destination, ec)) {
        destination /= source.filename();
    }

    // Configure overwrite options
    auto options = overwrite ? fs::copy_options::overwrite_existing 
                             : fs::copy_options::skip_existing;

    // Execute file copy
    fs::copy_file(source, destination, options, ec);

    if (ec) {
        return "Copy error: " + ec.message() + "\n";
    }

    return "\t1 file(s) copied.\n";
}

int main() {
    // Example 1: Copy file and rename in same directory
    std::cout << copy_item("test.exe", "test_backup.exe");

    // Example 2: Copy file into another folder
    std::cout << copy_item("build.txt", "C:\\Users\\abdul\\OneDrive\\Documents\\Pictures");

    return 0;
}