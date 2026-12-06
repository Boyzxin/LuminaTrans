#pragma once

#include <d3d11.h>
#include <windows.h>

#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "config.hpp"
#include "controller.hpp"
#include "overlay_d2d.hpp"
#include "region_selector.hpp"

struct ImFont;

namespace lt {

struct HistoryRow {
    std::string time_str;
    std::string original_utf8;
    std::string translated_utf8;
    std::string badge_utf8;
    int ocr_ms = 0;
    int trans_ms = 0;
    bool cached = false;
};

class MainWindow {
public:
    MainWindow();
    ~MainWindow();

    bool Create(HINSTANCE hInst, bool start_minimized);
    void RenderFrame(const std::wstring* dump_bmp = nullptr);
    void SetActiveTab(int tab) { active_tab_ = tab; }
    bool SaveBackbufferBmp(const std::wstring& path);
    bool IsWindowVisibleToUser() const { return hwnd_ && IsWindowVisible(hwnd_) && !IsIconic(hwnd_); }
    HWND GetHwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    // DirectX 11 + ImGui lifecycle
    bool InitD3D(HWND hwnd);
    void CleanupD3D();
    void CreateRenderTarget();
    void CleanupRenderTarget();
    void InitImGui();
    void ShutdownImGui();

    // UI tabs
    void DrawUI();
    void DrawTitleBar();
    void DrawSidebar();
    void DrawTabDashboard();
    void DrawTabSpeedCursor();
    void DrawTabAiEngines();
    void DrawTabOverlayStyle();
    void DrawTabAudioHistory();

    // Actions & System
    void SyncBuffersFromConfig();
    void SaveAndApplyConfig();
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
    void OnDemoPreview();
    void OnTestConnectionAsync();
    void CopyToClipboardUtf8(const std::string& utf8);

    HINSTANCE hInst_ = nullptr;
    HWND hwnd_ = nullptr;
    float dpi_scale_ = 1.0f;
    int client_w_ = 960;
    int client_h_ = 640;

    // DirectX 11 objects
    ID3D11Device* d3d_device_ = nullptr;
    ID3D11DeviceContext* d3d_ctx_ = nullptr;
    IDXGISwapChain* swap_chain_ = nullptr;
    ID3D11RenderTargetView* main_rtv_ = nullptr;
    bool imgui_ready_ = false;
    bool pending_resize_ = false;
    UINT resize_w_ = 0;
    UINT resize_h_ = 0;

    // Fonts
    ImFont* font_regular_ = nullptr;
    ImFont* font_semibold_ = nullptr;
    ImFont* font_title_ = nullptr;
    ImFont* font_mono_ = nullptr;

    // Core app components
    AppConfig cfg_;
    std::unique_ptr<AppController> controller_;
    OverlayWindowD2D overlay_;
    RegionSelector selector_;

    // UI state
    int active_tab_ = 0;
    bool show_keys_ = false;
    char buf_gemini_key_[256] = {};
    char buf_gemini_model_[128] = {};
    char buf_groq_key_[256] = {};
    char buf_openai_url_[256] = {};
    char buf_openai_key_[256] = {};
    char buf_openai_model_[128] = {};
    char buf_deepl_key_[256] = {};
    char buf_hist_search_[128] = {};

    std::vector<OcrLanguageItem> ocr_langs_;
    std::deque<HistoryRow> history_;
    std::deque<float> latency_samples_;
    int last_ocr_ms_ = 0;
    int last_trans_ms_ = 0;
    bool last_was_cached_ = false;
    int audio_level_pct_ = 0;

    std::string status_utf8_ = "Hazır • Fare Üstü Akıllı Çeviri aktif";
    std::string test_banner_utf8_;
    bool test_banner_ok_ = true;
    bool test_running_ = false;

    std::wstring last_orig_;
    std::wstring last_trans_;
    bool tray_added_ = false;
    bool really_quitting_ = false;
};

}  // namespace lt
