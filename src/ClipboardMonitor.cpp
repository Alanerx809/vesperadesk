#include "ClipboardMonitor.hpp"
#include <windows.h>
#include <commdlg.h>
#include <algorithm>
#include <cstdio>
#include <ctime>

namespace VesperaDesk {

ClipboardMonitor::ClipboardMonitor(const std::filesystem::path& storageDirectory)
    : storageDirectory_(storageDirectory) {
    std::filesystem::create_directories(storageDirectory_);
}

void ClipboardMonitor::captureCurrentClipboardText() {
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) {
        return;
    }
    if (!OpenClipboard(nullptr)) {
        return;
    }

    HANDLE clipboardHandle = GetClipboardData(CF_UNICODETEXT);
    if (clipboardHandle != nullptr) {
        const wchar_t* wideText = static_cast<const wchar_t*>(GlobalLock(clipboardHandle));
        if (wideText != nullptr) {
            int utf8Size = WideCharToMultiByte(CP_UTF8, 0, wideText, -1, nullptr, 0, nullptr, nullptr);
            if (utf8Size > 1) {
                std::string captured(utf8Size - 1, '\0');
                WideCharToMultiByte(CP_UTF8, 0, wideText, -1, captured.data(), utf8Size, nullptr, nullptr);

                if (!captured.empty() && captured != lastCapturedText_) {
                    lastCapturedText_ = captured;
                    std::string meta = std::to_string(captured.size()) + " chars | " + formatCurrentTimestamp();
                    items_.insert(items_.begin(), ShelfItem{
                        nextId_++,
                        ShelfItemType::Text,
                        captured,
                        buildPreviewLabel(captured),
                        "TXT",
                        meta,
                        false,
                        std::chrono::system_clock::now()
                    });
                }
            }
            GlobalUnlock(clipboardHandle);
        }
    }
    CloseClipboard();
}

void ClipboardMonitor::addPinnedTextNote(const std::string& noteText) {
    if (noteText.empty()) {
        return;
    }
    std::string meta = "Pinned Note | " + formatCurrentTimestamp();
    items_.insert(items_.begin(), ShelfItem{
        nextId_++,
        ShelfItemType::Text,
        noteText,
        buildPreviewLabel(noteText),
        "NOTE",
        meta,
        true,
        std::chrono::system_clock::now()
    });
}

void ClipboardMonitor::addDroppedFile(const std::filesystem::path& filePath) {
    if (!std::filesystem::exists(filePath) || std::filesystem::is_directory(filePath)) {
        return;
    }
    std::filesystem::path cachedPath = storageDirectory_ / filePath.filename();
    std::error_code errorCode;
    std::filesystem::copy_file(filePath, cachedPath, std::filesystem::copy_options::overwrite_existing, errorCode);

    auto u8Cached = cachedPath.u8string();
    auto u8Filename = filePath.filename().u8string();
    auto u8Ext = filePath.extension().u8string();
    std::uintmax_t fileSize = std::filesystem::file_size(cachedPath, errorCode);
    std::string meta = formatByteSize(fileSize) + " | " + formatCurrentTimestamp();

    items_.insert(items_.begin(), ShelfItem{
        nextId_++,
        ShelfItemType::FilePath,
        std::string(reinterpret_cast<const char*>(u8Cached.data()), u8Cached.size()),
        std::string(reinterpret_cast<const char*>(u8Filename.data()), u8Filename.size()),
        std::string(reinterpret_cast<const char*>(u8Ext.data()), u8Ext.size()),
        meta,
        false,
        std::chrono::system_clock::now()
    });
}

void ClipboardMonitor::togglePin(std::size_t itemId) {
    for (auto& item : items_) {
        if (item.id == itemId) {
            item.isPinned = !item.isPinned;
            break;
        }
    }
}

void ClipboardMonitor::removeItem(std::size_t itemId) {
    items_.erase(
        std::remove_if(items_.begin(), items_.end(), [itemId](const ShelfItem& item) {
            if (item.id == itemId) {
                if (item.type == ShelfItemType::FilePath) {
                    std::error_code errorCode;
                    std::filesystem::path cachedPath(reinterpret_cast<const char8_t*>(item.content.c_str()));
                    std::filesystem::remove(cachedPath, errorCode);
                }
                return true;
            }
            return false;
        }),
        items_.end()
    );
}

void ClipboardMonitor::copyItemToSystemClipboard(std::size_t itemId) const {
    for (const auto& item : items_) {
        if (item.id == itemId && item.type == ShelfItemType::Text) {
            int wideSize = MultiByteToWideChar(CP_UTF8, 0, item.content.c_str(), -1, nullptr, 0);
            if (wideSize <= 0) {
                return;
            }
            HGLOBAL memoryHandle = GlobalAlloc(GMEM_MOVEABLE, wideSize * sizeof(wchar_t));
            if (memoryHandle == nullptr) {
                return;
            }
            wchar_t* wideBuffer = static_cast<wchar_t*>(GlobalLock(memoryHandle));
            if (wideBuffer != nullptr) {
                MultiByteToWideChar(CP_UTF8, 0, item.content.c_str(), -1, wideBuffer, wideSize);
                GlobalUnlock(memoryHandle);
                if (OpenClipboard(nullptr)) {
                    EmptyClipboard();
                    SetClipboardData(CF_UNICODETEXT, memoryHandle);
                    CloseClipboard();
                    return;
                }
            }
            GlobalFree(memoryHandle);
            break;
        }
    }
}

void ClipboardMonitor::saveFileItemToDestination(std::size_t itemId) const {
    std::filesystem::path sourcePath = getItemFilePath(itemId);
    if (sourcePath.empty() || !std::filesystem::exists(sourcePath)) {
        return;
    }

    wchar_t destinationBuffer[MAX_PATH] = {};
    std::wstring defaultName = sourcePath.filename().wstring();
    wcsncpy_s(destinationBuffer, defaultName.c_str(), MAX_PATH - 1);

    OPENFILENAMEW dialogConfig{};
    dialogConfig.lStructSize = sizeof(OPENFILENAMEW);
    dialogConfig.lpstrFilter = L"All Files (*.*)\0*.*\0";
    dialogConfig.lpstrFile = destinationBuffer;
    dialogConfig.nMaxFile = MAX_PATH;
    dialogConfig.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    dialogConfig.lpstrTitle = L"Save File from VesperaDesk";

    if (GetSaveFileNameW(&dialogConfig)) {
        std::error_code errorCode;
        std::filesystem::copy_file(
            sourcePath,
            std::filesystem::path(destinationBuffer),
            std::filesystem::copy_options::overwrite_existing,
            errorCode
        );
    }
}

std::filesystem::path ClipboardMonitor::getItemFilePath(std::size_t itemId) const {
    for (const auto& item : items_) {
        if (item.id == itemId && item.type == ShelfItemType::FilePath) {
            return std::filesystem::path(reinterpret_cast<const char8_t*>(item.content.c_str()));
        }
    }
    return {};
}

void ClipboardMonitor::purgeExpiredItems(std::chrono::seconds maxAge) {
    auto now = std::chrono::system_clock::now();
    items_.erase(
        std::remove_if(items_.begin(), items_.end(), [now, maxAge](const ShelfItem& item) {
            if (item.isPinned) {
                return false;
            }
            return (now - item.createdAt) > maxAge;
        }),
        items_.end()
    );
}

bool ClipboardMonitor::isContextMenuRegistered() const {
    HKEY registryKey = nullptr;
    LONG result = RegOpenKeyExW(
        HKEY_CURRENT_USER,
        L"Software\\Classes\\*\\shell\\SaveInVesperaDesk",
        0,
        KEY_READ,
        &registryKey
    );
    if (result == ERROR_SUCCESS) {
        RegCloseKey(registryKey);
        return true;
    }
    return false;
}

bool ClipboardMonitor::setContextMenuRegistration(bool enable) const {
    if (!enable) {
        LSTATUS status = RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\*\\shell\\SaveInVesperaDesk");
        return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
    }

    wchar_t executablePath[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, executablePath, MAX_PATH) == 0) {
        return false;
    }

    HKEY shellKey = nullptr;
    if (RegCreateKeyExW(
        HKEY_CURRENT_USER,
        L"Software\\Classes\\*\\shell\\SaveInVesperaDesk",
        0,
        nullptr,
        REG_OPTION_NON_VOLATILE,
        KEY_WRITE,
        nullptr,
        &shellKey,
        nullptr
    ) != ERROR_SUCCESS) {
        return false;
    }

    const wchar_t* menuLabel = L"Save in VesperaDesk";
    RegSetValueExW(
        shellKey,
        nullptr,
        0,
        REG_SZ,
        reinterpret_cast<const BYTE*>(menuLabel),
        static_cast<DWORD>((wcslen(menuLabel) + 1) * sizeof(wchar_t))
    );

    RegSetValueExW(
        shellKey,
        L"Icon",
        0,
        REG_SZ,
        reinterpret_cast<const BYTE*>(executablePath),
        static_cast<DWORD>((wcslen(executablePath) + 1) * sizeof(wchar_t))
    );

    HKEY commandKey = nullptr;
    if (RegCreateKeyExW(
        shellKey,
        L"command",
        0,
        nullptr,
        REG_OPTION_NON_VOLATILE,
        KEY_WRITE,
        nullptr,
        &commandKey,
        nullptr
    ) != ERROR_SUCCESS) {
        RegCloseKey(shellKey);
        return false;
    }

    std::wstring commandLine = L"\"" + std::wstring(executablePath) + L"\" --save \"%1\"";
    RegSetValueExW(
        commandKey,
        nullptr,
        0,
        REG_SZ,
        reinterpret_cast<const BYTE*>(commandLine.c_str()),
        static_cast<DWORD>((commandLine.size() + 1) * sizeof(wchar_t))
    );

    RegCloseKey(commandKey);
    RegCloseKey(shellKey);
    return true;
}

const std::vector<ShelfItem>& ClipboardMonitor::getItems() const {
    return items_;
}

std::string ClipboardMonitor::buildPreviewLabel(const std::string& rawText) const {
    std::string clean;
    clean.reserve(56);
    for (char ch : rawText) {
        if (ch == '\n' || ch == '\r' || ch == '\t') {
            clean.push_back(' ');
        } else {
            clean.push_back(ch);
        }
        if (clean.size() >= 42) {
            clean += "...";
            break;
        }
    }
    return clean;
}

std::string ClipboardMonitor::formatByteSize(std::uintmax_t bytes) const {
    char buffer[32] = {};
    if (bytes < 1024) {
        std::snprintf(buffer, sizeof(buffer), "%llu B", static_cast<unsigned long long>(bytes));
    } else if (bytes < 1024 * 1024) {
        std::snprintf(buffer, sizeof(buffer), "%.1f KB", static_cast<double>(bytes) / 1024.0);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%.2f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    }
    return buffer;
}

std::string ClipboardMonitor::formatCurrentTimestamp() const {
    std::time_t now = std::time(nullptr);
    std::tm localTime{};
    localtime_s(&localTime, &now);
    char buffer[16] = {};
    std::strftime(buffer, sizeof(buffer), "%H:%M:%S", &localTime);
    return buffer;
}

}
