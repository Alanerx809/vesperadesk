#include "MainWindow.hpp"
#include "OutboundDragDrop.hpp"
#include <imgui.h>
#include <algorithm>
#include <cmath>

namespace VesperaDesk {

MainWindow::MainWindow(HWND windowHandle, ClipboardMonitor& clipboardMonitor)
    : windowHandle_(windowHandle),
      clipboardMonitor_(clipboardMonitor),
      startupTime_(std::chrono::steady_clock::now()) {
    contextMenuRegistered_ = clipboardMonitor_.isContextMenuRegistered();
    openNewTab(ModuleType::ShelfAndClipboard);
    openNewTab(ModuleType::Scratchpad);
    activeTabId_ = tabs_.front().id;
}

void MainWindow::renderFrame() {
    auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - startupTime_
    ).count();

    if (elapsedMs < 1350) {
        renderSplashScreen(static_cast<float>(elapsedMs) / 1350.0f);
        return;
    }

    if (ImGui::IsKeyPressed(ImGuiKey_F11)) {
        toggleFullscreenMode();
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    ImGuiWindowFlags rootFlags = ImGuiWindowFlags_NoTitleBar
        | ImGuiWindowFlags_NoResize
        | ImGuiWindowFlags_NoMove
        | ImGuiWindowFlags_NoCollapse
        | ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::Begin("VesperaDeskRoot", nullptr, rootFlags);

    renderCustomTitleBar();
    ImGui::Separator();

    if (overlayMode_) {
        renderOverlayView();
    } else {
        renderNavigationSidebar();
        ImGui::SameLine();

        ImGui::BeginChild("WorkspaceContainer", ImVec2(0.0f, 0.0f), false);
        renderWorkspaceTabBar();

        ImGui::BeginChild("WorkspaceContent", ImVec2(0.0f, 0.0f), true);
        WorkspaceTab* currentTab = findActiveTab();
        if (currentTab != nullptr) {
            switch (currentTab->moduleType) {
                case ModuleType::ShelfAndClipboard:
                    renderShelfModule();
                    break;
                case ModuleType::FileDeduplicator:
                    renderDeduplicatorModule();
                    break;
                case ModuleType::ResourceWatchdog:
                    renderWatchdogModule();
                    break;
                case ModuleType::DevLauncher:
                    renderDevLauncherModule();
                    break;
                case ModuleType::Scratchpad:
                    renderScratchpadModule(*currentTab);
                    break;
            }
        }
        ImGui::EndChild();
        ImGui::EndChild();
    }

    ImGui::End();
}

void MainWindow::toggleOverlayMode() {
    if (fullscreenMode_) {
        fullscreenMode_ = false;
    }
    overlayMode_ = !overlayMode_;
    applyWindowBounds();
}

void MainWindow::toggleFullscreenMode() {
    if (overlayMode_) {
        overlayMode_ = false;
    }
    if (!fullscreenMode_) {
        GetWindowRect(windowHandle_, &windowedRestoreRect_);
    }
    fullscreenMode_ = !fullscreenMode_;
    applyWindowBounds();
}

bool MainWindow::isOverlayMode() const {
    return overlayMode_;
}

void MainWindow::openNewTab(ModuleType moduleType) {
    WorkspaceTab newTab;
    newTab.id = nextTabId_++;
    newTab.moduleType = moduleType;
    newTab.title = std::string(getModuleDefaultTitle(moduleType)) + " #" + std::to_string(newTab.id);
    newTab.scratchpadContent.resize(16384, '\0');
    tabs_.push_back(std::move(newTab));
    activeTabId_ = tabs_.back().id;
}

void MainWindow::closeTab(std::size_t tabId) {
    if (tabs_.size() <= 1) {
        return;
    }
    for (std::size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i].id == tabId) {
            tabs_.erase(tabs_.begin() + static_cast<std::ptrdiff_t>(i));
            if (activeTabId_ == tabId) {
                std::size_t nextIndex = (i > 0) ? (i - 1) : 0;
                activeTabId_ = tabs_[nextIndex].id;
            }
            break;
        }
    }
}

WorkspaceTab* MainWindow::findActiveTab() {
    for (auto& tab : tabs_) {
        if (tab.id == activeTabId_) {
            return &tab;
        }
    }
    return tabs_.empty() ? nullptr : &tabs_.front();
}

const char* MainWindow::getModuleDefaultTitle(ModuleType moduleType) const {
    switch (moduleType) {
        case ModuleType::ShelfAndClipboard: return "Shelf";
        case ModuleType::FileDeduplicator: return "Deduplicator";
        case ModuleType::ResourceWatchdog: return "Watchdog";
        case ModuleType::DevLauncher: return "Projects";
        case ModuleType::Scratchpad: return "Note";
    }
    return "Tab";
}

VectorIconType MainWindow::getModuleIcon(ModuleType moduleType) const {
    switch (moduleType) {
        case ModuleType::ShelfAndClipboard: return VectorIconType::FolderShelf;
        case ModuleType::FileDeduplicator: return VectorIconType::Deduplicator;
        case ModuleType::ResourceWatchdog: return VectorIconType::WatchdogPulse;
        case ModuleType::DevLauncher: return VectorIconType::DevCode;
        case ModuleType::Scratchpad: return VectorIconType::ScratchpadNote;
    }
    return VectorIconType::FileDocument;
}

bool MainWindow::drawIconButton(
    const char* id,
    VectorIconType icon,
    const char* tooltip,
    float size,
    bool active
) {
    if (active) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.388f, 0.922f, 1.00f));
    }
    bool clicked = ImGui::Button(id, ImVec2(size, size));
    if (active) {
        ImGui::PopStyleColor();
    }

    ImVec2 itemMin = ImGui::GetItemRectMin();
    ImVec2 itemMax = ImGui::GetItemRectMax();
    float iconSize = size * 0.62f;
    ImVec2 iconPos(
        itemMin.x + (size - iconSize) * 0.5f,
        itemMin.y + (size - iconSize) * 0.5f
    );
    ImU32 color = (ImGui::IsItemHovered() || active)
        ? IM_COL32(255, 255, 255, 255)
        : IM_COL32(203, 213, 225, 255);
    VectorIcons::drawIcon(ImGui::GetWindowDrawList(), icon, iconPos, iconSize, color);

    if (tooltip != nullptr && ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", tooltip);
    }
    return clicked;
}

void MainWindow::renderSplashScreen(float progress) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    ImGuiWindowFlags splashFlags = ImGuiWindowFlags_NoTitleBar
        | ImGuiWindowFlags_NoResize
        | ImGuiWindowFlags_NoMove
        | ImGuiWindowFlags_NoScrollbar;

    ImGui::Begin("VesperaDeskSplash", nullptr, splashFlags);

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImVec2 center(
        viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
        viewport->WorkPos.y + viewport->WorkSize.y * 0.44f
    );

    float pulse = 0.5f + 0.5f * std::sin(progress * 9.42f);
    ImU32 glowColor = IM_COL32(37, 99, 235, static_cast<int>(45 + pulse * 55));
    drawList->AddCircleFilled(center, 66.0f + pulse * 8.0f, glowColor, 48);
    drawList->AddCircle(center, 74.0f, IM_COL32(56, 189, 248, 90), 48, 1.5f);

    float logoSize = 68.0f;
    VectorIcons::drawIcon(
        drawList,
        VectorIconType::BrandLogo,
        ImVec2(center.x - logoSize * 0.5f, center.y - logoSize * 0.5f),
        logoSize,
        IM_COL32(255, 255, 255, 255),
        IM_COL32(56, 189, 248, 255)
    );

    const char* brandTitle = "VESPERADESK";
    ImVec2 titleSize = ImGui::CalcTextSize(brandTitle);
    ImGui::SetCursorScreenPos(ImVec2(center.x - titleSize.x * 0.5f, center.y + 62.0f));
    ImGui::TextColored(ImVec4(0.941f, 0.957f, 0.984f, 1.0f), "%s", brandTitle);

    const char* statusText = (progress < 0.35f)
        ? "Initializing DirectX 11 Pipeline..."
        : (progress < 0.75f)
            ? "Mounting Background Clipboard & Drop-Zone..."
            : "Preparing Multi-Tab Workspace...";
    ImVec2 statusSize = ImGui::CalcTextSize(statusText);
    ImGui::SetCursorScreenPos(ImVec2(center.x - statusSize.x * 0.5f, center.y + 88.0f));
    ImGui::TextDisabled("%s", statusText);

    float barWidth = 280.0f;
    float barHeight = 5.0f;
    ImVec2 barMin(center.x - barWidth * 0.5f, center.y + 120.0f);
    ImVec2 barMax(barMin.x + barWidth, barMin.y + barHeight);
    drawList->AddRectFilled(barMin, barMax, IM_COL32(21, 27, 38, 255), 3.0f);

    float clampedProgress = std::clamp(progress, 0.0f, 1.0f);
    drawList->AddRectFilled(
        barMin,
        ImVec2(barMin.x + barWidth * clampedProgress, barMax.y),
        IM_COL32(56, 189, 248, 255),
        3.0f
    );

    ImGui::End();
}

void MainWindow::renderCustomTitleBar() {
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImVec2 cursorPos = ImGui::GetCursorScreenPos();
    VectorIcons::drawIcon(
        drawList,
        VectorIconType::BrandLogo,
        ImVec2(cursorPos.x, cursorPos.y + 1.0f),
        24.0f,
        IM_COL32(255, 255, 255, 255)
    );

    ImGui::Dummy(ImVec2(26.0f, 24.0f));
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(0.941f, 0.957f, 0.984f, 1.0f), "VESPERADESK");

    if (!overlayMode_) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "WORKSPACE");
    }

    float buttonSize = 28.0f;
    float controlsWidth = overlayMode_ ? (buttonSize * 2 + 12.0f) : (buttonSize * 4 + 28.0f);
    ImGui::SameLine(ImGui::GetWindowWidth() - controlsWidth - 14.0f);

    if (drawIconButton("##BtnOverlay", VectorIconType::OverlayWindow, "Toggle Overlay", buttonSize, overlayMode_)) {
        toggleOverlayMode();
    }

    if (!overlayMode_) {
        ImGui::SameLine();
        if (drawIconButton("##BtnFullscreen", VectorIconType::FullscreenExpand, "Fullscreen (F11)", buttonSize, fullscreenMode_)) {
            toggleFullscreenMode();
        }
        ImGui::SameLine();
        if (drawIconButton("##BtnMinimize", VectorIconType::MinimizeDash, "Minimize", buttonSize, false)) {
            ShowWindow(windowHandle_, SW_MINIMIZE);
        }
    }

    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.863f, 0.149f, 0.149f, 1.00f));
    if (drawIconButton("##BtnHideTray", VectorIconType::CloseCross, "Hide to Background Tray", buttonSize, false)) {
        ShowWindow(windowHandle_, SW_HIDE);
    }
    ImGui::PopStyleColor();

    if (!fullscreenMode_ && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered()) {
        ImVec2 mousePos = ImGui::GetMousePos();
        if (mousePos.y - ImGui::GetMainViewport()->WorkPos.y <= 44.0f) {
            isDraggingWindow_ = true;
            GetCursorPos(&dragStartCursor_);
            GetWindowRect(windowHandle_, &dragStartWindowRect_);
        }
    }
    if (isDraggingWindow_) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            POINT currentCursor{};
            GetCursorPos(&currentCursor);
            SetWindowPos(
                windowHandle_,
                nullptr,
                dragStartWindowRect_.left + (currentCursor.x - dragStartCursor_.x),
                dragStartWindowRect_.top + (currentCursor.y - dragStartCursor_.y),
                0,
                0,
                SWP_NOSIZE | SWP_NOZORDER
            );
        } else {
            isDraggingWindow_ = false;
        }
    }
}

void MainWindow::renderNavigationSidebar() {
    ImGui::BeginChild("Sidebar", ImVec2(215.0f, 0.0f), true);

    ImGui::TextDisabled("MODULES");
    ImGui::Spacing();

    WorkspaceTab* activeTab = findActiveTab();
    ModuleType currentModule = (activeTab != nullptr) ? activeTab->moduleType : ModuleType::ShelfAndClipboard;

    auto drawNavRow = [this, currentModule](const char* label, ModuleType moduleType) {
        bool selected = (currentModule == moduleType);
        if (selected) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.388f, 0.922f, 1.00f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.220f, 0.741f, 0.973f, 1.00f));
        }

        if (ImGui::Button(label, ImVec2(-1.0f, 38.0f))) {
            WorkspaceTab* targetTab = findActiveTab();
            if (targetTab != nullptr) {
                targetTab->moduleType = moduleType;
                targetTab->title = std::string(getModuleDefaultTitle(moduleType)) + " #" + std::to_string(targetTab->id);
            }
        }

        ImVec2 itemMin = ImGui::GetItemRectMin();
        VectorIcons::drawIcon(
            ImGui::GetWindowDrawList(),
            getModuleIcon(moduleType),
            ImVec2(itemMin.x + 10.0f, itemMin.y + 9.0f),
            20.0f,
            selected ? IM_COL32(255, 255, 255, 255) : IM_COL32(148, 163, 184, 255)
        );

        if (selected) {
            ImGui::PopStyleColor(2);
        }
    };

    drawNavRow("      Drop-Zone Shelf", ModuleType::ShelfAndClipboard);
    drawNavRow("      Deduplicator", ModuleType::FileDeduplicator);
    drawNavRow("      Watchdog", ModuleType::ResourceWatchdog);
    drawNavRow("      Dev Launcher", ModuleType::DevLauncher);
    drawNavRow("      Scratchpad", ModuleType::Scratchpad);

    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 88.0f);
    ImGui::Separator();
    if (ImGui::Checkbox("Explorer Context Menu", &contextMenuRegistered_)) {
        if (!clipboardMonitor_.setContextMenuRegistration(contextMenuRegistered_)) {
            contextMenuRegistered_ = clipboardMonitor_.isContextMenuRegistered();
        }
    }

    ImGui::EndChild();
}

void MainWindow::renderWorkspaceTabBar() {
    ImGui::BeginChild("WorkspaceTabs", ImVec2(0.0f, 38.0f), false);

    for (std::size_t i = 0; i < tabs_.size(); ++i) {
        const WorkspaceTab& tab = tabs_[i];
        bool isCurrent = (tab.id == activeTabId_);

        ImGui::PushID(static_cast<int>(tab.id));
        if (isCurrent) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.388f, 0.922f, 1.00f));
        }

        std::string paddedTitle = "     " + tab.title + (tabs_.size() > 1 ? "   x" : "  ");
        if (ImGui::Button(paddedTitle.c_str(), ImVec2(0.0f, 32.0f))) {
            ImVec2 itemMax = ImGui::GetItemRectMax();
            if (tabs_.size() > 1 && ImGui::GetMousePos().x >= itemMax.x - 24.0f) {
                closeTab(tab.id);
                if (isCurrent) {
                    ImGui::PopStyleColor();
                }
                ImGui::PopID();
                break;
            }
            activeTabId_ = tab.id;
        }

        ImVec2 itemMin = ImGui::GetItemRectMin();
        VectorIcons::drawIcon(
            ImGui::GetWindowDrawList(),
            getModuleIcon(tab.moduleType),
            ImVec2(itemMin.x + 8.0f, itemMin.y + 7.0f),
            18.0f,
            isCurrent ? IM_COL32(255, 255, 255, 255) : IM_COL32(148, 163, 184, 255)
        );

        if (isCurrent) {
            ImGui::PopStyleColor();
        }
        ImGui::PopID();
        ImGui::SameLine();
    }

    if (drawIconButton("##AddNewTab", VectorIconType::PlusAdd, "New Tab", 32.0f, false)) {
        openNewTab(ModuleType::ShelfAndClipboard);
    }

    ImGui::EndChild();
}

void MainWindow::renderOverlayView() {
    ImGui::BeginChild("OverlayDropZone", ImVec2(0.0f, 0.0f), true);

    ImGui::Checkbox("Auto-remove after drag out", &removeAfterDragOut_);
    ImGui::Separator();

    const auto& items = clipboardMonitor_.getItems();
    float availWidth = ImGui::GetContentRegionAvail().x;
    int columns = std::max(1, static_cast<int>(availWidth / 160.0f));
    float tileWidth = (availWidth - (columns - 1) * 8.0f) / static_cast<float>(columns);

    int index = 0;
    std::size_t pendingRemoveId = 0;

    for (const auto& item : items) {
        if (index % columns != 0) {
            ImGui::SameLine();
        }
        ImGui::PushID(static_cast<int>(item.id));
        ImGui::BeginChild("OverlayTile", ImVec2(tileWidth, 128.0f), true);

        ImVec2 tileMin = ImGui::GetCursorScreenPos();
        bool isFile = (item.type == ShelfItemType::FilePath);
        if (isFile) {
            VectorIcons::drawFileBadgeIcon(ImGui::GetWindowDrawList(), item.extensionLabel, ImVec2(tileMin.x + (tileWidth - 52.0f) * 0.5f, tileMin.y), 38.0f);
        } else {
            VectorIcons::drawIcon(ImGui::GetWindowDrawList(), VectorIconType::TextSnippet, ImVec2(tileMin.x + (tileWidth - 52.0f) * 0.5f, tileMin.y), 38.0f, IM_COL32(226, 232, 240, 255));
        }

        ImGui::Dummy(ImVec2(0.0f, 40.0f));
        ImGui::TextUnformatted(item.previewLabel.c_str());

        if (isFile && ImGui::IsWindowHovered() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 6.0f)) {
            std::filesystem::path filePath = clipboardMonitor_.getItemFilePath(item.id);
            if (OutboundDragDrop::beginFileDragOut(filePath) && removeAfterDragOut_) {
                pendingRemoveId = item.id;
            }
        }

        if (drawIconButton("##OvPin", VectorIconType::Pin, "Pin", 24.0f, item.isPinned)) {
            clipboardMonitor_.togglePin(item.id);
        }
        ImGui::SameLine();
        if (isFile) {
            if (drawIconButton("##OvSave", VectorIconType::SaveDisk, "Save As", 24.0f, false)) {
                clipboardMonitor_.saveFileItemToDestination(item.id);
            }
        } else {
            if (drawIconButton("##OvCopy", VectorIconType::Copy, "Copy", 24.0f, false)) {
                clipboardMonitor_.copyItemToSystemClipboard(item.id);
            }
        }
        ImGui::SameLine();
        if (drawIconButton("##OvDel", VectorIconType::Trash, "Delete", 24.0f, false)) {
            pendingRemoveId = item.id;
        }

        ImGui::EndChild();
        ImGui::PopID();
        ++index;
    }

    if (pendingRemoveId != 0) {
        clipboardMonitor_.removeItem(pendingRemoveId);
    }

    ImGui::EndChild();
}

void MainWindow::renderShelfModule() {
    const char* retentionLabels[] = { "1 Hour", "24 Hours", "Never" };
    ImGui::SetNextItemWidth(140.0f);
    ImGui::Combo("##RetentionCombo", &retentionOptionIndex_, retentionLabels, 3);

    ImGui::SameLine();
    if (ImGui::Button("Clean Expired", ImVec2(115.0f, 0.0f))) {
        if (retentionOptionIndex_ == 0) {
            clipboardMonitor_.purgeExpiredItems(std::chrono::hours(1));
        } else if (retentionOptionIndex_ == 1) {
            clipboardMonitor_.purgeExpiredItems(std::chrono::hours(24));
        }
    }

    ImGui::SameLine();
    ImGui::Checkbox("Auto-remove file after drag out", &removeAfterDragOut_);

    ImGui::Separator();

    const auto& items = clipboardMonitor_.getItems();
    if (items.empty()) {
        ImGui::BeginChild("EmptyDropBanner", ImVec2(0.0f, 140.0f), true);
        ImGui::SetCursorPosY(54.0f);
        ImGui::TextDisabled("    Drop files onto VesperaDesk or press Ctrl+C anywhere. Drag file tiles out to copy them anywhere.");
        ImGui::EndChild();
        return;
    }

    float availWidth = ImGui::GetContentRegionAvail().x;
    int columns = std::max(1, static_cast<int>(availWidth / 215.0f));
    float tileWidth = (availWidth - (columns - 1) * 12.0f) / static_cast<float>(columns);

    int index = 0;
    std::size_t pendingRemoveId = 0;

    for (const auto& item : items) {
        if (index % columns != 0) {
            ImGui::SameLine();
        }

        ImGui::PushID(static_cast<int>(item.id));
        if (item.isPinned) {
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.220f, 0.741f, 0.973f, 1.00f));
        }

        ImGui::BeginChild("ShelfTileCard", ImVec2(tileWidth, 152.0f), true);

        bool isFile = (item.type == ShelfItemType::FilePath);
        ImVec2 tileTopLeft = ImGui::GetCursorScreenPos();
        float iconSize = 48.0f;
        ImVec2 iconPos(tileTopLeft.x + (tileWidth - 24.0f - iconSize) * 0.5f, tileTopLeft.y + 2.0f);

        if (isFile) {
            VectorIcons::drawFileBadgeIcon(ImGui::GetWindowDrawList(), item.extensionLabel, iconPos, iconSize);
        } else {
            VectorIcons::drawIcon(
                ImGui::GetWindowDrawList(),
                VectorIconType::TextSnippet,
                iconPos,
                iconSize,
                IM_COL32(226, 232, 240, 255)
            );
        }

        ImGui::Dummy(ImVec2(0.0f, 54.0f));
        ImGui::TextUnformatted(item.previewLabel.c_str());
        ImGui::TextDisabled("%s", item.metaLabel.c_str());

        if (isFile && ImGui::IsWindowHovered() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 6.0f)) {
            std::filesystem::path filePath = clipboardMonitor_.getItemFilePath(item.id);
            if (OutboundDragDrop::beginFileDragOut(filePath) && removeAfterDragOut_) {
                pendingRemoveId = item.id;
            }
        }

        if (drawIconButton("##TilePin", VectorIconType::Pin, "Pin", 26.0f, item.isPinned)) {
            clipboardMonitor_.togglePin(item.id);
        }
        ImGui::SameLine();
        if (isFile) {
            if (drawIconButton("##TileSave", VectorIconType::SaveDisk, "Save As", 26.0f, false)) {
                clipboardMonitor_.saveFileItemToDestination(item.id);
            }
        } else {
            if (drawIconButton("##TileCopy", VectorIconType::Copy, "Copy Text", 26.0f, false)) {
                clipboardMonitor_.copyItemToSystemClipboard(item.id);
            }
        }
        ImGui::SameLine();
        if (drawIconButton("##TileDel", VectorIconType::Trash, "Remove", 26.0f, false)) {
            pendingRemoveId = item.id;
        }

        ImGui::EndChild();

        if (item.isPinned) {
            ImGui::PopStyleColor();
        }
        ImGui::PopID();
        ++index;
    }

    if (pendingRemoveId != 0) {
        clipboardMonitor_.removeItem(pendingRemoveId);
    }
}

void MainWindow::renderDeduplicatorModule() {
    ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "SAFE FILE MANAGER & DEDUPLICATOR");
    ImGui::Separator();
    ImGui::TextDisabled("Milestone 4: Multi-threaded scanner, SHA-256 hashing & 3-digit Safe-Delete confirmation.");
    // TODO: Implement std::filesystem parallel scanner and SHA-256 duplicate grouping
}

void MainWindow::renderWatchdogModule() {
    ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "RESOURCE WATCHDOG & PROCESS MANAGER");
    ImGui::Separator();
    ImGui::TextDisabled("Milestone 3: Background RAM/CPU threshold alerts and process priority control.");
    // TODO: Implement CreateToolhelp32Snapshot and GetProcessMemoryInfo background sampler
}

void MainWindow::renderDevLauncherModule() {
    ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "DEV LAUNCHER");
    ImGui::Separator();
    ImGui::TextDisabled("Milestone 2: Project cards with 1-click VS Code & repository launch.");
    // TODO: Implement SQLite project storage and ShellExecuteW launcher
}

void MainWindow::renderScratchpadModule(WorkspaceTab& tab) {
    ImGui::InputTextMultiline(
        "##ScratchpadEditor",
        tab.scratchpadContent.data(),
        tab.scratchpadContent.size(),
        ImVec2(-1.0f, -1.0f)
    );
    // TODO: Connect real-time persistence to SQLite database
}

void MainWindow::applyWindowBounds() {
    if (fullscreenMode_) {
        HMONITOR monitor = MonitorFromWindow(windowHandle_, MONITOR_DEFAULTTONEAREST);
        MONITORINFO monitorInfo{ sizeof(MONITORINFO) };
        GetMonitorInfoW(monitor, &monitorInfo);
        SetWindowPos(
            windowHandle_,
            HWND_TOP,
            monitorInfo.rcMonitor.left,
            monitorInfo.rcMonitor.top,
            monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left,
            monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top,
            SWP_SHOWWINDOW
        );
    } else if (overlayMode_) {
        SetWindowPos(windowHandle_, HWND_TOPMOST, 40, 40, 390, 540, SWP_SHOWWINDOW);
    } else {
        SetWindowPos(
            windowHandle_,
            HWND_NOTOPMOST,
            windowedRestoreRect_.left,
            windowedRestoreRect_.top,
            windowedRestoreRect_.right - windowedRestoreRect_.left,
            windowedRestoreRect_.bottom - windowedRestoreRect_.top,
            SWP_SHOWWINDOW
        );
    }
}

}