#pragma once

#include "AppLauncher.hpp"
#include "ClipboardMonitor.hpp"
#include "DatabaseManager.hpp"
#include "VectorIcons.hpp"
#include <windows.h>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace VesperaDesk {

enum class ModuleType {
    ShelfAndClipboard,
    AppDeckAndClock,
    DevLauncher,
    Scratchpad,
    FileDeduplicator,
    ResourceWatchdog
};

struct WorkspaceTab {
    std::size_t id;
    std::string title;
    ModuleType moduleType;
    std::int64_t activeNoteId = 0;
    char noteTitleBuffer[128] = "Nowa notatka";
    std::string scratchpadContent;
    bool notePinnedToOverlay = false;
    bool markdownPreviewMode = false;
};

class MainWindow {
public:
    MainWindow(
        HWND windowHandle,
        ClipboardMonitor& clipboardMonitor,
        DatabaseManager& databaseManager,
        AppLauncher& appLauncher
    );

    void renderFrame();
    void toggleOverlayMode();
    void toggleFullscreenMode();
    bool isOverlayMode() const;

private:
    HWND windowHandle_;
    ClipboardMonitor& clipboardMonitor_;
    DatabaseManager& databaseManager_;
    AppLauncher& appLauncher_;

    std::vector<WorkspaceTab> tabs_;
    std::size_t activeTabId_ = 1;
    std::size_t nextTabId_ = 1;

    std::vector<DevProject> projects_;
    char newProjectName_[128] = "";
    char newProjectDesc_[256] = "";
    char newProjectTags_[128] = "C++20, ImGui";
    char newProjectPath_[512] = "";
    char newProjectRepo_[256] = "https://github.com/";

    std::vector<SavedNote> savedNotes_;

    char appSearchBuffer_[128] = "";
    std::string selectedAppCategory_ = "Wszystkie";
    std::string selectedAppCollection_ = "Wszystkie";
    char newAppNameBuffer_[128] = "";
    char newAppPathBuffer_[512] = "";
    char newAppCategoryBuffer_[64] = "";
    char newAppCollectionBuffer_[64] = "Ulubione";
    std::int64_t editingAppId_ = 0;
    char editAppCategoryBuffer_[64] = "";
    char editAppCollectionBuffer_[64] = "";

    bool overlayMode_ = false;
    bool fullscreenMode_ = false;
    RECT windowedRestoreRect_{ 120, 120, 1280, 860 };

    int retentionOptionIndex_ = 1;
    bool removeAfterDragOut_ = false;
    bool contextMenuRegistered_ = false;

    bool isDraggingWindow_ = false;
    POINT dragStartCursor_{};
    RECT dragStartWindowRect_{};

    std::chrono::steady_clock::time_point startupTime_;

    void openNewTab(ModuleType moduleType);
    void closeTab(std::size_t tabId);
    WorkspaceTab* findActiveTab();
    const char* getModuleDefaultTitle(ModuleType moduleType) const;
    VectorIconType getModuleIcon(ModuleType moduleType) const;

    void refreshProjectsFromDb();
    void refreshNotesFromDb();
    void loadNoteIntoTab(WorkspaceTab& tab, const SavedNote& note);

    bool drawIconButton(const char* id, VectorIconType icon, const char* tooltip, float size = 28.0f, bool active = false);

    void renderSplashScreen(float progress);
    void renderCustomTitleBar();
    void renderNavigationSidebar();
    void renderWorkspaceTabBar();
    void renderOverlayView();
    void renderShelfModule();
    void renderAppDeckAndClockModule();
    void renderDevLauncherModule();
    void renderScratchpadModule(WorkspaceTab& tab);
    void renderDeduplicatorModule();
    void renderWatchdogModule();
    void applyWindowBounds();
};

}