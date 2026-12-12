#include "AppLauncher.hpp"
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <algorithm>
#include <cctype>
#include <set>

namespace VesperaDesk {

namespace {

std::string toLowerAscii(const std::string& text) {
    std::string result;
    result.reserve(text.size());
    for (unsigned char ch : text) {
        result.push_back(static_cast<char>(std::tolower(ch)));
    }
    return result;
}

std::wstring utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    int sizeNeeded = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    if (sizeNeeded <= 1) {
        return {};
    }
    std::wstring wide(sizeNeeded - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, wide.data(), sizeNeeded);
    return wide;
}

std::string pathToUtf8(const std::filesystem::path& path) {
    auto u8 = path.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

}

AppLauncher::AppLauncher(ID3D11Device* d3dDevice, DatabaseManager& databaseManager)
    : d3dDevice_(d3dDevice),
      databaseManager_(databaseManager) {
    reloadFromDatabase();
    if (apps_.empty()) {
        scanInstalledApplications();
    }
}

AppLauncher::~AppLauncher() {
    for (auto& pair : iconCache_) {
        if (pair.second != nullptr) {
            pair.second->Release();
        }
    }
    iconCache_.clear();
}

void AppLauncher::reloadFromDatabase() {
    apps_ = databaseManager_.loadApps();
}

bool AppLauncher::isIgnoredShortcutName(const std::string& lowerName) const {
    const char* ignoredKeywords[] = {
        "uninstall", "deinstal", "odinstaluj", "readme", "help", "pomoc",
        "manual", "license", "licencja", "website", "strona", "updater",
        "aktualizator", "config", "konfiguracja", "settings", "release notes"
    };
    for (const char* keyword : ignoredKeywords) {
        if (lowerName.find(keyword) != std::string::npos) {
            return true;
        }
    }
    return false;
}

std::string AppLauncher::classifyApplicationCategory(const std::string& appName, const std::string& pathLower) {
    std::string combined = toLowerAscii(appName) + " " + pathLower;

    const char* gameKeywords[] = {
        "steam", "epic games", "roblox", "minecraft", "counter-strike", "cs2",
        "valorant", "league of legends", "riot", "gta", "rockstar", "ubisoft",
        "ea app", "origin", "gog", "battle.net", "xbox", "game", "gra",
        "hollow knight", "witcher", "cyberpunk", "fifa", "fc 2", "red dead"
    };
    for (const char* kw : gameKeywords) {
        if (combined.find(kw) != std::string::npos) {
            return "Gry";
        }
    }

    const char* devKeywords[] = {
        "visual studio", "vscode", "code", "clion", "pycharm", "intellij",
        "jetbrains", "git", "github", "docker", "cmake", "python", "mingw",
        "godot", "unity", "unreal", "blender", "orcaslicer", "arduino",
        "terminal", "powershell", "wsl", "sqlite", "postman", "sublime", "notepad++"
    };
    for (const char* kw : devKeywords) {
        if (combined.find(kw) != std::string::npos) {
            return "Programowanie";
        }
    }

    const char* browserSocialKeywords[] = {
        "chrome", "firefox", "edge", "opera", "brave", "vivaldi", "tor",
        "discord", "telegram", "whatsapp", "slack", "teams", "zoom", "skype", "thunderbird"
    };
    for (const char* kw : browserSocialKeywords) {
        if (combined.find(kw) != std::string::npos) {
            return "Internet i Komunikacja";
        }
    }

    const char* mediaKeywords[] = {
        "spotify", "vlc", "obs", "audacity", "gimp", "photoshop", "premiere",
        "davinci", "kdenlive", "paint", "media player", "itunes", "mpv", "handbrake"
    };
    for (const char* kw : mediaKeywords) {
        if (combined.find(kw) != std::string::npos) {
            return "Multimedia";
        }
    }

    return "Narzedzia";
}

void AppLauncher::scanInstalledApplications() {
    std::vector<std::filesystem::path> scanRoots;

    PWSTR commonPrograms = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_CommonPrograms, 0, nullptr, &commonPrograms))) {
        scanRoots.emplace_back(commonPrograms);
        CoTaskMemFree(commonPrograms);
    }

    PWSTR userPrograms = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Programs, 0, nullptr, &userPrograms))) {
        scanRoots.emplace_back(userPrograms);
        CoTaskMemFree(userPrograms);
    }

    std::error_code errorCode;
    for (const auto& root : scanRoots) {
        if (!std::filesystem::exists(root, errorCode)) {
            continue;
        }
        for (std::filesystem::recursive_directory_iterator it(root, std::filesystem::directory_options::skip_permission_denied, errorCode), end;
             it != end;
             it.increment(errorCode)) {
            if (errorCode || !it->is_regular_file(errorCode)) {
                continue;
            }
            std::filesystem::path entryPath = it->path();
            std::string extLower = toLowerAscii(pathToUtf8(entryPath.extension()));
            if (extLower != ".lnk" && extLower != ".exe") {
                continue;
            }

            std::string stemName = pathToUtf8(entryPath.stem());
            std::string lowerName = toLowerAscii(stemName);
            if (stemName.empty() || isIgnoredShortcutName(lowerName)) {
                continue;
            }

            std::string fullUtf8Path = pathToUtf8(entryPath);
            std::string category = classifyApplicationCategory(stemName, toLowerAscii(fullUtf8Path));

            DesktopAppEntry entry;
            entry.name = stemName;
            entry.executablePath = fullUtf8Path;
            entry.category = category;
            entry.collectionName = "Wszystkie";
            entry.isAutoScanned = true;
            databaseManager_.upsertApp(entry);
        }
    }

    reloadFromDatabase();
}

void AppLauncher::addManualApplication(
    const std::string& customName,
    const std::filesystem::path& filePath,
    const std::string& category,
    const std::string& collection
) {
    if (filePath.empty()) {
        return;
    }
    std::string finalName = customName.empty() ? pathToUtf8(filePath.stem()) : customName;
    std::string fullUtf8Path = pathToUtf8(filePath);
    std::string finalCategory = category.empty()
        ? classifyApplicationCategory(finalName, toLowerAscii(fullUtf8Path))
        : category;

    DesktopAppEntry entry;
    entry.name = finalName;
    entry.executablePath = fullUtf8Path;
    entry.category = finalCategory;
    entry.collectionName = collection.empty() ? "Ulubione" : collection;
    entry.isAutoScanned = false;

    databaseManager_.upsertApp(entry);
    reloadFromDatabase();
}

void AppLauncher::updateAppMetadata(std::int64_t appId, const std::string& category, const std::string& collection) {
    databaseManager_.updateAppCategoryAndCollection(appId, category, collection);
    reloadFromDatabase();
}

void AppLauncher::removeApplication(std::int64_t appId) {
    databaseManager_.deleteApp(appId);
    reloadFromDatabase();
}

void AppLauncher::launchApplication(const std::string& executablePath) const {
    std::wstring widePath = utf8ToWide(executablePath);
    if (!widePath.empty()) {
        ShellExecuteW(nullptr, L"open", widePath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}

void AppLauncher::launchDevWorkspace(const DevProject& project) const {
    if (!project.localPath.empty()) {
        std::wstring wideFolder = utf8ToWide(project.localPath);
        HINSTANCE codeResult = ShellExecuteW(nullptr, L"open", L"code", wideFolder.c_str(), wideFolder.c_str(), SW_HIDE);
        if (reinterpret_cast<INT_PTR>(codeResult) <= 32) {
            ShellExecuteW(nullptr, L"open", wideFolder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    }
    if (!project.repoUrl.empty()) {
        std::wstring wideUrl = utf8ToWide(project.repoUrl);
        ShellExecuteW(nullptr, L"open", wideUrl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}

ID3D11ShaderResourceView* AppLauncher::getOrLoadIconTexture(const std::string& executablePath) {
    auto found = iconCache_.find(executablePath);
    if (found != iconCache_.end()) {
        return found->second;
    }

    std::filesystem::path targetPath(reinterpret_cast<const char8_t*>(executablePath.c_str()));
    ID3D11ShaderResourceView* srv = createTextureFromFileIcon(targetPath);
    iconCache_[executablePath] = srv;
    return srv;
}

ID3D11ShaderResourceView* AppLauncher::createTextureFromFileIcon(const std::filesystem::path& targetPath) {
    if (d3dDevice_ == nullptr) {
        return nullptr;
    }

    SHFILEINFOW fileInfo{};
    DWORD_PTR infoResult = SHGetFileInfoW(
        targetPath.wstring().c_str(),
        FILE_ATTRIBUTE_NORMAL,
        &fileInfo,
        sizeof(SHFILEINFOW),
        SHGFI_ICON | SHGFI_LARGEICON
    );

    if (infoResult == 0 || fileInfo.hIcon == nullptr) {
        return nullptr;
    }

    ICONINFO iconInfo{};
    if (!GetIconInfo(fileInfo.hIcon, &iconInfo)) {
        DestroyIcon(fileInfo.hIcon);
        return nullptr;
    }

    BITMAP bmp{};
    GetObjectW(iconInfo.hbmColor ? iconInfo.hbmColor : iconInfo.hbmMask, sizeof(BITMAP), &bmp);
    int width = (bmp.bmWidth > 0) ? bmp.bmWidth : 32;
    int height = (bmp.bmHeight > 0) ? std::abs(bmp.bmHeight) : 32;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    std::vector<DWORD> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
    HDC screenDc = GetDC(nullptr);
    HDC memDc = CreateCompatibleDC(screenDc);
    HBITMAP dib = CreateDIBSection(memDc, &bmi, DIB_RGB_COLORS, nullptr, nullptr, 0);

    if (dib != nullptr) {
        HGDIOBJ oldObj = SelectObject(memDc, dib);
        DrawIconEx(memDc, 0, 0, fileInfo.hIcon, width, height, 0, nullptr, DI_NORMAL);
        GetDIBits(memDc, dib, 0, static_cast<UINT>(height), pixels.data(), &bmi, DIB_RGB_COLORS);
        SelectObject(memDc, oldObj);
        DeleteObject(dib);
    }

    DeleteDC(memDc);
    ReleaseDC(nullptr, screenDc);

    if (iconInfo.hbmColor != nullptr) {
        DeleteObject(iconInfo.hbmColor);
    }
    if (iconInfo.hbmMask != nullptr) {
        DeleteObject(iconInfo.hbmMask);
    }
    DestroyIcon(fileInfo.hIcon);

    for (DWORD& px : pixels) {
        BYTE b = static_cast<BYTE>(px & 0xFF);
        BYTE g = static_cast<BYTE>((px >> 8) & 0xFF);
        BYTE r = static_cast<BYTE>((px >> 16) & 0xFF);
        BYTE a = static_cast<BYTE>((px >> 24) & 0xFF);
        px = (static_cast<DWORD>(a) << 24)
           | (static_cast<DWORD>(b) << 16)
           | (static_cast<DWORD>(g) << 8)
           | static_cast<DWORD>(r);
    }

    D3D11_TEXTURE2D_DESC texDesc{};
    texDesc.Width = static_cast<UINT>(width);
    texDesc.Height = static_cast<UINT>(height);
    texDesc.MipLevels = 1;
    texDesc.ArraySize = 1;
    texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    texDesc.SampleDesc.Count = 1;
    texDesc.Usage = D3D11_USAGE_DEFAULT;
    texDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA initData{};
    initData.pSysMem = pixels.data();
    initData.SysMemPitch = static_cast<UINT>(width * 4);

    ID3D11Texture2D* texture = nullptr;
    if (FAILED(d3dDevice_->CreateTexture2D(&texDesc, &initData, &texture)) || texture == nullptr) {
        return nullptr;
    }

    ID3D11ShaderResourceView* srv = nullptr;
    d3dDevice_->CreateShaderResourceView(texture, nullptr, &srv);
    texture->Release();
    return srv;
}

const std::vector<DesktopAppEntry>& AppLauncher::getApps() const {
    return apps_;
}

std::vector<std::string> AppLauncher::getAvailableCategories() const {
    std::set<std::string> uniqueCategories{
        "Wszystkie",
        "Gry",
        "Programowanie",
        "Internet i Komunikacja",
        "Multimedia",
        "Narzedzia"
    };
    for (const auto& app : apps_) {
        if (!app.category.empty()) {
            uniqueCategories.insert(app.category);
        }
    }
    std::vector<std::string> result;
    result.push_back("Wszystkie");
    for (const auto& cat : uniqueCategories) {
        if (cat != "Wszystkie") {
            result.push_back(cat);
        }
    }
    return result;
}

std::vector<std::string> AppLauncher::getAvailableCollections() const {
    std::set<std::string> uniqueCollections{ "Wszystkie", "Ulubione" };
    for (const auto& app : apps_) {
        if (!app.collectionName.empty() && app.collectionName != "Wszystkie") {
            uniqueCollections.insert(app.collectionName);
        }
    }
    std::vector<std::string> result;
    result.push_back("Wszystkie");
    for (const auto& col : uniqueCollections) {
        if (col != "Wszystkie") {
            result.push_back(col);
        }
    }
    return result;
}

std::filesystem::path AppLauncher::browseForExecutableOrShortcut(HWND ownerWindow) {
    wchar_t fileBuffer[MAX_PATH] = {};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(OPENFILENAMEW);
    dialog.hwndOwner = ownerWindow;
    dialog.lpstrFilter = L"Applications & Shortcuts (*.exe;*.lnk)\0*.exe;*.lnk\0All Files (*.*)\0*.*\0";
    dialog.lpstrFile = fileBuffer;
    dialog.nMaxFile = MAX_PATH;
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    dialog.lpstrTitle = L"Select Application to Add";

    if (GetOpenFileNameW(&dialog)) {
        return std::filesystem::path(fileBuffer);
    }
    return {};
}

std::filesystem::path AppLauncher::browseForFolder(HWND ownerWindow) {
    BROWSEINFOW browseInfo{};
    browseInfo.hwndOwner = ownerWindow;
    browseInfo.lpszTitle = L"Select Project Folder";
    browseInfo.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&browseInfo);
    if (pidl != nullptr) {
        wchar_t folderBuffer[MAX_PATH] = {};
        if (SHGetPathFromIDListW(pidl, folderBuffer)) {
            CoTaskMemFree(pidl);
            return std::filesystem::path(folderBuffer);
        }
        CoTaskMemFree(pidl);
    }
    return {};
}

}