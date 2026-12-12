#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace VesperaDesk {

enum class ShelfItemType {
    Text,
    FilePath
};

struct ShelfItem {
    std::size_t id;
    ShelfItemType type;
    std::string content;
    std::string previewLabel;
    std::string extensionLabel;
    std::string metaLabel;
    bool isPinned;
    std::chrono::system_clock::time_point createdAt;
};

class ClipboardMonitor {
public:
    explicit ClipboardMonitor(const std::filesystem::path& storageDirectory);

    void captureCurrentClipboardText();
    void addPinnedTextNote(const std::string& noteText);
    void addDroppedFile(const std::filesystem::path& filePath);
    void togglePin(std::size_t itemId);
    void removeItem(std::size_t itemId);
    void copyItemToSystemClipboard(std::size_t itemId) const;
    void saveFileItemToDestination(std::size_t itemId) const;
    std::filesystem::path getItemFilePath(std::size_t itemId) const;
    void purgeExpiredItems(std::chrono::seconds maxAge);

    bool isContextMenuRegistered() const;
    bool setContextMenuRegistration(bool enable) const;

    const std::vector<ShelfItem>& getItems() const;

private:
    std::filesystem::path storageDirectory_;
    std::vector<ShelfItem> items_;
    std::string lastCapturedText_;
    std::size_t nextId_ = 1;

    std::string buildPreviewLabel(const std::string& rawText) const;
    std::string formatByteSize(std::uintmax_t bytes) const;
    std::string formatCurrentTimestamp() const;
};

}
