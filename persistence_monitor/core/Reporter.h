#pragma once

#include "IPersistenceChecker.h"

#include <string>

struct HealthSnapshot {
    bool file_present = false;
    bool process_alive = false;
    bool persistence_alive = false;
};

class Reporter {
public:
    Reporter(std::string remote_ip, int remote_port);

    std::string BuildJson(const IPersistenceChecker& checker,
                          const std::wstring& payload_path,
                          const HealthSnapshot& health) const;

    bool Send(const std::string& json_body) const;

    const std::string& RemoteIP() const { return remote_ip_; }
    int RemotePort() const { return remote_port_; }

private:
    std::string remote_ip_;
    int remote_port_;
};