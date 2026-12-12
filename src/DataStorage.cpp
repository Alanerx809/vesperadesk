#include "DataStorage.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>

namespace VesperaDesk {

DataStorage::DataStorage(const std::filesystem::path& storageDirectory)
    : storageDirectory_(storageDirectory) {
    std::filesystem::create_directories(storageDirectory_);
    loadAll();
}

void DataStorage::loadAll() {
    loadProjects();
    loadNotes();
    loadCustomApps();
    loadCollections();

    if (notes_.empty()) {
        createNote("Szybka notatka", "# VesperaDesk Scratchpad\n\nZapisuj szybkie pomysly, komendy lub fragmenty kodu.");
    }
}

void DataStorage::saveAll() const {
    saveProjects();
    saveNotes();
    saveCustomApps();
    saveCollections();
}

std::vector<DevProject>& DataStorage::getProjects() {
    return projects_;
}

const std::vector<DevProject>& DataStorage::getProjects() const {
    return projects_;
}

void DataStorage::addProject(DevProject project) {
    project.id = nextProjectId_++;
    projects_.push_back(std::move(project));
    saveProjects();
}

void DataStorage::updateProject(const DevProject& updatedProject) {
    for (auto& p : projects_) {
        if (p.id == updatedProject.id) {
            p = updatedProject;
            saveProjects();
            break;
        }
    }
}

void DataStorage::removeProject(std::size_t projectId) {
    projects_.erase(
        std::remove_if(projects_.begin(), projects_.end(), [projectId](const DevProject& p) {
            return p.id == projectId;
        }),
        projects_.end()
    );
    saveProjects();
}

std::vector<ScratchpadNote>& DataStorage::getNotes() {
    return notes_;
}

const std::vector<ScratchpadNote>& DataStorage::getNotes() const {
    return notes_;
}

ScratchpadNote& DataStorage::createNote(const std::string& title, const std::string& initialContent) {
    ScratchpadNote note;
    note.id = nextNoteId_++;
    note.title = title;
    note.content = initialContent;
    note.updatedAt = "Teraz";
    notes_.push_back(std::move(note));
    saveNotes();
    return notes_.back();
}

void DataStorage::removeNote(std::size_t noteId) {
    if (notes_.size() <= 1) {
        return;
    }
    notes_.erase(
        std::remove_if(notes_.begin(), notes_.end(), [noteId](const ScratchpadNote& n) {
            return n.id == noteId;
        }),
        notes_.end()
    );
    saveNotes();
}

std::vector<DesktopAppEntry>& DataStorage::getCustomApps() {
    return customApps_;
}

const std::vector<DesktopAppEntry>& DataStorage::getCustomApps() const {
    return customApps_;
}

void DataStorage::addCustomApp(DesktopAppEntry app) {
    app.id = nextCustomAppId_++;
    app.isAutoScanned = false;
    customApps_.push_back(std::move(app));
    saveCustomApps();
}

void DataStorage::removeCustomApp(std::size_t appId) {
    customApps_.erase(
        std::remove_if(customApps_.begin(), customApps_.end(), [appId](const DesktopAppEntry& a) {
            return a.id == appId;
        }),
        customApps_.end()
    );
    saveCustomApps();
}

std::vector<AppCollection>& DataStorage::getCollections() {
    return collections_;
}

const std::vector<AppCollection>& DataStorage::getCollections() const {
    return collections_;
}

void DataStorage::createCollection(const std::string& name) {
    if (name.empty()) {
        return;
    }
    AppCollection col;
    col.id = nextCollectionId_++;
    col.name = name;
    collections_.push_back(std::move(col));
    saveCollections();
}

void DataStorage::removeCollection(std::size_t collectionId) {
    collections_.erase(
        std::remove_if(collections_.begin(), collections_.end(), [collectionId](const AppCollection& c) {
            return c.id == collectionId;
        }),
        collections_.end()
    );
    saveCollections();
}

void DataStorage::toggleAppInCollection(std::size_t collectionId, const std::string& executablePath) {
    for (auto& col : collections_) {
        if (col.id == collectionId) {
            auto it = std::find(col.appPaths.begin(), col.appPaths.end(), executablePath);
            if (it != col.appPaths.end()) {
                col.appPaths.erase(it);
            } else {
                col.appPaths.push_back(executablePath);
            }
            saveCollections();
            break;
        }
    }
}

std::string DataStorage::escapeField(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (char c : value) {
        if (c == '\\') {
            out += "\\\\";
        } else if (c == '|') {
            out += "\\p";
        } else if (c == '\n') {
            out += "\\n";
        } else if (c == '\r') {
            out += "\\r";
        } else if (c == ';') {
            out += "\\s";
        } else {
            out.push_back(c);
        }
    }
    return out;
}

std::string DataStorage::unescapeField(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\\' && i + 1 < value.size()) {
            char next = value[i + 1];
            if (next == '\\') {
                out.push_back('\\');
                ++i;
            } else if (next == 'p') {
                out.push_back('|');
                ++i;
            } else if (next == 'n') {
                out.push_back('\n');
                ++i;
            } else if (next == 'r') {
                out.push_back('\r');
                ++i;
            } else if (next == 's') {
                out.push_back(';');
                ++i;
            } else {
                out.push_back(value[i]);
            }
        } else {
            out.push_back(value[i]);
        }
    }
    return out;
}

std::vector<std::string> DataStorage::splitEscapedLine(const std::string& line, char delimiter) {
    std::vector<std::string> tokens;
    std::string current;
    bool escaped = false;
    for (char c : line) {
        if (escaped) {
            current.push_back('\\');
            current.push_back(c);
            escaped = false;
        } else if (c == '\\') {
            escaped = true;
        } else if (c == delimiter) {
            tokens.push_back(unescapeField(current));
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    tokens.push_back(unescapeField(current));
    return tokens;
}

void DataStorage::saveProjects() const {
    std::ofstream file(storageDirectory_ / "projects.db", std::ios::trunc);
    for (const auto& p : projects_) {
        file << p.id << '|'
             << escapeField(p.name) << '|'
             << escapeField(p.description) << '|'
             << escapeField(p.tags) << '|'
             << escapeField(p.status) << '|'
             << escapeField(p.localPath) << '|'
             << escapeField(p.repositoryUrl) << '|'
             << escapeField(p.iconPath) << '\n';
    }
}

void DataStorage::loadProjects() {
    projects_.clear();
    nextProjectId_ = 1;
    std::ifstream file(storageDirectory_ / "projects.db");
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) {
            continue;
        }
        auto parts = splitEscapedLine(line, '|');
        if (parts.size() >= 7) {
            DevProject p;
            p.id = static_cast<std::size_t>(std::stoull(parts[0]));
            p.name = parts[1];
            p.description = parts[2];
            p.tags = parts[3];
            p.status = parts[4];
            p.localPath = parts[5];
            p.repositoryUrl = parts[6];
            if (parts.size() >= 8) {
                p.iconPath = parts[7];
            }
            nextProjectId_ = std::max(nextProjectId_, p.id + 1);
            projects_.push_back(std::move(p));
        }
    }
}

void DataStorage::saveNotes() const {
    std::ofstream file(storageDirectory_ / "notes.db", std::ios::trunc);
    for (const auto& n : notes_) {
        file << n.id << '|'
             << escapeField(n.title) << '|'
             << escapeField(n.content) << '|'
             << escapeField(n.updatedAt) << '\n';
    }
}

void DataStorage::loadNotes() {
    notes_.clear();
    nextNoteId_ = 1;
    std::ifstream file(storageDirectory_ / "notes.db");
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) {
            continue;
        }
        auto parts = splitEscapedLine(line, '|');
        if (parts.size() >= 4) {
            ScratchpadNote n;
            n.id = static_cast<std::size_t>(std::stoull(parts[0]));
            n.title = parts[1];
            n.content = parts[2];
            n.updatedAt = parts[3];
            nextNoteId_ = std::max(nextNoteId_, n.id + 1);
            notes_.push_back(std::move(n));
        }
    }
}

void DataStorage::saveCustomApps() const {
    std::ofstream file(storageDirectory_ / "custom_apps.db", std::ios::trunc);
    for (const auto& a : customApps_) {
        file << a.id << '|'
             << escapeField(a.name) << '|'
             << escapeField(a.executablePath) << '|'
             << escapeField(a.category) << '|'
             << escapeField(a.customIconPath) << '\n';
    }
}

void DataStorage::loadCustomApps() {
    customApps_.clear();
    nextCustomAppId_ = 1;
    std::ifstream file(storageDirectory_ / "custom_apps.db");
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) {
            continue;
        }
        auto parts = splitEscapedLine(line, '|');
        if (parts.size() >= 4) {
            DesktopAppEntry a;
            a.id = static_cast<std::size_t>(std::stoull(parts[0]));
            a.name = parts[1];
            a.executablePath = parts[2];
            a.category = parts[3];
            if (parts.size() >= 5) {
                a.customIconPath = parts[4];
            }
            a.isAutoScanned = false;
            nextCustomAppId_ = std::max(nextCustomAppId_, a.id + 1);
            customApps_.push_back(std::move(a));
        }
    }
}

void DataStorage::saveCollections() const {
    std::ofstream file(storageDirectory_ / "collections.db", std::ios::trunc);
    for (const auto& c : collections_) {
        std::string joinedPaths;
        for (std::size_t i = 0; i < c.appPaths.size(); ++i) {
            if (i > 0) {
                joinedPaths += ';';
            }
            joinedPaths += escapeField(c.appPaths[i]);
        }
        file << c.id << '|'
             << escapeField(c.name) << '|'
             << joinedPaths << '\n';
    }
}

void DataStorage::loadCollections() {
    collections_.clear();
    nextCollectionId_ = 1;
    std::ifstream file(storageDirectory_ / "collections.db");
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) {
            continue;
        }
        auto parts = splitEscapedLine(line, '|');
        if (parts.size() >= 3) {
            AppCollection c;
            c.id = static_cast<std::size_t>(std::stoull(parts[0]));
            c.name = parts[1];
            if (!parts[2].empty()) {
                c.appPaths = splitEscapedLine(parts[2], ';');
            }
            nextCollectionId_ = std::max(nextCollectionId_, c.id + 1);
            collections_.push_back(std::move(c));
        }
    }
}

}
