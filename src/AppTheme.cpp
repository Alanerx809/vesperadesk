#include "AppTheme.hpp"
#include <imgui.h>
#include <filesystem>

namespace VesperaDesk {

void AppTheme::loadSystemFonts(float dpiScale) {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();

    ImFontConfig fontConfig;
    fontConfig.OversampleH = 4;
    fontConfig.OversampleV = 3;
    fontConfig.PixelSnapH = true;

    static const ImWchar polishGlyphRanges[] = {
        0x0020, 0x00FF,
        0x0100, 0x017F,
        0x2010, 0x205E,
        0,
    };

    float scaledFontSize = 16.0f * dpiScale;
    const std::filesystem::path segoePath = "C:\\Windows\\Fonts\\segoeui.ttf";
    if (std::filesystem::exists(segoePath)) {
        io.Fonts->AddFontFromFileTTF(segoePath.string().c_str(), scaledFontSize, &fontConfig, polishGlyphRanges);
    } else {
        io.Fonts->AddFontDefault();
    }
}

void AppTheme::applyMinimalistDarkBlue() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 8.0f;
    style.ChildRounding = 8.0f;
    style.FrameRounding = 6.0f;
    style.PopupRounding = 6.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding = 5.0f;
    style.TabRounding = 6.0f;

    style.WindowBorderSize = 1.0f;
    style.ChildBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.PopupBorderSize = 1.0f;

    style.WindowPadding = ImVec2(14.0f, 12.0f);
    style.FramePadding = ImVec2(10.0f, 6.0f);
    style.ItemSpacing = ImVec2(10.0f, 8.0f);
    style.ScrollbarSize = 9.0f;

    ImVec4 deepBlack = ImVec4(0.039f, 0.047f, 0.059f, 1.00f);
    ImVec4 panelBg = ImVec4(0.063f, 0.075f, 0.102f, 1.00f);
    ImVec4 cardBg = ImVec4(0.082f, 0.098f, 0.133f, 1.00f);
    ImVec4 surfaceHover = ImVec4(0.114f, 0.141f, 0.196f, 1.00f);
    ImVec4 steelBorder = ImVec4(0.153f, 0.188f, 0.255f, 1.00f);
    ImVec4 cobaltBlue = ImVec4(0.145f, 0.388f, 0.922f, 1.00f);
    ImVec4 electricBlue = ImVec4(0.220f, 0.741f, 0.973f, 1.00f);
    ImVec4 primaryText = ImVec4(0.941f, 0.957f, 0.984f, 1.00f);
    ImVec4 mutedText = ImVec4(0.518f, 0.580f, 0.678f, 1.00f);

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text] = primaryText;
    colors[ImGuiCol_TextDisabled] = mutedText;
    colors[ImGuiCol_WindowBg] = deepBlack;
    colors[ImGuiCol_ChildBg] = panelBg;
    colors[ImGuiCol_PopupBg] = cardBg;
    colors[ImGuiCol_Border] = steelBorder;
    colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

    colors[ImGuiCol_FrameBg] = cardBg;
    colors[ImGuiCol_FrameBgHovered] = surfaceHover;
    colors[ImGuiCol_FrameBgActive] = surfaceHover;

    colors[ImGuiCol_TitleBg] = deepBlack;
    colors[ImGuiCol_TitleBgActive] = panelBg;
    colors[ImGuiCol_TitleBgCollapsed] = deepBlack;

    colors[ImGuiCol_Button] = cardBg;
    colors[ImGuiCol_ButtonHovered] = cobaltBlue;
    colors[ImGuiCol_ButtonActive] = electricBlue;

    colors[ImGuiCol_Header] = cardBg;
    colors[ImGuiCol_HeaderHovered] = surfaceHover;
    colors[ImGuiCol_HeaderActive] = cobaltBlue;

    colors[ImGuiCol_ScrollbarBg] = deepBlack;
    colors[ImGuiCol_ScrollbarGrab] = steelBorder;
    colors[ImGuiCol_ScrollbarGrabHovered] = cobaltBlue;
    colors[ImGuiCol_ScrollbarGrabActive] = electricBlue;

    colors[ImGuiCol_CheckMark] = electricBlue;
    colors[ImGuiCol_SliderGrab] = cobaltBlue;
    colors[ImGuiCol_SliderGrabActive] = electricBlue;
    colors[ImGuiCol_Separator] = steelBorder;
    colors[ImGuiCol_SeparatorHovered] = electricBlue;
    colors[ImGuiCol_SeparatorActive] = electricBlue;
}

}
