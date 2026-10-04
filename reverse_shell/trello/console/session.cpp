#include "session.h"
#include "ui.h"
#include "../config.h"
#include "../common/http_utils.h"
#include "../common/trello_api.h"
#include "../common/file_transfer.h"

#include <windows.h>
#include <iostream>
#include <thread>
#include <chrono>
#include <cstring>

static std::string WaitForResult(const std::string& resListId, int timeoutSecs = 30) {
    auto start = std::chrono::steady_clock::now();
    while (true) {
        std::string cmd, out;
        if (FetchSingleResult(resListId, cmd, out)) {
            return out;
        }
        auto now = std::chrono::steady_clock::now();
        if (std::chrono::duration_cast<std::chrono::seconds>(now - start).count() > timeoutSecs)
            return "";
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

static std::string FileBaseNameLocal(const std::string& path) {
    size_t pos = path.find_last_of("/\\");
    if (pos == std::string::npos) return path;
    return path.substr(pos + 1);
}

static void HandleDownloadCommand(const std::string& cmd,
                                  const std::string& cmdListId,
                                  const std::string& resListId,
                                  int pollIntervalSecs) {
    std::cout << "[..] Downloading from device...\n";
    std::string cmdCardId = PostBoardCommand(cmdListId, cmd);

    std::string manifestDesc;
    std::string resultCardId;
    bool transferFailed = false;
    auto deadline = std::chrono::steady_clock::now() +
                    std::chrono::seconds(pollIntervalSecs * 5 + 20);

    while (std::chrono::steady_clock::now() < deadline) {
        std::string listPath = "/1/lists/" + resListId + "/cards?filter=open";
        std::string cardsJson = HttpGet(L"api.trello.com", BuildPath(listPath).c_str());
        auto names = JsonExtractArrayStrings(cardsJson, "name");
        auto descs = JsonExtractArrayStrings(cardsJson, "desc");
        auto cardIds = JsonExtractArrayStrings(cardsJson, "id");
        size_t count = names.size();
        if (descs.size() < count) count = descs.size();
        if (cardIds.size() < count) count = cardIds.size();

        for (size_t i = 0; i < count; ++i) {
            if (!TransferResultNameMatches(names[i], cmd)) continue;

            std::string desc = UnescapeJson(descs[i]);
            if (desc.rfind("TRELLO_FILE_MANIFEST:", 0) == 0) {
                manifestDesc = desc;
                resultCardId = cardIds[i];
                break;
            }
            if (!desc.empty()) {
                std::cout << "[ERR] Download failed: " << desc << "\n";
                HttpDelete(L"api.trello.com", BuildPath("/1/cards/" + cardIds[i]).c_str());
                transferFailed = true;
                break;
            }
        }
        if (transferFailed) break;
        if (!manifestDesc.empty()) break;
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    if (!transferFailed) {
        if (manifestDesc.empty()) {
            std::cout << "[ERR] Download timed out.\n";
            HttpDelete(L"api.trello.com", BuildPath("/1/cards/" + cmdCardId).c_str());
        } else {
            std::string originalName = JsonExtractString(
                manifestDesc.substr(std::strlen("TRELLO_FILE_MANIFEST:")),
                "originalName");
            if (originalName.empty())
                originalName = "downloaded_file.bin";

            CreateDirectoryA("downloads", NULL);
            std::string localPath = std::string("downloads\\") + originalName;

            std::string dlError;
            if (DownloadCardFile(resultCardId, localPath, dlError)) {
                std::cout << "[OK] Saved to " << localPath << "\n";
            } else {
                std::cout << "[ERR] Local save failed: " << dlError << "\n";
            }
        }
    }

    if (!resultCardId.empty()) {
        HttpDelete(L"api.trello.com", BuildPath("/1/cards/" + resultCardId).c_str());
    }
}

static void HandleUploadCommand(const std::string& cmd,
                                const std::string& cmdListId,
                                const std::string& resListId,
                                int pollIntervalSecs) {
    std::string localPath = cmd.substr(7);
    size_t first = localPath.find_first_not_of(" \t\r\n\"'");
    size_t last = localPath.find_last_not_of(" \t\r\n\"'");
    if (first == std::string::npos) {
        std::cout << "[ERR] Usage: upload <local-filepath>\n";
        return;
    }
    localPath = localPath.substr(first, last - first + 1);

    std::string stagingName = "upload-staging " + FileBaseNameLocal(localPath);
    std::string stagingCardId = CreateTrelloCard(resListId, stagingName);
    if (stagingCardId.empty()) {
        std::cout << "[ERR] Failed to create staging card.\n";
        return;
    }

    std::cout << "[..] Uploading to device...\n";
    std::string attachUrl;
    std::string upError;
    if (!UploadFileToTrello(localPath, stagingCardId, attachUrl, upError)) {
        std::cout << "[ERR] Staging upload failed: " << upError << "\n";
        HttpDelete(L"api.trello.com", BuildPath("/1/cards/" + stagingCardId).c_str());
        return;
    }

    std::string syncCmd = "upload " + stagingCardId;
    PostBoardCommand(cmdListId, syncCmd);

    std::string result = WaitForResult(resListId, pollIntervalSecs * 10 + 60);
    if (result.empty()) {
        std::cout << "[ERR] Upload to device timed out.\n";
    } else {
        if (result.rfind("Saved:", 0) == 0) {
            std::cout << "[OK] " << result << "\n";
        } else {
            std::cout << result;
            if (!result.empty() && result.back() != '\n')
                std::cout << "\n";
        }
    }

    HttpDelete(L"api.trello.com", BuildPath("/1/cards/" + stagingCardId).c_str());
}

void RunInteractiveSession(const std::string& deviceKey,
                           const std::string& cmdListId,
                           const std::string& resListId,
                           int pollIntervalSecs)
{
    SetWindowTitle("Trello Agent - " + deviceKey);

    PostBoardCommand(cmdListId, "!session_start");
    std::string sessionResp = WaitForResult(resListId, pollIntervalSecs * 2 + 10);
    if (sessionResp.empty() ||
        (sessionResp.find("Session started") == std::string::npos &&
         sessionResp.find("already active") == std::string::npos))
    {
        std::cout << "[ERR] Failed to start session. Response: " << sessionResp << std::endl;
        return;
    }

    FetchAllResults(resListId);

    std::cout << "\nConnected to " << FormatDeviceLabel(ParseDeviceKey(deviceKey)) << "\n";
    std::cout << "Poll interval: " << pollIntervalSecs << "s\n";
    std::cout << "Type 'help' for commands, 'exit' to quit.\n\n";

    while (true) {
        std::cout << FormatSessionPrompt(deviceKey);
        std::string cmd;
        std::getline(std::cin, cmd);

        if (cmd.empty())
            continue;

        if (cmd == "help" || cmd == "?") {
            PrintSessionHelp();
            continue;
        }

        if (cmd.rfind("set_poll ", 0) == 0) {
            try {
                int secs = std::stoi(cmd.substr(10));
                if (secs >= 1) {
                    pollIntervalSecs = secs;
                    PostBoardCommand(cmdListId, "!set_poll " + std::to_string(secs));
                    std::this_thread::sleep_for(std::chrono::seconds(pollIntervalSecs * 2));
                    FetchAllResults(resListId);
                }
            } catch (...) {
            }
            continue;
        }

        if (cmd == "exit" || cmd == "quit") {
            PostBoardCommand(cmdListId, "!session_stop");
            std::this_thread::sleep_for(std::chrono::seconds(pollIntervalSecs * 2));
            FetchAllResults(resListId);
            break;
        }

        if (cmd.rfind("download ", 0) == 0) {
            HandleDownloadCommand(cmd, cmdListId, resListId, pollIntervalSecs);
            std::cout << "\n";
            continue;
        }

        if (cmd.rfind("upload ", 0) == 0) {
            HandleUploadCommand(cmd, cmdListId, resListId, pollIntervalSecs);
            std::cout << "\n";
            continue;
        }

        std::string cmdCardId = PostBoardCommand(cmdListId, cmd);

        const int maxTries = 5;
        bool gotOutput = false;
        for (int i = 0; i < maxTries; ++i) {
            std::this_thread::sleep_for(std::chrono::seconds(pollIntervalSecs));
            std::string listPath = "/1/lists/" + resListId + "/cards?filter=open";
            std::wstring wListPath = BuildPath(listPath);
            std::string cardsJson = HttpGet(L"api.trello.com", wListPath.c_str());
            if (!cardsJson.empty()) {
                auto cardIds = JsonExtractArrayStrings(cardsJson, "id");
                if (!cardIds.empty()) {
                    if (FetchAllResults(resListId)) {
                        gotOutput = true;
                        break;
                    }
                }
            }
        }

        if (!gotOutput) {
            std::cout << "[!!] No response after " << maxTries * pollIntervalSecs
                      << "s (poll=" << pollIntervalSecs << "s x " << maxTries << " tries)\n";
            std::cout << "Deleting command card" << std::endl;
            HttpDelete(L"api.trello.com", BuildPath("/1/cards/" + cmdCardId).c_str());
        }

        std::cout << "\n";
    }
}
