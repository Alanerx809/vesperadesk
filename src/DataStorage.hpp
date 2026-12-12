#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace VesperaDesk {

struct DevProject {
    std::size_t id = 0;
    std::string name;
    std::string description;
    std::string tags;
    std::string status;
    std::string localPath;
    std::string repositoryUrl;
    std::string iconPath;
};

struct ScratchpadNote {
    std::size_t id = 0;
    std::string title;
    std::string content;
    std::string updatedAt;
};

struct DesktopAppEntry {
    std::size_t id = 0;
    std::string name;
    std::string executablePath;
    std::string category;
    std::string customIconPath;
    bool isAutoScanned = false;
    bool isFavorite = false;
};

struct AppCollection {
    std::size_t id = 0;
    std::string name;
    std::vector<std::string> appPaths;
};

class DataStorage {
public:
    explicit DataStorage(const std::filesystem::path& storageDirectory);

    void loadAll();
    void saveAll() const;

    std::vector<DevProject>& getProjects();
    const std::vector<DevProject>& getProjects() const;
    void addProject(DevProject project);
    void updateProject(const DevProject& updatedProject);
    void removeProject(std::size_t projectId);

    std::vector<ScratchpadNote>& getNotes();
    const std::vector<ScratchpadNote>& getNotes() const;
    ScratchpadNote& createNote(const std::string& title, const std::string& initialContent);
    void removeNote(std::size_t noteId);

    std::vector<DesktopAppEntry>& getCustomApps();
    const std::vector<DesktopAppEntry>& getCustomApps() const;
    void addCustomApp(DesktopAppEntry app);
    void removeCustomApp(std::size_t appId);

    std::vector<AppCollection>& getCollections();
    const std::vector<AppCollection>& getCollections() const;
    void createCollection(const std::string& name);
    void removeCollection(std::size_t collectionId);
    void toggleAppInCollection(std::size_t collectionId, const std::string& executablePath);

private:
    std::filesystem::path storageDirectory_;
    std::vector<DevProject> projects_;
    std::vector<ScratchpadNote> notes_;
    std::vector<DesktopAppEntry> customApps_;
    std::vector<AppCollection> collections_;

    std::size_t nextProjectId_ = 1;
    std::size_t nextNoteId_ = 1;
    std::size_t nextCustomAppId_ = 1;
    std::size_t nextCollectionId_ = 1;

    static std::string escapeField(const std::string& value);
    static std::string unescapeField(const std::string& value);
    static std::vector<std::string> splitEscapedLine(const std::string& line, char delimiter);

    void saveProjects() const;
    void loadProjects();
    void saveNotes() const;
    void loadNotes();
    void saveCustomApps() const;
    void loadCustomApps();
    void saveCollections() const;
    void loadCollections();
};

}
