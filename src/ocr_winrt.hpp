#pragma once

#include <windows.h>

#include <string>
#include <vector>

#include "screen_capture.hpp"

namespace lt {

struct OcrLineBox {
    std::wstring text;
    RECT screen_rect{};  // Exact physical screen pixels!
};

struct OcrExtraction {
    std::wstring text;
    RECT text_screen_rect{};  // Tight physical bounding rect of the matched text cluster
    int latency_ms = 0;
    bool hit = false;
};

struct OcrLanguageItem {
    std::string tag;
    std::wstring display_name;
};

class WinRtOcrEngine {
public:
    static std::vector<OcrLanguageItem> ListInstalledLanguages();

    // Recognize ALL lines in a captured frame with physical screen coordinates
    std::vector<OcrLineBox> RecognizeLines(const CapturedFrame& frame, const std::string& lang_tag, int& out_ms);

    // SMART CURSOR-TARGETED OCR:
    // Picks ONLY the text line directly under/touching the mouse cursor + its cohesive paragraph!
    // Ignores unrelated HUD elements, minimaps, buttons, and empty backgrounds!
    OcrExtraction ExtractNearCursor(const CapturedFrame& frame, POINT cursor_phys, const std::string& lang_tag);

    // Full-region OCR (for Fixed Region & Quick Snap modes)
    OcrExtraction ExtractRegion(const CapturedFrame& frame, const std::string& lang_tag);
};

}  // namespace lt
