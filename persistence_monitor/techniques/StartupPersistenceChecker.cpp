#include "StartupPersistenceChecker.h"
#include "../core/Utils.h"

#include <filesystem>

namespace fs = std::filesystem;

StartupPersistenceChecker::StartupPersistenceChecker(std::wstring startup_folder,
                                                     std::wstring payload_path)
    : startup_folder_(std::move(startup_folder)), payload_path_(std::move(payload_path)) {}

std::wstring StartupPersistenceChecker::TechniqueName() const {
    return L"startup";
}

std::wstring StartupPersistenceChecker::PersistenceTarget() const {
    return startup_folder_;
}

bool StartupPersistenceChecker::IsPersistenceActive() const {
    std::wstring file_name = GetFileName(payload_path_);
    std::wstring direct_path = startup_folder_ + L"\\" + file_name;
    if (FileExists(direct_path)) {
        return true;
    }

    std::wstring lnk_path =
        startup_folder_ + L"\\" + fs::path(file_name).stem().wstring() + L".lnk";
    return FileExists(lnk_path);
}