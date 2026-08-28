#include <windows.h>

int main() {
    // Parameters: (Parent Window, Message Text, Title Text, Flags)
    MessageBox(
        NULL, 
        "Hello! This is a native C++ pop-up box.", 
        "Notification", 
        MB_OK | MB_ICONINFORMATION
    );

    return 0;
}