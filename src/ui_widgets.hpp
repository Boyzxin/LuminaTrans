#pragma once

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace lt::ui {

struct ThemePalette {
    ImVec4 bg_window;      // Deep obsidian backdrop
    ImVec4 bg_sidebar;     // Left sidebar
    ImVec4 bg_card;        // Elevated glass card
    ImVec4 bg_card_hover;  // Hovered card / control
    ImVec4 bg_input;       // Input field dark well
    ImVec4 border;         // Subtle hairline border
    ImVec4 text_primary;   // Crisp near-white
    ImVec4 text_muted;     // Slate secondary text
    ImVec4 accent;         // Main neon accent (Cyan / Violet / Emerald / Amber)
    ImVec4 accent_hover;
    ImVec4 accent_soft;    // Low-alpha tint for active sidebar pills & glows
    ImVec4 success;        // Live green
    ImVec4 danger;         // Active stop red
};

inline ThemePalette GetPalette(int accent_preset) {
    ThemePalette p{};
    p.bg_window     = ImVec4(0.043f, 0.055f, 0.090f, 1.00f);  // #0B0E17
    p.bg_sidebar    = ImVec4(0.031f, 0.039f, 0.067f, 1.00f);  // #080A11
    p.bg_card       = ImVec4(0.067f, 0.086f, 0.141f, 1.00f);  // #111624
    p.bg_card_hover = ImVec4(0.094f, 0.122f, 0.196f, 1.00f);  // #181F32
    p.bg_input      = ImVec4(0.039f, 0.051f, 0.086f, 1.00f);  // #0A0D16
    p.border        = ImVec4(0.133f, 0.169f, 0.255f, 1.00f);  // #222B41
    p.text_primary  = ImVec4(0.945f, 0.961f, 0.988f, 1.00f);  // #F1F5FC
    p.text_muted    = ImVec4(0.553f, 0.616f, 0.725f, 1.00f);  // #8D9DB9
    p.success       = ImVec4(0.063f, 0.725f, 0.506f, 1.00f);  // #10B981
    p.danger        = ImVec4(0.898f, 0.224f, 0.275f, 1.00f);  // #E53946

    switch (accent_preset) {
        case 1:  // Neon Violet (Discord/Gaming)
            p.accent       = ImVec4(0.545f, 0.361f, 0.965f, 1.00f);  // #8B5CF6
            p.accent_hover = ImVec4(0.655f, 0.545f, 0.980f, 1.00f);
            p.accent_soft  = ImVec4(0.545f, 0.361f, 0.965f, 0.16f);
            break;
        case 2:  // Cyber Emerald
            p.accent       = ImVec4(0.063f, 0.725f, 0.506f, 1.00f);  // #10B981
            p.accent_hover = ImVec4(0.204f, 0.827f, 0.600f, 1.00f);
            p.accent_soft  = ImVec4(0.063f, 0.725f, 0.506f, 0.16f);
            break;
        case 3:  // Amber Gold
            p.accent       = ImVec4(0.961f, 0.620f, 0.043f, 1.00f);  // #F59E0B
            p.accent_hover = ImVec4(0.984f, 0.749f, 0.141f, 1.00f);
            p.accent_soft  = ImVec4(0.961f, 0.620f, 0.043f, 0.16f);
            break;
        case 0:
        default:  // Electric Cyan (Steam/Fluent Neon)
            p.accent       = ImVec4(0.055f, 0.647f, 0.914f, 1.00f);  // #0EA5E9
            p.accent_hover = ImVec4(0.220f, 0.741f, 0.973f, 1.00f);  // #38BDF8
            p.accent_soft  = ImVec4(0.055f, 0.647f, 0.914f, 0.16f);
            break;
    }
    return p;
}

inline void ApplyModernDarkStyle(const ThemePalette& pal) {
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowPadding     = ImVec2(0.0f, 0.0f);
    st.FramePadding      = ImVec2(12.0f, 8.0f);
    st.CellPadding       = ImVec2(8.0f, 6.0f);
    st.ItemSpacing       = ImVec2(10.0f, 10.0f);
    st.ItemInnerSpacing  = ImVec2(8.0f, 6.0f);
    st.ScrollbarSize     = 8.0f;
    st.GrabMinSize       = 14.0f;

    st.WindowBorderSize  = 0.0f;
    st.ChildBorderSize   = 1.0f;
    st.PopupBorderSize   = 1.0f;
    st.FrameBorderSize   = 1.0f;

    st.WindowRounding    = 0.0f;
    st.ChildRounding     = 12.0f;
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
    c[ImGuiCol_PopupBg]              = ImVec4(0.055f, 0.071f, 0.118f, 0.98f);
    c[ImGuiCol_Border]               = pal.border;
    c[ImGuiCol_BorderShadow]         = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg]              = pal.bg_input;
    c[ImGuiCol_FrameBgHovered]       = pal.bg_card_hover;
    c[ImGuiCol_FrameBgActive]        = pal.bg_card_hover;
    c[ImGuiCol_TitleBg]              = pal.bg_sidebar;
    c[ImGuiCol_TitleBgActive]        = pal.bg_sidebar;
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.20f, 0.25f, 0.36f, 0.75f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.28f, 0.35f, 0.48f, 0.95f);
    c[ImGuiCol_ScrollbarGrabActive]  = pal.accent;
    c[ImGuiCol_CheckMark]            = pal.accent;
    c[ImGuiCol_SliderGrab]           = pal.accent;
    c[ImGuiCol_SliderGrabActive]     = pal.accent_hover;
    c[ImGuiCol_Button]               = ImVec4(0.11f, 0.145f, 0.225f, 1.00f);
    c[ImGuiCol_ButtonHovered]        = ImVec4(0.15f, 0.20f, 0.30f, 1.00f);
    c[ImGuiCol_ButtonActive]         = ImVec4(0.09f, 0.12f, 0.19f, 1.00f);
    c[ImGuiCol_Header]               = pal.accent_soft;
    c[ImGuiCol_HeaderHovered]        = ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.28f);
    c[ImGuiCol_HeaderActive]         = ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.40f);
    c[ImGuiCol_Separator]            = pal.border;
    c[ImGuiCol_PlotLines]            = pal.accent_hover;
    c[ImGuiCol_PlotHistogram]        = pal.accent;
}

// Crisp vector icons drawn cleanly via ImDrawList (ZERO ugly monochrome emojis!)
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
            // Clean sparkle / AI diamond star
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
            dl->AddRect(ImVec2(center.x - r * 0.85f, center.y - r * 0.65f),
                        ImVec2(center.x + r * 0.85f, center.y + r * 0.65f), col, 3.0f, 0, 1.7f);
            dl->AddLine(ImVec2(center.x - r * 0.45f, center.y + r * 0.15f),
                        ImVec2(center.x + r * 0.45f, center.y + r * 0.15f), col, 2.0f);
            break;
        }
        case VecIcon::AudioHistory: {
            // Audio equalizer bars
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

// Smooth iOS / Fluent 2 animated pill toggle switch (inspired by cmdwtf/imgui_toggle)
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
    ImVec4 colOff = ImGui::IsItemHovered() ? ImVec4(0.18f, 0.22f, 0.33f, 1.0f) : ImVec4(0.13f, 0.16f, 0.25f, 1.0f);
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
        dl->AddRectFilled(ImVec2(p.x + 2.0f, p.y + 8.0f * sc), ImVec2(p.x + 5.5f * sc, p.y + h - 8.0f * sc),
                          ImGui::ColorConvertFloat4ToU32(pal.accent), 2.0f);
    } else if (hovered) {
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(255, 255, 255, 11), 9.0f * sc);
    }

    ImU32 col = selected ? ImGui::ColorConvertFloat4ToU32(pal.accent_hover)
                         : (hovered ? ImGui::ColorConvertFloat4ToU32(pal.text_primary)
                                    : ImGui::ColorConvertFloat4ToU32(pal.text_muted));

    DrawVectorIcon(dl, icon, ImVec2(p.x + 22.0f * sc, p.y + h * 0.5f), 7.5f * sc, col);

    ImVec2 textSz = ImGui::CalcTextSize(label);
    dl->AddText(ImVec2(p.x + 40.0f * sc, p.y + (h - textSz.y) * 0.5f),
                selected ? ImGui::ColorConvertFloat4ToU32(pal.text_primary) : col,
                label);

    return clicked;
}

// Vibrant modern accent pill button
inline bool AccentButton(const char* label, const ImVec2& size, ImVec4 baseCol, ImVec4 hoverCol) {
    ImGui::PushStyleColor(ImGuiCol_Button, baseCol);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hoverCol);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(baseCol.x * 0.85f, baseCol.y * 0.85f, baseCol.z * 0.85f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(hoverCol.x, hoverCol.y, hoverCol.z, 0.55f));
    bool pressed = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);
    return pressed;
}

// Sleek keyboard-cap hotkey pill (e.g. "Alt + M")
inline void HotkeyPill(const char* key_text, const ThemePalette& pal) {
    ImVec2 sz = ImGui::CalcTextSize(key_text);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float pw = sz.x + 14.0f;
    float ph = sz.y + 6.0f;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + pw, p.y + ph), IM_COL32(18, 25, 42, 255), 5.0f);
    dl->AddRect(p, ImVec2(p.x + pw, p.y + ph), ImGui::ColorConvertFloat4ToU32(pal.border), 5.0f, 0, 1.0f);
    dl->AddText(ImVec2(p.x + 7.0f, p.y + 3.0f), ImGui::ColorConvertFloat4ToU32(pal.accent_hover), key_text);
    ImGui::Dummy(ImVec2(pw, ph));
}

// Live smooth latency bar graph (shows OCR ms + Translation ms clearly!)
inline void DrawLatencyTelemetry(const float* samples, int count, float height, const ThemePalette& pal) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + height), ImGui::ColorConvertFloat4ToU32(pal.bg_input), 8.0f);
    dl->AddRect(p, ImVec2(p.x + w, p.y + height), ImGui::ColorConvertFloat4ToU32(pal.border), 8.0f);

    if (count > 0) {
        float maxV = 220.0f;
        for (int i = 0; i < count; ++i) maxV = std::max(maxV, samples[i]);

        float pad = 8.0f;
        float barGap = 4.0f;
        float barW = std::max(3.0f, (w - pad * 2.0f - barGap * (count - 1)) / count);
        for (int i = 0; i < count; ++i) {
            float v = samples[i];
            float norm = std::clamp(v / maxV, 0.04f, 1.0f);
            float bh = norm * (height - pad * 2.0f);
            float x1 = p.x + pad + i * (barW + barGap);
            float y2 = p.y + height - pad;
            float y1 = y2 - bh;

            ImVec4 barCol = (v <= 5.0f) ? pal.success : ((v <= 180.0f) ? pal.accent : ImVec4(0.96f, 0.62f, 0.04f, 1.0f));
            dl->AddRectFilled(ImVec2(x1, y1), ImVec2(x1 + barW, y2), ImGui::ColorConvertFloat4ToU32(barCol), 3.0f);
        }
    }
    ImGui::Dummy(ImVec2(w, height));
}

}  // namespace lt::ui
