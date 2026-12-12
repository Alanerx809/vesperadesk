#include "VectorIcons.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace VesperaDesk {

void VectorIcons::drawIcon(
    ImDrawList* drawList,
    VectorIconType type,
    ImVec2 topLeft,
    float size,
    ImU32 primaryColor,
    ImU32 accentColor
) {
    float x = topLeft.x;
    float y = topLeft.y;
    float s = size;
    float stroke = std::max(1.5f, s * 0.085f);

    switch (type) {
        case VectorIconType::BrandLogo: {
            drawList->AddRectFilled(
                ImVec2(x + s * 0.08f, y + s * 0.12f),
                ImVec2(x + s * 0.68f, y + s * 0.72f),
                IM_COL32(37, 99, 235, 255),
                s * 0.14f
            );
            drawList->AddRect(
                ImVec2(x + s * 0.28f, y + s * 0.28f),
                ImVec2(x + s * 0.90f, y + s * 0.90f),
                accentColor,
                s * 0.14f,
                0,
                stroke * 1.15f
            );
            break;
        }

        case VectorIconType::FileDocument: {
            float fold = s * 0.26f;
            ImVec2 p1(x + s * 0.20f, y + s * 0.10f);
            ImVec2 p2(x + s * 0.80f - fold, y + s * 0.10f);
            ImVec2 p3(x + s * 0.80f, y + s * 0.10f + fold);
            ImVec2 p4(x + s * 0.80f, y + s * 0.90f);
            ImVec2 p5(x + s * 0.20f, y + s * 0.90f);
            ImVec2 outline[5] = { p1, p2, p3, p4, p5 };
            drawList->AddPolyline(outline, 5, primaryColor, ImDrawFlags_Closed, stroke);
            drawList->AddLine(p2, ImVec2(p2.x, p3.y), accentColor, stroke);
            drawList->AddLine(ImVec2(p2.x, p3.y), p3, accentColor, stroke);
            break;
        }

        case VectorIconType::TextSnippet: {
            drawList->AddRect(
                ImVec2(x + s * 0.14f, y + s * 0.16f),
                ImVec2(x + s * 0.86f, y + s * 0.84f),
                primaryColor,
                s * 0.12f,
                0,
                stroke
            );
            drawList->AddLine(ImVec2(x + s * 0.28f, y + s * 0.36f), ImVec2(x + s * 0.72f, y + s * 0.36f), accentColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.28f, y + s * 0.52f), ImVec2(x + s * 0.68f, y + s * 0.52f), primaryColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.28f, y + s * 0.68f), ImVec2(x + s * 0.54f, y + s * 0.68f), primaryColor, stroke);
            break;
        }

        case VectorIconType::Pin: {
            ImVec2 center(x + s * 0.50f, y + s * 0.36f);
            drawList->AddCircle(center, s * 0.20f, primaryColor, 16, stroke);
            drawList->AddLine(ImVec2(x + s * 0.50f, y + s * 0.56f), ImVec2(x + s * 0.50f, y + s * 0.88f), accentColor, stroke);
            break;
        }

        case VectorIconType::Copy: {
            drawList->AddRect(
                ImVec2(x + s * 0.32f, y + s * 0.16f),
                ImVec2(x + s * 0.84f, y + s * 0.68f),
                accentColor,
                s * 0.10f,
                0,
                stroke
            );
            drawList->AddRect(
                ImVec2(x + s * 0.16f, y + s * 0.32f),
                ImVec2(x + s * 0.68f, y + s * 0.84f),
                primaryColor,
                s * 0.10f,
                0,
                stroke
            );
            break;
        }

        case VectorIconType::Trash: {
            drawList->AddLine(ImVec2(x + s * 0.20f, y + s * 0.26f), ImVec2(x + s * 0.80f, y + s * 0.26f), primaryColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.38f, y + s * 0.16f), ImVec2(x + s * 0.62f, y + s * 0.16f), accentColor, stroke);
            drawList->AddRect(
                ImVec2(x + s * 0.26f, y + s * 0.26f),
                ImVec2(x + s * 0.74f, y + s * 0.86f),
                primaryColor,
                s * 0.08f,
                0,
                stroke
            );
            drawList->AddLine(ImVec2(x + s * 0.42f, y + s * 0.40f), ImVec2(x + s * 0.42f, y + s * 0.72f), primaryColor, stroke * 0.9f);
            drawList->AddLine(ImVec2(x + s * 0.58f, y + s * 0.40f), ImVec2(x + s * 0.58f, y + s * 0.72f), primaryColor, stroke * 0.9f);
            break;
        }

        case VectorIconType::SaveDisk: {
            drawList->AddRect(
                ImVec2(x + s * 0.16f, y + s * 0.16f),
                ImVec2(x + s * 0.84f, y + s * 0.84f),
                primaryColor,
                s * 0.10f,
                0,
                stroke
            );
            drawList->AddRect(
                ImVec2(x + s * 0.30f, y + s * 0.16f),
                ImVec2(x + s * 0.66f, y + s * 0.40f),
                accentColor,
                0.0f,
                0,
                stroke * 0.9f
            );
            drawList->AddRect(
                ImVec2(x + s * 0.28f, y + s * 0.54f),
                ImVec2(x + s * 0.72f, y + s * 0.84f),
                primaryColor,
                0.0f,
                0,
                stroke * 0.9f
            );
            break;
        }

        case VectorIconType::OverlayWindow: {
            drawList->AddRect(
                ImVec2(x + s * 0.14f, y + s * 0.20f),
                ImVec2(x + s * 0.72f, y + s * 0.76f),
                primaryColor,
                s * 0.10f,
                0,
                stroke
            );
            drawList->AddRectFilled(
                ImVec2(x + s * 0.44f, y + s * 0.44f),
                ImVec2(x + s * 0.88f, y + s * 0.84f),
                accentColor,
                s * 0.10f
            );
            break;
        }

        case VectorIconType::FullscreenExpand: {
            float arm = s * 0.24f;
            drawList->AddLine(ImVec2(x + s * 0.18f, y + s * 0.18f), ImVec2(x + s * 0.18f + arm, y + s * 0.18f), primaryColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.18f, y + s * 0.18f), ImVec2(x + s * 0.18f, y + s * 0.18f + arm), primaryColor, stroke);

            drawList->AddLine(ImVec2(x + s * 0.82f, y + s * 0.18f), ImVec2(x + s * 0.82f - arm, y + s * 0.18f), accentColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.82f, y + s * 0.18f), ImVec2(x + s * 0.82f, y + s * 0.18f + arm), accentColor, stroke);

            drawList->AddLine(ImVec2(x + s * 0.18f, y + s * 0.82f), ImVec2(x + s * 0.18f + arm, y + s * 0.82f), accentColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.18f, y + s * 0.82f), ImVec2(x + s * 0.18f, y + s * 0.82f - arm), accentColor, stroke);

            drawList->AddLine(ImVec2(x + s * 0.82f, y + s * 0.82f), ImVec2(x + s * 0.82f - arm, y + s * 0.82f), primaryColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.82f, y + s * 0.82f), ImVec2(x + s * 0.82f, y + s * 0.82f - arm), primaryColor, stroke);
            break;
        }

        case VectorIconType::MinimizeDash: {
            drawList->AddLine(ImVec2(x + s * 0.22f, y + s * 0.56f), ImVec2(x + s * 0.78f, y + s * 0.56f), primaryColor, stroke);
            break;
        }

        case VectorIconType::CloseCross: {
            drawList->AddLine(ImVec2(x + s * 0.24f, y + s * 0.24f), ImVec2(x + s * 0.76f, y + s * 0.76f), primaryColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.76f, y + s * 0.24f), ImVec2(x + s * 0.24f, y + s * 0.76f), primaryColor, stroke);
            break;
        }

        case VectorIconType::PlusAdd: {
            drawList->AddLine(ImVec2(x + s * 0.50f, y + s * 0.22f), ImVec2(x + s * 0.50f, y + s * 0.78f), accentColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.22f, y + s * 0.50f), ImVec2(x + s * 0.78f, y + s * 0.50f), accentColor, stroke);
            break;
        }

        case VectorIconType::FolderShelf: {
            drawList->AddRect(
                ImVec2(x + s * 0.14f, y + s * 0.28f),
                ImVec2(x + s * 0.86f, y + s * 0.82f),
                primaryColor,
                s * 0.10f,
                0,
                stroke
            );
            drawList->AddLine(ImVec2(x + s * 0.14f, y + s * 0.44f), ImVec2(x + s * 0.86f, y + s * 0.44f), accentColor, stroke);
            break;
        }

        case VectorIconType::Deduplicator: {
            drawList->AddCircle(ImVec2(x + s * 0.42f, y + s * 0.42f), s * 0.22f, primaryColor, 18, stroke);
            drawList->AddCircle(ImVec2(x + s * 0.60f, y + s * 0.58f), s * 0.22f, accentColor, 18, stroke);
            break;
        }

        case VectorIconType::WatchdogPulse: {
            ImVec2 pts[5] = {
                ImVec2(x + s * 0.12f, y + s * 0.54f),
                ImVec2(x + s * 0.32f, y + s * 0.54f),
                ImVec2(x + s * 0.44f, y + s * 0.24f),
                ImVec2(x + s * 0.58f, y + s * 0.78f),
                ImVec2(x + s * 0.88f, y + s * 0.50f)
            };
            drawList->AddPolyline(pts, 5, accentColor, 0, stroke);
            break;
        }

        case VectorIconType::DevCode: {
            drawList->AddLine(ImVec2(x + s * 0.36f, y + s * 0.26f), ImVec2(x + s * 0.16f, y + s * 0.50f), primaryColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.16f, y + s * 0.50f), ImVec2(x + s * 0.36f, y + s * 0.74f), primaryColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.64f, y + s * 0.26f), ImVec2(x + s * 0.84f, y + s * 0.50f), accentColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.84f, y + s * 0.50f), ImVec2(x + s * 0.64f, y + s * 0.74f), accentColor, stroke);
            break;
        }

        case VectorIconType::ScratchpadNote: {
            drawList->AddRect(
                ImVec2(x + s * 0.18f, y + s * 0.14f),
                ImVec2(x + s * 0.82f, y + s * 0.86f),
                primaryColor,
                s * 0.10f,
                0,
                stroke
            );
            drawList->AddLine(ImVec2(x + s * 0.32f, y + s * 0.36f), ImVec2(x + s * 0.68f, y + s * 0.36f), accentColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.32f, y + s * 0.54f), ImVec2(x + s * 0.60f, y + s * 0.54f), primaryColor, stroke);
            break;
        }

        case VectorIconType::AppGrid: {
            float cell = s * 0.28f;
            drawList->AddRect(ImVec2(x + s * 0.16f, y + s * 0.16f), ImVec2(x + s * 0.16f + cell, y + s * 0.16f + cell), primaryColor, s * 0.06f, 0, stroke);
            drawList->AddRect(ImVec2(x + s * 0.56f, y + s * 0.16f), ImVec2(x + s * 0.56f + cell, y + s * 0.16f + cell), accentColor, s * 0.06f, 0, stroke);
            drawList->AddRect(ImVec2(x + s * 0.16f, y + s * 0.56f), ImVec2(x + s * 0.16f + cell, y + s * 0.56f + cell), accentColor, s * 0.06f, 0, stroke);
            drawList->AddRect(ImVec2(x + s * 0.56f, y + s * 0.56f), ImVec2(x + s * 0.56f + cell, y + s * 0.56f + cell), primaryColor, s * 0.06f, 0, stroke);
            break;
        }

        case VectorIconType::ClockTime: {
            ImVec2 center(x + s * 0.50f, y + s * 0.50f);
            drawList->AddCircle(center, s * 0.36f, primaryColor, 24, stroke);
            drawList->AddLine(center, ImVec2(center.x, y + s * 0.28f), accentColor, stroke);
            drawList->AddLine(center, ImVec2(x + s * 0.68f, center.y), accentColor, stroke);
            break;
        }

        case VectorIconType::SearchGlass: {
            ImVec2 center(x + s * 0.44f, y + s * 0.44f);
            drawList->AddCircle(center, s * 0.26f, primaryColor, 20, stroke);
            drawList->AddLine(ImVec2(x + s * 0.63f, y + s * 0.63f), ImVec2(x + s * 0.84f, y + s * 0.84f), accentColor, stroke * 1.1f);
            break;
        }

        case VectorIconType::RocketLaunch: {
            ImVec2 pts[3] = {
                ImVec2(x + s * 0.28f, y + s * 0.20f),
                ImVec2(x + s * 0.82f, y + s * 0.50f),
                ImVec2(x + s * 0.28f, y + s * 0.80f)
            };
            drawList->AddTriangleFilled(pts[0], pts[1], pts[2], primaryColor);
            break;
        }

        case VectorIconType::ExternalLink: {
            drawList->AddRect(ImVec2(x + s * 0.18f, y + s * 0.30f), ImVec2(x + s * 0.70f, y + s * 0.82f), primaryColor, s * 0.08f, 0, stroke);
            drawList->AddLine(ImVec2(x + s * 0.48f, y + s * 0.52f), ImVec2(x + s * 0.84f, y + s * 0.16f), accentColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.58f, y + s * 0.16f), ImVec2(x + s * 0.84f, y + s * 0.16f), accentColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.84f, y + s * 0.16f), ImVec2(x + s * 0.84f, y + s * 0.42f), accentColor, stroke);
            break;
        }

        case VectorIconType::CollectionFolder: {
            drawList->AddRect(ImVec2(x + s * 0.14f, y + s * 0.26f), ImVec2(x + s * 0.86f, y + s * 0.82f), primaryColor, s * 0.10f, 0, stroke);
            drawList->AddLine(ImVec2(x + s * 0.14f, y + s * 0.26f), ImVec2(x + s * 0.44f, y + s * 0.26f), accentColor, stroke * 1.4f);
            break;
        }

        case VectorIconType::ScanRefresh: {
            drawList->AddCircle(ImVec2(x + s * 0.50f, y + s * 0.50f), s * 0.32f, primaryColor, 20, stroke);
            drawList->AddLine(ImVec2(x + s * 0.50f, y + s * 0.18f), ImVec2(x + s * 0.68f, y + s * 0.30f), accentColor, stroke);
            break;
        }

        case VectorIconType::ImportFile: {
            drawList->AddRect(ImVec2(x + s * 0.18f, y + s * 0.14f), ImVec2(x + s * 0.82f, y + s * 0.86f), primaryColor, s * 0.10f, 0, stroke);
            drawList->AddLine(ImVec2(x + s * 0.50f, y + s * 0.28f), ImVec2(x + s * 0.50f, y + s * 0.68f), accentColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.34f, y + s * 0.52f), ImVec2(x + s * 0.50f, y + s * 0.68f), accentColor, stroke);
            drawList->AddLine(ImVec2(x + s * 0.66f, y + s * 0.52f), ImVec2(x + s * 0.50f, y + s * 0.68f), accentColor, stroke);
            break;
        }

        case VectorIconType::EditPencil: {
            drawList->AddLine(ImVec2(x + s * 0.24f, y + s * 0.76f), ImVec2(x + s * 0.74f, y + s * 0.26f), primaryColor, stroke * 1.2f);
            drawList->AddLine(ImVec2(x + s * 0.64f, y + s * 0.18f), ImVec2(x + s * 0.82f, y + s * 0.36f), accentColor, stroke * 1.2f);
            drawList->AddLine(ImVec2(x + s * 0.18f, y + s * 0.82f), ImVec2(x + s * 0.34f, y + s * 0.78f), accentColor, stroke);
            break;
        }

        case VectorIconType::ImagePicture: {
            drawList->AddRect(ImVec2(x + s * 0.14f, y + s * 0.20f), ImVec2(x + s * 0.86f, y + s * 0.80f), primaryColor, s * 0.10f, 0, stroke);
            drawList->AddCircleFilled(ImVec2(x + s * 0.34f, y + s * 0.38f), s * 0.08f, accentColor);
            ImVec2 m1(x + s * 0.22f, y + s * 0.72f);
            ImVec2 m2(x + s * 0.46f, y + s * 0.48f);
            ImVec2 m3(x + s * 0.62f, y + s * 0.62f);
            ImVec2 m4(x + s * 0.72f, y + s * 0.50f);
            ImVec2 m5(x + s * 0.82f, y + s * 0.72f);
            ImVec2 ridge[5] = { m1, m2, m3, m4, m5 };
            drawList->AddPolyline(ridge, 5, accentColor, 0, stroke);
            break;
        }
    }
}

void VectorIcons::drawFileBadgeIcon(
    ImDrawList* drawList,
    const std::string& extensionLabel,
    ImVec2 topLeft,
    float size
) {
    std::string upperExt;
    for (char ch : extensionLabel) {
        if (ch != '.') {
            upperExt.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(ch))));
        }
    }
    if (upperExt.empty()) {
        upperExt = "FILE";
    }
    if (upperExt.size() > 4) {
        upperExt.resize(4);
    }

    ImU32 badgeFill = IM_COL32(37, 99, 235, 255);
    if (upperExt == "TXT" || upperExt == "MD" || upperExt == "LOG") {
        badgeFill = IM_COL32(14, 165, 233, 255);
    } else if (upperExt == "CPP" || upperExt == "HPP" || upperExt == "PY" || upperExt == "JS") {
        badgeFill = IM_COL32(37, 99, 235, 255);
    } else if (upperExt == "PNG" || upperExt == "JPG" || upperExt == "WEBP") {
        badgeFill = IM_COL32(16, 185, 129, 255);
    } else if (upperExt == "ZIP" || upperExt == "RAR" || upperExt == "7Z") {
        badgeFill = IM_COL32(245, 158, 11, 255);
    }

    drawIcon(
        drawList,
        VectorIconType::FileDocument,
        topLeft,
        size,
        IM_COL32(226, 232, 240, 255),
        badgeFill
    );

    float badgeWidth = size * 0.76f;
    float badgeHeight = size * 0.30f;
    ImVec2 badgeMin(topLeft.x + (size - badgeWidth) * 0.5f, topLeft.y + size * 0.56f);
    ImVec2 badgeMax(badgeMin.x + badgeWidth, badgeMin.y + badgeHeight);

    drawList->AddRectFilled(badgeMin, badgeMax, badgeFill, 4.0f);

    float fontSize = std::max(10.0f, size * 0.22f);
    ImVec2 textSize = ImGui::GetFont()->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, upperExt.c_str());
    ImVec2 textPos(
        badgeMin.x + (badgeWidth - textSize.x) * 0.5f,
        badgeMin.y + (badgeHeight - textSize.y) * 0.5f
    );
    drawList->AddText(ImGui::GetFont(), fontSize, textPos, IM_COL32(255, 255, 255, 255), upperExt.c_str());
}

}
