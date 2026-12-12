#pragma once

#include <imgui.h>
#include <string>

namespace VesperaDesk {

enum class VectorIconType {
    BrandLogo,
    FileDocument,
    TextSnippet,
    Pin,
    Copy,
    Trash,
    SaveDisk,
    OverlayWindow,
    FullscreenExpand,
    MinimizeDash,
    CloseCross,
    PlusAdd,
    FolderShelf,
    Deduplicator,
    WatchdogPulse,
    DevCode,
    ScratchpadNote,
    AppGrid,
    ClockTime,
    SearchGlass,
    RocketLaunch,
    ExternalLink,
    CollectionFolder,
    ScanRefresh,
    ImportFile,
    EditPencil,
    ImagePicture
};

class VectorIcons {
public:
    static void drawIcon(
        ImDrawList* drawList,
        VectorIconType type,
        ImVec2 topLeft,
        float size,
        ImU32 primaryColor,
        ImU32 accentColor = IM_COL32(56, 189, 248, 255)
    );

    static void drawFileBadgeIcon(
        ImDrawList* drawList,
        const std::string& extensionLabel,
        ImVec2 topLeft,
        float size
    );
};

}
