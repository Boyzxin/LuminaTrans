#pragma once

#include <windows.h>

#include <cstdint>
#include <vector>

namespace lt {

struct CapturedFrame {
    int width = 0;
    int height = 0;
    int origin_x = 0;   // Physical screen X
    int origin_y = 0;   // Physical screen Y
    float scale = 1.0f; // Upscale factor applied (e.g., 1.0 or 2.0)
    std::vector<uint8_t> bgra;

    bool IsValid() const { return width > 0 && height > 0 && bgra.size() == static_cast<size_t>(width) * height * 4; }
};

class ScreenCapture {
public:
    // Exact 1:1 physical screen capture (PerMonitorV2 — ZERO DPI drift!)
    static CapturedFrame CaptureRect(const RECT& phys_rect, bool upscale_small = true);

    // Clamp a capture box centered around physical cursor position inside its monitor
    static RECT MakeCursorBox(POINT cursor_phys, int box_w, int box_h);

    // Fast grayscale downsampled Mean Absolute Difference [0..255]
    static double ComputeFrameDiff(const CapturedFrame& a, const CapturedFrame& b);
};

}  // namespace lt
