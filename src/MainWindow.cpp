#include "MainWindow.hpp"
#include "OutboundDragDrop.hpp"
#include <imgui.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>

namespace VesperaDesk {

namespace {

std::string toLowerText(const std::string& input) {
    std::string output;
    output.reserve(input.size());
    for (unsigned char ch : input) {
        output.push_back(static_cast<char>(std::tolower(ch)));
    }
    return output;
}

}

MainWindow::MainWindow(
    HWND windowHandle,
    ClipboardMonitor& clipboardMonitor,
    DatabaseManager& databaseManager,
    AppLauncher& appLauncher
)
    : windowHandle_(windowHandle),
      clipboardMonitor_(clipboardMonitor),
      databaseManager_(databaseManager),
      appLauncher_(appLauncher),
      startupTime_(std::chrono::steady_clock::now()) {
    contextMenuRegistered_ = clipboardMonitor_.isContextMenuRegistered();
    refreshProjectsFromDb();
    refreshNotesFromDb();

    openNewTab(ModuleType::AppDeckAndClock);
    openNewTab(ModuleType::ShelfAndClipboard);
    openNewTab(ModuleType::DevLauncher);
    openNewTab(ModuleType::Scratchpad);

    if (!savedNotes_.empty()) {
        loadNoteIntoTab(tabs_.back(), savedNotes_.front());
    }
    activeTabId_ = tabs_.front().id;
}

void MainWindow::refreshProjectsFromDb() {
    projects_ = databaseManager_.loadProjects();
}

void MainWindow::refreshNotesFromDb() {
    savedNotes_ = databaseManager_.loadNotes();
}

void MainWindow::loadNoteIntoTab(WorkspaceTab& tab, const SavedNote& note) {
    tab.activeNoteId = note.id;
    std::strncpy(tab.noteTitleBuffer, note.title.c_str(), sizeof(tab.noteTitleBuffer) - 1);
    tab.noteTitleBuffer[sizeof(tab.noteTitleBuffer) - 1] = '\0';
    tab.scratchpadContent.assign(32768, '\0');
    std::size_t copyLen = std::min(note.content.size(), tab.scratchpadContent.size() - 1);
    std::memcpy(tab.scratchpadContent.data(), note.content.data(), copyLen);
    tab.notePinnedToOverlay = note.pinnedToOverlay;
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
                case ModuleType::AppDeckAndClock:
                    renderAppDeckAndClockModule();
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
        case ModuleType::AppDeckAndClock: return "Desktop";
        case ModuleType::DevLauncher: return "Projects";
        case ModuleType::Scratchpad: return "Notes";
        case ModuleType::FileDeduplicator: return "Deduplicator";
        case ModuleType::ResourceWatchdog: return "Watchdog";
    }
    return "Tab";
}

VectorIconType MainWindow::getModuleIcon(ModuleType moduleType) const {
    switch (moduleType) {
        case ModuleType::ShelfAndClipboard: return VectorIconType::FolderShelf;
        case ModuleType::AppDeckAndClock: return VectorIconType::AppGridClock;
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
        ? "Initializing DirectX 11 & SQLite Engine..."
        : (progress < 0.75f)
            ? "Indexing Installed Apps & Dev Projects..."
            : "Mounting Multi-Tab Workspace...";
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
        ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "DESKTOP & WORKSPACE");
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
    ModuleType currentModule = (activeTab != nullptr) ? activeTab->moduleType : ModuleType::AppDeckAndClock;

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

    drawNavRow("      Desktop & Clock", ModuleType::AppDeckAndClock);
    drawNavRow("      Drop-Zone Shelf", ModuleType::ShelfAndClipboard);
    drawNavRow("      Dev Launcher", ModuleType::DevLauncher);
    drawNavRow("      Scratchpad Notes", ModuleType::Scratchpad);
    drawNavRow("      Deduplicator", ModuleType::FileDeduplicator);
    drawNavRow("      Watchdog", ModuleType::ResourceWatchdog);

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
        openNewTab(ModuleType::AppDeckAndClock);
    }

    ImGui::EndChild();
}

void MainWindow::renderOverlayView() {
    ImGui::BeginChild("OverlayDropZone", ImVec2(0.0f, 0.0f), true);

    ImGui::Checkbox("Auto-remove after drag out", &removeAfterDragOut_);
    ImGui::Separator();

    bool hasPinnedNotes = false;
    for (const auto& note : savedNotes_) {
        if (note.pinnedToOverlay) {
            hasPinnedNotes = true;
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.220f, 0.741f, 0.973f, 1.00f));
            ImGui::BeginChild(("PinnedNoteOverlay_" + std::to_string(note.id)).c_str(), ImVec2(0.0f, 74.0f), true);
            ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "%s", note.title.c_str());
            ImGui::TextWrapped("%s", note.content.c_str());
            ImGui::EndChild();
            ImGui::PopStyleColor();
        }
    }
    if (hasPinnedNotes) {
        ImGui::Separator();
    }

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

void MainWindow::renderAppDeckAndClockModule() {
    std::time_t now = std::time(nullptr);
    std::tm localTime{};
    localtime_s(&localTime, &now);

    char timeBuffer[32] = {};
    std::strftime(timeBuffer, sizeof(timeBuffer), "%H:%M:%S", &localTime);

    char dateBuffer[64] = {};
    std::strftime(dateBuffer, sizeof(dateBuffer), "%A, %d.%m.%Y", &localTime);

    ImGui::BeginChild("DesktopClockHeader", ImVec2(0.0f, 88.0f), true);
    ImGui::SetWindowFontScale(2.15f);
    ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "%s", timeBuffer);
    ImGui::SetWindowFontScale(1.0f);
    ImGui::TextDisabled("%s", dateBuffer);

    ImGui::SameLine(ImGui::GetWindowWidth() - 430.0f);
    ImGui::SetCursorPosY(24.0f);
    ImGui::SetNextItemWidth(250.0f);
    ImGui::InputTextWithHint("##SearchApps", "Szukaj aplikacji...", appSearchBuffer_, sizeof(appSearchBuffer_));

    ImGui::SameLine();
    if (ImGui::Button("Skanuj PC", ImVec2(95.0f, 28.0f))) {
        appLauncher_.scanInstalledApplications();
    }

    ImGui::SameLine();
    if (ImGui::Button("+ Dodaj", ImVec2(65.0f, 28.0f))) {
        ImGui::OpenPopup("AddDesktopAppModal");
    }
    ImGui::EndChild();

    if (ImGui::BeginPopupModal("AddDesktopAppModal", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "DODAJ WLASNA APLIKACJE DO PULPITU");
        ImGui::Separator();

        ImGui::InputText("Nazwa aplikacji", newAppNameBuffer_, sizeof(newAppNameBuffer_));
        ImGui::InputText("Sciezka (.exe / .lnk)", newAppPathBuffer_, sizeof(newAppPathBuffer_));
        ImGui::SameLine();
        if (ImGui::Button("Przegladaj...")) {
            std::filesystem::path chosen = AppLauncher::browseForExecutableOrShortcut(windowHandle_);
            if (!chosen.empty()) {
                auto u8Path = chosen.u8string();
                std::strncpy(newAppPathBuffer_, reinterpret_cast<const char*>(u8Path.data()), sizeof(newAppPathBuffer_) - 1);
                if (newAppNameBuffer_[0] == '\0') {
                    auto u8Stem = chosen.stem().u8string();
                    std::strncpy(newAppNameBuffer_, reinterpret_cast<const char*>(u8Stem.data()), sizeof(newAppNameBuffer_) - 1);
                }
            }
        }
        ImGui::InputText("Kategoria (puste = auto)", newAppCategoryBuffer_, sizeof(newAppCategoryBuffer_));
        ImGui::InputText("Kolekcja", newAppCollectionBuffer_, sizeof(newAppCollectionBuffer_));

        ImGui::Separator();
        if (ImGui::Button("Zapisz na pulpicie", ImVec2(150.0f, 30.0f))) {
            if (newAppPathBuffer_[0] != '\0') {
                std::filesystem::path appPath(reinterpret_cast<const char8_t*>(newAppPathBuffer_));
                appLauncher_.addManualApplication(newAppNameBuffer_, appPath, newAppCategoryBuffer_, newAppCollectionBuffer_);
                newAppNameBuffer_[0] = '\0';
                newAppPathBuffer_[0] = '\0';
                newAppCategoryBuffer_[0] = '\0';
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Anuluj", ImVec2(100.0f, 30.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    if (ImGui::BeginPopupModal("EditAppCollectionModal", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "PRZYPISZ KATEGORIE I KOLEKCJE");
        ImGui::Separator();
        ImGui::InputText("Kategoria", editAppCategoryBuffer_, sizeof(editAppCategoryBuffer_));
        ImGui::InputText("Kolekcja", editAppCollectionBuffer_, sizeof(editAppCollectionBuffer_));
        ImGui::Separator();
        if (ImGui::Button("Zapisz zmiany", ImVec2(130.0f, 28.0f))) {
            appLauncher_.updateAppMetadata(editingAppId_, editAppCategoryBuffer_, editAppCollectionBuffer_);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Zamknij", ImVec2(90.0f, 28.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::Spacing();
    ImGui::TextDisabled("KATEGORIE:");
    ImGui::SameLine();
    for (const auto& category : appLauncher_.getAvailableCategories()) {
        bool isSelected = (selectedAppCategory_ == category);
        if (isSelected) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.388f, 0.922f, 1.00f));
        }
        if (ImGui::Button((category + "##CatFilter").c_str())) {
            selectedAppCategory_ = category;
        }
        if (isSelected) {
            ImGui::PopStyleColor();
        }
        ImGui::SameLine();
    }
    ImGui::NewLine();

    ImGui::TextDisabled("KOLEKCJE:");
    ImGui::SameLine();
    for (const auto& collection : appLauncher_.getAvailableCollections()) {
        bool isSelected = (selectedAppCollection_ == collection);
        if (isSelected) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.388f, 0.922f, 1.00f));
        }
        if (ImGui::Button((collection + "##ColFilter").c_str())) {
            selectedAppCollection_ = collection;
        }
        if (isSelected) {
            ImGui::PopStyleColor();
        }
        ImGui::SameLine();
    }
    ImGui::NewLine();
    ImGui::Separator();

    std::string searchLower = toLowerText(appSearchBuffer_);
    const auto& allApps = appLauncher_.getApps();

    std::vector<const DesktopAppEntry*> filteredApps;
    for (const auto& app : allApps) {
        if (selectedAppCategory_ != "Wszystkie" && app.category != selectedAppCategory_) {
            continue;
        }
        if (selectedAppCollection_ != "Wszystkie" && app.collectionName != selectedAppCollection_) {
            continue;
        }
        if (!searchLower.empty()) {
            std::string nameLower = toLowerText(app.name);
            std::string catLower = toLowerText(app.category);
            std::string colLower = toLowerText(app.collectionName);
            if (nameLower.find(searchLower) == std::string::npos
                && catLower.find(searchLower) == std::string::npos
                && colLower.find(searchLower) == std::string::npos) {
                continue;
            }
        }
        filteredApps.push_back(&app);
    }

    ImGui::BeginChild("AppsGridScroll", ImVec2(0.0f, 0.0f), false);

    float availWidth = ImGui::GetContentRegionAvail().x;
    int columns = std::max(1, static_cast<int>(availWidth / 155.0f));
    float tileWidth = (availWidth - (columns - 1) * 10.0f) / static_cast<float>(columns);

    int colIndex = 0;
    std::int64_t pendingDeleteAppId = 0;
    bool openEditModal = false;

    for (const DesktopAppEntry* appPtr : filteredApps) {
        const DesktopAppEntry& app = *appPtr;
        if (colIndex % columns != 0) {
            ImGui::SameLine();
        }

        ImGui::PushID(static_cast<int>(app.id));
        ImGui::BeginChild("AppTile", ImVec2(tileWidth, 134.0f), true);

        ID3D11ShaderResourceView* iconSrv = appLauncher_.getOrLoadIconTexture(app.executablePath);
        float iconSize = 42.0f;
        ImGui::SetCursorPosX((tileWidth - iconSize) * 0.5f);
        if (iconSrv != nullptr) {
            ImGui::Image(reinterpret_cast<ImTextureID>(iconSrv), ImVec2(iconSize, iconSize));
        } else {
            ImVec2 fallbackPos = ImGui::GetCursorScreenPos();
            VectorIcons::drawIcon(ImGui::GetWindowDrawList(), VectorIconType::AppGridClock, fallbackPos, iconSize, IM_COL32(226, 232, 240, 255));
            ImGui::Dummy(ImVec2(iconSize, iconSize));
        }

        if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            appLauncher_.launchApplication(app.executablePath);
        }

        ImGui::TextUnformatted(app.name.c_str());
        ImGui::TextDisabled("%s", app.category.c_str());

        if (ImGui::Button("Uruchom", ImVec2(tileWidth - 78.0f, 24.0f))) {
            appLauncher_.launchApplication(app.executablePath);
        }
        ImGui::SameLine();
        if (drawIconButton("##AppColEdit", VectorIconType::PlusAdd, "Kategoria / Kolekcja", 24.0f, false)) {
            editingAppId_ = app.id;
            std::strncpy(editAppCategoryBuffer_, app.category.c_str(), sizeof(editAppCategoryBuffer_) - 1);
            std::strncpy(editAppCollectionBuffer_, app.collectionName.c_str(), sizeof(editAppCollectionBuffer_) - 1);
            openEditModal = true;
        }
        ImGui::SameLine();
        if (drawIconButton("##AppRemove", VectorIconType::Trash, "Usun z listy", 24.0f, false)) {
            pendingDeleteAppId = app.id;
        }

        ImGui::EndChild();
        ImGui::PopID();
        ++colIndex;
    }

    ImGui::EndChild();

    if (openEditModal) {
        ImGui::OpenPopup("EditAppCollectionModal");
    }
    if (pendingDeleteAppId != 0) {
        appLauncher_.removeApplication(pendingDeleteAppId);
    }
}

void MainWindow::renderDevLauncherModule() {
    ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "DEV LAUNCHER & PROJECT WORKSPACES");
    ImGui::SameLine(ImGui::GetWindowWidth() - 180.0f);
    if (ImGui::Button("+ Nowy Projekt", ImVec2(150.0f, 28.0f))) {
        ImGui::OpenPopup("CreateDevProjectModal");
    }
    ImGui::Separator();

    if (ImGui::BeginPopupModal("CreateDevProjectModal", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "DODAJ PROJEKT PROGRAMISTYCZNY");
        ImGui::Separator();

        ImGui::InputText("Nazwa projektu", newProjectName_, sizeof(newProjectName_));
        ImGui::InputText("Opis", newProjectDesc_, sizeof(newProjectDesc_));
        ImGui::InputText("Tagi", newProjectTags_, sizeof(newProjectTags_));
        ImGui::InputText("Folder lokalny", newProjectPath_, sizeof(newProjectPath_));
        ImGui::SameLine();
        if (ImGui::Button("Folder...")) {
            std::filesystem::path folder = AppLauncher::browseForFolder(windowHandle_);
            if (!folder.empty()) {
                auto u8Folder = folder.u8string();
                std::strncpy(newProjectPath_, reinterpret_cast<const char*>(u8Folder.data()), sizeof(newProjectPath_) - 1);
            }
        }
        ImGui::InputText("URL Repozytorium", newProjectRepo_, sizeof(newProjectRepo_));

        ImGui::Separator();
        if (ImGui::Button("Utworz karte projektu", ImVec2(170.0f, 30.0f))) {
            if (newProjectName_[0] != '\0') {
                DevProject proj;
                proj.name = newProjectName_;
                proj.description = newProjectDesc_;
                proj.tags = newProjectTags_;
                proj.status = "ACTIVE";
                proj.localPath = newProjectPath_;
                proj.repoUrl = newProjectRepo_;

                databaseManager_.insertProject(proj);
                refreshProjectsFromDb();

                newProjectName_[0] = '\0';
                newProjectDesc_[0] = '\0';
                newProjectPath_[0] = '\0';
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Anuluj", ImVec2(100.0f, 30.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    if (projects_.empty()) {
        ImGui::BeginChild("EmptyProjectsCard", ImVec2(0.0f, 130.0f), true);
        ImGui::SetCursorPosY(50.0f);
        ImGui::TextDisabled("    Brak zapisanych projektow. Kliknij '+ Nowy Projekt', aby przypisac folder lokalny oraz repozytorium GitHub.");
        ImGui::EndChild();
        return;
    }

    float availWidth = ImGui::GetContentRegionAvail().x;
    int columns = std::max(1, static_cast<int>(availWidth / 340.0f));
    float cardWidth = (availWidth - (columns - 1) * 12.0f) / static_cast<float>(columns);

    int index = 0;
    std::int64_t pendingDeleteProjectId = 0;

    for (const auto& proj : projects_) {
        if (index % columns != 0) {
            ImGui::SameLine();
        }

        ImGui::PushID(static_cast<int>(proj.id));
        ImGui::BeginChild("DevProjectCard", ImVec2(cardWidth, 178.0f), true);

        ImGui::TextColored(ImVec4(0.941f, 0.957f, 0.984f, 1.0f), "%s", proj.name.c_str());
        ImGui::SameLine(cardWidth - 82.0f);
        ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "[%s]", proj.status.c_str());

        ImGui::TextWrapped("%s", proj.description.c_str());
        ImGui::TextColored(ImVec4(0.518f, 0.580f, 0.678f, 1.0f), "Tags: %s", proj.tags.c_str());
        ImGui::TextDisabled("%s", proj.localPath.c_str());

        ImGui::SetCursorPosY(134.0f);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.388f, 0.922f, 1.00f));
        if (ImGui::Button("Launch Workspace (VS Code + Repo)", ImVec2(cardWidth - 56.0f, 30.0f))) {
            appLauncher_.launchDevWorkspace(proj);
        }
        ImGui::PopStyleColor();

        ImGui::SameLine();
        if (drawIconButton("##DelProj", VectorIconType::Trash, "Usun projekt", 30.0f, false)) {
            pendingDeleteProjectId = proj.id;
        }

        ImGui::EndChild();
        ImGui::PopID();
        ++index;
    }

    if (pendingDeleteProjectId != 0) {
        databaseManager_.deleteProject(pendingDeleteProjectId);
        refreshProjectsFromDb();
    }
}

void MainWindow::renderScratchpadModule(WorkspaceTab& tab) {
    ImGui::BeginChild("NotesSidebar", ImVec2(240.0f, 0.0f), true);
    if (ImGui::Button("+ Nowa Notatka", ImVec2(-1.0f, 30.0f))) {
        tab.activeNoteId = 0;
        std::strcpy(tab.noteTitleBuffer, "Nowa notatka");
        std::fill(tab.scratchpadContent.begin(), tab.scratchpadContent.end(), '\0');
        tab.notePinnedToOverlay = false;
    }
    ImGui::Separator();

    std::int64_t pendingDeleteNoteId = 0;
    for (const auto& note : savedNotes_) {
        ImGui::PushID(static_cast<int>(note.id));
        bool selected = (tab.activeNoteId == note.id);
        if (selected) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.388f, 0.922f, 1.00f));
        }
        if (ImGui::Button(note.title.c_str(), ImVec2(175.0f, 28.0f))) {
            loadNoteIntoTab(tab, note);
        }
        if (selected) {
            ImGui::PopStyleColor();
        }
        ImGui::SameLine();
        if (drawIconButton("##DelNote", VectorIconType::Trash, "Usun notatke", 28.0f, false)) {
            pendingDeleteNoteId = note.id;
        }
        ImGui::PopID();
    }

    if (pendingDeleteNoteId != 0) {
        databaseManager_.deleteNote(pendingDeleteNoteId);
        if (tab.activeNoteId == pendingDeleteNoteId) {
            tab.activeNoteId = 0;
        }
        refreshNotesFromDb();
    }
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("NoteEditorPane", ImVec2(0.0f, 0.0f), false);
    ImGui::SetNextItemWidth(260.0f);
    ImGui::InputText("##NoteTitle", tab.noteTitleBuffer, sizeof(tab.noteTitleBuffer));

    ImGui::SameLine();
    ImGui::Checkbox("Przypnij do Overlay", &tab.notePinnedToOverlay);

    ImGui::SameLine();
    ImGui::Checkbox("Podglad Markdown", &tab.markdownPreviewMode);

    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.388f, 0.922f, 1.00f));
    if (ImGui::Button("Zapisz w SQLite", ImVec2(130.0f, 28.0f))) {
        SavedNote toSave;
        toSave.id = tab.activeNoteId;
        toSave.title = (tab.noteTitleBuffer[0] != '\0') ? tab.noteTitleBuffer : "Bez tytulu";
        toSave.content = tab.scratchpadContent.c_str();
        toSave.pinnedToOverlay = tab.notePinnedToOverlay;
        tab.activeNoteId = databaseManager_.saveNote(toSave);
        refreshNotesFromDb();
    }
    ImGui::PopStyleColor();

    ImGui::Separator();

    if (tab.markdownPreviewMode) {
        ImGui::BeginChild("MarkdownPreviewBox", ImVec2(0.0f, 0.0f), true);
        std::string text = tab.scratchpadContent.c_str();
        std::size_t lineStart = 0;
        while (lineStart <= text.size()) {
            std::size_t lineEnd = text.find('\n', lineStart);
            std::string line = (lineEnd == std::string::npos)
                ? text.substr(lineStart)
                : text.substr(lineStart, lineEnd - lineStart);

            if (line.rfind("# ", 0) == 0) {
                ImGui::SetWindowFontScale(1.45f);
                ImGui::TextColored(ImVec4(0.220f, 0.741f, 0.973f, 1.0f), "%s", line.substr(2).c_str());
                ImGui::SetWindowFontScale(1.0f);
                ImGui::Separator();
            } else if (line.rfind("## ", 0) == 0) {
                ImGui::SetWindowFontScale(1.22f);
                ImGui::TextColored(ImVec4(0.580f, 0.765f, 0.992f, 1.0f), "%s", line.substr(3).c_str());
                ImGui::SetWindowFontScale(1.0f);
            } else if (line.rfind("- ", 0) == 0 || line.rfind("* ", 0) == 0) {
                ImGui::Bullet();
                ImGui::TextWrapped("%s", line.substr(2).c_str());
            } else {
                ImGui::TextWrapped("%s", line.c_str());
            }

            if (lineEnd == std::string::npos) {
                break;
            }
            lineStart = lineEnd + 1;
        }
        ImGui::EndChild();
    } else {
        ImGui::InputTextMultiline(
            "##ScratchpadEditor",
            tab.scratchpadContent.data(),
            tab.scratchpadContent.size(),
            ImVec2(-1.0f, -1.0f)
        );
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