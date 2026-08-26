#pragma once
#include <string>

// Chunked Trello attachment upload/download and related matching helpers.

bool UploadResultNameMatches(const std::string& cardName, const std::string& uploadCmd);

bool UploadFileToTrello(const std::string& filePath,
                        const std::string& cardId,
                        std::string& outAttachUrl,
                        std::string& outErrorMessage);

bool DownloadCardFile(const std::string& cardId,
                      const std::string& localSavePath,
                      std::string& outErrorMessage);
