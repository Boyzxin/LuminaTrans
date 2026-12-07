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
    NearCursor = 0,
    FixedBottom = 1,
};

struct AppConfig {
    // Languages
    std::string source_lang = "auto";
    std::string target_lang = "tr";
    std::string ocr_lang_tag = "auto";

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
    double audio_silence_sec = 0.50;
    double audio_max_chunk_sec = 4.0;

    // Ultra-Fast Smart Cursor / Hover Mode
    bool cursor_hover_auto = true;
    int cursor_dwell_ms = 110;           // Snappy 110ms pause (down from 320ms!)
    int cursor_box_w = 480;              // Tighter focused box = faster 10-15ms OCR!
    int cursor_box_h = 180;
    bool smart_noise_filter = true;
    bool disk_cache_enabled = true;      // Persistent 0ms disk cache across sessions!

    // Fixed Region Mode (exact 1:1 physical pixels)
    RECT fixed_region = {360, 760, 1560, 960};
    int region_interval_ms = 220;        // Faster region polling (was 400ms)
    double region_diff_threshold = 2.6;

    // Overlay Appearance
    OverlayPlacement placement = OverlayPlacement::NearCursor;
    int font_size = 19;
    int bg_opacity = 220;
    bool show_original = true;
    bool click_through = true;
    bool exclude_from_capture = true;
    int accent_preset = 0;               // 0=Noel Gecesi, 1=Kuzey Işıkları, 2=Altın Yılbaşı, 3=Elektrik Cyan, 4=Neon Mor
    bool holiday_snow_enabled = true;    // Animated DX11 snowfall & twinkling Christmas string lights!
    int overlay_x = 400;
    int overlay_y = 820;
    int overlay_w = 880;
    int overlay_h = 130;

    // System
    bool start_with_windows = false;
    bool minimize_to_tray = true;

    static std::wstring GetAppDataDir();
    static std::wstring GetConfigFilePath();
    static std::wstring GetCacheFilePath();
    bool Save() const;
    static AppConfig Load();
    static void ApplyWindowsAutoStart(bool enable);
};

}  // namespace lt
