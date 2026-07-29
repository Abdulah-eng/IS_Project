#include <windows.h>

int main() {
    // Show a basic Windows message box
    MessageBox(
        NULL,                             // Owner window handle (NULL = no parent window)
        "Hello! This is a simple C++ MessageBox.", // Message text
        "Notice",                         // Dialog box title
        MB_OK | MB_ICONINFORMATION        // Style: OK button with an Info icon
    );

    return 0;
}