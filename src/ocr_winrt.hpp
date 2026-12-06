#pragma once

#include <windows.h>

#include <mutex>
#include <string>
#include <vector>

#include "screen_capture.hpp"

namespace lt {

struct OcrLineBox {
    std::wstring text;
    RECT screen_rect{};
};

struct OcrExtraction {
    std::wstring text;
    RECT text_screen_rect{};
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

    std::vector<OcrLineBox> RecognizeLines(const CapturedFrame& frame, const std::string& lang_tag, int& out_ms);
    OcrExtraction ExtractNearCursor(const CapturedFrame& frame, POINT cursor_phys, const std::string& lang_tag);
    OcrExtraction ExtractRegion(const CapturedFrame& frame, const std::string& lang_tag);

private:
    std::mutex cache_mu_;
    std::string cached_tag_;
    void* cached_engine_abi_ = nullptr;  // Held via internal WinRT cache in .cpp
};

}  // namespace lt
