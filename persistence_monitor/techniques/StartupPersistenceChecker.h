#pragma once

#include "../core/IPersistenceChecker.h"

#include <string>

class StartupPersistenceChecker final : public IPersistenceChecker {
public:
    StartupPersistenceChecker(std::wstring startup_folder, std::wstring payload_path);

    std::wstring TechniqueName() const override;
    std::wstring PersistenceTarget() const override;
    bool IsPersistenceActive() const override;

private:
    std::wstring startup_folder_;
    std::wstring payload_path_;
};