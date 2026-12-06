#pragma once

#include <d2d1.h>
#include <dwrite.h>
#include <windows.h>

#include <functional>
#include <string>

#include "config.hpp"

namespace lt {

class OverlayWindowD2D {
public:
    OverlayWindowD2D();
    ~OverlayWindowD2D();

    bool Create(HINSTANCE hInst, const AppConfig& cfg);
    void Destroy();

    void ApplyConfig(const AppConfig& cfg);
    void SetClickThrough(bool enabled);

    // Show subtitle in Tooltip Mode (auto-sized neatly above/below anchor_rect near cursor!)
    void ShowNearRect(
        const RECT& anchor_screen_rect,
        const std::wstring& original,
        const std::wstring& translated,
        const std::wstring& badge);

    // Show subtitle in Fixed Bar Mode (at saved overlay_x/y/w/h)
    void ShowFixed(
        const std::wstring& original,
        const std::wstring& translated,
        const std::wstring& badge);

    void Hide();
    bool IsVisible() const;
    HWND GetHwnd() const { return hwnd_; }
    RECT GetCurrentRect() const;

    void SetGeometryChangedCallback(std::function<void(const RECT&)> cb) { on_geom_changed_ = std::move(cb); }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    void EnsureD2D();
    void ReleaseD2D();
    void RenderLayered();
    SIZE MeasureTooltipSize(const std::wstring& original, const std::wstring& translated, int max_w);

    HWND hwnd_ = nullptr;
    AppConfig cfg_;
    std::wstring original_;
    std::wstring translated_;
    std::wstring badge_;
    bool tooltip_mode_ = true;

    ID2D1Factory* d2d_factory_ = nullptr;
    IDWriteFactory* dwrite_factory_ = nullptr;
    ID2D1DCRenderTarget* dc_rt_ = nullptr;

    bool dragging_ = false;
    POINT drag_start_cursor_{};
    RECT drag_start_rect_{};

    std::function<void(const RECT&)> on_geom_changed_;
};

}  // namespace lt
