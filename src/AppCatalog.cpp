#include "AppCatalog.hpp"
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wincodec.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <unordered_set>

namespace VesperaDesk {

namespace {

std::string toLowerAscii(const std::string& input) {
    std::string result = input;
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return result;
}

std::string trimWhitespace(const std::string& str) {
    std::size_t first = 0;
    while (first < str.size() && std::isspace(static_cast<unsigned char>(str[first]))) {
        ++first;
    }
    std::size_t last = str.size();
    while (last > first && std::isspace(static_cast<unsigned char>(str[last - 1]))) {
        --last;
    }
    std::string trimmed = str.substr(first, last - first);
    if (trimmed.size() >= 2 &&
        ((trimmed.front() == '"' && trimmed.back() == '"') ||
         (trimmed.front() == '\'' && trimmed.back() == '\''))) {
        trimmed = trimmed.substr(1, trimmed.size() - 2);
    }
    return trimmed;
}

std::wstring utf8ToWide(const std::string& str) {
    if (str.empty()) {
        return {};
    }
    int sizeNeeded = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), static_cast<int>(str.size()), nullptr, 0);
    std::wstring wide(sizeNeeded, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), static_cast<int>(str.size()), wide.data(), sizeNeeded);
    return wide;
}

std::string wideToUtf8(const std::wstring& wstr) {
    if (wstr.empty()) {
        return {};
    }
    int sizeNeeded = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), static_cast<int>(wstr.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(sizeNeeded, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), static_cast<int>(wstr.size()), utf8.data(), sizeNeeded, nullptr, nullptr);
    return utf8;
}

}

AppCatalog::AppCatalog(ID3D11Device* d3dDevice, DataStorage& storage)
    : d3dDevice_(d3dDevice),
      storage_(storage) {
    scanInstalledApplications();
}

AppCatalog::~AppCatalog() {
    releaseIconTextures();
}

void AppCatalog::releaseIconTextures() {
    for (auto& pair : iconTextureCache_) {
        if (pair.second != nullptr) {
            pair.second->Release();
        }
    }
    iconTextureCache_.clear();
}

void AppCatalog::scanInstalledApplications() {
    scannedApps_.clear();
    std::unordered_set<std::string> seenLowerPaths;

    for (const auto& custom : storage_.getCustomApps()) {
        seenLowerPaths.insert(toLowerAscii(custom.executablePath));
    }

    std::vector<std::filesystem::path> startMenuRoots;
    PWSTR commonPrograms = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_CommonPrograms, 0, nullptr, &commonPrograms)) && commonPrograms != nullptr) {
        startMenuRoots.emplace_back(commonPrograms);
        CoTaskMemFree(commonPrograms);
    }

    PWSTR userPrograms = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Programs, 0, nullptr, &userPrograms)) && userPrograms != nullptr) {
        startMenuRoots.emplace_back(userPrograms);
        CoTaskMemFree(userPrograms);
    }

    std::size_t scanId = 10000;
    for (const auto& root : startMenuRoots) {
        std::error_code ec;
        if (!std::filesystem::exists(root, ec)) {
            continue;
        }
        for (std::filesystem::recursive_directory_iterator it(root, std::filesystem::directory_options::skip_permission_denied, ec);
             it != std::filesystem::recursive_directory_iterator();
             it.increment(ec)) {
            if (ec) {
                ec.clear();
                continue;
            }
            if (!it->is_regular_file(ec)) {
                continue;
            }
            std::filesystem::path entryPath = it->path();
            if (toLowerAscii(entryPath.extension().string()) != ".lnk") {
                continue;
            }

            std::string displayName = wideToUtf8(entryPath.stem().wstring());
            std::string lowerName = toLowerAscii(displayName);
            if (isIgnoredSystemShortcut(lowerName)) {
                continue;
            }

            std::wstring resolvedWide = resolveShortcutTarget(entryPath.wstring());
            if (resolvedWide.empty()) {
                continue;
            }

            std::filesystem::path targetPath(resolvedWide);
            std::string lowerExt = toLowerAscii(targetPath.extension().string());
            if (lowerExt != ".exe" || !std::filesystem::exists(targetPath, ec)) {
                continue;
            }

            std::string utf8Target = wideToUtf8(targetPath.wstring());
            std::string lowerTarget = toLowerAscii(utf8Target);
            if (seenLowerPaths.count(lowerTarget) > 0) {
                continue;
            }
            seenLowerPaths.insert(lowerTarget);

            DesktopAppEntry app;
            app.id = scanId++;
            app.name = displayName;
            app.executablePath = utf8Target;
            app.category = classifyApplicationCategory(displayName, utf8Target);
            app.isAutoScanned = true;
            scannedApps_.push_back(std::move(app));
        }
    }

    rebuildMergedCatalog();
}

void AppCatalog::rebuildMergedCatalog() {
    mergedApps_.clear();
    mergedApps_.reserve(storage_.getCustomApps().size() + scannedApps_.size());

    for (const auto& custom : storage_.getCustomApps()) {
        mergedApps_.push_back(custom);
    }
    for (const auto& scanned : scannedApps_) {
        mergedApps_.push_back(scanned);
    }

    std::sort(mergedApps_.begin(), mergedApps_.end(), [](const DesktopAppEntry& a, const DesktopAppEntry& b) {
        return toLowerAscii(a.name) < toLowerAscii(b.name);
    });
}

const std::vector<DesktopAppEntry>& AppCatalog::getAllApps() const {
    return mergedApps_;
}

std::vector<std::string> AppCatalog::getAvailableCategories() const {
    return {
        "Wszystkie",
        "Gry",
        "Programowanie",
        "Przegladarki",
        "Komunikacja",
        "Multimedia",
        "Narzedzia",
        "Biuro"
    };
}

std::string AppCatalog::classifyApplicationCategory(const std::string& appName, const std::string& executablePath) const {
    std::string combined = toLowerAscii(appName + " " + executablePath);

    static const std::vector<std::string> gameKeywords = {
        "steam", "epic games", "riot", "valorant", "counter-strike", "cs2",
        "minecraft", "roblox", "ubisoft", "ea app", "origin", "gog", "battle.net",
        "rockstar", "gta", "cyberpunk", "witcher", "fortnite", "league of legends",
        "discord overlay", "geforce", "xbox", "playnite", "retroarch", "dolphin", "pcsx2", "game"
    };
    for (const auto& kw : gameKeywords) {
        if (combined.find(kw) != std::string::npos) {
            return "Gry";
        }
    }

    static const std::vector<std::string> devKeywords = {
        "code", "visual studio", "clion", "pycharm", "intellij", "webstorm",
        "rider", "git", "github", "docker", "cmake", "python", "node", "mingw",
        "terminal", "powershell", "wsl", "postman", "dbeaver", "sqlite", "blender",
        "unity", "unreal", "godot", "android studio", "notepad++", "sublime", "cursor"
    };
    for (const auto& kw : devKeywords) {
        if (combined.find(kw) != std::string::npos) {
            return "Programowanie";
        }
    }

    static const std::vector<std::string> browserKeywords = {
        "chrome", "firefox", "edge", "opera", "brave", "vivaldi", "tor browser", "zen"
    };
    for (const auto& kw : browserKeywords) {
        if (combined.find(kw) != std::string::npos) {
            return "Przegladarki";
        }
    }

    static const std::vector<std::string> commKeywords = {
        "discord", "teams", "slack", "zoom", "telegram", "whatsapp", "skype", "thunderbird", "signal"
    };
    for (const auto& kw : commKeywords) {
        if (combined.find(kw) != std::string::npos) {
            return "Komunikacja";
        }
    }

    static const std::vector<std::string> mediaKeywords = {
        "spotify", "vlc", "obs", "audacity", "gimp", "photoshop", "premiere",
        "davinci", "mpv", "foobar", "winamp", "itunes", "handbrake", "kdenlive", "paint.net"
    };
    for (const auto& kw : mediaKeywords) {
        if (combined.find(kw) != std::string::npos) {
            return "Multimedia";
        }
    }

    static const std::vector<std::string> officeKeywords = {
        "word", "excel", "powerpoint", "onenote", "outlook", "libreoffice",
        "acrobat", "foxit", "sumatrapdf", "notion", "obsidian", "calc", "writer"
    };
    for (const auto& kw : officeKeywords) {
        if (combined.find(kw) != std::string::npos) {
            return "Biuro";
        }
    }

    return "Narzedzia";
}

ImTextureID AppCatalog::getAppIconTexture(const std::string& executablePath, const std::string& customIconPath) {
    if (!customIconPath.empty()) {
        ImTextureID customTex = getCustomImageTexture(customIconPath);
        if (customTex != 0) {
            return customTex;
        }
    }

    auto it = iconTextureCache_.find(executablePath);
    if (it != iconTextureCache_.end()) {
        return reinterpret_cast<ImTextureID>(it->second);
    }

    ID3D11ShaderResourceView* srv = createTextureFromFileIcon(utf8ToWide(executablePath));
    iconTextureCache_[executablePath] = srv;
    return reinterpret_cast<ImTextureID>(srv);
}

ImTextureID AppCatalog::getCustomImageTexture(const std::string& imagePath) {
    if (imagePath.empty()) {
        return 0;
    }
    std::string cacheKey = "img::" + imagePath;
    auto it = iconTextureCache_.find(cacheKey);
    if (it != iconTextureCache_.end()) {
        return reinterpret_cast<ImTextureID>(it->second);
    }

    std::wstring widePath = utf8ToWide(imagePath);
    std::filesystem::path p(widePath);
    std::string ext = toLowerAscii(p.extension().string());

    ID3D11ShaderResourceView* srv = nullptr;
    if (ext == ".exe" || ext == ".ico") {
        srv = createTextureFromFileIcon(widePath);
    } else {
        srv = createTextureFromImageFile(widePath);
        if (srv == nullptr) {
            srv = createTextureFromFileIcon(widePath);
        }
    }
    iconTextureCache_[cacheKey] = srv;
    return reinterpret_cast<ImTextureID>(srv);
}

ID3D11ShaderResourceView* AppCatalog::createTextureFromImageFile(const std::wstring& imagePath) {
    if (d3dDevice_ == nullptr || imagePath.empty()) {
        return nullptr;
    }

    IWICImagingFactory* wicFactory = nullptr;
    HRESULT hr = CoCreateInstance(
        CLSID_WICImagingFactory,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&wicFactory)
    );
    if (FAILED(hr) || wicFactory == nullptr) {
        return nullptr;
    }

    ID3D11ShaderResourceView* shaderResourceView = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    if (SUCCEEDED(wicFactory->CreateDecoderFromFilename(
        imagePath.c_str(),
        nullptr,
        GENERIC_READ,
        WICDecodeMetadataCacheOnLoad,
        &decoder
    )) && decoder != nullptr) {
        IWICBitmapFrameDecode* frame = nullptr;
        if (SUCCEEDED(decoder->GetFrame(0, &frame)) && frame != nullptr) {
            IWICFormatConverter* converter = nullptr;
            if (SUCCEEDED(wicFactory->CreateFormatConverter(&converter)) && converter != nullptr) {
                if (SUCCEEDED(converter->Initialize(
                    frame,
                    GUID_WICPixelFormat32bppRGBA,
                    WICBitmapDitherTypeNone,
                    nullptr,
                    0.0,
                    WICBitmapPaletteTypeCustom
                ))) {
                    UINT width = 0;
                    UINT height = 0;
                    converter->GetSize(&width, &height);
                    if (width > 0 && height > 0) {
                        std::vector<unsigned char> pixels(width * height * 4);
                        if (SUCCEEDED(converter->CopyPixels(
                            nullptr,
                            width * 4,
                            static_cast<UINT>(pixels.size()),
                            pixels.data()
                        ))) {
                            D3D11_TEXTURE2D_DESC texDesc{};
                            texDesc.Width = width;
                            texDesc.Height = height;
                            texDesc.MipLevels = 1;
                            texDesc.ArraySize = 1;
                            texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                            texDesc.SampleDesc.Count = 1;
                            texDesc.Usage = D3D11_USAGE_DEFAULT;
                            texDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

                            D3D11_SUBRESOURCE_DATA subData{};
                            subData.pSysMem = pixels.data();
                            subData.SysMemPitch = width * 4;

                            ID3D11Texture2D* texture = nullptr;
                            if (SUCCEEDED(d3dDevice_->CreateTexture2D(&texDesc, &subData, &texture)) && texture != nullptr) {
                                D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
                                srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                                srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                                srvDesc.Texture2D.MipLevels = 1;
                                d3dDevice_->CreateShaderResourceView(texture, &srvDesc, &shaderResourceView);
                                texture->Release();
                            }
                        }
                    }
                }
                converter->Release();
            }
            frame->Release();
        }
        decoder->Release();
    }

    wicFactory->Release();
    return shaderResourceView;
}

ID3D11ShaderResourceView* AppCatalog::createTextureFromFileIcon(const std::wstring& filePath) {
    if (d3dDevice_ == nullptr || filePath.empty()) {
        return nullptr;
    }

    SHFILEINFOW shellFileInfo{};
    DWORD_PTR result = SHGetFileInfoW(
        filePath.c_str(),
        0,
        &shellFileInfo,
        sizeof(shellFileInfo),
        SHGFI_ICON | SHGFI_LARGEICON
    );

    if (result == 0 || shellFileInfo.hIcon == nullptr) {
        return nullptr;
    }

    const int iconWidth = 32;
    const int iconHeight = 32;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = iconWidth;
    bmi.bmiHeader.biHeight = -iconHeight;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pixelBits = nullptr;
    HDC screenDc = GetDC(nullptr);
    HDC memDc = CreateCompatibleDC(screenDc);
    HBITMAP dibBitmap = CreateDIBSection(memDc, &bmi, DIB_RGB_COLORS, &pixelBits, nullptr, 0);
    ReleaseDC(nullptr, screenDc);

    ID3D11ShaderResourceView* shaderResourceView = nullptr;

    if (dibBitmap != nullptr && pixelBits != nullptr) {
        HGDIOBJ oldBitmap = SelectObject(memDc, dibBitmap);
        std::vector<unsigned char> rgbaBuffer(iconWidth * iconHeight * 4, 0);
        std::memcpy(pixelBits, rgbaBuffer.data(), rgbaBuffer.size());

        DrawIconEx(memDc, 0, 0, shellFileInfo.hIcon, iconWidth, iconHeight, 0, nullptr, DI_NORMAL);

        const unsigned char* bgra = static_cast<const unsigned char*>(pixelBits);
        bool hasNonZeroAlpha = false;
        for (int i = 0; i < iconWidth * iconHeight; ++i) {
            rgbaBuffer[i * 4 + 0] = bgra[i * 4 + 2];
            rgbaBuffer[i * 4 + 1] = bgra[i * 4 + 1];
            rgbaBuffer[i * 4 + 2] = bgra[i * 4 + 0];
            rgbaBuffer[i * 4 + 3] = bgra[i * 4 + 3];
            if (rgbaBuffer[i * 4 + 3] != 0) {
                hasNonZeroAlpha = true;
            }
        }
        if (!hasNonZeroAlpha) {
            for (int i = 0; i < iconWidth * iconHeight; ++i) {
                if (rgbaBuffer[i * 4 + 0] != 0 || rgbaBuffer[i * 4 + 1] != 0 || rgbaBuffer[i * 4 + 2] != 0) {
                    rgbaBuffer[i * 4 + 3] = 255;
                }
            }
        }

        D3D11_TEXTURE2D_DESC texDesc{};
        texDesc.Width = iconWidth;
        texDesc.Height = iconHeight;
        texDesc.MipLevels = 1;
        texDesc.ArraySize = 1;
        texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        texDesc.SampleDesc.Count = 1;
        texDesc.Usage = D3D11_USAGE_DEFAULT;
        texDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        D3D11_SUBRESOURCE_DATA subResource{};
        subResource.pSysMem = rgbaBuffer.data();
        subResource.SysMemPitch = iconWidth * 4;

        ID3D11Texture2D* texture = nullptr;
        if (SUCCEEDED(d3dDevice_->CreateTexture2D(&texDesc, &subResource, &texture)) && texture != nullptr) {
            D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
            srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            srvDesc.Texture2D.MipLevels = 1;
            d3dDevice_->CreateShaderResourceView(texture, &srvDesc, &shaderResourceView);
            texture->Release();
        }

        SelectObject(memDc, oldBitmap);
        DeleteObject(dibBitmap);
    }

    DeleteDC(memDc);
    DestroyIcon(shellFileInfo.hIcon);
    return shaderResourceView;
}

std::wstring AppCatalog::resolveShortcutTarget(const std::wstring& shortcutPath) const {
    IShellLinkW* shellLink = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&shellLink));
    if (FAILED(hr) || shellLink == nullptr) {
        return {};
    }

    IPersistFile* persistFile = nullptr;
    std::wstring resolvedPath;
    if (SUCCEEDED(shellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&persistFile))) && persistFile != nullptr) {
        if (SUCCEEDED(persistFile->Load(shortcutPath.c_str(), STGM_READ))) {
            wchar_t targetBuffer[MAX_PATH] = {};
            WIN32_FIND_DATAW findData{};
            if (SUCCEEDED(shellLink->GetPath(targetBuffer, MAX_PATH, &findData, SLGP_RAWPATH))) {
                resolvedPath = targetBuffer;
            }
        }
        persistFile->Release();
    }
    shellLink->Release();
    return resolvedPath;
}

bool AppCatalog::isIgnoredSystemShortcut(const std::string& lowerName) const {
    static const std::vector<std::string> ignored = {
        "uninstall", "odinstaluj", "deinstaluj", "readme", "help", "pomoc",
        "documentation", "dokumentacja", "license", "website", "url",
        "command prompt", "wiersz polecen", "registry editor", "edytor rejestru",
        "narrator", "magnifier", "lupa", "on-screen keyboard", "klawiatura ekranowa",
        "character map", "tablica znakow", "steps recorder", "component services",
        "computer management", "defragment", "disk cleanup", "event viewer",
        "iscsi", "odbc", "performance monitor", "print management", "recovery",
        "resource monitor", "services", "system configuration", "system information",
        "task scheduler", "windows firewall", "windows memory"
    };
    for (const auto& token : ignored) {
        if (lowerName.find(token) != std::string::npos) {
            return true;
        }
    }
    return false;
}

void AppCatalog::launchExecutable(const std::string& executablePath) {
    if (executablePath.empty()) {
        return;
    }
    std::wstring widePath = utf8ToWide(executablePath);
    std::filesystem::path fsPath(widePath);
    std::wstring workingDir = fsPath.parent_path().wstring();
    ShellExecuteW(nullptr, L"open", widePath.c_str(), nullptr, workingDir.empty() ? nullptr : workingDir.c_str(), SW_SHOWNORMAL);
}

void AppCatalog::launchWorkspaceProject(const DevProject& project) {
    if (!project.localPath.empty()) {
        std::wstring wideFolder = utf8ToWide(project.localPath);
        HINSTANCE codeRes = ShellExecuteW(nullptr, L"open", L"code", (L"\"" + wideFolder + L"\"").c_str(), wideFolder.c_str(), SW_HIDE);
        if (reinterpret_cast<INT_PTR>(codeRes) <= 32) {
            ShellExecuteW(nullptr, L"open", wideFolder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    }
    if (!project.repositoryUrl.empty()) {
        std::wstring wideUrl = utf8ToWide(project.repositoryUrl);
        ShellExecuteW(nullptr, L"open", wideUrl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}

std::string AppCatalog::browseForExecutableFile() {
    wchar_t fileBuffer[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.lpstrFilter = L"Executables (*.exe)\0*.exe\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuffer;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = L"Wybierz aplikacje (.exe)";
    if (GetOpenFileNameW(&ofn)) {
        return wideToUtf8(fileBuffer);
    }
    return {};
}

std::string AppCatalog::browseForFolder() {
    std::string selectedFolder;
    IFileOpenDialog* fileDialog = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fileDialog))) && fileDialog != nullptr) {
        DWORD options = 0;
        fileDialog->GetOptions(&options);
        fileDialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        if (SUCCEEDED(fileDialog->Show(nullptr))) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(fileDialog->GetResult(&item)) && item != nullptr) {
                PWSTR pszFilePath = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &pszFilePath)) && pszFilePath != nullptr) {
                    selectedFolder = wideToUtf8(pszFilePath);
                    CoTaskMemFree(pszFilePath);
                }
                item->Release();
            }
        }
        fileDialog->Release();
    }
    return selectedFolder;
}

std::string AppCatalog::browseForIconOrImageFile() {
    wchar_t fileBuffer[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.lpstrFilter = L"Ikony i obrazy (*.png;*.jpg;*.jpeg;*.ico;*.bmp;*.exe)\0*.png;*.jpg;*.jpeg;*.ico;*.bmp;*.exe\0Wszystkie pliki (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuffer;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = L"Wybierz ikone (PNG, JPG, ICO, EXE)";
    if (GetOpenFileNameW(&ofn)) {
        return wideToUtf8(fileBuffer);
    }
    return {};
}

std::string AppCatalog::browseForVesperaProjectFile() {
    wchar_t fileBuffer[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.lpstrFilter = L"Vespera Project (*.vesperaproj)\0*.vesperaproj\0Wszystkie pliki (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuffer;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = L"Importuj plik .vesperaproj";
    if (GetOpenFileNameW(&ofn)) {
        return wideToUtf8(fileBuffer);
    }
    return {};
}

bool AppCatalog::parseVesperaProjectFile(const std::filesystem::path& filePath, DevProject& outProject) {
    std::ifstream file(filePath);
    if (!file.is_open()) {
        return false;
    }

    outProject = DevProject{};
    outProject.name = wideToUtf8(filePath.stem().wstring());
    outProject.status = "Aktywny";

    std::string line;
    bool foundAnyKey = false;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::size_t colonPos = line.find(':');
        if (colonPos == std::string::npos) {
            continue;
        }
        std::string key = toLowerAscii(trimWhitespace(line.substr(0, colonPos)));
        std::string val = trimWhitespace(line.substr(colonPos + 1));

        if (key == "icon_path" || key == "icon") {
            outProject.iconPath = val;
            foundAnyKey = true;
        } else if (key == "project_path" || key == "path" || key == "local_path") {
            outProject.localPath = val;
            foundAnyKey = true;
        } else if (key == "github_link" || key == "github" || key == "repo" || key == "repository_url") {
            outProject.repositoryUrl = val;
            foundAnyKey = true;
        } else if (key == "name" || key == "project_name") {
            if (!val.empty()) {
                outProject.name = val;
            }
            foundAnyKey = true;
        } else if (key == "description" || key == "desc") {
            outProject.description = val;
            foundAnyKey = true;
        } else if (key == "tags") {
            outProject.tags = val;
            foundAnyKey = true;
        } else if (key == "status") {
            if (!val.empty()) {
                outProject.status = val;
            }
            foundAnyKey = true;
        }
    }

    if (outProject.localPath.empty()) {
        outProject.localPath = wideToUtf8(filePath.parent_path().wstring());
    }
    return foundAnyKey;
}

std::vector<DevProject> AppCatalog::scanDriveForVesperaProjects() {
    std::vector<DevProject> discovered;
    std::vector<std::filesystem::path> scanRoots;

    PWSTR userProfile = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &userProfile)) && userProfile != nullptr) {
        scanRoots.emplace_back(userProfile);
        CoTaskMemFree(userProfile);
    }

    DWORD drivesMask = GetLogicalDrives();
    for (int i = 0; i < 26; ++i) {
        if ((drivesMask & (1 << i)) != 0) {
            wchar_t driveRoot[4] = { static_cast<wchar_t>(L'A' + i), L':', L'\\', L'\0' };
            UINT driveType = GetDriveTypeW(driveRoot);
            if (driveType == DRIVE_FIXED || driveType == DRIVE_REMOVABLE) {
                scanRoots.emplace_back(driveRoot);
            }
        }
    }

    static const std::unordered_set<std::string> skipDirs = {
        "windows", "program files", "program files (x86)", "programdata",
        "$recycle.bin", "system volume information", "appdata", "node_modules",
        ".git", ".vs", "build", "cmake-build-debug", "cmake-build-release"
    };

    std::unordered_set<std::string> seenFilePaths;
    for (const auto& root : scanRoots) {
        std::error_code ec;
        if (!std::filesystem::exists(root, ec)) {
            continue;
        }
        std::filesystem::recursive_directory_iterator it(
            root,
            std::filesystem::directory_options::skip_permission_denied,
            ec
        );
        std::filesystem::recursive_directory_iterator endIt;
        while (it != endIt) {
            if (ec) {
                ec.clear();
                it.increment(ec);
                continue;
            }

            if (it->is_directory(ec)) {
                std::string dirName = toLowerAscii(wideToUtf8(it->path().filename().wstring()));
                if (skipDirs.count(dirName) > 0 || it.depth() > 6) {
                    it.disable_recursion_pending();
                }
            } else if (it->is_regular_file(ec)) {
                if (toLowerAscii(it->path().extension().string()) == ".vesperaproj") {
                    std::string normPath = toLowerAscii(wideToUtf8(it->path().wstring()));
                    if (seenFilePaths.insert(normPath).second) {
                        DevProject parsed;
                        if (parseVesperaProjectFile(it->path(), parsed)) {
                            discovered.push_back(std::move(parsed));
                        }
                    }
                }
            }
            it.increment(ec);
        }
    }

    return discovered;
}

}
