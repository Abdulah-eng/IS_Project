#pragma once

#include "../core/IReportSink.h"

#include <string>

class FirebaseReportSink : public IReportSink {
public:
    FirebaseReportSink(std::wstring db_host,
                       std::string client_base_path,
                       std::string id_token,
                       std::string hostname);

    bool Publish(const IPersistenceChecker& checker,
                 const std::wstring& payload_path,
                 const HealthSnapshot& health) override;

private:
    std::wstring db_host_;
    std::string client_base_path_;
    std::string id_token_;
    std::string hostname_;
};