#pragma once

#include <windows.h>

#include <string>

namespace lt {

enum class TranslatorBackend : int {
    GoogleFree = 0,
    GeminiAI = 1,
    OpenAICompat = 2,
    DeepL = 3,
};

enum class OverlayPlacement : int {
    NearCursor = 0,    // Floating tooltip neatly above/below detected text near mouse
    FixedBottom = 1,   // Classic subtitle bar (draggable anywhere)
};

struct AppConfig {
    // Languages
    std::string source_lang = "auto";
    std::string target_lang = "tr";
    std::string ocr_lang_tag = "auto";  // Windows OCR language tag ("auto", "en-US", "ja", ...)

    // Translation engine
    TranslatorBackend backend = TranslatorBackend::GoogleFree;
    std::string gemini_api_key;
    std::string gemini_model = "gemini-2.5-flash-lite";
    std::string openai_base_url = "http://localhost:11434/v1";
    std::string openai_api_key;
    std::string openai_model = "qwen2.5:7b";
    std::string deepl_api_key;
    bool deepl_free_api = true;

    // Live Audio (WASAPI Loopback -> Groq Whisper or Gemini Audio)
    std::string groq_api_key;
    double audio_vad_threshold = 0.015;
    double audio_silence_sec = 0.55;
    double audio_max_chunk_sec = 4.5;

    // Smart Cursor / Hover Mode (mousun üstündeki metni okuma!)
    bool cursor_hover_auto = true;       // Automatically translate when mouse rests on text
    int cursor_dwell_ms = 320;           // Pause duration (ms) before reading under cursor
    int cursor_box_w = 560;              // Physical capture width around cursor
    int cursor_box_h = 220;              // Physical capture height around cursor
    bool smart_noise_filter = true;      // Filter out FPS counters, numbers, single-char junk, already-Turkish text

    // Fixed Region Mode (exact physical pixels!)
    RECT fixed_region = {360, 760, 1560, 960};
    int region_interval_ms = 400;
    double region_diff_threshold = 2.8;

    // Overlay Appearance
    OverlayPlacement placement = OverlayPlacement::NearCursor;
    int font_size = 19;
    int bg_opacity = 215;                // 0..255
    bool show_original = true;
    bool click_through = true;           // Default click-through in hover mode!
    bool exclude_from_capture = true;    // WDA_EXCLUDEFROMCAPTURE so OCR never reads overlay
    int overlay_x = 400;
    int overlay_y = 820;
    int overlay_w = 880;
    int overlay_h = 130;

    // System
    bool start_with_windows = false;
    bool minimize_to_tray = true;

    static std::wstring GetConfigFilePath();
    bool Save() const;
    static AppConfig Load();
    static void ApplyWindowsAutoStart(bool enable);
};

}  // namespace lt
