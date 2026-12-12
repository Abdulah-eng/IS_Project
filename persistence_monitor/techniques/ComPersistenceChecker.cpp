#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "ComPersistenceChecker.h"

ComPersistenceChecker::ComPersistenceChecker(std::wstring clsid) : clsid_(std::move(clsid)) {}

std::wstring ComPersistenceChecker::TechniqueName() const {
    return L"com";
}

std::wstring ComPersistenceChecker::PersistenceTarget() const {
    return clsid_;
}

bool ComPersistenceChecker::IsPersistenceActive() const {
    std::wstring reg_path = L"CLSID\\" + clsid_ + L"\\InprocServer32";
    HKEY h_key = nullptr;
    LONG result =
        RegOpenKeyExW(HKEY_CLASSES_ROOT, reg_path.c_str(), 0, KEY_READ, &h_key);
    if (result == ERROR_SUCCESS) {
        RegCloseKey(h_key);
        return true;
    }
    return false;
}