#pragma once

#include <windows.h>

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#include "audio_wasapi.hpp"
#include "config.hpp"
#include "ocr_winrt.hpp"
#include "translator.hpp"

namespace lt {

constexpr UINT WM_APP_TRANSLATION = WM_APP + 10;
constexpr UINT WM_APP_HIDE_TOOLTIP = WM_APP + 11;
constexpr UINT WM_APP_STATUS = WM_APP + 12;
constexpr UINT WM_APP_AUDIO_LEVEL = WM_APP + 13;

struct TranslationEvent {
    std::wstring original;
    std::wstring translated;
    std::wstring badge;
    RECT anchor_rect{};
    bool use_tooltip = true;
    int latency_ms = 0;
};

class AppController {
public:
    explicit AppController(HWND notify_hwnd);
    ~AppController();

    void UpdateConfig(const AppConfig& cfg);
    TranslatorEngine& GetTranslator() { return translator_; }

    // Mode 1: Smart Cursor / Hover Mode (mousun üstündeki metni okuma!)
    void StartCursorMode();
    void StopCursorMode();
    bool IsCursorModeRunning() const { return cursor_running_.load(); }
    void TranslateUnderCursorNow();

    // Mode 2: Fixed Screen Region Mode
    void StartRegionMode();
    void StopRegionMode();
    bool IsRegionModeRunning() const { return region_running_.load(); }
    void TriggerRegionRescan() { region_force_scan_.store(true); }

    // Mode 3: One-shot Quick Snap
    void TranslateRectOnce(const RECT& phys_rect);

    // Mode 4: Live System Audio (YouTube / Games WASAPI Loopback)
    bool StartAudioMode();
    void StopAudioMode();
    bool IsAudioModeRunning() const { return audio_.IsRunning(); }

    void StopAll();

private:
    void CursorWorkerLoop();
    void RegionWorkerLoop();
    void PostTranslation(TranslationEvent* ev);
    void PostStatus(const std::wstring& msg);
    AppConfig SnapshotConfig();

    HWND notify_hwnd_ = nullptr;
    std::mutex cfg_mu_;
    AppConfig cfg_;

    TranslatorEngine translator_;
    WinRtOcrEngine ocr_;
    WasapiAudioTranslator audio_;

    std::atomic<bool> cursor_running_{false};
    std::thread cursor_thread_;

    std::atomic<bool> region_running_{false};
    std::atomic<bool> region_force_scan_{false};
    std::thread region_thread_;
};

}  // namespace lt
