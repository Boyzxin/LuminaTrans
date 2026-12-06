#include <windows.h>
#include <commctrl.h>
#include <winrt/base.h>

#include "main_window.hpp"

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR lpCmdLine, int) {
    // 1. Per-Monitor V2 DPI Awareness MUST run before any window or screen metric call!
    // Guarantees 1:1 physical pixel alignment on 100%, 125%, 150%, 200% and multi-monitor displays.
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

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
