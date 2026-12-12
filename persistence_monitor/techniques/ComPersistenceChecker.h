#pragma once

#include "../core/IPersistenceChecker.h"

#include <string>

class ComPersistenceChecker final : public IPersistenceChecker {
public:
    explicit ComPersistenceChecker(std::wstring clsid);

    std::wstring TechniqueName() const override;
    std::wstring PersistenceTarget() const override;
    bool IsPersistenceActive() const override;

private:
    std::wstring clsid_;
};