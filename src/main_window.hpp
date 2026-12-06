#pragma once

#include <windows.h>

#include <memory>
#include <string>
#include <vector>

#include "config.hpp"
#include "controller.hpp"
#include "overlay_d2d.hpp"
#include "region_selector.hpp"

namespace lt {

class MainWindow {
public:
    MainWindow();
    ~MainWindow();

    bool Create(HINSTANCE hInst, bool start_minimized);
    HWND GetHwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    void CreateControls();
    void LoadConfigToControls();
    void SaveControlsToConfig();
    void RegisterGlobalHotkeys();
    void UnregisterGlobalHotkeys();
    void AddTrayIcon();
    void RemoveTrayIcon();
    void ShowTrayMenu();

    void OnToggleCursorMode();
    void OnToggleRegionMode();
    void OnSelectFixedRegion();
    void OnQuickSnap();
    void OnToggleAudioMode();
    void OnToggleClickThrough();
    void OnToggleOverlayVisible();
    void OnTestConnection();
    void OnCopyLast();
    void OnClearHistory();
    void OnOpenWindowsOcrSettings();

    void UpdateModeButtons();
    void SetStatusText(const std::wstring& text);
    void AppendHistory(const std::wstring& orig, const std::wstring& trans, const std::wstring& badge);
    int S(int px) const;  // DPI-aware pixel scaler

    HINSTANCE hInst_ = nullptr;
    HWND hwnd_ = nullptr;
    UINT dpi_ = 96;
    AppConfig cfg_;

    std::unique_ptr<AppController> controller_;
    OverlayWindowD2D overlay_;
    RegionSelector selector_;

    // GDI styling resources (Modern Windows 11 Dark Palette)
    HBRUSH br_bg_ = nullptr;
    HBRUSH br_card_ = nullptr;
    HBRUSH br_input_ = nullptr;
    HFONT font_title_ = nullptr;
    HFONT font_bold_ = nullptr;
    HFONT font_reg_ = nullptr;
    HFONT font_small_ = nullptr;

    // Controls
    HWND btn_cursor_ = nullptr;
    HWND btn_cursor_now_ = nullptr;
    HWND btn_region_ = nullptr;
    HWND btn_select_region_ = nullptr;
    HWND btn_snap_ = nullptr;
    HWND btn_audio_ = nullptr;
    HWND btn_lock_ = nullptr;
    HWND btn_hide_ov_ = nullptr;
    HWND btn_demo_ = nullptr;

    HWND cmb_src_ = nullptr;
    HWND cmb_tgt_ = nullptr;
    HWND cmb_engine_ = nullptr;
    HWND cmb_ocr_lang_ = nullptr;
    HWND cmb_placement_ = nullptr;
    HWND btn_ocr_packs_ = nullptr;

    HWND chk_hover_auto_ = nullptr;
    HWND chk_noise_filter_ = nullptr;
    HWND chk_show_orig_ = nullptr;
    HWND chk_exclude_cap_ = nullptr;
    HWND chk_autostart_ = nullptr;

    HWND edt_dwell_ = nullptr;
    HWND edt_font_size_ = nullptr;
    HWND edt_opacity_ = nullptr;

    HWND edt_gemini_key_ = nullptr;
    HWND edt_groq_key_ = nullptr;
    HWND edt_openai_url_ = nullptr;
    HWND edt_openai_model_ = nullptr;
    HWND edt_deepl_key_ = nullptr;

    HWND btn_save_ = nullptr;
    HWND btn_test_ = nullptr;
    HWND btn_copy_ = nullptr;
    HWND btn_clear_ = nullptr;
    HWND edt_history_ = nullptr;
    HWND lbl_status_ = nullptr;
    HWND lbl_region_ = nullptr;
    HWND lbl_audio_lvl_ = nullptr;

    std::vector<std::string> ocr_lang_tags_;
    std::wstring last_orig_;
    std::wstring last_trans_;
    bool tray_added_ = false;
    bool really_quitting_ = false;
};

}  // namespace lt
