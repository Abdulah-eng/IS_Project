#pragma once
#include <string>
#include <cstdint>

// Upload a local file to a Trello card as one or more attachments.
// Writes a TRELLO_FILE_MANIFEST marker into the card description.
bool UploadFileToTrello(const std::string& filePath,
                        const std::string& cardId,
                        std::string& outAttachUrl,
                        std::string& outErrorMessage);

// Download and reassemble all attachments on a card to a local path.
bool DownloadCardFile(const std::string& cardId,
                      const std::string& localSavePath,
                      std::string& outErrorMessage);
