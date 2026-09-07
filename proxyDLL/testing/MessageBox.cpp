#include <windows.h>

int main() {
    // Arguments: Handle to owner window, Message text, Window title, Flags for buttons/icons
    MessageBox(
        NULL, 
        "This is the body of the message box.", 
        "Message Box Title", 
        MB_OK | MB_ICONINFORMATION
    );
    
    return 0;
}

// compile with: g++ MessageBox.cpp -o MessageBox.exe