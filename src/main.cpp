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

    // Render an in-memory BGRA32 game scene (Dialogue block + distant "144 FPS" HUD noise)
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
    // Test 1: Cursor hovering on dialogue line 1 (100 + 180, 100 + 48)
    auto extText = ocr.ExtractNearCursor(frame, POINT{280, 148}, "auto");
    // Test 2: Cursor hovering on empty dark space (100 + 400, 100 + 180)
    auto extEmpty = ocr.ExtractNearCursor(frame, POINT{500, 280}, "auto");
    // Test 3: Cursor hovering on "144 FPS" noise (100 + 660, 100 + 205)
    auto extFps = ocr.ExtractNearCursor(frame, POINT{760, 305}, "auto");

    std::wstring cleanedText = lt::TextFilter::Clean(extText.text);
    bool textValid = lt::TextFilter::IsWorthTranslating(cleanedText, "tr", true);
    bool fpsFilteredOut = !lt::TextFilter::IsWorthTranslating(lt::TextFilter::Clean(extFps.text), "tr", true);

    lt::AppConfig cfg;
    lt::TranslatorEngine tr;
    tr.UpdateConfig(cfg);
    auto trRes = tr.Translate(cleanedText);

    std::ofstream log("selftest_result.txt", std::ios::binary | std::ios::trunc);
    log << "OCR_TEXT_HIT=" << (extText.hit ? "true" : "false") << " (" << extText.latency_ms << " ms)\n"
        << "OCR_TEXT=" << lt::WideToUtf8(cleanedText) << "\n"
        << "OCR_TEXT_VALID=" << (textValid ? "true" : "false") << "\n"
        << "OCR_EMPTY_HIT=" << (extEmpty.hit ? "true" : "false") << "\n"
        << "OCR_FPS_RAW=" << lt::WideToUtf8(extFps.text) << "\n"
        << "OCR_FPS_FILTERED_OUT=" << (fpsFilteredOut ? "true" : "false") << "\n"
        << "TRANS_ENGINE=" << trRes.engine_label << " (" << trRes.latency_ms << " ms)\n"
        << "TRANS_OUT=" << lt::WideToUtf8(trRes.translated) << "\n";
    log.close();

    winrt::uninit_apartment();
    return (extText.hit && textValid && !extEmpty.hit && fpsFilteredOut && !trRes.translated.empty()) ? 0 : 2;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR lpCmdLine, int) {
    // 1. Per-Monitor V2 DPI Awareness MUST run before any window or screen metric call!
    // Guarantees 1:1 physical pixel alignment on 100%, 125%, 150%, 200% and multi-monitor displays.
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    if (lpCmdLine && wcsstr(lpCmdLine, L"--selftest") != nullptr) {
        return RunSelfTest();
    }

    // 2. Single-instance guard (also used by Inno Setup installer/uninstaller AppMutex!)
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"Global\\LuminaTransAI_Mutex_v2");
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(L"LuminaTransMainWindowClass_v2", nullptr);
        if (existing) {
            ShowWindow(existing, SW_RESTORE);
            SetForegroundWindow(existing);
        }
        CloseHandle(hMutex);
        return 0;
    }

    // 3. Initialize Common Controls v6 & WinRT UI apartment
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES};
    InitCommonControlsEx(&icc);
    winrt::init_apartment(winrt::apartment_type::single_threaded);

    bool startMinimized = (lpCmdLine && wcsstr(lpCmdLine, L"--minimized") != nullptr);

    {
        lt::MainWindow mainWin;
        if (!mainWin.Create(hInstance, startMinimized)) {
            MessageBoxW(nullptr, L"LuminaTrans AI penceresi başlatılamadı.", L"Hata", MB_ICONERROR);
            if (hMutex) CloseHandle(hMutex);
            winrt::uninit_apartment();
            return 1;
        }

        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    winrt::uninit_apartment();
    if (hMutex) {
        ReleaseMutex(hMutex);
        CloseHandle(hMutex);
    }
    return 0;
}
