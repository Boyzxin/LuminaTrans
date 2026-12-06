#include "controller.hpp"

#include <winrt/base.h>

#include <algorithm>
#include <chrono>
#include <cmath>

#include "json_mini.hpp"
#include "screen_capture.hpp"
#include "text_filter.hpp"

namespace lt {

AppController::AppController(HWND notify_hwnd)
    : notify_hwnd_(notify_hwnd), audio_(translator_) {
    // Immediately pre-warm HTTP/2 TLS 1.3 connections in background at startup!
    translator_.PrewarmAsync();
}

AppController::~AppController() { StopAll(); }

void AppController::UpdateConfig(const AppConfig& cfg) {
    {
        std::lock_guard<std::mutex> lock(cfg_mu_);
        cfg_ = cfg;
    }
    translator_.UpdateConfig(cfg);
}

AppConfig AppController::SnapshotConfig() {
    std::lock_guard<std::mutex> lock(cfg_mu_);
    return cfg_;
}

void AppController::PostTranslation(TranslationEvent* ev) {
    if (!notify_hwnd_ || !PostMessageW(notify_hwnd_, WM_APP_TRANSLATION, 0, reinterpret_cast<LPARAM>(ev))) {
        delete ev;
    }
}

void AppController::PostStatus(const std::wstring& msg) {
    if (!notify_hwnd_) return;
    auto* s = new std::wstring(msg);
    if (!PostMessageW(notify_hwnd_, WM_APP_STATUS, 0, reinterpret_cast<LPARAM>(s))) {
        delete s;
    }
}

void AppController::StopAll() {
    StopCursorMode();
    StopRegionMode();
    StopAudioMode();
}

void AppController::StartCursorMode() {
    if (cursor_running_.load()) return;
    cursor_running_.store(true);
    cursor_thread_ = std::thread(&AppController::CursorWorkerLoop, this);
    PostStatus(L"Fare Üstü Akıllı Çeviri aktif — imleci yabancı yazının üstüne getirin (Alt+Q anlık).");
}

void AppController::StopCursorMode() {
    cursor_running_.store(false);
    if (cursor_thread_.joinable()) cursor_thread_.join();
    if (notify_hwnd_) PostMessageW(notify_hwnd_, WM_APP_HIDE_TOOLTIP, 0, 0);
}

void AppController::CursorWorkerLoop() {
    winrt::init_apartment(winrt::apartment_type::multi_threaded);

    POINT anchorPt{};
    GetCursorPos(&anchorPt);
    auto stableSince = std::chrono::steady_clock::now();
    bool scannedAtCurrentRest = false;
    bool tooltipShown = false;
    RECT activeTextRect{};
    std::wstring lastSource;

    while (cursor_running_.load()) {
        Sleep(16);  // 60Hz responsive cursor polling!
        AppConfig cfg = SnapshotConfig();
        if (!cfg.cursor_hover_auto) {
            Sleep(80);
            continue;
        }

        POINT cur{};
        if (!GetCursorPos(&cur)) continue;

        HWND underHwnd = WindowFromPoint(cur);
        if (underHwnd && (underHwnd == notify_hwnd_ || GetAncestor(underHwnd, GA_ROOT) == notify_hwnd_)) {
            if (tooltipShown) {
                tooltipShown = false;
                PostMessageW(notify_hwnd_, WM_APP_HIDE_TOOLTIP, 0, 0);
            }
            anchorPt = cur;
            stableSince = std::chrono::steady_clock::now();
            scannedAtCurrentRest = true;
            continue;
        }

        int moveDist = std::max(std::abs(cur.x - anchorPt.x), std::abs(cur.y - anchorPt.y));

        if (tooltipShown) {
            int dx = 0, dy = 0;
            if (cur.x < activeTextRect.left) dx = activeTextRect.left - cur.x;
            else if (cur.x > activeTextRect.right) dx = cur.x - activeTextRect.right;
            if (cur.y < activeTextRect.top) dy = activeTextRect.top - cur.y;
            else if (cur.y > activeTextRect.bottom) dy = cur.y - activeTextRect.bottom;

            if (dx > 80 || dy > 60) {
                tooltipShown = false;
                lastSource.clear();
                PostMessageW(notify_hwnd_, WM_APP_HIDE_TOOLTIP, 0, 0);
            }
        }

        if (moveDist > 7) {
            anchorPt = cur;
            stableSince = std::chrono::steady_clock::now();
            scannedAtCurrentRest = false;
            continue;
        }

        if (scannedAtCurrentRest) continue;

        auto dwellMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now() - stableSince)
                           .count();
        if (dwellMs < std::clamp(cfg.cursor_dwell_ms, 40, 1200)) continue;

        scannedAtCurrentRest = true;

        RECT box = ScreenCapture::MakeCursorBox(cur, cfg.cursor_box_w, cfg.cursor_box_h);
        CapturedFrame frame = ScreenCapture::CaptureRect(box, true);
        if (!frame.IsValid()) continue;

        OcrExtraction ext = ocr_.ExtractNearCursor(frame, cur, cfg.ocr_lang_tag);
        if (!ext.hit) continue;

        std::wstring cleaned = TextFilter::Clean(ext.text);
        if (cfg.smart_noise_filter && !TextFilter::IsWorthTranslating(cleaned, cfg.target_lang, true)) {
            continue;
        }
        if (tooltipShown && TextFilter::Similarity(cleaned, lastSource) >= 0.88) {
            continue;
        }

        auto tr = translator_.Translate(cleaned);
        if (tr.translated.empty()) continue;

        if (cfg.smart_noise_filter && TextFilter::Similarity(cleaned, tr.translated) >= 0.92) {
            continue;
        }

        lastSource = cleaned;
        activeTextRect = ext.text_screen_rect;
        tooltipShown = true;

        auto* ev = new TranslationEvent();
        ev->original = cleaned;
        ev->translated = tr.translated;
        ev->anchor_rect = ext.text_screen_rect;
        ev->use_tooltip = (cfg.placement == OverlayPlacement::NearCursor);
        ev->ocr_ms = ext.latency_ms;
        ev->trans_ms = tr.latency_ms;
        ev->latency_ms = ext.latency_ms + tr.latency_ms;
        ev->cached = tr.cached;
        ev->badge = L"Fare • " + Utf8ToWide(tr.engine_label) + L" (" +
                    std::to_wstring(ev->ocr_ms) + L"+" + std::to_wstring(ev->trans_ms) + L" ms)";
        PostTranslation(ev);
    }

    winrt::uninit_apartment();
}

void AppController::TranslateUnderCursorNow() {
    POINT cur{};
    if (!GetCursorPos(&cur)) return;
    AppConfig cfg = SnapshotConfig();

    std::thread([this, cur, cfg]() {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        RECT box = ScreenCapture::MakeCursorBox(cur, cfg.cursor_box_w, cfg.cursor_box_h);
        CapturedFrame frame = ScreenCapture::CaptureRect(box, true);
        OcrExtraction ext = ocr_.ExtractNearCursor(frame, cur, cfg.ocr_lang_tag);
        if (!ext.hit) {
            PostStatus(L"İmlecin altında okunabilir metin bulunamadı.");
            winrt::uninit_apartment();
            return;
        }
        std::wstring cleaned = TextFilter::Clean(ext.text);
        if (cleaned.empty()) {
            winrt::uninit_apartment();
            return;
        }
        auto tr = translator_.Translate(cleaned);
        if (!tr.translated.empty()) {
            auto* ev = new TranslationEvent();
            ev->original = cleaned;
            ev->translated = tr.translated;
            ev->anchor_rect = ext.text_screen_rect;
            ev->use_tooltip = (cfg.placement == OverlayPlacement::NearCursor);
            ev->ocr_ms = ext.latency_ms;
            ev->trans_ms = tr.latency_ms;
            ev->latency_ms = ext.latency_ms + tr.latency_ms;
            ev->cached = tr.cached;
            ev->badge = L"Anlık İmleç • " + Utf8ToWide(tr.engine_label) + L" (" +
                        std::to_wstring(ev->ocr_ms) + L"+" + std::to_wstring(ev->trans_ms) + L" ms)";
            PostTranslation(ev);
        } else {
            PostStatus(L"Çeviri alınamadı: " + Utf8ToWide(tr.error));
        }
        winrt::uninit_apartment();
    }).detach();
}

void AppController::StartRegionMode() {
    if (region_running_.load()) return;
    region_running_.store(true);
    region_force_scan_.store(true);
    region_thread_ = std::thread(&AppController::RegionWorkerLoop, this);
    PostStatus(L"Sabit Bölge İzleme aktif (Alt+R ile bölgeyi değiştirebilirsiniz).");
}

void AppController::StopRegionMode() {
    region_running_.store(false);
    if (region_thread_.joinable()) region_thread_.join();
}

void AppController::RegionWorkerLoop() {
    winrt::init_apartment(winrt::apartment_type::multi_threaded);

    CapturedFrame prevFrame;
    std::wstring lastSource;

    while (region_running_.load()) {
        auto loopStart = std::chrono::steady_clock::now();
        AppConfig cfg = SnapshotConfig();

        int rw = cfg.fixed_region.right - cfg.fixed_region.left;
        int rh = cfg.fixed_region.bottom - cfg.fixed_region.top;
        if (rw >= 20 && rh >= 14) {
            CapturedFrame frame = ScreenCapture::CaptureRect(cfg.fixed_region, true);
            bool forced = region_force_scan_.exchange(false);
            double diff = forced ? 255.0 : ScreenCapture::ComputeFrameDiff(frame, prevFrame);

            if (frame.IsValid() && (forced || diff >= cfg.region_diff_threshold)) {
                prevFrame = std::move(frame);
                OcrExtraction ext = ocr_.ExtractRegion(prevFrame, cfg.ocr_lang_tag);
                if (ext.hit) {
                    std::wstring cleaned = TextFilter::Clean(ext.text);
                    bool ok = !cleaned.empty();
                    if (ok && cfg.smart_noise_filter) {
                        ok = TextFilter::IsWorthTranslating(cleaned, cfg.target_lang, false);
                    }
                    if (ok && (forced || TextFilter::Similarity(cleaned, lastSource) < 0.88)) {
                        lastSource = cleaned;
                        auto tr = translator_.Translate(cleaned);
                        if (!tr.translated.empty()) {
                            auto* ev = new TranslationEvent();
                            ev->original = cleaned;
                            ev->translated = tr.translated;
                            ev->anchor_rect = cfg.fixed_region;
                            ev->use_tooltip = false;
                            ev->ocr_ms = ext.latency_ms;
                            ev->trans_ms = tr.latency_ms;
                            ev->latency_ms = ext.latency_ms + tr.latency_ms;
                            ev->cached = tr.cached;
                            ev->badge = L"Bölge • " + Utf8ToWide(tr.engine_label) + L" (" +
                                        std::to_wstring(ev->ocr_ms) + L"+" + std::to_wstring(ev->trans_ms) + L" ms)";
                            PostTranslation(ev);
                        }
                    }
                }
            }
        }

        int intervalMs = std::clamp(cfg.region_interval_ms, 100, 2000);
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now() - loopStart)
                           .count();
        int remain = intervalMs - static_cast<int>(elapsed);
        while (remain > 0 && region_running_.load()) {
            int step = std::min(30, remain);
            Sleep(step);
            remain -= step;
        }
    }

    winrt::uninit_apartment();
}

void AppController::TranslateRectOnce(const RECT& phys_rect) {
    AppConfig cfg = SnapshotConfig();
    PostStatus(L"Seçilen alan okunuyor...");
    std::thread([this, phys_rect, cfg]() {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        CapturedFrame frame = ScreenCapture::CaptureRect(phys_rect, true);
        OcrExtraction ext = ocr_.ExtractRegion(frame, cfg.ocr_lang_tag);
        if (!ext.hit) {
            PostStatus(L"Seçilen bölgede okunabilir yazı bulunamadı.");
            winrt::uninit_apartment();
            return;
        }
        std::wstring cleaned = TextFilter::Clean(ext.text);
        auto tr = translator_.Translate(cleaned);
        if (!tr.translated.empty()) {
            auto* ev = new TranslationEvent();
            ev->original = cleaned;
            ev->translated = tr.translated;
            ev->anchor_rect = phys_rect;
            ev->use_tooltip = (cfg.placement == OverlayPlacement::NearCursor);
            ev->ocr_ms = ext.latency_ms;
            ev->trans_ms = tr.latency_ms;
            ev->latency_ms = ext.latency_ms + tr.latency_ms;
            ev->cached = tr.cached;
            ev->badge = L"Tek Sefer • " + Utf8ToWide(tr.engine_label) + L" (" +
                        std::to_wstring(ev->ocr_ms) + L"+" + std::to_wstring(ev->trans_ms) + L" ms)";
            PostTranslation(ev);
        } else {
            PostStatus(L"Çeviri başarısız: " + Utf8ToWide(tr.error));
        }
        winrt::uninit_apartment();
    }).detach();
}

bool AppController::StartAudioMode() {
    AppConfig cfg = SnapshotConfig();
    return audio_.Start(
        cfg,
        [this](const std::wstring& orig, const std::wstring& trans, const std::string& meta, int ms) {
            auto* ev = new TranslationEvent();
            ev->original = orig;
            ev->translated = trans;
            ev->use_tooltip = false;
            ev->ocr_ms = 0;
            ev->trans_ms = ms;
            ev->latency_ms = ms;
            ev->badge = L"Ses • " + Utf8ToWide(meta) + L" (" + std::to_wstring(ms) + L" ms)";
            PostTranslation(ev);
        },
        [this](float lvl) {
            if (notify_hwnd_) {
                PostMessageW(notify_hwnd_, WM_APP_AUDIO_LEVEL, static_cast<WPARAM>(lvl * 100.0f), 0);
            }
        },
        [this](const std::wstring& st) { PostStatus(st); });
}

void AppController::StopAudioMode() { audio_.Stop(); }

}  // namespace lt
