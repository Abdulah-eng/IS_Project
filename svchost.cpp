#include <windows.h>

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    MessageBox(NULL, "Hello! Here is your pop-up.", "Notification", MB_OK | MB_ICONINFORMATION);
    return 0;
}