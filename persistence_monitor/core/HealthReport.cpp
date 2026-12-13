#include "HealthReport.h"
#include "Utils.h"

#include <ctime>
#include <sstream>

std::string JsonEscape(const std::string& value) {
    std::ostringstream out;
    out << '"';
    for (char ch : value) {
        switch (ch) {
            case '"':
                out << "\\\"";
                break;
            case '\\':
                out << "\\\\";
                break;
            case '\b':
                out << "\\b";
                break;
            case '\f':
                out << "\\f";
                break;
            case '\n':
                out << "\\n";
                break;
            case '\r':
                out << "\\r";
                break;
            case '\t':
                out << "\\t";
                break;
            default:
                if (static_cast<unsigned char>(ch) < 0x20) {
                    std::ostringstream hex;
                    hex << std::hex << std::uppercase;
                    hex.width(4);
                    hex.fill('0');
                    hex << static_cast<int>(static_cast<unsigned char>(ch));
                    out << "\\u" << hex.str() << std::dec;
                } else {
                    out << ch;
                }
                break;
        }
    }
    out << '"';
    return out.str();
}

std::string BuildHealthReportJson(const IPersistenceChecker& checker,
                                  const std::wstring& payload_path,
                                  const HealthSnapshot& health) {
    std::ostringstream report;
    report << '{'
           << "\"timestamp\":" << std::time(nullptr) << ','
           << "\"technique\":" << JsonEscape(WideToUtf8(checker.TechniqueName())) << ','
           << "\"persistence_target\":" << JsonEscape(WideToUtf8(checker.PersistenceTarget()))
           << ','
           << "\"payload_path\":" << JsonEscape(WideToUtf8(payload_path)) << ','
           << "\"file_present\":" << (health.file_present ? "true" : "false") << ','
           << "\"process_alive\":" << (health.process_alive ? "true" : "false") << ','
           << "\"persistence_alive\":" << (health.persistence_alive ? "true" : "false") << '}';
    return report.str();
}