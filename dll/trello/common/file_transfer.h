#pragma once
#include <string>

// Chunked Trello attachment upload/download and related matching helpers.

// True if card title matches a transfer command (handles Trello truncation / JSON escapes).
bool TransferResultNameMatches(const std::string& cardName, const std::string& cmd);

bool UploadFileToTrello(const std::string& filePath,
                        const std::string& cardId,
                        std::string& outAttachUrl,
                        std::string& outErrorMessage);

bool DownloadCardFile(const std::string& cardId,
                      const std::string& localSavePath,
                      std::string& outErrorMessage);

// Read originalName from a card's TRELLO_FILE_MANIFEST description.
bool GetManifestOriginalName(const std::string& cardId, std::string& outOriginalName);
