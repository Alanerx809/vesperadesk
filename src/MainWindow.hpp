#pragma once

#include "ClipboardMonitor.hpp"
#include "VectorIcons.hpp"
#include <windows.h>
#include <chrono>
#include <string>
#include <vector>

namespace VesperaDesk {

enum class ModuleType {
    ShelfAndClipboard,
    FileDeduplicator,
    ResourceWatchdog,
    DevLauncher,
    Scratchpad
};

struct WorkspaceTab {
    std::size_t id;
    std::string title;
    ModuleType moduleType;
    std::string scratchpadContent;
};

class MainWindow {
public:
    MainWindow(HWND windowHandle, ClipboardMonitor& clipboardMonitor);

    void renderFrame();
    void toggleOverlayMode();
    void toggleFullscreenMode();
    bool isOverlayMode() const;

private:
    HWND windowHandle_;
    ClipboardMonitor& clipboardMonitor_;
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

    void openNewTab(ModuleType moduleType);
    void closeTab(std::size_t tabId);
    WorkspaceTab* findActiveTab();
    const char* getModuleDefaultTitle(ModuleType moduleType) const;
    VectorIconType getModuleIcon(ModuleType moduleType) const;

    bool drawIconButton(const char* id, VectorIconType icon, const char* tooltip, float size = 28.0f, bool active = false);

    void renderSplashScreen(float progress);
    void renderCustomTitleBar();
    void renderNavigationSidebar();
    void renderWorkspaceTabBar();
    void renderOverlayView();
    void renderShelfModule();
    void renderDeduplicatorModule();
    void renderWatchdogModule();
    void renderDevLauncherModule();
    void renderScratchpadModule(WorkspaceTab& tab);
    void applyWindowBounds();
};

}