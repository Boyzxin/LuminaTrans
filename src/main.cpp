#include <windows.h>
#include <commctrl.h>
#include <winrt/base.h>

#include <fstream>

#include "config.hpp"
#include "json_mini.hpp"
#include "main_window.hpp"
#include "ocr_winrt.hpp"
#include "text_filter.hpp"
#include "translator.hpp"

namespace {

int RunSelfTest() {
    winrt::init_apartment(winrt::apartment_type::multi_threaded);

    const int w = 780, h = 240;
    HDC screenDC = GetDC(nullptr);
    HDC memDC = CreateCompatibleDC(screenDC);
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ oldBmp = SelectObject(memDC, bmp);

    RECT full{0, 0, w, h};
    HBRUSH bg = CreateSolidBrush(RGB(18, 22, 34));
    FillRect(memDC, &full, bg);
    DeleteObject(bg);

    SetBkMode(memDC, TRANSPARENT);
    SetTextColor(memDC, RGB(245, 248, 255));
    HFONT fMain = CreateFontW(-30, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
    HGDIOBJ oldF = SelectObject(memDC, fMain);
    RECT r1{30, 28, 740, 72};
    RECT r2{30, 72, 740, 118};
    DrawTextW(memDC, L"Press E to open the Ancient Gate.", -1, &r1, DT_LEFT | DT_SINGLELINE);
    DrawTextW(memDC, L"Warning: A powerful Boss awaits inside!", -1, &r2, DT_LEFT | DT_SINGLELINE);

    HFONT fHud = CreateFontW(-20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
    SelectObject(memDC, fHud);
    SetTextColor(memDC, RGB(80, 240, 120));
    RECT rFps{620, 190, 760, 225};
    DrawTextW(memDC, L"144 FPS", -1, &rFps, DT_LEFT | DT_SINGLELINE);
    SelectObject(memDC, oldF);
    DeleteObject(fMain);
    DeleteObject(fHud);

    lt::CapturedFrame frame;
    frame.width = w;
    frame.height = h;
    frame.origin_x = 100;
    frame.origin_y = 100;
    frame.scale = 1.0f;
    frame.bgra.resize(static_cast<size_t>(w) * h * 4);
    memcpy(frame.bgra.data(), bits, frame.bgra.size());
    for (size_t i = 3; i < frame.bgra.size(); i += 4) frame.bgra[i] = 255;

    SelectObject(memDC, oldBmp);
    DeleteObject(bmp);
    DeleteDC(memDC);
    ReleaseDC(nullptr, screenDC);

    lt::WinRtOcrEngine ocr;
    // Warm up cached WinRT OcrEngine once (like real app!)
    ocr.ExtractNearCursor(frame, POINT{280, 148}, "auto");
    // Now measure steady-state OCR latency!
    auto extText = ocr.ExtractNearCursor(frame, POINT{280, 148}, "auto");
    auto extEmpty = ocr.ExtractNearCursor(frame, POINT{500, 280}, "auto");
    auto extFps = ocr.ExtractNearCursor(frame, POINT{760, 305}, "auto");

    std::wstring cleanedText = lt::TextFilter::Clean(extText.text);
    bool textValid = lt::TextFilter::IsWorthTranslating(cleanedText, "tr", true);
    bool fpsFilteredOut = !lt::TextFilter::IsWorthTranslating(lt::TextFilter::Clean(extFps.text), "tr", true);

    lt::AppConfig cfg;
    lt::TranslatorEngine tr;
    tr.UpdateConfig(cfg);
    tr.ClearCache(false);
    // Pre-warm all 3 HTTP/2 TLS 1.3 hosts concurrently (same as real app startup!)
    tr.PrewarmAsync();
    Sleep(900);
    auto trWarm = tr.Translate(cleanedText, "en");
    auto trCached = tr.Translate(cleanedText, "en");

    std::ofstream log("selftest_result.txt", std::ios::binary | std::ios::trunc);
    log << "OCR_WARM_HIT=" << (extText.hit ? "true" : "false") << " (" << extText.latency_ms << " ms)\n"
        << "OCR_TEXT=" << lt::WideToUtf8(cleanedText) << "\n"
        << "OCR_EMPTY_HIT=" << (extEmpty.hit ? "true" : "false") << "\n"
        << "OCR_FPS_FILTERED_OUT=" << (fpsFilteredOut ? "true" : "false") << "\n"
        << "TRANS_WARM_HTTP2=" << trWarm.engine_label << " (" << trWarm.latency_ms << " ms)\n"
        << "TRANS_CACHED=" << trCached.engine_label << " (" << trCached.latency_ms << " ms)\n"
        << "TRANS_OUT=" << lt::WideToUtf8(trWarm.translated) << "\n";
    log.close();

    lt::WinHttpClient::Shutdown();
    winrt::uninit_apartment();
    return (extText.hit && textValid && !extEmpty.hit && fpsFilteredOut && !trWarm.translated.empty() && trCached.cached) ? 0 : 2;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR lpCmdLine, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    if (lpCmdLine && wcsstr(lpCmdLine, L"--selftest") != nullptr) {
        return RunSelfTest();
    }

    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"Global\\LuminaTransAI_Mutex_v2");
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(L"LuminaTransMainWindowClass_v3", nullptr);
        if (existing) {
            ShowWindow(existing, SW_RESTORE);
            SetForegroundWindow(existing);
        }
        CloseHandle(hMutex);
        return 0;
    }

    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES};
    InitCommonControlsEx(&icc);
    winrt::init_apartment(winrt::apartment_type::single_threaded);

    bool startMinimized = (lpCmdLine && wcsstr(lpCmdLine, L"--minimized") != nullptr);
    bool dumpUi = (lpCmdLine && wcsstr(lpCmdLine, L"--dump-ui") != nullptr);

    {
        lt::MainWindow mainWin;
        if (!mainWin.Create(hInstance, startMinimized && !dumpUi)) {
            MessageBoxW(nullptr, L"LuminaTrans AI DirectX 11 penceresi başlatılamadı.", L"Hata", MB_ICONERROR);
            if (hMutex) CloseHandle(hMutex);
            winrt::uninit_apartment();
            return 1;
        }

        if (dumpUi) {
            for (int tab = 0; tab < 5; ++tab) {
                mainWin.SetActiveTab(tab);
                for (int f = 0; f < 3; ++f) mainWin.RenderFrame();
                std::wstring outPath = L"ui_tab_" + std::to_wstring(tab) + L".bmp";
                mainWin.RenderFrame(&outPath);
            }
            DestroyWindow(mainWin.GetHwnd());
        } else {
            // Smart hybrid message loop:
            // - Visible: smooth 60Hz VSync DirectX 11 Dear ImGui rendering
            // - Minimized to System Tray while gaming: blocks cleanly on GetMessageW -> 0.0% GPU / 0.0% CPU!
            bool running = true;
            MSG msg{};
            while (running) {
                if (!mainWin.IsWindowVisibleToUser()) {
                    if (GetMessageW(&msg, nullptr, 0, 0) <= 0) break;
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                    continue;
                }
                while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                    if (msg.message == WM_QUIT) {
                        running = false;
                        break;
                    }
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
                if (!running) break;
                mainWin.RenderFrame();
            }
        }
    }

    winrt::uninit_apartment();
    if (hMutex) {
        ReleaseMutex(hMutex);
        CloseHandle(hMutex);
    }
    return 0;
}
