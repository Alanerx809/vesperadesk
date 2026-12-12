#include "MainWindow.hpp"
#include "OutboundDragDrop.hpp"
#include <imgui.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <sstream>
#include <unordered_set>

namespace VesperaDesk {

namespace {

std::string toLowerUtf8(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

std::string ellipsizeTextToWidth(const std::string& text, float maxWidth) {
    if (text.empty() || maxWidth <= 12.0f) {
        return "";
    }
    if (ImGui::CalcTextSize(text.c_str()).x <= maxWidth) {
        return text;
    }
    const char* ellipsis = "...";
    float ellipsisWidth = ImGui::CalcTextSize(ellipsis).x;
    std::string trimmed = text;
    while (!trimmed.empty() && ImGui::CalcTextSize(trimmed.c_str()).x + ellipsisWidth > maxWidth) {
        trimmed.pop_back();
    }
    return trimmed + ellipsis;
}

void renderFormattedMarkdownLines(const std::string& markdownText) {
    std::istringstream stream(markdownText);
    std::string line;
    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.rfind("# ", 0) == 0) {
            ImGui::SetWindowFontScale(1.30f);
            ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "%s", line.substr(2).c_str());
            ImGui::SetWindowFontScale(1.0f);
            ImGui::Separator();
        } else if (line.rfind("## ", 0) == 0) {
            ImGui::SetWindowFontScale(1.15f);
            ImGui::TextColored(ImVec4(0.576f, 0.773f, 0.992f, 1.0f), "%s", line.substr(3).c_str());
            ImGui::SetWindowFontScale(1.0f);
        } else if (line.rfind("- ", 0) == 0 || line.rfind("* ", 0) == 0) {
            ImGui::Bullet();
            ImGui::TextWrapped("%s", line.substr(2).c_str());
        } else if (line.rfind("```", 0) == 0) {
            ImGui::Separator();
        } else {
            ImGui::TextWrapped("%s", line.c_str());
        }
    }
}

}

MainWindow::MainWindow(
    HWND windowHandle,
    ClipboardMonitor& clipboardMonitor,
    DataStorage& dataStorage,
    AppCatalog& appCatalog,
    ResourceWatchdog& resourceWatchdog
)
    : windowHandle_(windowHandle),
      clipboardMonitor_(clipboardMonitor),
      dataStorage_(dataStorage),
      appCatalog_(appCatalog),
      resourceWatchdog_(resourceWatchdog),
      startupTime_(std::chrono::steady_clock::now()) {
    contextMenuRegistered_ = clipboardMonitor_.isContextMenuRegistered();
    if (!dataStorage_.getNotes().empty()) {
        selectedNoteId_ = dataStorage_.getNotes().front().id;
    }
    openNewTab(ModuleType::AppHubAndClock);
    openNewTab(ModuleType::DevLauncher);
    openNewTab(ModuleType::ResourceWatchdog);
    activeTabId_ = tabs_.front().id;
}

void MainWindow::renderFrame() {
    auto now = std::chrono::steady_clock::now();
    auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - startupTime_).count();
    double elapsedSec = static_cast<double>(elapsedMs) / 1000.0;

    resourceWatchdog_.updateIfNeeded(elapsedSec);

    if (elapsedMs < 1100) {
        renderSplashScreen(static_cast<float>(elapsedMs) / 1100.0f);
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
                case ModuleType::AppHubAndClock:
                    renderAppHubModule();
                    break;
                case ModuleType::DevLauncher:
                    renderDevLauncherModule();
                    break;
                case ModuleType::Scratchpad:
                    renderScratchpadModule(*currentTab);
                    break;
                case ModuleType::FileDeduplicator:
                    renderDeduplicatorModule();
                    break;
                case ModuleType::ResourceWatchdog:
                    renderWatchdogModule();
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
    if (!dataStorage_.getNotes().empty()) {
        newTab.boundNoteId = dataStorage_.getNotes().front().id;
        newTab.scratchpadContent = dataStorage_.getNotes().front().content;
    }
    newTab.scratchpadContent.resize(32768, '\0');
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
        case ModuleType::AppHubAndClock: return "App Hub";
        case ModuleType::DevLauncher: return "Projects";
        case ModuleType::Scratchpad: return "Scratchpad";
        case ModuleType::FileDeduplicator: return "Deduplicator";
        case ModuleType::ResourceWatchdog: return "Watchdog";
    }
    return "Tab";
}

VectorIconType MainWindow::getModuleIcon(ModuleType moduleType) const {
    switch (moduleType) {
        case ModuleType::ShelfAndClipboard: return VectorIconType::FolderShelf;
        case ModuleType::AppHubAndClock: return VectorIconType::AppGrid;
        case ModuleType::DevLauncher: return VectorIconType::DevCode;
        case ModuleType::Scratchpad: return VectorIconType::ScratchpadNote;
        case ModuleType::FileDeduplicator: return VectorIconType::Deduplicator;
        case ModuleType::ResourceWatchdog: return VectorIconType::WatchdogPulse;
    }
    return VectorIconType::FileDocument;
}

bool MainWindow::drawIconButton(
    const char* id,
    VectorIconType icon,
    const char* tooltip,
    float size,
    bool active,
    ImU32 accentOverride
) {
    if (active) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.388f, 0.922f, 1.00f));
    }
    bool clicked = ImGui::Button(id, ImVec2(size, size));
    if (active) {
        ImGui::PopStyleColor();
    }

    ImVec2 itemMin = ImGui::GetItemRectMin();
    float iconSize = size * 0.58f;
    ImVec2 iconPos(
        itemMin.x + (size - iconSize) * 0.5f,
        itemMin.y + (size - iconSize) * 0.5f
    );
    ImU32 color = (ImGui::IsItemHovered() || active)
        ? IM_COL32(255, 255, 255, 255)
        : IM_COL32(203, 213, 225, 255);
    VectorIcons::drawIcon(ImGui::GetWindowDrawList(), icon, iconPos, iconSize, color, accentOverride);

    if (tooltip != nullptr && ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", tooltip);
    }
    return clicked;
}

void MainWindow::resetProjectForm() {
    editingProjectId_ = 0;
    newProjectName_[0] = '\0';
    newProjectDesc_[0] = '\0';
    newProjectTags_[0] = '\0';
    newProjectStatusIdx_ = 0;
    newProjectPath_[0] = '\0';
    newProjectRepo_[0] = '\0';
    newProjectIconPath_[0] = '\0';
}

void MainWindow::beginEditProject(const DevProject& proj) {
    editingProjectId_ = proj.id;
    std::snprintf(newProjectName_, sizeof(newProjectName_), "%s", proj.name.c_str());
    std::snprintf(newProjectDesc_, sizeof(newProjectDesc_), "%s", proj.description.c_str());
    std::snprintf(newProjectTags_, sizeof(newProjectTags_), "%s", proj.tags.c_str());
    std::snprintf(newProjectPath_, sizeof(newProjectPath_), "%s", proj.localPath.c_str());
    std::snprintf(newProjectRepo_, sizeof(newProjectRepo_), "%s", proj.repositoryUrl.c_str());
    std::snprintf(newProjectIconPath_, sizeof(newProjectIconPath_), "%s", proj.iconPath.c_str());

    if (proj.status == "W trakcie") {
        newProjectStatusIdx_ = 1;
    } else if (proj.status == "Planowany") {
        newProjectStatusIdx_ = 2;
    } else if (proj.status == "Ukonczony") {
        newProjectStatusIdx_ = 3;
    } else {
        newProjectStatusIdx_ = 0;
    }
    showAddProjectModal_ = true;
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

    const char* statusText = (progress < 0.40f)
        ? "Initializing DirectX 11 & App Catalog..."
        : (progress < 0.75f)
            ? "Loading Resource Watchdog & .vesperaproj..."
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
    ImGui::BeginChild("Sidebar", ImVec2(220.0f, 0.0f), true);

    ImGui::TextDisabled("MODULES");
    ImGui::Spacing();

    WorkspaceTab* activeTab = findActiveTab();
    ModuleType currentModule = (activeTab != nullptr) ? activeTab->moduleType : ModuleType::AppHubAndClock;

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

    drawNavRow("      Apps & Clock", ModuleType::AppHubAndClock);
    drawNavRow("      Drop-Zone Shelf", ModuleType::ShelfAndClipboard);
    drawNavRow("      Dev Launcher", ModuleType::DevLauncher);
    drawNavRow("      Scratchpad", ModuleType::Scratchpad);
    drawNavRow("      Watchdog", ModuleType::ResourceWatchdog);
    drawNavRow("      Deduplicator", ModuleType::FileDeduplicator);

    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 126.0f);
    ImGui::Separator();
    ImGui::TextDisabled("CPU: %.0f%% | RAM: %d%%", resourceWatchdog_.getTotalCpuPercent(), resourceWatchdog_.getRamLoadPercent());
    ImGui::Spacing();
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
        openNewTab(ModuleType::AppHubAndClock);
    }

    ImGui::EndChild();
}

void MainWindow::renderOverlayView() {
    ImGui::BeginChild("OverlayDropZone", ImVec2(0.0f, 0.0f), true);

    ImGui::Checkbox("Auto-remove after drag out", &removeAfterDragOut_);
    ImGui::Separator();

    const auto& items = clipboardMonitor_.getItems();
    float availWidth = ImGui::GetContentRegionAvail().x;
    int columns = std::max(1, static_cast<int>(availWidth / 156.0f));
    float tileWidth = (availWidth - (columns - 1) * 8.0f) / static_cast<float>(columns);

    int index = 0;
    std::size_t pendingRemoveId = 0;

    for (const auto& item : items) {
        if (index % columns != 0) {
            ImGui::SameLine();
        }
        ImGui::PushID(static_cast<int>(item.id));
        ImGui::BeginChild("OverlayTile", ImVec2(tileWidth, 122.0f), true, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

        float innerW = ImGui::GetContentRegionAvail().x;
        ImVec2 tileMin = ImGui::GetCursorScreenPos();
        bool isFile = (item.type == ShelfItemType::FilePath);
        if (isFile) {
            VectorIcons::drawFileBadgeIcon(ImGui::GetWindowDrawList(), item.extensionLabel, ImVec2(tileMin.x + (innerW - 36.0f) * 0.5f, tileMin.y), 36.0f);
        } else {
            VectorIcons::drawIcon(ImGui::GetWindowDrawList(), VectorIconType::TextSnippet, ImVec2(tileMin.x + (innerW - 36.0f) * 0.5f, tileMin.y), 36.0f, IM_COL32(226, 232, 240, 255));
        }

        ImGui::Dummy(ImVec2(0.0f, 38.0f));
        std::string clippedLabel = ellipsizeTextToWidth(item.previewLabel, innerW);
        ImGui::TextUnformatted(clippedLabel.c_str());

        if (isFile && ImGui::IsWindowHovered() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 6.0f)) {
            std::filesystem::path filePath = clipboardMonitor_.getItemFilePath(item.id);
            if (OutboundDragDrop::beginFileDragOut(filePath) && removeAfterDragOut_) {
                pendingRemoveId = item.id;
            }
        }

        float btnSize = 24.0f;
        float rowW = btnSize * 3.0f + 8.0f;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (innerW - rowW) * 0.5f));
        if (drawIconButton("##OvPin", VectorIconType::Pin, "Pin", btnSize, item.isPinned)) {
            clipboardMonitor_.togglePin(item.id);
        }
        ImGui::SameLine(0.0f, 4.0f);
        if (isFile) {
            if (drawIconButton("##OvSave", VectorIconType::SaveDisk, "Save As", btnSize, false)) {
                clipboardMonitor_.saveFileItemToDestination(item.id);
            }
        } else {
            if (drawIconButton("##OvCopy", VectorIconType::Copy, "Copy", btnSize, false)) {
                clipboardMonitor_.copyItemToSystemClipboard(item.id);
            }
        }
        ImGui::SameLine(0.0f, 4.0f);
        if (drawIconButton("##OvDel", VectorIconType::Trash, "Delete", btnSize, false)) {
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
    int columns = std::max(1, static_cast<int>(availWidth / 190.0f));
    float tileWidth = (availWidth - (columns - 1) * 10.0f) / static_cast<float>(columns);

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

        ImGui::BeginChild("ShelfTileCard", ImVec2(tileWidth, 146.0f), true, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

        float innerW = ImGui::GetContentRegionAvail().x;
        bool isFile = (item.type == ShelfItemType::FilePath);
        ImVec2 tileTopLeft = ImGui::GetCursorScreenPos();
        float iconSize = 44.0f;
        ImVec2 iconPos(tileTopLeft.x + (innerW - iconSize) * 0.5f, tileTopLeft.y + 2.0f);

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

        ImGui::Dummy(ImVec2(0.0f, 48.0f));
        std::string clippedTitle = ellipsizeTextToWidth(item.previewLabel, innerW);
        ImGui::TextUnformatted(clippedTitle.c_str());
        std::string clippedMeta = ellipsizeTextToWidth(item.metaLabel, innerW);
        ImGui::TextDisabled("%s", clippedMeta.c_str());

        if (isFile && ImGui::IsWindowHovered() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 6.0f)) {
            std::filesystem::path filePath = clipboardMonitor_.getItemFilePath(item.id);
            if (OutboundDragDrop::beginFileDragOut(filePath) && removeAfterDragOut_) {
                pendingRemoveId = item.id;
            }
        }

        float btnSize = 26.0f;
        float rowWidth = btnSize * 3.0f + 12.0f;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (innerW - rowWidth) * 0.5f));
        if (drawIconButton("##TilePin", VectorIconType::Pin, "Pin", btnSize, item.isPinned)) {
            clipboardMonitor_.togglePin(item.id);
        }
        ImGui::SameLine(0.0f, 6.0f);
        if (isFile) {
            if (drawIconButton("##TileSave", VectorIconType::SaveDisk, "Save As", btnSize, false)) {
                clipboardMonitor_.saveFileItemToDestination(item.id);
            }
        } else {
            if (drawIconButton("##TileCopy", VectorIconType::Copy, "Copy Text", btnSize, false)) {
                clipboardMonitor_.copyItemToSystemClipboard(item.id);
            }
        }
        ImGui::SameLine(0.0f, 6.0f);
        if (drawIconButton("##TileDel", VectorIconType::Trash, "Remove", btnSize, false)) {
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

void MainWindow::renderAppHubModule() {
    std::time_t now = std::time(nullptr);
    std::tm localTm{};
    localtime_s(&localTm, &now);

    char timeBuf[32] = {};
    std::strftime(timeBuf, sizeof(timeBuf), "%H:%M:%S", &localTm);

    static const char* polishDays[] = {
        "Niedziela", "Poniedzialek", "Wtorek", "Sroda", "Czwartek", "Piatek", "Sobota"
    };
    static const char* polishMonths[] = {
        "stycznia", "lutego", "marca", "kwietnia", "maja", "czerwca",
        "lipca", "sierpnia", "wrzesnia", "pazdziernika", "listopada", "grudnia"
    };
    char dateBuf[96] = {};
    std::snprintf(
        dateBuf,
        sizeof(dateBuf),
        "%s, %d %s %d",
        polishDays[localTm.tm_wday % 7],
        localTm.tm_mday,
        polishMonths[localTm.tm_mon % 12],
        1900 + localTm.tm_year
    );

    ImGui::BeginChild("AppHubClockBanner", ImVec2(0.0f, 82.0f), true, ImGuiWindowFlags_NoScrollbar);
    ImVec2 bannerPos = ImGui::GetCursorScreenPos();
    VectorIcons::drawIcon(ImGui::GetWindowDrawList(), VectorIconType::ClockTime, ImVec2(bannerPos.x + 4.0f, bannerPos.y + 8.0f), 44.0f, IM_COL32(226, 232, 240, 255));
    ImGui::SetCursorPosX(68.0f);
    ImGui::SetWindowFontScale(1.85f);
    ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "%s", timeBuf);
    ImGui::SetWindowFontScale(1.0f);
    ImGui::SetCursorPosX(68.0f);
    ImGui::TextDisabled("%s", dateBuf);

    ImGui::SameLine(ImGui::GetWindowWidth() - 94.0f);
    ImGui::SetCursorPosY(22.0f);
    if (drawIconButton("##BtnAddAppModal", VectorIconType::PlusAdd, "Dodaj wlasna aplikacje", 36.0f, showAddAppModal_)) {
        showAddAppModal_ = !showAddAppModal_;
    }
    ImGui::SameLine(0.0f, 8.0f);
    if (drawIconButton("##BtnRescanApps", VectorIconType::ScanRefresh, "Skanuj ponownie aplikacje", 36.0f, false)) {
        appCatalog_.scanInstalledApplications();
    }
    ImGui::EndChild();

    if (showAddAppModal_) {
        ImGui::BeginChild("AddCustomAppPanel", ImVec2(0.0f, 162.0f), true, ImGuiWindowFlags_NoScrollbar);
        ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "DODAJ WLASNA APLIKACJE");
        ImGui::SetNextItemWidth(220.0f);
        ImGui::InputTextWithHint("##CustomAppName", "Nazwa aplikacji", newCustomAppName_, sizeof(newCustomAppName_));
        ImGui::SameLine();
        const char* catOptions[] = { "Gry", "Programowanie", "Przegladarki", "Komunikacja", "Multimedia", "Narzedzia", "Biuro" };
        ImGui::SetNextItemWidth(170.0f);
        ImGui::Combo("##CustomAppCat", &newCustomAppCategoryIdx_, catOptions, 7);

        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 42.0f);
        ImGui::InputTextWithHint("##CustomAppPath", "Sciezka do pliku .exe", newCustomAppPath_, sizeof(newCustomAppPath_));
        ImGui::SameLine();
        if (drawIconButton("##BrowseExeBtn", VectorIconType::FolderShelf, "Wybierz plik .exe", 28.0f, false)) {
            std::string chosen = AppCatalog::browseForExecutableFile();
            if (!chosen.empty()) {
                std::snprintf(newCustomAppPath_, sizeof(newCustomAppPath_), "%s", chosen.c_str());
                if (newCustomAppName_[0] == '\0') {
                    std::filesystem::path p(chosen);
                    std::string stem = p.stem().string();
                    std::snprintf(newCustomAppName_, sizeof(newCustomAppName_), "%s", stem.c_str());
                }
            }
        }

        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 80.0f);
        ImGui::InputTextWithHint("##CustomAppIcon", "Opcjonalna wlasna ikona (.png / .ico / .jpg)", newCustomAppIconPath_, sizeof(newCustomAppIconPath_));
        ImGui::SameLine();
        if (drawIconButton("##BrowseAppIconBtn", VectorIconType::ImagePicture, "Wybierz wlasna ikone", 28.0f, false)) {
            std::string chosenIcon = AppCatalog::browseForIconOrImageFile();
            if (!chosenIcon.empty()) {
                std::snprintf(newCustomAppIconPath_, sizeof(newCustomAppIconPath_), "%s", chosenIcon.c_str());
            }
        }
        ImGui::SameLine();
        if (drawIconButton("##SaveCustomAppBtn", VectorIconType::SaveDisk, "Zapisz aplikacje", 28.0f, true)) {
            if (newCustomAppPath_[0] != '\0') {
                DesktopAppEntry entry;
                entry.name = (newCustomAppName_[0] != '\0')
                    ? std::string(newCustomAppName_)
                    : std::filesystem::path(newCustomAppPath_).stem().string();
                entry.executablePath = newCustomAppPath_;
                entry.category = catOptions[newCustomAppCategoryIdx_];
                entry.customIconPath = newCustomAppIconPath_;
                dataStorage_.addCustomApp(std::move(entry));
                appCatalog_.rebuildMergedCatalog();
                newCustomAppName_[0] = '\0';
                newCustomAppPath_[0] = '\0';
                newCustomAppIconPath_[0] = '\0';
                showAddAppModal_ = false;
            }
        }
        ImGui::EndChild();
    }

    ImGui::BeginChild("AppHubSidebar", ImVec2(205.0f, 0.0f), true);
    ImGui::TextDisabled("KATEGORIE");
    ImGui::Spacing();

    for (const auto& cat : appCatalog_.getAvailableCategories()) {
        bool active = (selectedCollectionId_ == 0 && selectedAppCategory_ == cat);
        if (active) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.388f, 0.922f, 1.00f));
        }
        if (ImGui::Button(cat.c_str(), ImVec2(-1.0f, 28.0f))) {
            selectedCollectionId_ = 0;
            selectedAppCategory_ = cat;
        }
        if (active) {
            ImGui::PopStyleColor();
        }
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::TextDisabled("MOJE KOLEKCJE");
    ImGui::Spacing();

    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 36.0f);
    ImGui::InputTextWithHint("##NewColName", "Nowa kolekcja...", newCollectionName_, sizeof(newCollectionName_));
    ImGui::SameLine();
    if (drawIconButton("##BtnCreateCol", VectorIconType::PlusAdd, "Utworz kolekcje", 28.0f, false)) {
        if (newCollectionName_[0] != '\0') {
            dataStorage_.createCollection(newCollectionName_);
            newCollectionName_[0] = '\0';
        }
    }

    std::size_t pendingDeleteCol = 0;
    for (const auto& col : dataStorage_.getCollections()) {
        ImGui::PushID(static_cast<int>(col.id));
        bool isColActive = (selectedCollectionId_ == col.id);
        if (isColActive) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.388f, 0.922f, 1.00f));
        }
        std::string colLabel = col.name + " (" + std::to_string(col.appPaths.size()) + ")";
        if (ImGui::Button(colLabel.c_str(), ImVec2(ImGui::GetContentRegionAvail().x - 34.0f, 28.0f))) {
            selectedCollectionId_ = col.id;
        }
        if (isColActive) {
            ImGui::PopStyleColor();
        }
        ImGui::SameLine();
        if (drawIconButton("##DelCol", VectorIconType::Trash, "Usun kolekcje", 28.0f, false)) {
            pendingDeleteCol = col.id;
        }
        ImGui::PopID();
    }
    if (pendingDeleteCol != 0) {
        if (selectedCollectionId_ == pendingDeleteCol) {
            selectedCollectionId_ = 0;
        }
        dataStorage_.removeCollection(pendingDeleteCol);
    }

    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("AppHubGridArea", ImVec2(0.0f, 0.0f), true);
    ImGui::SetNextItemWidth(320.0f);
    ImGui::InputTextWithHint("##AppSearchInput", "Szukaj aplikacji po nazwie lub kategorii...", appSearchQuery_, sizeof(appSearchQuery_));
    ImGui::SameLine();
    ImGui::TextDisabled("Wykryto: %zu aplikacji", appCatalog_.getAllApps().size());
    ImGui::Separator();

    const AppCollection* activeCollection = nullptr;
    if (selectedCollectionId_ != 0) {
        for (const auto& col : dataStorage_.getCollections()) {
            if (col.id == selectedCollectionId_) {
                activeCollection = &col;
                break;
            }
        }
    }

    std::string lowerQuery = toLowerUtf8(appSearchQuery_);
    std::vector<const DesktopAppEntry*> visibleApps;
    for (const auto& app : appCatalog_.getAllApps()) {
        if (activeCollection != nullptr) {
            if (std::find(activeCollection->appPaths.begin(), activeCollection->appPaths.end(), app.executablePath) == activeCollection->appPaths.end()) {
                continue;
            }
        } else if (selectedAppCategory_ != "Wszystkie" && app.category != selectedAppCategory_) {
            continue;
        }

        if (!lowerQuery.empty()) {
            std::string hay = toLowerUtf8(app.name + " " + app.category);
            if (hay.find(lowerQuery) == std::string::npos) {
                continue;
            }
        }
        visibleApps.push_back(&app);
    }

    float availWidth = ImGui::GetContentRegionAvail().x;
    int columns = std::max(1, static_cast<int>(availWidth / 155.0f));
    float cardWidth = (availWidth - (columns - 1) * 10.0f) / static_cast<float>(columns);

    int colIdx = 0;
    std::size_t pendingRemoveCustomApp = 0;

    for (const DesktopAppEntry* app : visibleApps) {
        if (colIdx % columns != 0) {
            ImGui::SameLine();
        }

        ImGui::PushID(static_cast<int>(app->id));
        ImGui::BeginChild(
            "AppTileCard",
            ImVec2(cardWidth, 144.0f),
            true,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse
        );

        float innerW = ImGui::GetContentRegionAvail().x;
        ImTextureID iconTex = appCatalog_.getAppIconTexture(app->executablePath, app->customIconPath);
        float iconDrawSize = 40.0f;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (innerW - iconDrawSize) * 0.5f);
        if (iconTex) {
            ImGui::Image(iconTex, ImVec2(iconDrawSize, iconDrawSize));
        } else {
            ImVec2 pos = ImGui::GetCursorScreenPos();
            VectorIcons::drawIcon(ImGui::GetWindowDrawList(), VectorIconType::AppGrid, pos, iconDrawSize, IM_COL32(56, 189, 248, 255));
            ImGui::Dummy(ImVec2(iconDrawSize, iconDrawSize));
        }
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            AppCatalog::launchExecutable(app->executablePath);
        }

        std::string clippedName = ellipsizeTextToWidth(app->name, innerW);
        float nameTextW = ImGui::CalcTextSize(clippedName.c_str()).x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (innerW - nameTextW) * 0.5f));
        ImGui::TextUnformatted(clippedName.c_str());
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s\n(%s)", app->name.c_str(), app->executablePath.c_str());
        }

        std::string clippedCat = ellipsizeTextToWidth(app->category, innerW);
        float catTextW = ImGui::CalcTextSize(clippedCat.c_str()).x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (innerW - catTextW) * 0.5f));
        ImGui::TextDisabled("%s", clippedCat.c_str());

        // Compact icon-only action buttons centered at the bottom of the tile (no text overflow, no scrollbars)
        float iconBtnSize = 28.0f;
        float btnGap = 8.0f;
        float buttonsRowWidth = iconBtnSize * 2.0f + btnGap;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (innerW - buttonsRowWidth) * 0.5f));

        if (drawIconButton("##AppLaunchIcon", VectorIconType::RocketLaunch, "Uruchom aplikacje", iconBtnSize, true)) {
            AppCatalog::launchExecutable(app->executablePath);
        }

        ImGui::SameLine(0.0f, btnGap);
        if (drawIconButton("##AppColBtn", VectorIconType::CollectionFolder, "Dodaj do kolekcji / Opcje", iconBtnSize, false)) {
            ImGui::OpenPopup("AssignCollectionPopup");
        }

        if (ImGui::BeginPopup("AssignCollectionPopup")) {
            ImGui::TextDisabled("Przypisz do kolekcji:");
            ImGui::Separator();
            if (dataStorage_.getCollections().empty()) {
                ImGui::TextDisabled("Brak kolekcji (utworz po lewej)");
            } else {
                for (const auto& col : dataStorage_.getCollections()) {
                    bool inCol = std::find(col.appPaths.begin(), col.appPaths.end(), app->executablePath) != col.appPaths.end();
                    if (ImGui::MenuItem(col.name.c_str(), nullptr, inCol)) {
                        dataStorage_.toggleAppInCollection(col.id, app->executablePath);
                    }
                }
            }
            if (!app->isAutoScanned) {
                ImGui::Separator();
                if (ImGui::MenuItem("Usun z listy recznej")) {
                    pendingRemoveCustomApp = app->id;
                }
            }
            ImGui::EndPopup();
        }

        ImGui::EndChild();
        ImGui::PopID();
        ++colIdx;
    }

    if (pendingRemoveCustomApp != 0) {
        dataStorage_.removeCustomApp(pendingRemoveCustomApp);
        appCatalog_.rebuildMergedCatalog();
    }

    ImGui::EndChild();
}

void MainWindow::renderDevLauncherModule() {
    ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "DEV LAUNCHER — MENEDZER PROJEKTOW");

    float topControlsWidth = 116.0f;
    ImGui::SameLine(ImGui::GetWindowWidth() - topControlsWidth - 28.0f);

    if (drawIconButton("##BtnImportVesperaProj", VectorIconType::ImportFile, "Importuj plik .vesperaproj", 30.0f, false)) {
        std::string chosenFile = AppCatalog::browseForVesperaProjectFile();
        if (!chosenFile.empty()) {
            DevProject imported;
            if (AppCatalog::parseVesperaProjectFile(std::filesystem::path(chosenFile), imported)) {
                dataStorage_.addProject(std::move(imported));
                projectScanStatusMessage_ = "Zaimportowano projekt z pliku .vesperaproj!";
            } else {
                projectScanStatusMessage_ = "Nie udalo sie odczytac pliku .vesperaproj.";
            }
        }
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (drawIconButton("##BtnScanVesperaProj", VectorIconType::ScanRefresh, "Skanuj komputer w poszukiwaniu plikow .vesperaproj", 30.0f, false)) {
        std::vector<DevProject> found = AppCatalog::scanDriveForVesperaProjects();
        std::unordered_set<std::string> existingPaths;
        for (const auto& existing : dataStorage_.getProjects()) {
            if (!existing.localPath.empty()) {
                existingPaths.insert(toLowerUtf8(existing.localPath));
            }
        }
        int addedCount = 0;
        for (auto& proj : found) {
            std::string key = toLowerUtf8(proj.localPath);
            if (key.empty() || existingPaths.count(key) == 0) {
                if (!key.empty()) {
                    existingPaths.insert(key);
                }
                dataStorage_.addProject(std::move(proj));
                ++addedCount;
            }
        }
        char msgBuf[160] = {};
        std::snprintf(
            msgBuf,
            sizeof(msgBuf),
            "Skanowanie zakonczone: znaleziono %zu plikow .vesperaproj (dodano %d nowych).",
            found.size(),
            addedCount
        );
        projectScanStatusMessage_ = msgBuf;
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (drawIconButton("##BtnToggleNewProject", VectorIconType::PlusAdd, "Dodaj nowy projekt recznie", 30.0f, showAddProjectModal_ && editingProjectId_ == 0)) {
        if (showAddProjectModal_) {
            showAddProjectModal_ = false;
            resetProjectForm();
        } else {
            resetProjectForm();
            showAddProjectModal_ = true;
        }
    }

    if (!projectScanStatusMessage_.empty()) {
        ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "%s", projectScanStatusMessage_.c_str());
    }
    ImGui::Separator();

    if (showAddProjectModal_) {
        ImGui::BeginChild("NewProjectForm", ImVec2(0.0f, 224.0f), true, ImGuiWindowFlags_NoScrollbar);
        ImGui::TextColored(
            ImVec4(0.220f, 0.741f, 0.973f, 1.0f),
            editingProjectId_ != 0 ? "EDYTUJ KAFELEK PROJEKTU" : "DODAJ KAFELEK PROJEKTU"
        );

        ImGui::SetNextItemWidth(230.0f);
        ImGui::InputTextWithHint("##ProjName", "Nazwa projektu", newProjectName_, sizeof(newProjectName_));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(230.0f);
        ImGui::InputTextWithHint("##ProjTags", "Tagi (np. C++20, DirectX, SQLite)", newProjectTags_, sizeof(newProjectTags_));
        ImGui::SameLine();
        const char* statusOptions[] = { "Aktywny", "W trakcie", "Planowany", "Ukonczony" };
        ImGui::SetNextItemWidth(140.0f);
        ImGui::Combo("##ProjStatus", &newProjectStatusIdx_, statusOptions, 4);

        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##ProjDesc", "Krotki opis projektu...", newProjectDesc_, sizeof(newProjectDesc_));

        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 40.0f);
        ImGui::InputTextWithHint("##ProjLocalPath", "Sciezka lokalna do folderu z kodem (project_path)", newProjectPath_, sizeof(newProjectPath_));
        ImGui::SameLine();
        if (drawIconButton("##BrowseProjFolder", VectorIconType::FolderShelf, "Wybierz folder projektu", 28.0f, false)) {
            std::string folder = AppCatalog::browseForFolder();
            if (!folder.empty()) {
                std::snprintf(newProjectPath_, sizeof(newProjectPath_), "%s", folder.c_str());
            }
        }

        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 40.0f);
        ImGui::InputTextWithHint("##ProjIconPath", "Sciezka do ikony projektu (.png / .ico / .jpg) (icon_path)", newProjectIconPath_, sizeof(newProjectIconPath_));
        ImGui::SameLine();
        if (drawIconButton("##BrowseProjIcon", VectorIconType::ImagePicture, "Wybierz plik ikony", 28.0f, false)) {
            std::string iconFile = AppCatalog::browseForIconOrImageFile();
            if (!iconFile.empty()) {
                std::snprintf(newProjectIconPath_, sizeof(newProjectIconPath_), "%s", iconFile.c_str());
            }
        }

        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 80.0f);
        ImGui::InputTextWithHint("##ProjRepoUrl", "Link do GitHub / repozytorium (github_link)", newProjectRepo_, sizeof(newProjectRepo_));
        ImGui::SameLine();
        if (drawIconButton("##SaveProjBtn", VectorIconType::SaveDisk, "Zapisz projekt", 28.0f, true)) {
            if (newProjectName_[0] != '\0') {
                DevProject proj;
                proj.id = editingProjectId_;
                proj.name = newProjectName_;
                proj.description = newProjectDesc_;
                proj.tags = newProjectTags_;
                proj.status = statusOptions[newProjectStatusIdx_];
                proj.localPath = newProjectPath_;
                proj.repositoryUrl = newProjectRepo_;
                proj.iconPath = newProjectIconPath_;

                if (editingProjectId_ != 0) {
                    dataStorage_.updateProject(proj);
                } else {
                    dataStorage_.addProject(std::move(proj));
                }

                resetProjectForm();
                showAddProjectModal_ = false;
            }
        }
        ImGui::SameLine();
        if (drawIconButton("##CancelProjBtn", VectorIconType::CloseCross, "Anuluj", 28.0f, false)) {
            resetProjectForm();
            showAddProjectModal_ = false;
        }
        ImGui::EndChild();
    }

    const auto& projects = dataStorage_.getProjects();
    if (projects.empty()) {
        ImGui::BeginChild("EmptyProjectsBanner", ImVec2(0.0f, 130.0f), true);
        ImGui::SetCursorPosY(46.0f);
        ImGui::TextDisabled("    Brak zapisanych projektow. Uzyj ikon w prawym gornym rogu: Importuj .vesperaproj, Skanuj dysk lub Dodaj (+).");
        ImGui::EndChild();
        return;
    }

    float availWidth = ImGui::GetContentRegionAvail().x;
    int columns = std::max(1, static_cast<int>(availWidth / 250.0f));
    float cardWidth = (availWidth - (columns - 1) * 12.0f) / static_cast<float>(columns);

    int index = 0;
    std::size_t pendingDeleteProjectId = 0;

    for (const auto& proj : projects) {
        if (index % columns != 0) {
            ImGui::SameLine();
        }
        ImGui::PushID(static_cast<int>(proj.id));
        ImGui::BeginChild(
            "ProjectCard",
            ImVec2(cardWidth, 178.0f),
            true,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse
        );

        float innerW = ImGui::GetContentRegionAvail().x;

        // Top row: Project icon + Title + Status badge
        ImTextureID customProjTex = appCatalog_.getCustomImageTexture(proj.iconPath);
        float projIconSize = 36.0f;
        if (customProjTex) {
            ImGui::Image(customProjTex, ImVec2(projIconSize, projIconSize));
        } else {
            ImVec2 iconPos = ImGui::GetCursorScreenPos();
            VectorIcons::drawIcon(
                ImGui::GetWindowDrawList(),
                VectorIconType::DevCode,
                iconPos,
                projIconSize,
                IM_COL32(226, 232, 240, 255),
                IM_COL32(56, 189, 248, 255)
            );
            ImGui::Dummy(ImVec2(projIconSize, projIconSize));
        }

        ImGui::SameLine(0.0f, 10.0f);
        ImGui::BeginGroup();
        std::string clippedProjName = ellipsizeTextToWidth(proj.name, innerW - projIconSize - 12.0f);
        ImGui::TextColored(ImVec4(0.941f, 0.957f, 0.984f, 1.0f), "%s", clippedProjName.c_str());
        ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "[%s]", proj.status.c_str());
        ImGui::EndGroup();

        std::string descLine = proj.description.empty()
            ? (proj.tags.empty() ? "Brak opisu projektu." : ("Tagi: " + proj.tags))
            : proj.description;
        std::string clippedDesc = ellipsizeTextToWidth(descLine, innerW);
        ImGui::TextDisabled("%s", clippedDesc.c_str());

        std::string clippedPath = ellipsizeTextToWidth(proj.localPath.empty() ? "-" : proj.localPath, innerW);
        ImGui::TextDisabled("%s", clippedPath.c_str());
        if (ImGui::IsItemHovered() && !proj.localPath.empty()) {
            ImGui::SetTooltip("Folder: %s\nRepo: %s", proj.localPath.c_str(), proj.repositoryUrl.c_str());
        }

        // Bottom icon-only action bar (fits cleanly inside every tile without scrolling)
        ImGui::SetCursorPosY(134.0f);
        float btnSize = 28.0f;
        float gap = 8.0f;
        float totalBarW = btnSize * 4.0f + gap * 3.0f;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (innerW - totalBarW) * 0.5f));

        if (drawIconButton("##LaunchProjIcon", VectorIconType::RocketLaunch, "Uruchom Workspace (VS Code + GitHub)", btnSize, true)) {
            AppCatalog::launchWorkspaceProject(proj);
        }
        ImGui::SameLine(0.0f, gap);
        if (drawIconButton("##OpenRepoOnly", VectorIconType::ExternalLink, "Otworz GitHub / Repozytorium", btnSize, false)) {
            if (!proj.repositoryUrl.empty()) {
                AppCatalog::launchExecutable(proj.repositoryUrl);
            }
        }
        ImGui::SameLine(0.0f, gap);
        if (drawIconButton("##EditProject", VectorIconType::EditPencil, "Edytuj kafelek / ikone", btnSize, false)) {
            beginEditProject(proj);
        }
        ImGui::SameLine(0.0f, gap);
        if (drawIconButton("##DelProject", VectorIconType::Trash, "Usun projekt", btnSize, false)) {
            pendingDeleteProjectId = proj.id;
        }

        ImGui::EndChild();
        ImGui::PopID();
        ++index;
    }

    if (pendingDeleteProjectId != 0) {
        if (editingProjectId_ == pendingDeleteProjectId) {
            resetProjectForm();
            showAddProjectModal_ = false;
        }
        dataStorage_.removeProject(pendingDeleteProjectId);
    }
}

void MainWindow::renderScratchpadModule(WorkspaceTab& tab) {
    auto& notes = dataStorage_.getNotes();
    ScratchpadNote* activeNote = nullptr;
    for (auto& n : notes) {
        if (n.id == selectedNoteId_) {
            activeNote = &n;
            break;
        }
    }
    if (activeNote == nullptr && !notes.empty()) {
        selectedNoteId_ = notes.front().id;
        activeNote = &notes.front();
    }

    ImGui::BeginChild("NotesSidebar", ImVec2(220.0f, 0.0f), true);
    ImGui::TextDisabled("NOTATKI");
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 36.0f);
    ImGui::InputTextWithHint("##NewNoteTitle", "Tytul notatki...", newNoteTitle_, sizeof(newNoteTitle_));
    ImGui::SameLine();
    if (drawIconButton("##AddNoteBtn", VectorIconType::PlusAdd, "Nowa notatka", 28.0f, false)) {
        std::string title = (newNoteTitle_[0] != '\0') ? std::string(newNoteTitle_) : ("Notatka #" + std::to_string(notes.size() + 1));
        ScratchpadNote& created = dataStorage_.createNote(title, "# " + title + "\n\n");
        selectedNoteId_ = created.id;
        tab.boundNoteId = 0;
        newNoteTitle_[0] = '\0';
    }

    ImGui::Separator();
    std::size_t pendingDeleteNote = 0;
    for (const auto& n : notes) {
        ImGui::PushID(static_cast<int>(n.id));
        bool isSelected = (n.id == selectedNoteId_);
        if (isSelected) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.388f, 0.922f, 1.00f));
        }
        if (ImGui::Button(n.title.c_str(), ImVec2(ImGui::GetContentRegionAvail().x - 34.0f, 30.0f))) {
            selectedNoteId_ = n.id;
            tab.boundNoteId = 0;
        }
        if (isSelected) {
            ImGui::PopStyleColor();
        }
        ImGui::SameLine();
        if (drawIconButton("##DelNoteBtn", VectorIconType::Trash, "Usun notatke", 28.0f, false)) {
            pendingDeleteNote = n.id;
        }
        ImGui::PopID();
    }
    if (pendingDeleteNote != 0) {
        dataStorage_.removeNote(pendingDeleteNote);
    }
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("ScratchpadEditorContainer", ImVec2(0.0f, 0.0f), true);
    if (activeNote != nullptr) {
        if (tab.boundNoteId != activeNote->id) {
            tab.boundNoteId = activeNote->id;
            tab.scratchpadContent = activeNote->content;
            tab.scratchpadContent.resize(32768, '\0');
        }

        ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "%s", activeNote->title.c_str());
        ImGui::SameLine(ImGui::GetWindowWidth() - 340.0f);
        if (ImGui::Button(scratchpadPreviewMarkdown_ ? "Tryb edycji" : "Podglad Markdown", ImVec2(145.0f, 26.0f))) {
            scratchpadPreviewMarkdown_ = !scratchpadPreviewMarkdown_;
        }
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.388f, 0.922f, 1.00f));
        if (ImGui::Button("Przypnij do nakladki", ImVec2(175.0f, 26.0f))) {
            std::string currentText(tab.scratchpadContent.c_str());
            if (!currentText.empty()) {
                clipboardMonitor_.addPinnedTextNote(activeNote->title + ": " + currentText);
            }
        }
        ImGui::PopStyleColor();
        ImGui::Separator();

        if (scratchpadPreviewMarkdown_) {
            ImGui::BeginChild("MarkdownPreviewPane", ImVec2(0.0f, 0.0f), false);
            renderFormattedMarkdownLines(std::string(tab.scratchpadContent.c_str()));
            ImGui::EndChild();
        } else {
            if (ImGui::InputTextMultiline(
                "##ScratchpadEditor",
                tab.scratchpadContent.data(),
                tab.scratchpadContent.size(),
                ImVec2(-1.0f, -1.0f)
            )) {
                activeNote->content = std::string(tab.scratchpadContent.c_str());
                dataStorage_.saveAll();
            }
        }
    }
    ImGui::EndChild();
}

void MainWindow::renderWatchdogModule() {
    ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "RESOURCE WATCHDOG & PROCESS MANAGER");
    ImGui::SameLine(ImGui::GetWindowWidth() - 62.0f);
    if (drawIconButton("##BtnRefreshWatchdog", VectorIconType::ScanRefresh, "Odswiez procesy teraz", 28.0f, false)) {
        resourceWatchdog_.forceRefresh();
    }
    ImGui::Separator();

    // Top telemetry cards: CPU & RAM
    float availW = ImGui::GetContentRegionAvail().x;
    float halfW = (availW - 12.0f) * 0.5f;

    ImGui::BeginChild("CpuTelemetryCard", ImVec2(halfW, 92.0f), true, ImGuiWindowFlags_NoScrollbar);
    double cpuPct = resourceWatchdog_.getTotalCpuPercent();
    ImGui::TextDisabled("OBCIAZENIE PROCESORA (CPU)");
    ImGui::SetWindowFontScale(1.45f);
    ImGui::TextColored(
        cpuPct >= watchdogCpuThreshold_ ? ImVec4(0.937f, 0.267f, 0.267f, 1.0f) : ImVec4(0.220f, 0.741f, 0.973f, 1.0f),
        "%.1f%%",
        cpuPct
    );
    ImGui::SetWindowFontScale(1.0f);
    ImGui::ProgressBar(static_cast<float>(cpuPct / 100.0), ImVec2(-1.0f, 10.0f), "");
    ImGui::EndChild();

    ImGui::SameLine(0.0f, 12.0f);

    ImGui::BeginChild("RamTelemetryCard", ImVec2(halfW, 92.0f), true, ImGuiWindowFlags_NoScrollbar);
    int ramPct = resourceWatchdog_.getRamLoadPercent();
    ImGui::TextDisabled("ZUZYCIE PAMIECI OPERACYJNEJ (RAM)");
    ImGui::SetWindowFontScale(1.45f);
    ImGui::TextColored(
        ramPct >= static_cast<int>(watchdogRamThreshold_) ? ImVec4(0.937f, 0.267f, 0.267f, 1.0f) : ImVec4(0.145f, 0.388f, 0.922f, 1.0f),
        "%d%%  (%.1f / %.1f GB)",
        ramPct,
        resourceWatchdog_.getUsedRamGb(),
        resourceWatchdog_.getTotalRamGb()
    );
    ImGui::SetWindowFontScale(1.0f);
    ImGui::ProgressBar(static_cast<float>(ramPct) / 100.0f, ImVec2(-1.0f, 10.0f), "");
    ImGui::EndChild();

    // Threshold controls & search bar
    ImGui::SetNextItemWidth(220.0f);
    ImGui::InputTextWithHint("##ProcSearch", "Filtruj proces (np. chrome, code)...", processSearchQuery_, sizeof(processSearchQuery_));

    ImGui::SameLine();
    const char* sortLabels[] = { "Sortuj: RAM (malejaco)", "Sortuj: CPU (malejaco)", "Sortuj: Nazwa (A-Z)" };
    ImGui::SetNextItemWidth(190.0f);
    ImGui::Combo("##ProcSort", &processSortMode_, sortLabels, 3);

    ImGui::SameLine();
    ImGui::SetNextItemWidth(125.0f);
    if (ImGui::SliderFloat("Prog CPU %", &watchdogCpuThreshold_, 50.0f, 99.0f, "%.0f%%")) {
        resourceWatchdog_.setThresholds(watchdogRamThreshold_, watchdogCpuThreshold_);
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(125.0f);
    if (ImGui::SliderFloat("Prog RAM %", &watchdogRamThreshold_, 50.0f, 99.0f, "%.0f%%")) {
        resourceWatchdog_.setThresholds(watchdogRamThreshold_, watchdogCpuThreshold_);
    }

    // Alerts log banner (if any threshold exceeded)
    const auto& alerts = resourceWatchdog_.getAlerts();
    if (!alerts.empty()) {
        ImGui::BeginChild("WatchdogAlertsBox", ImVec2(0.0f, 64.0f), true);
        ImGui::TextColored(ImVec4(0.961f, 0.620f, 0.043f, 1.0f), "OSTATNIE ALERTY ZASOBOW (%zu):", alerts.size());
        ImGui::SameLine(ImGui::GetWindowWidth() - 46.0f);
        if (drawIconButton("##ClearWatchdogAlerts", VectorIconType::Trash, "Wyczysc alerty", 22.0f, false)) {
            resourceWatchdog_.clearAlerts();
        }
        if (!alerts.empty()) {
            ImGui::TextWrapped("%s", alerts.front().c_str());
        }
        ImGui::EndChild();
    }

    // Filtered and sorted process list
    std::vector<ProcessMetricEntry> filteredProcs;
    std::string lowerFilter = toLowerUtf8(processSearchQuery_);
    for (const auto& p : resourceWatchdog_.getProcesses()) {
        if (!lowerFilter.empty() && toLowerUtf8(p.name).find(lowerFilter) == std::string::npos) {
            continue;
        }
        filteredProcs.push_back(p);
    }

    if (processSortMode_ == 0) {
        std::sort(filteredProcs.begin(), filteredProcs.end(), [](const ProcessMetricEntry& a, const ProcessMetricEntry& b) {
            return a.memoryMb > b.memoryMb;
        });
    } else if (processSortMode_ == 1) {
        std::sort(filteredProcs.begin(), filteredProcs.end(), [](const ProcessMetricEntry& a, const ProcessMetricEntry& b) {
            return a.cpuPercent > b.cpuPercent;
        });
    } else {
        std::sort(filteredProcs.begin(), filteredProcs.end(), [](const ProcessMetricEntry& a, const ProcessMetricEntry& b) {
            return toLowerUtf8(a.name) < toLowerUtf8(b.name);
        });
    }

    ImGuiTableFlags tableFlags = ImGuiTableFlags_BordersInnerH
        | ImGuiTableFlags_RowBg
        | ImGuiTableFlags_ScrollY
        | ImGuiTableFlags_SizingStretchProp;

    if (ImGui::BeginTable("ProcessWatchdogTable", 6, tableFlags, ImVec2(0.0f, 0.0f))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Proces", ImGuiTableColumnFlags_WidthStretch, 2.4f);
        ImGui::TableSetupColumn("PID", ImGuiTableColumnFlags_WidthFixed, 68.0f);
        ImGui::TableSetupColumn("RAM (MB)", ImGuiTableColumnFlags_WidthFixed, 95.0f);
        ImGui::TableSetupColumn("CPU (%)", ImGuiTableColumnFlags_WidthFixed, 82.0f);
        ImGui::TableSetupColumn("Priorytet", ImGuiTableColumnFlags_WidthFixed, 135.0f);
        ImGui::TableSetupColumn("Akcja", ImGuiTableColumnFlags_WidthFixed, 44.0f);
        ImGui::TableHeadersRow();

        DWORD currentPid = GetCurrentProcessId();
        for (const auto& proc : filteredProcs) {
            ImGui::TableNextRow();
            ImGui::PushID(static_cast<int>(proc.pid));

            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(proc.name.c_str());

            ImGui::TableSetColumnIndex(1);
            ImGui::TextDisabled("%lu", static_cast<unsigned long>(proc.pid));

            ImGui::TableSetColumnIndex(2);
            if (proc.memoryMb >= 1024.0) {
                ImGui::TextColored(ImVec4(0.961f, 0.620f, 0.043f, 1.0f), "%.1f MB", proc.memoryMb);
            } else {
                ImGui::Text("%.1f MB", proc.memoryMb);
            }

            ImGui::TableSetColumnIndex(3);
            if (proc.cpuPercent >= 25.0) {
                ImGui::TextColored(ImVec4(0.937f, 0.267f, 0.267f, 1.0f), "%.1f%%", proc.cpuPercent);
            } else {
                ImGui::Text("%.1f%%", proc.cpuPercent);
            }

            ImGui::TableSetColumnIndex(4);
            const char* prioLabel = ResourceWatchdog::priorityToPolishLabel(proc.priorityClass);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::BeginCombo("##PrioCombo", prioLabel)) {
                if (ImGui::MenuItem("Niski (Idle)", nullptr, proc.priorityClass == IDLE_PRIORITY_CLASS)) {
                    ResourceWatchdog::setProcessPriorityById(proc.pid, IDLE_PRIORITY_CLASS);
                    resourceWatchdog_.forceRefresh();
                }
                if (ImGui::MenuItem("Ponizej normy", nullptr, proc.priorityClass == BELOW_NORMAL_PRIORITY_CLASS)) {
                    ResourceWatchdog::setProcessPriorityById(proc.pid, BELOW_NORMAL_PRIORITY_CLASS);
                    resourceWatchdog_.forceRefresh();
                }
                if (ImGui::MenuItem("Normalny", nullptr, proc.priorityClass == NORMAL_PRIORITY_CLASS)) {
                    ResourceWatchdog::setProcessPriorityById(proc.pid, NORMAL_PRIORITY_CLASS);
                    resourceWatchdog_.forceRefresh();
                }
                if (ImGui::MenuItem("Powyzej normy", nullptr, proc.priorityClass == ABOVE_NORMAL_PRIORITY_CLASS)) {
                    ResourceWatchdog::setProcessPriorityById(proc.pid, ABOVE_NORMAL_PRIORITY_CLASS);
                    resourceWatchdog_.forceRefresh();
                }
                if (ImGui::MenuItem("Wysoki", nullptr, proc.priorityClass == HIGH_PRIORITY_CLASS)) {
                    ResourceWatchdog::setProcessPriorityById(proc.pid, HIGH_PRIORITY_CLASS);
                    resourceWatchdog_.forceRefresh();
                }
                ImGui::EndCombo();
            }

            ImGui::TableSetColumnIndex(5);
            if (proc.pid != currentPid) {
                if (drawIconButton("##KillProcBtn", VectorIconType::CloseCross, "Zakoncz proces", 24.0f, false)) {
                    if (ResourceWatchdog::terminateProcessById(proc.pid)) {
                        resourceWatchdog_.forceRefresh();
                    }
                }
            }

            ImGui::PopID();
        }
        ImGui::EndTable();
    }
}

void MainWindow::renderDeduplicatorModule() {
    ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "SAFE FILE MANAGER & DEDUPLICATOR");
    ImGui::Separator();
    ImGui::TextDisabled("Etap 4 (nastepny krok): Wielowatkowy skaner plikow, haszowanie SHA-256 i bezpieczne usuwanie z 3-cyfrowym potwierdzeniem.");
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
