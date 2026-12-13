#include "FirebaseReportSink.h"
#include "../core/HealthReport.h"
#include "firebase_winhttp.h"

#include <ctime>
#include <iostream>
#include <sstream>

FirebaseReportSink::FirebaseReportSink(std::wstring db_host,
                                       std::string client_base_path,
                                       std::string id_token,
                                       std::string hostname)
    : db_host_(std::move(db_host)),
      client_base_path_(std::move(client_base_path)),
      id_token_(std::move(id_token)),
      hostname_(std::move(hostname)) {}

bool FirebaseReportSink::Publish(const IPersistenceChecker& checker,
                                 const std::wstring& payload_path,
                                 const HealthSnapshot& health) {
    const std::string health_json = BuildHealthReportJson(checker, payload_path, health);

    std::ostringstream meta;
    meta << "{\"hostname\":" << JsonEscape(hostname_) << ",\"status\":\"online\",\"last_seen\":"
         << std::time(nullptr) << '}';

    const FirebaseWriteResult health_result =
        FirebasePutJsonEx(db_host_, client_base_path_ + "/health", id_token_, health_json);
    const FirebaseWriteResult meta_result =
        FirebasePutJsonEx(db_host_, client_base_path_ + "/meta", id_token_, meta.str());

    if (!health_result.ok) {
        std::cerr << "[-] Firebase PUT health failed";
        if (!health_result.response.empty()) {
            std::cerr << ": " << health_result.response;
        } else {
            std::cerr << " (empty response — check DB host / network)";
        }
        std::cerr << '\n';
    }
    if (!meta_result.ok) {
        std::cerr << "[-] Firebase PUT meta failed";
        if (!meta_result.response.empty()) {
            std::cerr << ": " << meta_result.response;
        } else {
            std::cerr << " (empty response — check DB host / network)";
        }
        std::cerr << '\n';
    }

    return health_result.ok && meta_result.ok;
}