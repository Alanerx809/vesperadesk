#pragma once

#include "AppCatalog.hpp"
#include "ClipboardMonitor.hpp"
#include "DataStorage.hpp"
#include "ResourceWatchdog.hpp"
#include "VectorIcons.hpp"
#include <windows.h>
#include <chrono>
#include <string>
#include <vector>

namespace VesperaDesk {

enum class ModuleType {
    ShelfAndClipboard,
    AppHubAndClock,
    DevLauncher,
    Scratchpad,
    FileDeduplicator,
    ResourceWatchdog
};

struct WorkspaceTab {
    std::size_t id;
    std::string title;
    ModuleType moduleType;
    std::size_t boundNoteId = 0;
    std::string scratchpadContent;
};

class MainWindow {
public:
    MainWindow(
        HWND windowHandle,
        ClipboardMonitor& clipboardMonitor,
        DataStorage& dataStorage,
        AppCatalog& appCatalog,
        ResourceWatchdog& resourceWatchdog
    );

    void renderFrame();
    void toggleOverlayMode();
    void toggleFullscreenMode();
    bool isOverlayMode() const;

private:
    HWND windowHandle_;
    ClipboardMonitor& clipboardMonitor_;
    DataStorage& dataStorage_;
    AppCatalog& appCatalog_;
    ResourceWatchdog& resourceWatchdog_;

    std::vector<WorkspaceTab> tabs_;
    std::size_t activeTabId_ = 1;
    std::size_t nextTabId_ = 1;

    bool overlayMode_ = false;
    bool fullscreenMode_ = false;
    RECT windowedRestoreRect_{ 120, 120, 1260, 840 };

    int retentionOptionIndex_ = 1;
    bool removeAfterDragOut_ = false;
    bool contextMenuRegistered_ = false;

    bool isDraggingWindow_ = false;
    POINT dragStartCursor_{};
    RECT dragStartWindowRect_{};

    std::chrono::steady_clock::time_point startupTime_;

    // Dev Launcher state (Add & Edit & Scan)
    std::size_t editingProjectId_ = 0;
    char newProjectName_[128] = {};
    char newProjectDesc_[256] = {};
    char newProjectTags_[128] = {};
    int newProjectStatusIdx_ = 0;
    char newProjectPath_[512] = {};
    char newProjectRepo_[512] = {};
    char newProjectIconPath_[512] = {};
    bool showAddProjectModal_ = false;
    std::string projectScanStatusMessage_;

    // Scratchpad state
    std::size_t selectedNoteId_ = 1;
    char newNoteTitle_[128] = {};
    bool scratchpadPreviewMarkdown_ = false;

    // App Hub state
    char appSearchQuery_[128] = {};
    std::string selectedAppCategory_ = "Wszystkie";
    std::size_t selectedCollectionId_ = 0;
    char newCollectionName_[96] = {};
    char newCustomAppName_[128] = {};
    char newCustomAppPath_[512] = {};
    char newCustomAppIconPath_[512] = {};
    int newCustomAppCategoryIdx_ = 1;
    bool showAddAppModal_ = false;

    // Resource Watchdog state (Stage 3)
    char processSearchQuery_[128] = {};
    int processSortMode_ = 0; // 0 = RAM desc, 1 = CPU desc, 2 = Name asc
    float watchdogRamThreshold_ = 85.0f;
    float watchdogCpuThreshold_ = 85.0f;

    void openNewTab(ModuleType moduleType);
    void closeTab(std::size_t tabId);
    WorkspaceTab* findActiveTab();
    const char* getModuleDefaultTitle(ModuleType moduleType) const;
    VectorIconType getModuleIcon(ModuleType moduleType) const;

    bool drawIconButton(
        const char* id,
        VectorIconType icon,
        const char* tooltip,
        float size = 28.0f,
        bool active = false,
        ImU32 accentOverride = IM_COL32(56, 189, 248, 255)
    );

    void resetProjectForm();
    void beginEditProject(const DevProject& proj);

    void renderSplashScreen(float progress);
    void renderCustomTitleBar();
    void renderNavigationSidebar();
    void renderWorkspaceTabBar();
    void renderOverlayView();
    void renderShelfModule();
    void renderAppHubModule();
    void renderDevLauncherModule();
    void renderScratchpadModule(WorkspaceTab& tab);
    void renderDeduplicatorModule();
    void renderWatchdogModule();
    void applyWindowBounds();
};

}
