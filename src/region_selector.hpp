#pragma once

#include <windows.h>

#include <functional>
#include <string>

namespace lt {

// 100% Exact Physical-Pixel Virtual Desktop Region Selector (ZERO DPI drift!)
class RegionSelector {
public:
    using ResultCallback = std::function<void(bool accepted, const RECT& phys_rect)>;

    RegionSelector();
    ~RegionSelector();

    void Start(HINSTANCE hInst, const std::wstring& banner, ResultCallback callback);
    void Cancel();

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);
    void Paint(HDC hdc);
    void CleanupBitmaps();

    HWND hwnd_ = nullptr;
    RECT virtual_rect_{};
    HBITMAP bmp_bright_ = nullptr;
    HBITMAP bmp_dim_ = nullptr;
    std::wstring banner_;
    ResultCallback callback_;

    bool selecting_ = false;
    POINT start_pt_{};  // Local client coordinates
    POINT end_pt_{};
};

}  // namespace lt
