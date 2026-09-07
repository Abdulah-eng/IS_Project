#pragma once
#include <string>
#include <vector>
#include <cstdint>

// Shared Trello board helpers (lists/cards/commands/results).

std::string  UrlEncode(const std::string& value);
std::wstring BuildPath(const std::string& endpoint);

std::string TruncateCardName(const std::string& name);

std::string CreateTrelloList(const std::string& boardId, const std::string& listName);
std::string CreateTrelloCard(const std::string& listId, const std::string& cardName);
std::string PostResults(const std::string& command, const std::string& result, const std::string& listId);
std::string PostBoardCommand(const std::string& cmdListId, const std::string& command);
void        DeleteCommandCard(const std::string& cardId);

bool UpdateCardDesc(const std::string& cardId, const std::string& description);

bool FetchSingleResult(const std::string& resListId, std::string& command, std::string& output);
bool FetchAllResults(const std::string& resListId);

void DeleteAllCardsInList(const std::string& listId);
bool ArchiveList(const std::string& listId);
void DeleteCardByNameInList(const std::string& listId, const std::string& cardName);
void CleanUpBoard(const std::string& boardId);
std::string CheckForExistingSession(const std::string& systemName, const std::string& userName, const std::string& pid);
