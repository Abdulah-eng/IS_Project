#pragma once

#include "IReportSink.h"

#include <string>

class Reporter : public IReportSink {
public:
    Reporter(std::string remote_ip, int remote_port);

    std::string BuildJson(const IPersistenceChecker& checker,
                          const std::wstring& payload_path,
                          const HealthSnapshot& health) const;

    bool Send(const std::string& json_body) const;

    bool Publish(const IPersistenceChecker& checker,
                 const std::wstring& payload_path,
                 const HealthSnapshot& health) override;

    const std::string& RemoteIP() const { return remote_ip_; }
    int RemotePort() const { return remote_port_; }

private:
    std::string remote_ip_;
    int remote_port_;
};