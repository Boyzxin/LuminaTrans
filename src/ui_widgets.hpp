#pragma once

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace lt::ui {

struct ThemePalette {
    ImVec4 bg_window;      // Deep winter night backdrop
    ImVec4 bg_sidebar;     // Darker sidebar
    ImVec4 bg_card;        // Elevated glass card
    ImVec4 bg_card_hover;  // Hovered surface
    ImVec4 bg_input;       // Input field well
    ImVec4 border;         // Hairline card border
    ImVec4 text_primary;   // Crisp snow-white
    ImVec4 text_muted;     // Frosted secondary text
    ImVec4 accent;         // Primary theme color
    ImVec4 accent_hover;   // Bright accent
    ImVec4 accent_alt;     // Secondary festive accent (Gold / Emerald / Violet)
    ImVec4 accent_soft;    // Low-alpha tint
    ImVec4 success;        // Pine emerald green
    ImVec4 danger;         // Crimson stop red
    bool is_holiday = true;
};

inline ThemePalette GetPalette(int accent_preset) {
    ThemePalette p{};
    p.text_primary = ImVec4(0.961f, 0.969f, 0.988f, 1.00f);
    p.text_muted   = ImVec4(0.600f, 0.651f, 0.745f, 1.00f);
    p.success      = ImVec4(0.063f, 0.745f, 0.514f, 1.00f);
    p.danger       = ImVec4(0.898f, 0.224f, 0.275f, 1.00f);

    switch (accent_preset) {
        case 1:  // Kuzey Işıkları (Arctic Frost Cyan + Pine Emerald)
            p.bg_window     = ImVec4(0.035f, 0.059f, 0.086f, 1.00f);  // #090F16
            p.bg_sidebar    = ImVec4(0.024f, 0.043f, 0.067f, 1.00f);  // #060B11
            p.bg_card       = ImVec4(0.055f, 0.090f, 0.133f, 0.94f);  // #0E1722
            p.bg_card_hover = ImVec4(0.082f, 0.133f, 0.192f, 1.00f);
            p.bg_input      = ImVec4(0.031f, 0.051f, 0.078f, 1.00f);
            p.border        = ImVec4(0.118f, 0.212f, 0.294f, 1.00f);
            p.accent        = ImVec4(0.149f, 0.745f, 0.965f, 1.00f);  // Ice Cyan
            p.accent_hover  = ImVec4(0.360f, 0.840f, 0.992f, 1.00f);
            p.accent_alt    = ImVec4(0.063f, 0.765f, 0.525f, 1.00f);  // Pine Emerald
            p.accent_soft   = ImVec4(0.149f, 0.745f, 0.965f, 0.16f);
            p.is_holiday    = true;
            break;

        case 2:  // Altın Yılbaşı (Warm Champagne Gold + Deep Burgundy)
            p.bg_window     = ImVec4(0.075f, 0.043f, 0.059f, 1.00f);  // #130B0F
            p.bg_sidebar    = ImVec4(0.055f, 0.031f, 0.043f, 1.00f);  // #0E080B
            p.bg_card       = ImVec4(0.114f, 0.067f, 0.090f, 0.94f);  // #1D1117
            p.bg_card_hover = ImVec4(0.165f, 0.098f, 0.129f, 1.00f);
            p.bg_input      = ImVec4(0.067f, 0.039f, 0.051f, 1.00f);
            p.border        = ImVec4(0.294f, 0.196f, 0.157f, 1.00f);
            p.accent        = ImVec4(0.945f, 0.651f, 0.114f, 1.00f);  // Warm Gold
            p.accent_hover  = ImVec4(0.988f, 0.784f, 0.275f, 1.00f);
            p.accent_alt    = ImVec4(0.882f, 0.180f, 0.310f, 1.00f);  // Ruby Crimson
            p.accent_soft   = ImVec4(0.945f, 0.651f, 0.114f, 0.16f);
            p.is_holiday    = true;
            break;

        case 3:  // Klasik Elektrik Cyan
            p.bg_window     = ImVec4(0.043f, 0.055f, 0.090f, 1.00f);
            p.bg_sidebar    = ImVec4(0.031f, 0.039f, 0.067f, 1.00f);
            p.bg_card       = ImVec4(0.067f, 0.086f, 0.141f, 0.95f);
            p.bg_card_hover = ImVec4(0.094f, 0.122f, 0.196f, 1.00f);
            p.bg_input      = ImVec4(0.039f, 0.051f, 0.086f, 1.00f);
            p.border        = ImVec4(0.133f, 0.169f, 0.255f, 1.00f);
            p.accent        = ImVec4(0.055f, 0.647f, 0.914f, 1.00f);
            p.accent_hover  = ImVec4(0.220f, 0.741f, 0.973f, 1.00f);
            p.accent_alt    = ImVec4(0.388f, 0.400f, 0.945f, 1.00f);
            p.accent_soft   = ImVec4(0.055f, 0.647f, 0.914f, 0.16f);
            p.is_holiday    = false;
            break;

        case 4:  // Neon Mor
            p.bg_window     = ImVec4(0.047f, 0.043f, 0.094f, 1.00f);
            p.bg_sidebar    = ImVec4(0.031f, 0.027f, 0.067f, 1.00f);
            p.bg_card       = ImVec4(0.075f, 0.067f, 0.145f, 0.95f);
            p.bg_card_hover = ImVec4(0.114f, 0.098f, 0.212f, 1.00f);
            p.bg_input      = ImVec4(0.043f, 0.039f, 0.086f, 1.00f);
            p.border        = ImVec4(0.188f, 0.161f, 0.322f, 1.00f);
            p.accent        = ImVec4(0.545f, 0.361f, 0.965f, 1.00f);
            p.accent_hover  = ImVec4(0.655f, 0.545f, 0.980f, 1.00f);
            p.accent_alt    = ImVec4(0.925f, 0.282f, 0.600f, 1.00f);
            p.accent_soft   = ImVec4(0.545f, 0.361f, 0.965f, 0.17f);
            p.is_holiday    = false;
            break;

        case 0:
        default:  // Noel Gecesi (Festive Crimson Red + Warm Gold + Deep Midnight Winter Pine)
            p.bg_window     = ImVec4(0.047f, 0.059f, 0.082f, 1.00f);  // #0C0F15
            p.bg_sidebar    = ImVec4(0.031f, 0.039f, 0.059f, 1.00f);  // #080A0F
            p.bg_card       = ImVec4(0.078f, 0.094f, 0.129f, 0.93f);  // #141821 frosted glass
            p.bg_card_hover = ImVec4(0.118f, 0.137f, 0.188f, 1.00f);
            p.bg_input      = ImVec4(0.043f, 0.051f, 0.075f, 1.00f);
            p.border        = ImVec4(0.220f, 0.165f, 0.200f, 1.00f);  // Subtle warm ruby-slate rim
            p.accent        = ImVec4(0.882f, 0.145f, 0.282f, 1.00f);  // Noel Crimson #E12548
            p.accent_hover  = ImVec4(0.965f, 0.255f, 0.380f, 1.00f);
            p.accent_alt    = ImVec4(0.961f, 0.718f, 0.176f, 1.00f);  // Festive Gold #F5B72D
            p.accent_soft   = ImVec4(0.882f, 0.145f, 0.282f, 0.18f);
            p.is_holiday    = true;
            break;
    }
    return p;
}

inline void ApplyModernDarkStyle(const ThemePalette& pal) {
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowPadding     = ImVec2(0.0f, 0.0f);
    st.FramePadding      = ImVec2(12.0f, 8.0f);
    st.CellPadding       = ImVec2(8.0f, 6.0f);
    st.ItemSpacing       = ImVec2(10.0f, 9.0f);
    st.ItemInnerSpacing  = ImVec2(8.0f, 6.0f);
    st.ScrollbarSize     = 7.0f;
    st.GrabMinSize       = 14.0f;

    st.WindowBorderSize  = 0.0f;
    st.ChildBorderSize   = 1.0f;
    st.PopupBorderSize   = 1.0f;
    st.FrameBorderSize   = 1.0f;

    st.WindowRounding    = 0.0f;
    st.ChildRounding     = 13.0f;
    st.FrameRounding     = 8.0f;
    st.PopupRounding     = 10.0f;
    st.ScrollbarRounding = 8.0f;
    st.GrabRounding      = 8.0f;
    st.TabRounding       = 8.0f;

    ImVec4* c = st.Colors;
    c[ImGuiCol_Text]                 = pal.text_primary;
    c[ImGuiCol_TextDisabled]         = pal.text_muted;
    c[ImGuiCol_WindowBg]             = pal.bg_window;
    c[ImGuiCol_ChildBg]              = pal.bg_card;
    c[ImGuiCol_PopupBg]              = ImVec4(0.055f, 0.067f, 0.102f, 0.98f);
    c[ImGuiCol_Border]               = pal.border;
    c[ImGuiCol_BorderShadow]         = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg]              = pal.bg_input;
    c[ImGuiCol_FrameBgHovered]       = pal.bg_card_hover;
    c[ImGuiCol_FrameBgActive]        = pal.bg_card_hover;
    c[ImGuiCol_TitleBg]              = pal.bg_sidebar;
    c[ImGuiCol_TitleBgActive]        = pal.bg_sidebar;
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.24f, 0.27f, 0.36f, 0.72f);
    c[ImGuiCol_ScrollbarGrabHovered] = pal.accent_hover;
    c[ImGuiCol_ScrollbarGrabActive]  = pal.accent;
    c[ImGuiCol_CheckMark]            = pal.accent_alt;
    c[ImGuiCol_SliderGrab]           = pal.accent;
    c[ImGuiCol_SliderGrabActive]     = pal.accent_hover;
    c[ImGuiCol_Button]               = ImVec4(0.118f, 0.141f, 0.204f, 1.00f);
    c[ImGuiCol_ButtonHovered]        = ImVec4(0.165f, 0.196f, 0.275f, 1.00f);
    c[ImGuiCol_ButtonActive]         = ImVec4(0.094f, 0.114f, 0.165f, 1.00f);
    c[ImGuiCol_Header]               = pal.accent_soft;
    c[ImGuiCol_HeaderHovered]        = ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.28f);
    c[ImGuiCol_HeaderActive]         = ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.40f);
    c[ImGuiCol_Separator]            = pal.border;
    c[ImGuiCol_PlotLines]            = pal.accent_hover;
    c[ImGuiCol_PlotHistogram]        = pal.accent;
}

// =========================================================================
// FESTIVE 60 FPS NOEL & WINTER VECTOR RENDERING (Snowfall, Fairy Lights, Santa Hat!)
// =========================================================================

// Subtle winter aurora glow + 60 FPS gentle parallax snowfall behind UI cards
inline void DrawWinterBackdropAndSnow(ImDrawList* dl, ImVec2 origin, ImVec2 size, float timeSec, const ThemePalette& pal, bool snowEnabled) {
    // Rich winter night vertical + corner aurora ambient glow
    ImU32 topCol = ImGui::ColorConvertFloat4ToU32(ImVec4(pal.bg_window.x * 1.15f, pal.bg_window.y * 1.05f, pal.bg_window.z * 1.25f, 1.0f));
    ImU32 botCol = ImGui::ColorConvertFloat4ToU32(pal.bg_window);
    dl->AddRectFilledMultiColor(origin, ImVec2(origin.x + size.x, origin.y + size.y), topCol, topCol, botCol, botCol);

    if (pal.is_holiday) {
        // Soft radial holiday aura in top-right (subtle festive glow)
        ImVec2 glowC(origin.x + size.x * 0.85f, origin.y + size.y * 0.10f);
        dl->AddCircleFilled(glowC, size.x * 0.34f,
                            ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.045f)), 48);
        dl->AddCircleFilled(ImVec2(origin.x + size.x * 0.20f, origin.y + size.y * 0.88f), size.x * 0.28f,
                            ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent_alt.x, pal.accent_alt.y, pal.accent_alt.z, 0.035f)), 48);
    }

    if (!snowEnabled) return;

    // 56 deterministic parallax snowflakes (zero allocations!)
    constexpr int kFlakes = 56;
    for (int i = 0; i < kFlakes; ++i) {
        // Deterministic pseudo-random seeds per flake
        float h1 = std::fmod(std::sin(static_cast<float>(i) * 12.9898f) * 43758.5453f, 1.0f);
        if (h1 < 0) h1 += 1.0f;
        float h2 = std::fmod(std::sin(static_cast<float>(i) * 78.233f) * 24634.6345f, 1.0f);
        if (h2 < 0) h2 += 1.0f;
        float h3 = std::fmod(std::sin(static_cast<float>(i) * 39.425f) * 15731.743f, 1.0f);
        if (h3 < 0) h3 += 1.0f;

        float depth = 0.45f + h3 * 0.85f;  // parallax speed & size
        float speedY = (20.0f + h3 * 36.0f);
        float y = std::fmod(h2 * size.y + timeSec * speedY, size.y + 12.0f) - 6.0f;
        float sway = std::sin(timeSec * (0.9f + h3 * 0.8f) + h1 * 6.283f) * (14.0f * depth);
        float x = std::fmod(h1 * size.x + sway + size.x, size.x);

        float rad = 1.2f + h3 * 2.1f;
        int alpha = static_cast<int>(55.0f + h3 * 135.0f);
        ImVec2 pos(origin.x + x, origin.y + y);

        // Soft frost halo + crisp bright snow core
        dl->AddCircleFilled(pos, rad * 2.0f, IM_COL32(210, 235, 255, alpha / 4), 10);
        dl->AddCircleFilled(pos, rad, IM_COL32(245, 250, 255, alpha), 10);
    }
}

// Draped twinkling Christmas string lights gently glowing under the title bar!
inline void DrawChristmasLights(ImDrawList* dl, float xStart, float xEnd, float yBase, float timeSec, float sc) {
    float span = xEnd - xStart;
    if (span < 100.0f) return;

    constexpr int kBulbs = 18;
    const ImVec4 bulbColors[4] = {
        ImVec4(0.96f, 0.24f, 0.34f, 1.0f),  // Christmas Red
        ImVec4(0.99f, 0.78f, 0.22f, 1.0f),  // Warm Festive Gold
        ImVec4(0.12f, 0.82f, 0.56f, 1.0f),  // Pine Emerald
        ImVec4(0.28f, 0.78f, 0.99f, 1.0f),  // Winter Ice Blue
    };

    // Delicate scalloped garland wire
    float segW = span / static_cast<float>(kBulbs);
    for (int i = 0; i < kBulbs; ++i) {
        float x0 = xStart + i * segW;
        float x1 = x0 + segW;
        float xm = (x0 + x1) * 0.5f;
        float sag = 5.5f * sc;
        dl->AddBezierQuadratic(
            ImVec2(x0, yBase),
            ImVec2(xm, yBase + sag),
            ImVec2(x1, yBase),
            IM_COL32(55, 72, 62, 165),
            1.2f);
    }

    // Glowing twinkling bulbs hanging at each scallop midpoint
    for (int i = 0; i < kBulbs; ++i) {
        float bx = xStart + (i + 0.5f) * segW;
        float by = yBase + 4.8f * sc;

        // Gentle breathing twinkle
        float twinkle = 0.55f + 0.45f * std::sin(timeSec * 2.6f + static_cast<float>(i) * 0.85f);
        const ImVec4& col = bulbColors[i % 4];

        // Outer soft halo -> inner bright glow -> white-hot filament dot
        dl->AddCircleFilled(ImVec2(bx, by), (8.5f + twinkle * 3.0f) * sc,
                            ImGui::ColorConvertFloat4ToU32(ImVec4(col.x, col.y, col.z, 0.08f * twinkle)), 14);
        dl->AddCircleFilled(ImVec2(bx, by), (4.6f + twinkle * 1.2f) * sc,
                            ImGui::ColorConvertFloat4ToU32(ImVec4(col.x, col.y, col.z, 0.25f * twinkle)), 12);
        dl->AddCircleFilled(ImVec2(bx, by), 2.5f * sc,
                            ImGui::ColorConvertFloat4ToU32(ImVec4(col.x, col.y, col.z, 0.75f + 0.25f * twinkle)), 12);
        dl->AddCircleFilled(ImVec2(bx, by - 0.5f * sc), 1.0f * sc, IM_COL32(255, 255, 255, static_cast<int>(190 * twinkle)), 8);
    }
}

// Cute crisp vector Santa Hat perched on the LT app emblem!
inline void DrawHolidayLogoEmblem(ImDrawList* dl, float ex, float ey, float es, const ThemePalette& pal, ImFont* boldFont) {
    ImU32 c1 = ImGui::ColorConvertFloat4ToU32(pal.accent);
    ImU32 c2 = ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent.x * 0.62f, pal.accent.y * 0.55f, pal.accent.z * 0.72f, 1.0f));
    dl->AddRectFilledMultiColor(ImVec2(ex, ey), ImVec2(ex + es, ey + es), c1, c1, c2, c2);
    dl->AddRect(ImVec2(ex, ey), ImVec2(ex + es, ey + es),
                ImGui::ColorConvertFloat4ToU32(pal.is_holiday ? pal.accent_alt : pal.accent_hover), 6.0f, 0, 1.4f);

    ImGui::PushFont(boldFont);
    ImVec2 ltSz = ImGui::CalcTextSize("LT");
    dl->AddText(ImVec2(ex + (es - ltSz.x) * 0.5f, ey + (es - ltSz.y) * 0.5f - 0.5f), IM_COL32(255, 255, 255, 255), "LT");
    ImGui::PopFont();

    if (pal.is_holiday) {
        // Mini red & white Santa hat tucked onto the top-right corner of the badge!
        float hx = ex + es * 0.58f;
        float hy = ey + 2.0f;
        float hs = es * 0.55f;
        dl->AddTriangleFilled(
            ImVec2(hx - hs * 0.45f, hy + hs * 0.15f),
            ImVec2(hx + hs * 0.55f, hy + hs * 0.35f),
            ImVec2(hx + hs * 0.35f, hy - hs * 0.55f),
            IM_COL32(228, 36, 62, 255));
        // Fluffy white brim & pom-pom
        dl->AddLine(ImVec2(hx - hs * 0.52f, hy + hs * 0.18f), ImVec2(hx + hs * 0.58f, hy + hs * 0.38f),
                    IM_COL32(250, 252, 255, 255), std::max(2.6f, es * 0.13f));
        dl->AddCircleFilled(ImVec2(hx + hs * 0.48f, hy - hs * 0.48f), std::max(2.2f, es * 0.12f),
                            IM_COL32(255, 255, 255, 255), 10);
    }
}

// Draw a delicate 6-branch vector snowflake
inline void DrawSnowflake(ImDrawList* dl, ImVec2 c, float r, ImU32 col, float thickness = 1.4f) {
    for (int i = 0; i < 3; ++i) {
        float ang = static_cast<float>(i) * 1.0471975f;  // 60 deg
        float dx = std::cos(ang) * r;
        float dy = std::sin(ang) * r;
        dl->AddLine(ImVec2(c.x - dx, c.y - dy), ImVec2(c.x + dx, c.y + dy), col, thickness);
    }
    dl->AddCircleFilled(c, r * 0.22f, col, 8);
}

// Subtle top highlight + festive snow sparkle on glass cards
inline void DecorateCardTop(ImDrawList* dl, ImVec2 minP, ImVec2 maxP, const ThemePalette& pal, bool accentHighlight = false) {
    float r = 13.0f;
    // Soft frost sheen across top inner rim
    ImU32 leftCol = accentHighlight
                        ? ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.72f))
                        : IM_COL32(255, 255, 255, 32);
    ImU32 rightCol = accentHighlight
                         ? ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent_alt.x, pal.accent_alt.y, pal.accent_alt.z, 0.55f))
                         : IM_COL32(255, 255, 255, 10);
    dl->AddRectFilledMultiColor(
        ImVec2(minP.x + r, minP.y + 1.0f),
        ImVec2(maxP.x - r, minP.y + (accentHighlight ? 3.0f : 2.0f)),
        leftCol, rightCol, rightCol, leftCol);
}

// Crisp vector icons drawn via ImDrawList
enum class VecIcon { Dashboard, Cursor, Brain, Palette, AudioHistory };

inline void DrawVectorIcon(ImDrawList* dl, VecIcon icon, ImVec2 center, float r, ImU32 col) {
    switch (icon) {
        case VecIcon::Dashboard: {
            float g = r * 0.18f;
            float s = r * 0.78f;
            dl->AddRectFilled(ImVec2(center.x - s, center.y - s), ImVec2(center.x - g, center.y - g), col, 2.0f);
            dl->AddRectFilled(ImVec2(center.x + g, center.y - s), ImVec2(center.x + s, center.y - g), col, 2.0f);
            dl->AddRectFilled(ImVec2(center.x - s, center.y + g), ImVec2(center.x - g, center.y + s), col, 2.0f);
            dl->AddRectFilled(ImVec2(center.x + g, center.y + g), ImVec2(center.x + s, center.y + s), col, 2.0f);
            break;
        }
        case VecIcon::Cursor: {
            dl->AddCircle(center, r * 0.75f, col, 20, 1.7f);
            dl->AddCircleFilled(center, r * 0.22f, col);
            dl->AddLine(ImVec2(center.x - r, center.y), ImVec2(center.x - r * 0.48f, center.y), col, 1.6f);
            dl->AddLine(ImVec2(center.x + r * 0.48f, center.y), ImVec2(center.x + r, center.y), col, 1.6f);
            dl->AddLine(ImVec2(center.x, center.y - r), ImVec2(center.x, center.y - r * 0.48f), col, 1.6f);
            dl->AddLine(ImVec2(center.x, center.y + r * 0.48f), ImVec2(center.x, center.y + r), col, 1.6f);
            break;
        }
        case VecIcon::Brain: {
            ImVec2 pts[4] = {
                ImVec2(center.x, center.y - r),
                ImVec2(center.x + r * 0.75f, center.y),
                ImVec2(center.x, center.y + r),
                ImVec2(center.x - r * 0.75f, center.y),
            };
            dl->AddPolyline(pts, 4, col, ImDrawFlags_Closed, 1.7f);
            dl->AddCircleFilled(center, r * 0.25f, col);
            break;
        }
        case VecIcon::Palette: {
            DrawSnowflake(dl, center, r * 0.88f, col, 1.6f);
            break;
        }
        case VecIcon::AudioHistory: {
            float bw = r * 0.26f;
            float heights[4] = {0.45f, 0.92f, 0.65f, 0.35f};
            for (int i = 0; i < 4; ++i) {
                float x = center.x - r * 0.72f + i * (r * 0.48f);
                float h = r * heights[i];
                dl->AddRectFilled(ImVec2(x - bw * 0.5f, center.y - h), ImVec2(x + bw * 0.5f, center.y + h), col, 1.5f);
            }
            break;
        }
    }
}

// Smooth iOS / Fluent 2 animated pill toggle switch
inline bool ToggleSwitch(const char* str_id, bool* v, const ThemePalette& pal) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;

    ImGuiID id = window->GetID(str_id);
    const float sc = std::max(1.0f, ImGui::GetFontSize() / 16.0f);
    const float height = std::round(22.0f * sc);
    const float width = std::round(42.0f * sc);
    const float radius = height * 0.5f;

    ImVec2 p = ImGui::GetCursorScreenPos();
    bool clicked = ImGui::InvisibleButton(str_id, ImVec2(width, height));
    if (clicked) *v = !(*v);

    static std::unordered_map<ImGuiID, float> animState;
    float& t = animState[id];
    float target = *v ? 1.0f : 0.0f;
    float dt = ImGui::GetIO().DeltaTime;
    t += (target - t) * std::min(1.0f, dt * 14.0f);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec4 colOff = ImGui::IsItemHovered() ? ImVec4(0.18f, 0.21f, 0.30f, 1.0f) : ImVec4(0.12f, 0.15f, 0.22f, 1.0f);
    ImVec4 colOn = ImGui::IsItemHovered() ? pal.accent_hover : pal.accent;
    ImVec4 bg(
        colOff.x + (colOn.x - colOff.x) * t,
        colOff.y + (colOn.y - colOff.y) * t,
        colOff.z + (colOn.z - colOff.z) * t,
        1.0f);

    dl->AddRectFilled(p, ImVec2(p.x + width, p.y + height), ImGui::ColorConvertFloat4ToU32(bg), radius);
    if (!(*v)) {
        dl->AddRect(p, ImVec2(p.x + width, p.y + height), ImGui::ColorConvertFloat4ToU32(pal.border), radius, 0, 1.0f);
    }

    float knobX = p.x + radius + t * (width - height);
    dl->AddCircleFilled(ImVec2(knobX, p.y + radius), radius - 3.0f * sc, IM_COL32(255, 255, 255, 255), 24);
    return clicked;
}

// Smooth sidebar nav button with glowing vertical pill indicator
inline bool SidebarTab(const char* label, VecIcon icon, bool selected, const ThemePalette& pal) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;

    const float sc = std::max(1.0f, ImGui::GetFontSize() / 16.0f);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    float h = std::round(40.0f * sc);

    bool clicked = ImGui::InvisibleButton(label, ImVec2(w, h));
    bool hovered = ImGui::IsItemHovered();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (selected) {
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), ImGui::ColorConvertFloat4ToU32(pal.accent_soft), 9.0f * sc);
        dl->AddRect(p, ImVec2(p.x + w, p.y + h),
                    ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.35f)),
                    9.0f * sc, 0, 1.0f);
        dl->AddRectFilled(ImVec2(p.x + 2.5f, p.y + 8.0f * sc), ImVec2(p.x + 6.0f * sc, p.y + h - 8.0f * sc),
                          ImGui::ColorConvertFloat4ToU32(pal.is_holiday ? pal.accent_alt : pal.accent), 2.5f);
    } else if (hovered) {
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(255, 255, 255, 13), 9.0f * sc);
    }

    ImU32 col = selected ? ImGui::ColorConvertFloat4ToU32(pal.is_holiday ? pal.accent_alt : pal.accent_hover)
                         : (hovered ? ImGui::ColorConvertFloat4ToU32(pal.text_primary)
                                    : ImGui::ColorConvertFloat4ToU32(pal.text_muted));

    DrawVectorIcon(dl, icon, ImVec2(p.x + 22.0f * sc, p.y + h * 0.5f), 7.5f * sc, col);

    ImVec2 textSz = ImGui::CalcTextSize(label);
    dl->AddText(ImVec2(p.x + 40.0f * sc, p.y + (h - textSz.y) * 0.5f),
                selected ? ImGui::ColorConvertFloat4ToU32(pal.text_primary) : col,
                label);

    return clicked;
}

// Smooth AAA horizontal gradient pill button!
inline bool GradientButton(const char* label, const ImVec2& size, ImVec4 colL, ImVec4 colR) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    bool clicked = ImGui::InvisibleButton(label, size);
    bool hovered = ImGui::IsItemHovered();
    bool active = ImGui::IsItemActive();

    float mult = active ? 0.84f : (hovered ? 1.12f : 1.0f);
    auto scaleCol = [mult](ImVec4 c) {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(
            std::min(1.0f, c.x * mult),
            std::min(1.0f, c.y * mult),
            std::min(1.0f, c.z * mult),
            c.w));
    };

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 pMax(p.x + size.x, p.y + size.y);
    // Clip rounded rectangle via subtle layered fill + border
    ImU32 uL = scaleCol(colL);
    ImU32 uR = scaleCol(colR);
    dl->AddRectFilled(p, pMax, uL, 9.0f);
    dl->AddRectFilledMultiColor(
        ImVec2(p.x + 3.0f, p.y + 1.0f),
        ImVec2(pMax.x - 3.0f, pMax.y - 1.0f),
        uL, uR, uR, uL);
    // Crisp top shine
    dl->AddLine(ImVec2(p.x + 10.0f, p.y + 1.5f), ImVec2(pMax.x - 10.0f, p.y + 1.5f), IM_COL32(255, 255, 255, hovered ? 95 : 55), 1.0f);
    dl->AddRect(p, pMax, IM_COL32(255, 255, 255, hovered ? 90 : 38), 9.0f, 0, 1.0f);

    // Label text centered (strip ## suffix if present)
    const char* end = ImGui::FindRenderedTextEnd(label);
    ImVec2 tSz = ImGui::CalcTextSize(label, end);
    dl->AddText(ImVec2(p.x + (size.x - tSz.x) * 0.5f, p.y + (size.y - tSz.y) * 0.5f - 0.5f),
                IM_COL32(255, 255, 255, 255), label, end);
    return clicked;
}

// Vibrant solid accent button
inline bool AccentButton(const char* label, const ImVec2& size, ImVec4 baseCol, ImVec4 hoverCol) {
    return GradientButton(label, size, baseCol, ImVec4(
        std::min(1.0f, (baseCol.x + hoverCol.x) * 0.52f),
        std::min(1.0f, (baseCol.y + hoverCol.y) * 0.52f),
        std::min(1.0f, (baseCol.z + hoverCol.z) * 0.52f),
        1.0f));
}

// Compact glowing KPI Stat Pill on Dashboard
inline void DrawStatBadge(const char* title, const char* value, ImVec4 dotCol, float w, float h, const ThemePalette& pal, ImFont* monoFont) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 pMax(p.x + w, p.y + h);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    dl->AddRectFilled(p, pMax, ImGui::ColorConvertFloat4ToU32(pal.bg_card), 10.0f);
    dl->AddRect(p, pMax, ImGui::ColorConvertFloat4ToU32(pal.border), 10.0f, 0, 1.0f);
    dl->AddRectFilled(ImVec2(p.x + 2.0f, p.y + 8.0f), ImVec2(p.x + 5.5f, pMax.y - 8.0f),
                      ImGui::ColorConvertFloat4ToU32(dotCol), 2.0f);

    dl->AddText(ImVec2(p.x + 15.0f, p.y + 6.0f), ImGui::ColorConvertFloat4ToU32(pal.text_muted), title);
    ImGui::PushFont(monoFont);
    dl->AddText(ImVec2(p.x + 15.0f, p.y + h * 0.50f), ImGui::ColorConvertFloat4ToU32(pal.text_primary), value);
    ImGui::PopFont();

    ImGui::Dummy(ImVec2(w, h));
}

// Upgraded smooth latency bar graph with subtle gridlines & festive emerald/gold/crimson bars!
inline void DrawLatencyTelemetry(const float* samples, int count, float height, const ThemePalette& pal) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + height), ImGui::ColorConvertFloat4ToU32(pal.bg_input), 9.0f);
    dl->AddRect(p, ImVec2(p.x + w, p.y + height), ImGui::ColorConvertFloat4ToU32(pal.border), 9.0f);

    // Subtle horizontal guide lines
    dl->AddLine(ImVec2(p.x + 8.0f, p.y + height * 0.33f), ImVec2(p.x + w - 8.0f, p.y + height * 0.33f), IM_COL32(255, 255, 255, 12));
    dl->AddLine(ImVec2(p.x + 8.0f, p.y + height * 0.66f), ImVec2(p.x + w - 8.0f, p.y + height * 0.66f), IM_COL32(255, 255, 255, 12));

    if (count > 0) {
        float maxV = 200.0f;
        for (int i = 0; i < count; ++i) maxV = std::max(maxV, samples[i]);

        float pad = 8.0f;
        float barGap = 4.0f;
        float barW = std::max(4.0f, (w - pad * 2.0f - barGap * (count - 1)) / count);
        for (int i = 0; i < count; ++i) {
            float v = samples[i];
            float norm = std::clamp(v / maxV, 0.07f, 1.0f);
            float bh = norm * (height - pad * 2.0f);
            float x1 = p.x + pad + i * (barW + barGap);
            float y2 = p.y + height - pad;
            float y1 = y2 - bh;

            ImVec4 topC = (v <= 5.0f) ? pal.success : ((v <= 140.0f) ? pal.accent_alt : pal.accent);
            ImVec4 botC(topC.x * 0.45f, topC.y * 0.45f, topC.z * 0.45f, 0.92f);
            dl->AddRectFilledMultiColor(
                ImVec2(x1, y1), ImVec2(x1 + barW, y2),
                ImGui::ColorConvertFloat4ToU32(topC), ImGui::ColorConvertFloat4ToU32(topC),
                ImGui::ColorConvertFloat4ToU32(botC), ImGui::ColorConvertFloat4ToU32(botC));
            // Glowing cap
            dl->AddRectFilled(ImVec2(x1, y1), ImVec2(x1 + barW, std::min(y2, y1 + 3.0f)),
                              ImGui::ColorConvertFloat4ToU32(topC), 2.0f);
        }
    }
    ImGui::Dummy(ImVec2(w, height));
}

}  // namespace lt::ui
