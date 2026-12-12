#pragma once

#include <sqlite3.h>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace VesperaDesk {

struct DevProject {
    std::int64_t id = 0;
    std::string name;
    std::string description;
    std::string tags;
    std::string status;
    std::string localPath;
    std::string repoUrl;
};

struct SavedNote {
    std::int64_t id = 0;
    std::string title;
    std::string content;
    bool pinnedToOverlay = false;
    std::string updatedAt;
};

struct DesktopAppEntry {
    std::int64_t id = 0;
    std::string name;
    std::string executablePath;
    std::string category;
    std::string collectionName;
    bool isAutoScanned = false;
};

class DatabaseManager {
public:
    explicit DatabaseManager(const std::filesystem::path& databasePath);
    ~DatabaseManager();

    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    std::vector<DevProject> loadProjects() const;
    std::int64_t insertProject(const DevProject& project) const;
    void deleteProject(std::int64_t projectId) const;

    std::vector<SavedNote> loadNotes() const;
    std::int64_t saveNote(const SavedNote& note) const;
    void deleteNote(std::int64_t noteId) const;

    std::vector<DesktopAppEntry> loadApps() const;
    std::int64_t upsertApp(const DesktopAppEntry& app) const;
    void updateAppCategoryAndCollection(std::int64_t appId, const std::string& category, const std::string& collectionName) const;
    void deleteApp(std::int64_t appId) const;

private:
    sqlite3* db_ = nullptr;

    void initializeSchema() const;
    void executeSql(const char* sql) const;
    std::string formatCurrentDateTime() const;
};

}