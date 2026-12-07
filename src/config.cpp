#include "config.hpp"

#include <shlobj.h>

#include <algorithm>
#include <fstream>
#include <sstream>

#include "json_mini.hpp"

namespace lt {

std::wstring AppConfig::GetAppDataDir() {
    PWSTR appData = nullptr;
    std::wstring dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appData)) && appData) {
        dir = std::wstring(appData) + L"\\LuminaTrans";
        CoTaskMemFree(appData);
    } else {
        dir = L".";
    }
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

std::wstring AppConfig::GetConfigFilePath() {
    return GetAppDataDir() + L"\\config.json";
}

std::wstring AppConfig::GetCacheFilePath() {
    return GetAppDataDir() + L"\\cache_v3.tsv";
}

bool AppConfig::Save() const {
    std::ostringstream oss;
    oss << "{\n"
        << "  \"config_version\": 4,\n"
        << "  \"source_lang\": \"" << JsonEscape(source_lang) << "\",\n"
        << "  \"target_lang\": \"" << JsonEscape(target_lang) << "\",\n"
        << "  \"ocr_lang_tag\": \"" << JsonEscape(ocr_lang_tag) << "\",\n"
        << "  \"backend\": " << static_cast<int>(backend) << ",\n"
        << "  \"gemini_api_key\": \"" << JsonEscape(gemini_api_key) << "\",\n"
        << "  \"gemini_model\": \"" << JsonEscape(gemini_model) << "\",\n"
        << "  \"openai_base_url\": \"" << JsonEscape(openai_base_url) << "\",\n"
        << "  \"openai_api_key\": \"" << JsonEscape(openai_api_key) << "\",\n"
        << "  \"openai_model\": \"" << JsonEscape(openai_model) << "\",\n"
        << "  \"deepl_api_key\": \"" << JsonEscape(deepl_api_key) << "\",\n"
        << "  \"deepl_free_api\": " << (deepl_free_api ? "true" : "false") << ",\n"
        << "  \"groq_api_key\": \"" << JsonEscape(groq_api_key) << "\",\n"
        << "  \"audio_vad_threshold\": " << audio_vad_threshold << ",\n"
        << "  \"audio_silence_sec\": " << audio_silence_sec << ",\n"
        << "  \"audio_max_chunk_sec\": " << audio_max_chunk_sec << ",\n"
        << "  \"cursor_hover_auto\": " << (cursor_hover_auto ? "true" : "false") << ",\n"
        << "  \"cursor_dwell_ms\": " << cursor_dwell_ms << ",\n"
        << "  \"cursor_box_w\": " << cursor_box_w << ",\n"
        << "  \"cursor_box_h\": " << cursor_box_h << ",\n"
        << "  \"smart_noise_filter\": " << (smart_noise_filter ? "true" : "false") << ",\n"
        << "  \"disk_cache_enabled\": " << (disk_cache_enabled ? "true" : "false") << ",\n"
        << "  \"fixed_left\": " << fixed_region.left << ",\n"
        << "  \"fixed_top\": " << fixed_region.top << ",\n"
        << "  \"fixed_right\": " << fixed_region.right << ",\n"
        << "  \"fixed_bottom\": " << fixed_region.bottom << ",\n"
        << "  \"region_interval_ms\": " << region_interval_ms << ",\n"
        << "  \"region_diff_threshold\": " << region_diff_threshold << ",\n"
        << "  \"placement\": " << static_cast<int>(placement) << ",\n"
        << "  \"font_size\": " << font_size << ",\n"
        << "  \"bg_opacity\": " << bg_opacity << ",\n"
        << "  \"show_original\": " << (show_original ? "true" : "false") << ",\n"
        << "  \"click_through\": " << (click_through ? "true" : "false") << ",\n"
        << "  \"exclude_from_capture\": " << (exclude_from_capture ? "true" : "false") << ",\n"
        << "  \"accent_preset\": " << accent_preset << ",\n"
        << "  \"holiday_snow_enabled\": " << (holiday_snow_enabled ? "true" : "false") << ",\n"
        << "  \"overlay_x\": " << overlay_x << ",\n"
        << "  \"overlay_y\": " << overlay_y << ",\n"
        << "  \"overlay_w\": " << overlay_w << ",\n"
        << "  \"overlay_h\": " << overlay_h << ",\n"
        << "  \"start_with_windows\": " << (start_with_windows ? "true" : "false") << ",\n"
        << "  \"minimize_to_tray\": " << (minimize_to_tray ? "true" : "false") << "\n"
        << "}\n";

    std::wstring path = GetConfigFilePath();
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) return false;
    std::string data = oss.str();
    ofs.write(data.data(), static_cast<std::streamsize>(data.size()));
    return ofs.good();
}

AppConfig AppConfig::Load() {
    AppConfig cfg;
    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    if (sw > 0 && sh > 0) {
        cfg.fixed_region = {sw / 5, sh - (sh / 4), sw - (sw / 5), sh - (sh / 14)};
        cfg.overlay_w = std::min(920, std::max(520, (sw * 55) / 100));
        cfg.overlay_h = 130;
        cfg.overlay_x = (sw - cfg.overlay_w) / 2;
        cfg.overlay_y = sh - cfg.overlay_h - 48;
    }

    std::wstring path = GetConfigFilePath();
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        cfg.Save();
        return cfg;
    }
    std::stringstream ss;
    ss << ifs.rdbuf();
    JsonValue root;
    if (!JsonParser::Parse(ss.str(), root) || !root.IsObject()) {
        return cfg;
    }

    cfg.source_lang = root.GetString("source_lang", cfg.source_lang);
    cfg.target_lang = root.GetString("target_lang", cfg.target_lang);
    cfg.ocr_lang_tag = root.GetString("ocr_lang_tag", cfg.ocr_lang_tag);
    cfg.backend = static_cast<TranslatorBackend>(root.GetInt("backend", static_cast<int>(cfg.backend)));
    cfg.gemini_api_key = root.GetString("gemini_api_key", cfg.gemini_api_key);
    cfg.gemini_model = root.GetString("gemini_model", cfg.gemini_model);
    cfg.openai_base_url = root.GetString("openai_base_url", cfg.openai_base_url);
    cfg.openai_api_key = root.GetString("openai_api_key", cfg.openai_api_key);
    cfg.openai_model = root.GetString("openai_model", cfg.openai_model);
    cfg.deepl_api_key = root.GetString("deepl_api_key", cfg.deepl_api_key);
    cfg.deepl_free_api = root.GetBool("deepl_free_api", cfg.deepl_free_api);
    cfg.groq_api_key = root.GetString("groq_api_key", cfg.groq_api_key);
    cfg.audio_vad_threshold = root.GetDouble("audio_vad_threshold", cfg.audio_vad_threshold);
    cfg.audio_silence_sec = root.GetDouble("audio_silence_sec", cfg.audio_silence_sec);
    cfg.audio_max_chunk_sec = root.GetDouble("audio_max_chunk_sec", cfg.audio_max_chunk_sec);
    int cfgVer = root.GetInt("config_version", 2);
    cfg.cursor_hover_auto = root.GetBool("cursor_hover_auto", cfg.cursor_hover_auto);
    if (cfgVer >= 3) {
        cfg.cursor_dwell_ms = std::min(root.GetInt("cursor_dwell_ms", cfg.cursor_dwell_ms), 1200);
        cfg.cursor_box_w = root.GetInt("cursor_box_w", cfg.cursor_box_w);
        cfg.cursor_box_h = root.GetInt("cursor_box_h", cfg.cursor_box_h);
        cfg.region_interval_ms = root.GetInt("region_interval_ms", cfg.region_interval_ms);
    } else {
        // Migrate old v2 slow defaults (320ms/400ms) -> new ultra-fast v3 defaults (110ms/220ms)!
        cfg.cursor_dwell_ms = 110;
        cfg.cursor_box_w = 480;
        cfg.cursor_box_h = 180;
        cfg.region_interval_ms = 220;
    }
    cfg.smart_noise_filter = root.GetBool("smart_noise_filter", cfg.smart_noise_filter);
    cfg.disk_cache_enabled = root.GetBool("disk_cache_enabled", cfg.disk_cache_enabled);
    cfg.fixed_region.left = root.GetInt("fixed_left", cfg.fixed_region.left);
    cfg.fixed_region.top = root.GetInt("fixed_top", cfg.fixed_region.top);
    cfg.fixed_region.right = root.GetInt("fixed_right", cfg.fixed_region.right);
    cfg.fixed_region.bottom = root.GetInt("fixed_bottom", cfg.fixed_region.bottom);
    cfg.region_diff_threshold = root.GetDouble("region_diff_threshold", cfg.region_diff_threshold);
    cfg.placement = static_cast<OverlayPlacement>(root.GetInt("placement", static_cast<int>(cfg.placement)));
    cfg.font_size = root.GetInt("font_size", cfg.font_size);
    cfg.bg_opacity = root.GetInt("bg_opacity", cfg.bg_opacity);
    cfg.show_original = root.GetBool("show_original", cfg.show_original);
    cfg.click_through = root.GetBool("click_through", cfg.click_through);
    cfg.exclude_from_capture = root.GetBool("exclude_from_capture", cfg.exclude_from_capture);
    cfg.accent_preset = (cfgVer >= 4) ? root.GetInt("accent_preset", 0) : 0;  // Default to Noel Gecesi on v3.5 upgrade!
    cfg.holiday_snow_enabled = root.GetBool("holiday_snow_enabled", true);
    cfg.overlay_x = root.GetInt("overlay_x", cfg.overlay_x);
    cfg.overlay_y = root.GetInt("overlay_y", cfg.overlay_y);
    cfg.overlay_w = root.GetInt("overlay_w", cfg.overlay_w);
    cfg.overlay_h = root.GetInt("overlay_h", cfg.overlay_h);
    cfg.start_with_windows = root.GetBool("start_with_windows", cfg.start_with_windows);
    cfg.minimize_to_tray = root.GetBool("minimize_to_tray", cfg.minimize_to_tray);
    if (cfgVer < 4) cfg.Save();
    return cfg;
}

void AppConfig::ApplyWindowsAutoStart(bool enable) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &hKey) != ERROR_SUCCESS) {
        return;
    }
    if (enable) {
        wchar_t exePath[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        std::wstring cmd = std::wstring(L"\"") + exePath + L"\" --minimized";
        RegSetValueExW(
            hKey,
            L"LuminaTransAI",
            0,
            REG_SZ,
            reinterpret_cast<const BYTE*>(cmd.c_str()),
            static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(hKey, L"LuminaTransAI");
    }
    RegCloseKey(hKey);
}

}  // namespace lt
