#include "DatabaseManager.hpp"
#include <cstdio>
#include <ctime>

namespace VesperaDesk {

DatabaseManager::DatabaseManager(const std::filesystem::path& databasePath) {
    std::error_code errorCode;
    if (databasePath.has_parent_path()) {
        std::filesystem::create_directories(databasePath.parent_path(), errorCode);
    }
    auto u8Path = databasePath.u8string();
    std::string utf8Path(reinterpret_cast<const char*>(u8Path.data()), u8Path.size());
    if (sqlite3_open(utf8Path.c_str(), &db_) == SQLITE_OK) {
        initializeSchema();
    }
}

DatabaseManager::~DatabaseManager() {
    if (db_ != nullptr) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

void DatabaseManager::executeSql(const char* sql) const {
    if (db_ == nullptr) {
        return;
    }
    char* errorMessage = nullptr;
    if (sqlite3_exec(db_, sql, nullptr, nullptr, &errorMessage) != SQLITE_OK) {
        if (errorMessage != nullptr) {
            sqlite3_free(errorMessage);
        }
    }
}

void DatabaseManager::initializeSchema() const {
    executeSql(
        "CREATE TABLE IF NOT EXISTS dev_projects ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "name TEXT NOT NULL,"
        "description TEXT NOT NULL,"
        "tags TEXT NOT NULL,"
        "status TEXT NOT NULL,"
        "local_path TEXT NOT NULL,"
        "repo_url TEXT NOT NULL"
        ");"
    );

    executeSql(
        "CREATE TABLE IF NOT EXISTS scratchpad_notes ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "title TEXT NOT NULL,"
        "content TEXT NOT NULL,"
        "pinned_overlay INTEGER NOT NULL DEFAULT 0,"
        "updated_at TEXT NOT NULL"
        ");"
    );

    executeSql(
        "CREATE TABLE IF NOT EXISTS desktop_apps ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "name TEXT NOT NULL,"
        "executable_path TEXT NOT NULL UNIQUE,"
        "category TEXT NOT NULL,"
        "collection_name TEXT NOT NULL,"
        "is_auto_scanned INTEGER NOT NULL DEFAULT 0"
        ");"
    );
}

std::string DatabaseManager::formatCurrentDateTime() const {
    std::time_t now = std::time(nullptr);
    std::tm localTime{};
    localtime_s(&localTime, &now);
    char buffer[32] = {};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", &localTime);
    return buffer;
}

std::vector<DevProject> DatabaseManager::loadProjects() const {
    std::vector<DevProject> projects;
    if (db_ == nullptr) {
        return projects;
    }

    const char* sql = "SELECT id, name, description, tags, status, local_path, repo_url FROM dev_projects ORDER BY id DESC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            DevProject proj;
            proj.id = sqlite3_column_int64(stmt, 0);
            proj.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            proj.description = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
            proj.tags = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
            proj.status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
            proj.localPath = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));
            proj.repoUrl = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6));
            projects.push_back(std::move(proj));
        }
        sqlite3_finalize(stmt);
    }
    return projects;
}

std::int64_t DatabaseManager::insertProject(const DevProject& project) const {
    if (db_ == nullptr) {
        return 0;
    }

    const char* sql = "INSERT INTO dev_projects (name, description, tags, status, local_path, repo_url) VALUES (?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    std::int64_t insertedId = 0;

    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, project.name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, project.description.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, project.tags.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, project.status.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 5, project.localPath.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 6, project.repoUrl.c_str(), -1, SQLITE_TRANSIENT);

        if (sqlite3_step(stmt) == SQLITE_DONE) {
            insertedId = sqlite3_last_insert_rowid(db_);
        }
        sqlite3_finalize(stmt);
    }
    return insertedId;
}

void DatabaseManager::deleteProject(std::int64_t projectId) const {
    if (db_ == nullptr) {
        return;
    }
    const char* sql = "DELETE FROM dev_projects WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(stmt, 1, projectId);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

std::vector<SavedNote> DatabaseManager::loadNotes() const {
    std::vector<SavedNote> notes;
    if (db_ == nullptr) {
        return notes;
    }

    const char* sql = "SELECT id, title, content, pinned_overlay, updated_at FROM scratchpad_notes ORDER BY pinned_overlay DESC, id DESC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            SavedNote note;
            note.id = sqlite3_column_int64(stmt, 0);
            note.title = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            note.content = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
            note.pinnedToOverlay = (sqlite3_column_int(stmt, 3) != 0);
            note.updatedAt = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
            notes.push_back(std::move(note));
        }
        sqlite3_finalize(stmt);
    }
    return notes;
}

std::int64_t DatabaseManager::saveNote(const SavedNote& note) const {
    if (db_ == nullptr) {
        return 0;
    }

    std::string nowStr = formatCurrentDateTime();
    if (note.id > 0) {
        const char* sql = "UPDATE scratchpad_notes SET title = ?, content = ?, pinned_overlay = ?, updated_at = ? WHERE id = ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, note.title.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 2, note.content.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, 3, note.pinnedToOverlay ? 1 : 0);
            sqlite3_bind_text(stmt, 4, nowStr.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int64(stmt, 5, note.id);
            sqlite3_step(stmt);
            sqlite3_finalize(stmt);
        }
        return note.id;
    }

    const char* sql = "INSERT INTO scratchpad_notes (title, content, pinned_overlay, updated_at) VALUES (?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    std::int64_t insertedId = 0;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, note.title.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, note.content.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 3, note.pinnedToOverlay ? 1 : 0);
        sqlite3_bind_text(stmt, 4, nowStr.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(stmt) == SQLITE_DONE) {
            insertedId = sqlite3_last_insert_rowid(db_);
        }
        sqlite3_finalize(stmt);
    }
    return insertedId;
}

void DatabaseManager::deleteNote(std::int64_t noteId) const {
    if (db_ == nullptr) {
        return;
    }
    const char* sql = "DELETE FROM scratchpad_notes WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(stmt, 1, noteId);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

std::vector<DesktopAppEntry> DatabaseManager::loadApps() const {
    std::vector<DesktopAppEntry> apps;
    if (db_ == nullptr) {
        return apps;
    }

    const char* sql = "SELECT id, name, executable_path, category, collection_name, is_auto_scanned FROM desktop_apps ORDER BY name COLLATE NOCASE ASC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            DesktopAppEntry app;
            app.id = sqlite3_column_int64(stmt, 0);
            app.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            app.executablePath = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
            app.category = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
            app.collectionName = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
            app.isAutoScanned = (sqlite3_column_int(stmt, 5) != 0);
            apps.push_back(std::move(app));
        }
        sqlite3_finalize(stmt);
    }
    return apps;
}

std::int64_t DatabaseManager::upsertApp(const DesktopAppEntry& app) const {
    if (db_ == nullptr) {
        return 0;
    }

    const char* sql =
        "INSERT INTO desktop_apps (name, executable_path, category, collection_name, is_auto_scanned) "
        "VALUES (?, ?, ?, ?, ?) "
        "ON CONFLICT(executable_path) DO NOTHING;";
    sqlite3_stmt* stmt = nullptr;
    std::int64_t insertedId = 0;

    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, app.name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, app.executablePath.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, app.category.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, app.collectionName.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 5, app.isAutoScanned ? 1 : 0);

        if (sqlite3_step(stmt) == SQLITE_DONE) {
            insertedId = sqlite3_last_insert_rowid(db_);
        }
        sqlite3_finalize(stmt);
    }
    return insertedId;
}

void DatabaseManager::updateAppCategoryAndCollection(
    std::int64_t appId,
    const std::string& category,
    const std::string& collectionName
) const {
    if (db_ == nullptr) {
        return;
    }
    const char* sql = "UPDATE desktop_apps SET category = ?, collection_name = ? WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, category.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, collectionName.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 3, appId);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

void DatabaseManager::deleteApp(std::int64_t appId) const {
    if (db_ == nullptr) {
        return;
    }
    const char* sql = "DELETE FROM desktop_apps WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(stmt, 1, appId);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

}