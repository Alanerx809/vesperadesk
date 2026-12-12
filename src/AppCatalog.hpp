#pragma once

#include "DataStorage.hpp"
#include <d3d11.h>
#include <imgui.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace VesperaDesk {

class AppCatalog {
public:
    AppCatalog(ID3D11Device* d3dDevice, DataStorage& storage);
    ~AppCatalog();

    void scanInstalledApplications();
    void rebuildMergedCatalog();

    const std::vector<DesktopAppEntry>& getAllApps() const;
    std::vector<std::string> getAvailableCategories() const;
    ImTextureID getAppIconTexture(const std::string& executablePath, const std::string& customIconPath = "");
    ImTextureID getCustomImageTexture(const std::string& imagePath);
    std::string classifyApplicationCategory(const std::string& appName, const std::string& executablePath) const;

    static void launchExecutable(const std::string& executablePath);
    static void launchWorkspaceProject(const DevProject& project);
    static std::string browseForExecutableFile();
    static std::string browseForFolder();
    static std::string browseForIconOrImageFile();
    static std::string browseForVesperaProjectFile();
    static bool parseVesperaProjectFile(const std::filesystem::path& filePath, DevProject& outProject);
    static std::vector<DevProject> scanDriveForVesperaProjects();

private:
    ID3D11Device* d3dDevice_;
    DataStorage& storage_;
    std::vector<DesktopAppEntry> scannedApps_;
    std::vector<DesktopAppEntry> mergedApps_;
    std::unordered_map<std::string, ID3D11ShaderResourceView*> iconTextureCache_;

    void releaseIconTextures();
    ID3D11ShaderResourceView* createTextureFromFileIcon(const std::wstring& filePath);
    ID3D11ShaderResourceView* createTextureFromImageFile(const std::wstring& imagePath);
    std::wstring resolveShortcutTarget(const std::wstring& shortcutPath) const;
    bool isIgnoredSystemShortcut(const std::string& lowerName) const;
};

}
