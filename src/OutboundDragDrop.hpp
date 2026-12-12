#pragma once

#include <filesystem>

namespace VesperaDesk {

class OutboundDragDrop {
public:
    static bool beginFileDragOut(const std::filesystem::path& filePath);
};

}
