#pragma once

#include "DatabaseManager.hpp"
#include <d3d11.h>
#include <windows.h>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace VesperaDesk {

class AppLauncher {
public:
    AppLauncher(ID3D11Device* d3dDevice, DatabaseManager& databaseManager);
    ~AppLauncher();

    void scanInstalledApplications();
    void addManualApplication(const std::string& customName, const std::filesystem::path& filePath, const std::string& category, const std::string& collection);
    void updateAppMetadata(std::int64_t appId, const std::string& category, const std::string& collection);
    void removeApplication(std::int64_t appId);

    void launchApplication(const std::string& executablePath) const;
    void launchDevWorkspace(const DevProject& project) const;

    ID3D11ShaderResourceView* getOrLoadIconTexture(const std::string& executablePath);
    const std::vector<DesktopAppEntry>& getApps() const;
    std::vector<std::string> getAvailableCategories() const;
    std::vector<std::string> getAvailableCollections() const;

    static std::string classifyApplicationCategory(const std::string& appName, const std::string& pathLower);
    static std::filesystem::path browseForExecutableOrShortcut(HWND ownerWindow);
    static std::filesystem::path browseForFolder(HWND ownerWindow);

private:
    ID3D11Device* d3dDevice_;
    DatabaseManager& databaseManager_;
    std::vector<DesktopAppEntry> apps_;
    std::unordered_map<std::string, ID3D11ShaderResourceView*> iconCache_;

    void reloadFromDatabase();
    bool isIgnoredShortcutName(const std::string& lowerName) const;
    ID3D11ShaderResourceView* createTextureFromFileIcon(const std::filesystem::path& targetPath);
};

}