#pragma once

#include <string>

class IPersistenceChecker {
public:
    virtual ~IPersistenceChecker() = default;

    virtual std::wstring TechniqueName() const = 0;
    virtual std::wstring PersistenceTarget() const = 0;
    virtual bool IsPersistenceActive() const = 0;
};