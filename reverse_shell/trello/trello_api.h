#pragma once
#include <string>

// Shared Trello API helpers used by both attacker and target.

std::string  UrlEncode(const std::string& value);
std::wstring BuildPath(const std::string& endpoint);

std::string CreateTrelloList(const std::string& boardId, const std::string& listName);
std::string PostResults(const std::string& command, const std::string& result, const std::string& listId);
void        PostCommandToTarget(const std::string& cmdListId, const std::string& command);
void        DeleteCommandCard(const std::string& cardId);

bool FetchSingleResultForTarget(const std::string& resListId, std::string& command, std::string& output);
bool FetchAllResultsForTarget(const std::string& resListId);

void DeleteAllCardsInList(const std::string& listId);
bool ArchiveList(const std::string& listId);
void DeleteCardByNameInList(const std::string& listId, const std::string& cardName);
