#include "main_window.hpp"

#include <dwmapi.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#include <shellapi.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iterator>
#include <thread>

#include "json_mini.hpp"
#include "ui_widgets.hpp"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace lt {

namespace {

constexpr wchar_t kMainClassName[] = L"LuminaTransMainWindowClass_v3";
constexpr UINT WM_APP_TRAY = WM_APP + 50;
constexpr UINT WM_APP_TEST_DONE = WM_APP + 51;

enum TrayCmd : int {
    ID_TRAY_OPEN = 2001,
    ID_TRAY_CURSOR,
    ID_TRAY_REGION,
    ID_TRAY_AUDIO,
    ID_TRAY_LOCK,
    ID_TRAY_EXIT,
};

enum HotkeyId : int {
    HK_CURSOR_MODE = 1,  // Alt+M
    HK_CURSOR_NOW = 2,   // Alt+Q
    HK_SELECT_REG = 3,   // Alt+R
    HK_REGION_MODE = 4,  // Alt+T
    HK_QUICK_SNAP = 5,   // Alt+S
    HK_AUDIO_MODE = 6,   // Alt+A
    HK_LOCK_OV = 7,      // Alt+L
    HK_HIDE_OV = 8,      // Alt+H
    HK_DEMO = 9,         // Internal test trigger
};

struct LangOpt {
    const char* code;
    const char* label;
};

constexpr LangOpt kSrcLangs[] = {
    {"auto", "Otomatik Algıla"},
    {"en", "İngilizce (English)"},
    {"ja", "Japonca"},
    {"ko", "Korece"},
    {"zh-CN", "Çince"},
    {"ru", "Rusça"},
    {"de", "Almanca"},
    {"fr", "Fransızca"},
    {"es", "İspanyolca"},
    {"it", "İtalyanca"},
    {"pt", "Portekizce"},
    {"tr", "Türkçe"},
};

constexpr LangOpt kTgtLangs[] = {
    {"tr", "Türkçe"},
    {"en", "İngilizce"},
    {"de", "Almanca"},
    {"fr", "Fransızca"},
    {"es", "İspanyolca"},
    {"ru", "Rusça"},
    {"ja", "Japonca"},
    {"ko", "Korece"},
    {"ar", "Arapça"},
};

struct TestResultPayload {
    bool ok = false;
    std::string text;
};

void CopyStrToBuf(const std::string& src, char* dst, size_t dstSize) {
    if (dstSize == 0) return;
    size_t n = std::min(src.size(), dstSize - 1);
    memcpy(dst, src.data(), n);
    dst[n] = '\0';
}

}  // namespace

MainWindow::MainWindow() = default;

MainWindow::~MainWindow() {
    UnregisterGlobalHotkeys();
    RemoveTrayIcon();
    if (controller_) controller_->StopAll();
    overlay_.Destroy();
    ShutdownImGui();
    CleanupD3D();
    WinHttpClient::Shutdown();
}

bool MainWindow::InitD3D(HWND hwnd) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL levels[2] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    HRESULT res = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2, D3D11_SDK_VERSION,
        &sd, &swap_chain_, &d3d_device_, &featureLevel, &d3d_ctx_);
    if (FAILED(res)) {
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        res = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2, D3D11_SDK_VERSION,
            &sd, &swap_chain_, &d3d_device_, &featureLevel, &d3d_ctx_);
    }
    if (FAILED(res)) {
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        res = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2, D3D11_SDK_VERSION,
            &sd, &swap_chain_, &d3d_device_, &featureLevel, &d3d_ctx_);
        if (FAILED(res)) return false;
    }
    CreateRenderTarget();
    return true;
}

void MainWindow::CreateRenderTarget() {
    if (!swap_chain_ || !d3d_device_) return;
    ID3D11Texture2D* backBuf = nullptr;
    if (SUCCEEDED(swap_chain_->GetBuffer(0, IID_PPV_ARGS(&backBuf))) && backBuf) {
        d3d_device_->CreateRenderTargetView(backBuf, nullptr, &main_rtv_);
        backBuf->Release();
    }
}

void MainWindow::CleanupRenderTarget() {
    if (main_rtv_) {
        main_rtv_->Release();
        main_rtv_ = nullptr;
    }
}

void MainWindow::CleanupD3D() {
    CleanupRenderTarget();
    if (swap_chain_) { swap_chain_->Release(); swap_chain_ = nullptr; }
    if (d3d_ctx_) { d3d_ctx_->Release(); d3d_ctx_ = nullptr; }
    if (d3d_device_) { d3d_device_->Release(); d3d_device_ = nullptr; }
}

void MainWindow::InitImGui() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;  // Keep %AppData%\LuminaTrans clean; no stray imgui.ini!
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Load crisp Windows Segoe UI with full Turkish Latin-Extended & punctuation glyph ranges!
    static const ImWchar kTurkishRanges[] = {
        0x0020, 0x00FF,  // Basic Latin + Latin Supplement (Ç, Ö, Ü, ç, ö, ü)
        0x0100, 0x017F,  // Latin Extended-A (Ğ, ğ, İ, ı, Ş, ş)
        0x2010, 0x203A,  // Dashes, bullets (•), quotes
        0x2190, 0x21CF,  // Arrows (→, ⇄)
        0,
    };

    float fs = std::round(16.0f * dpi_scale_);
    float fsTitle = std::round(22.0f * dpi_scale_);
    float fsMono = std::round(14.5f * dpi_scale_);

    ImFontConfig fc{};
    fc.OversampleH = 2;
    fc.OversampleV = 2;

    if (GetFileAttributesW(L"C:\\Windows\\Fonts\\segoeui.ttf") != INVALID_FILE_ATTRIBUTES) {
        font_regular_ = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", fs, &fc, kTurkishRanges);
    }
    if (GetFileAttributesW(L"C:\\Windows\\Fonts\\seguisb.ttf") != INVALID_FILE_ATTRIBUTES) {
        font_semibold_ = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\seguisb.ttf", fs, &fc, kTurkishRanges);
        font_title_ = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\seguisb.ttf", fsTitle, &fc, kTurkishRanges);
    }
    if (GetFileAttributesW(L"C:\\Windows\\Fonts\\consola.ttf") != INVALID_FILE_ATTRIBUTES) {
        font_mono_ = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\consola.ttf", fsMono, &fc, kTurkishRanges);
    }

    if (!font_regular_) font_regular_ = io.Fonts->AddFontDefault();
    if (!font_semibold_) font_semibold_ = font_regular_;
    if (!font_title_) font_title_ = font_semibold_;
    if (!font_mono_) font_mono_ = font_regular_;

    auto pal = ui::GetPalette(cfg_.accent_preset);
    ui::ApplyModernDarkStyle(pal);
    ImGui::GetStyle().ScaleAllSizes(dpi_scale_);

    ImGui_ImplWin32_Init(hwnd_);
    ImGui_ImplDX11_Init(d3d_device_, d3d_ctx_);
    imgui_ready_ = true;
}

void MainWindow::ShutdownImGui() {
    if (!imgui_ready_) return;
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    imgui_ready_ = false;
}

bool MainWindow::Create(HINSTANCE hInst, bool start_minimized) {
    hInst_ = hInst;
    cfg_ = AppConfig::Load();
    ocr_langs_ = WinRtOcrEngine::ListInstalledLanguages();
    SyncBuffersFromConfig();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = &MainWindow::WndProc;
    wc.hInstance = hInst_;
    wc.lpszClassName = kMainClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(hInst_, MAKEINTRESOURCEW(101));
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);

    HDC dc = GetDC(nullptr);
    UINT dpi = dc ? static_cast<UINT>(GetDeviceCaps(dc, LOGPIXELSX)) : 96;
    if (dc) ReleaseDC(nullptr, dc);
    dpi_scale_ = std::clamp(static_cast<float>(dpi) / 96.0f, 1.0f, 2.0f);

    client_w_ = static_cast<int>(std::round(940.0f * dpi_scale_));
    client_h_ = static_cast<int>(std::round(620.0f * dpi_scale_));
    int sx = (GetSystemMetrics(SM_CXSCREEN) - client_w_) / 2;
    int sy = std::max(24, (GetSystemMetrics(SM_CYSCREEN) - client_h_) / 2);

    // Frameless modern Windows 11 window (rounded corners + DWM shadow, zero dated title bar!)
    hwnd_ = CreateWindowExW(
        WS_EX_APPWINDOW,
        kMainClassName,
        L"LuminaTrans AI",
        WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU,
        sx, sy, client_w_, client_h_,
        nullptr, nullptr, hInst_, this);
    if (!hwnd_) return false;

    // Windows 11 native rounded corners + dark border
    DWORD cornerPref = 2;  // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd_, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &cornerPref, sizeof(cornerPref));
    BOOL darkMode = TRUE;
    DwmSetWindowAttribute(hwnd_, 20, &darkMode, sizeof(darkMode));
    COLORREF borderCol = RGB(34, 43, 65);
    DwmSetWindowAttribute(hwnd_, 34 /*DWMWA_BORDER_COLOR*/, &borderCol, sizeof(borderCol));

    if (!InitD3D(hwnd_)) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
        return false;
    }
    InitImGui();

    overlay_.Create(hInst_, cfg_);
    overlay_.SetGeometryChangedCallback([this](const RECT& r) {
        cfg_.overlay_x = r.left;
        cfg_.overlay_y = r.top;
        cfg_.Save();
    });

    controller_ = std::make_unique<AppController>(hwnd_);
    controller_->UpdateConfig(cfg_);

    AddTrayIcon();
    RegisterGlobalHotkeys();

    // Auto-start ultra-fast Cursor Hover Mode right on launch!
    controller_->StartCursorMode();

    if (!start_minimized) {
        ShowWindow(hwnd_, SW_SHOW);
        UpdateWindow(hwnd_);
    }
    return true;
}

void MainWindow::SyncBuffersFromConfig() {
    CopyStrToBuf(cfg_.gemini_api_key, buf_gemini_key_, sizeof(buf_gemini_key_));
    CopyStrToBuf(cfg_.gemini_model, buf_gemini_model_, sizeof(buf_gemini_model_));
    CopyStrToBuf(cfg_.groq_api_key, buf_groq_key_, sizeof(buf_groq_key_));
    CopyStrToBuf(cfg_.openai_base_url, buf_openai_url_, sizeof(buf_openai_url_));
    CopyStrToBuf(cfg_.openai_api_key, buf_openai_key_, sizeof(buf_openai_key_));
    CopyStrToBuf(cfg_.openai_model, buf_openai_model_, sizeof(buf_openai_model_));
    CopyStrToBuf(cfg_.deepl_api_key, buf_deepl_key_, sizeof(buf_deepl_key_));
}

void MainWindow::SaveAndApplyConfig() {
    cfg_.gemini_api_key = buf_gemini_key_;
    cfg_.gemini_model = buf_gemini_model_;
    cfg_.groq_api_key = buf_groq_key_;
    cfg_.openai_base_url = buf_openai_url_;
    cfg_.openai_api_key = buf_openai_key_;
    cfg_.openai_model = buf_openai_model_;
    cfg_.deepl_api_key = buf_deepl_key_;

    cfg_.Save();
    if (controller_) controller_->UpdateConfig(cfg_);
    overlay_.ApplyConfig(cfg_);
    if (imgui_ready_) {
        ui::ApplyModernDarkStyle(ui::GetPalette(cfg_.accent_preset));
        ImGui::GetStyle().ScaleAllSizes(dpi_scale_);
    }
}

void MainWindow::RenderFrame(const std::wstring* dump_bmp) {
    if (!imgui_ready_ || !d3d_ctx_ || !swap_chain_) return;

    if (pending_resize_ && resize_w_ > 0 && resize_h_ > 0) {
        CleanupRenderTarget();
        swap_chain_->ResizeBuffers(0, resize_w_, resize_h_, DXGI_FORMAT_UNKNOWN, 0);
        CreateRenderTarget();
        pending_resize_ = false;
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    DrawUI();

    ImGui::Render();
    const float clearCol[4] = {0.043f, 0.055f, 0.090f, 1.0f};
    d3d_ctx_->OMSetRenderTargets(1, &main_rtv_, nullptr);
    d3d_ctx_->ClearRenderTargetView(main_rtv_, clearCol);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    if (dump_bmp && !dump_bmp->empty()) {
        SaveBackbufferBmp(*dump_bmp);
    }
    swap_chain_->Present(1, 0);  // Smooth VSync 60 FPS
}

bool MainWindow::SaveBackbufferBmp(const std::wstring& path) {
    if (!swap_chain_ || !d3d_device_ || !d3d_ctx_) return false;
    ID3D11Texture2D* backBuf = nullptr;
    if (FAILED(swap_chain_->GetBuffer(0, IID_PPV_ARGS(&backBuf))) || !backBuf) return false;

    D3D11_TEXTURE2D_DESC desc{};
    backBuf->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags = 0;

    ID3D11Texture2D* staging = nullptr;
    if (FAILED(d3d_device_->CreateTexture2D(&desc, nullptr, &staging)) || !staging) {
        backBuf->Release();
        return false;
    }

    d3d_ctx_->CopyResource(staging, backBuf);
    backBuf->Release();

    D3D11_MAPPED_SUBRESOURCE mapped{};
    bool ok = false;
    if (SUCCEEDED(d3d_ctx_->Map(staging, 0, D3D11_MAP_READ, 0, &mapped))) {
        int w = static_cast<int>(desc.Width);
        int h = static_cast<int>(desc.Height);
        std::vector<uint8_t> pixels(static_cast<size_t>(w) * h * 4);
        for (int y = 0; y < h; ++y) {
            const uint8_t* srcRow = static_cast<const uint8_t*>(mapped.pData) + y * mapped.RowPitch;
            uint8_t* dstRow = pixels.data() + static_cast<size_t>(h - 1 - y) * w * 4;  // Bottom-up BMP
            for (int x = 0; x < w; ++x) {
                dstRow[x * 4 + 0] = srcRow[x * 4 + 2];  // B
                dstRow[x * 4 + 1] = srcRow[x * 4 + 1];  // G
                dstRow[x * 4 + 2] = srcRow[x * 4 + 0];  // R
                dstRow[x * 4 + 3] = 255;
            }
        }
        d3d_ctx_->Unmap(staging, 0);

        BITMAPFILEHEADER bfh{};
        BITMAPINFOHEADER bih{};
        bfh.bfType = 0x4D42;
        bfh.bfOffBits = sizeof(bfh) + sizeof(bih);
        bfh.bfSize = bfh.bfOffBits + static_cast<DWORD>(pixels.size());
        bih.biSize = sizeof(bih);
        bih.biWidth = w;
        bih.biHeight = h;
        bih.biPlanes = 1;
        bih.biBitCount = 32;
        bih.biCompression = BI_RGB;

        HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteFile(f, &bfh, sizeof(bfh), &written, nullptr);
            WriteFile(f, &bih, sizeof(bih), &written, nullptr);
            WriteFile(f, pixels.data(), static_cast<DWORD>(pixels.size()), &written, nullptr);
            CloseHandle(f);
            ok = true;
        }
    }
    staging->Release();
    return ok;
}

void MainWindow::DrawUI() {
    const auto pal = ui::GetPalette(cfg_.accent_preset);
    ImGuiIO& io = ImGui::GetIO();
    float timeSec = static_cast<float>(ImGui::GetTime());

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##LuminaRoot", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar();

    DrawTitleBar();

    float barH = std::round(46.0f * dpi_scale_);
    float sidebarW = std::round(220.0f * dpi_scale_);
    float bodyH = io.DisplaySize.y - barH;

    // Left Sidebar
    ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.bg_sidebar);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 0.0f);
    ImGui::BeginChild("##Sidebar", ImVec2(sidebarW, bodyH), false, ImGuiWindowFlags_NoScrollbar);
    DrawSidebar();
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();

    // Vertical hairline separator
    ImGui::GetWindowDrawList()->AddLine(ImVec2(sidebarW, barH), ImVec2(sidebarW, io.DisplaySize.y),
                                        ImGui::ColorConvertFloat4ToU32(pal.border), 1.0f);

    // Main Content Area with live 60 FPS animated Winter Aurora + Snowfall backdrop!
    ImGui::SameLine(0.0f, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22.0f * dpi_scale_, 20.0f * dpi_scale_));
    ImGui::BeginChild("##Content", ImVec2(io.DisplaySize.x - sidebarW, bodyH), false);

    // Draw rich winter night aurora + gently drifting snowflakes behind the glass cards
    ImVec2 contentOrigin = ImGui::GetWindowPos();
    ImVec2 contentSize = ImGui::GetWindowSize();
    ui::DrawWinterBackdropAndSnow(ImGui::GetWindowDrawList(), contentOrigin, contentSize, timeSec, pal,
                                  pal.is_holiday && cfg_.holiday_snow_enabled);

    // Draped twinkling Christmas fairy lights right under the titlebar!
    if (pal.is_holiday && cfg_.holiday_snow_enabled) {
        ui::DrawChristmasLights(ImGui::GetWindowDrawList(), contentOrigin.x + 8.0f,
                                contentOrigin.x + contentSize.x - 8.0f, contentOrigin.y + 2.0f, timeSec, dpi_scale_);
        ImGui::Dummy(ImVec2(0.0f, 10.0f * dpi_scale_));
    }

    // Restore crisp elevated dark-glass card surface & rounded hairline borders for all inner cards
    ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.bg_card);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 13.0f * dpi_scale_);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);

    switch (active_tab_) {
        case 0: DrawTabDashboard(); break;
        case 1: DrawTabSpeedCursor(); break;
        case 2: DrawTabAiEngines(); break;
        case 3: DrawTabOverlayStyle(); break;
        case 4: DrawTabAudioHistory(); break;
        default: DrawTabDashboard(); break;
    }

    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();

    ImGui::EndChild();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();

    // Subtle crisp outer border around frameless window
    ImGui::GetWindowDrawList()->AddRect(
        ImVec2(0.5f, 0.5f),
        ImVec2(io.DisplaySize.x - 0.5f, io.DisplaySize.y - 0.5f),
        ImGui::ColorConvertFloat4ToU32(pal.border),
        8.0f, 0, 1.0f);

    ImGui::End();
}

void MainWindow::DrawTitleBar() {
    const auto pal = ui::GetPalette(cfg_.accent_preset);
    float barH = std::round(46.0f * dpi_scale_);
    float winW = ImGui::GetIO().DisplaySize.x;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    dl->AddRectFilled(ImVec2(0, 0), ImVec2(winW, barH), ImGui::ColorConvertFloat4ToU32(pal.bg_sidebar));
    dl->AddLine(ImVec2(0, barH - 1.0f), ImVec2(winW, barH - 1.0f), ImGui::ColorConvertFloat4ToU32(pal.border), 1.0f);

    // Custom Holiday Santa-Hat LT Emblem!
    float ex = 16.0f * dpi_scale_;
    float ey = 11.0f * dpi_scale_;
    float es = 25.0f * dpi_scale_;
    ui::DrawHolidayLogoEmblem(dl, ex, ey, es, pal, font_semibold_);

    // Brand Title
    ImGui::PushFont(font_semibold_);
    dl->AddText(ImVec2(ex + es + 12.0f * dpi_scale_, (barH - ImGui::GetFontSize()) * 0.5f),
                ImGui::ColorConvertFloat4ToU32(pal.text_primary), "LuminaTrans AI");
    ImGui::PopFont();

    // Festive Holiday Edition badge
    float bx = ex + es + 136.0f * dpi_scale_;
    ImGui::PushFont(font_mono_);
    const char* verTag = pal.is_holiday ? "NOEL v3.5" : "v3.5 DX11";
    ImVec2 vSz = ImGui::CalcTextSize(verTag);
    float py = (barH - (vSz.y + 6.0f)) * 0.5f;
    dl->AddRectFilled(ImVec2(bx, py), ImVec2(bx + vSz.x + 14.0f, py + vSz.y + 6.0f),
                      ImGui::ColorConvertFloat4ToU32(pal.accent_soft), 6.0f);
    dl->AddRect(ImVec2(bx, py), ImVec2(bx + vSz.x + 14.0f, py + vSz.y + 6.0f),
                ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent_alt.x, pal.accent_alt.y, pal.accent_alt.z, 0.55f)),
                6.0f, 0, 1.0f);
    dl->AddText(ImVec2(bx + 7.0f, py + 3.0f),
                ImGui::ColorConvertFloat4ToU32(pal.is_holiday ? pal.accent_alt : pal.accent_hover), verTag);
    ImGui::PopFont();

    // Live latency pill in center-right of title bar
    char latBuf[96];
    if (last_ocr_ms_ > 0 || last_trans_ms_ > 0 || last_was_cached_) {
        snprintf(latBuf, sizeof(latBuf), "OCR %d ms  •  Çeviri %d ms%s",
                 last_ocr_ms_, last_trans_ms_, last_was_cached_ ? " (0ms)" : "");
    } else {
        snprintf(latBuf, sizeof(latBuf), "HTTP/2 Sıcak  •  %zu Önbellek",
                 controller_ ? controller_->GetTranslator().GetCacheCount() : 0);
    }
    ImGui::PushFont(font_mono_);
    ImVec2 lSz = ImGui::CalcTextSize(latBuf);
    float lx = winW - (112.0f * dpi_scale_) - lSz.x - 16.0f;
    bool anyActive = controller_ && (controller_->IsCursorModeRunning() || controller_->IsRegionModeRunning() || controller_->IsAudioModeRunning());
    dl->AddCircleFilled(ImVec2(lx - 10.0f, barH * 0.5f), 4.2f,
                        ImGui::ColorConvertFloat4ToU32(anyActive ? pal.success : pal.text_muted));
    dl->AddText(ImVec2(lx, (barH - lSz.y) * 0.5f), ImGui::ColorConvertFloat4ToU32(pal.text_muted), latBuf);
    ImGui::PopFont();

    // Minimize & Close custom window buttons
    float btnW = std::round(42.0f * dpi_scale_);
    ImGui::SetCursorPos(ImVec2(winW - btnW * 2.0f, 0));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1, 1, 1, 0.08f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(1, 1, 1, 0.14f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);

    if (ImGui::Button("##MinBtn", ImVec2(btnW, barH - 1.0f))) {
        ShowWindow(hwnd_, SW_MINIMIZE);
    }
    ImVec2 mMin = ImGui::GetItemRectMin();
    ImVec2 mMax = ImGui::GetItemRectMax();
    float mcx = (mMin.x + mMax.x) * 0.5f;
    float mcy = (mMin.y + mMax.y) * 0.5f;
    dl->AddLine(ImVec2(mcx - 5.5f, mcy), ImVec2(mcx + 5.5f, mcy), IM_COL32(205, 214, 232, 255), 1.5f);

    ImGui::SameLine(0.0f, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.86f, 0.18f, 0.24f, 0.92f));
    if (ImGui::Button("##CloseBtn", ImVec2(btnW, barH - 1.0f))) {
        if (cfg_.minimize_to_tray) ShowWindow(hwnd_, SW_HIDE);
        else { really_quitting_ = true; DestroyWindow(hwnd_); }
    }
    ImVec2 cMin = ImGui::GetItemRectMin();
    ImVec2 cMax = ImGui::GetItemRectMax();
    float ccx = (cMin.x + cMax.x) * 0.5f;
    float ccy = (cMin.y + cMax.y) * 0.5f;
    dl->AddLine(ImVec2(ccx - 5.0f, ccy - 5.0f), ImVec2(ccx + 5.0f, ccy + 5.0f), IM_COL32(235, 240, 248, 255), 1.6f);
    dl->AddLine(ImVec2(ccx + 5.0f, ccy - 5.0f), ImVec2(ccx - 5.0f, ccy + 5.0f), IM_COL32(235, 240, 248, 255), 1.6f);

    ImGui::PopStyleColor(5);
    ImGui::PopStyleVar();
    ImGui::SetCursorPos(ImVec2(0, barH));
}

void MainWindow::DrawSidebar() {
    const auto pal = ui::GetPalette(cfg_.accent_preset);
    float pad = 12.0f * dpi_scale_;
    ImGui::SetCursorPos(ImVec2(pad, 14.0f * dpi_scale_));
    ImGui::BeginGroup();
    ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x - pad);

    ImGui::PushStyleColor(ImGuiCol_Text, pal.text_muted);
    ImGui::TextUnformatted("  MENÜ");
    ImGui::PopStyleColor();
    ImGui::Spacing();

    float innerW = ImGui::GetWindowWidth() - pad * 2.0f;
    auto navItem = [&](int idx, const char* lbl, ui::VecIcon icon) {
        ImGui::SetCursorPosX(pad);
        ImGui::PushID(idx);
        ImGui::PushItemWidth(innerW);
        ImGui::BeginChild("##NavSlot", ImVec2(innerW, 42.0f * dpi_scale_), false,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
        if (ui::SidebarTab(lbl, icon, active_tab_ == idx, pal)) active_tab_ = idx;
        ImGui::EndChild();
        ImGui::PopItemWidth();
        ImGui::PopID();
    };

    navItem(0, "Kontrol Merkezi", ui::VecIcon::Dashboard);
    navItem(1, "Hız & Fare (OCR)", ui::VecIcon::Cursor);
    navItem(2, "Çeviri & Yapay Zeka", ui::VecIcon::Brain);
    navItem(3, "Overlay & Tema", ui::VecIcon::Palette);
    navItem(4, "Canlı Ses & Geçmiş", ui::VecIcon::AudioHistory);

    // Bottom quick status & hotkeys card inside sidebar
    float availY = ImGui::GetContentRegionAvail().y;
    float footerH = 148.0f * dpi_scale_;
    if (availY > footerH + 10.0f) {
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + availY - footerH);
    }

    ImGui::SetCursorPosX(pad);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.bg_card);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f * dpi_scale_, 10.0f * dpi_scale_));
    ImGui::BeginChild("##SideFooter", ImVec2(innerW, footerH - 12.0f * dpi_scale_), true, ImGuiWindowFlags_NoScrollbar);

    ImGui::PushStyleColor(ImGuiCol_Text, pal.text_muted);
    ImGui::TextUnformatted("Hızlı Kısayollar");
    ImGui::PopStyleColor();
    ImGui::Spacing();

    auto miniKey = [&](const char* k, const char* desc) {
        ImGui::PushFont(font_mono_);
        ImGui::PushStyleColor(ImGuiCol_Text, pal.accent_hover);
        ImGui::Text("%-5s", k);
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Text, pal.text_muted);
        ImGui::TextUnformatted(desc);
        ImGui::PopStyleColor();
    };
    miniKey("Alt+M", "Fare Modu");
    miniKey("Alt+Q", "Anlık Oku");
    miniKey("Alt+R", "Bölge Seç");
    miniKey("Alt+L", "Kilit Aç/Kapa");

    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    ImGui::PopItemWidth();
    ImGui::EndGroup();
}

void MainWindow::DrawTabDashboard() {
    const auto pal = ui::GetPalette(cfg_.accent_preset);
    float fullW = ImGui::GetContentRegionAvail().x;
    float gap = 12.0f * dpi_scale_;

    // Top Header + 1-Click Speed Selector Pills right on the Dashboard!
    ImGui::PushFont(font_title_);
    ImGui::TextUnformatted(pal.is_holiday ? "Kontrol Merkezi" : "Kontrol Merkezi");
    ImGui::PopFont();
    if (pal.is_holiday) {
        ImGui::SameLine();
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6.0f * dpi_scale_);
        ImGui::PushStyleColor(ImGuiCol_Text, pal.accent_alt);
        ImGui::TextUnformatted("  •  Mutlu Yıllar!");
        ImGui::PopStyleColor();
    }

    // Quick Speed Profile switcher aligned flush-right with the cards below!
    float pillW = 72.0f * dpi_scale_;
    float pillGap = 6.0f * dpi_scale_;
    float stripW = pillW * 3.0f + pillGap * 2.0f;
    ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x - stripW);
    auto speedPill = [&](const char* lbl, int dwellMs, int regMs) {
        bool sel = (cfg_.cursor_dwell_ms == dwellMs);
        if (sel) {
            if (ui::GradientButton(lbl, ImVec2(pillW, 26.0f * dpi_scale_), pal.accent, pal.accent_alt)) {
                cfg_.cursor_dwell_ms = dwellMs;
                cfg_.region_interval_ms = regMs;
                SaveAndApplyConfig();
            }
        } else {
            if (ImGui::Button(lbl, ImVec2(pillW, 26.0f * dpi_scale_))) {
                cfg_.cursor_dwell_ms = dwellMs;
                cfg_.region_interval_ms = regMs;
                SaveAndApplyConfig();
            }
        }
    };
    speedPill("Turbo", 60, 140);
    ImGui::SameLine(0, pillGap);
    speedPill("Dengeli", 110, 220);
    ImGui::SameLine(0, pillGap);
    speedPill("Rahat", 250, 350);

    ImGui::Spacing();

    // Quick Language (with 1-click Swap!) + Engine Bar
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f * dpi_scale_, 10.0f * dpi_scale_));
    ImGui::BeginChild("##QuickLangBar", ImVec2(fullW, 54.0f * dpi_scale_), true, ImGuiWindowFlags_NoScrollbar);
    {
        ui::DecorateCardTop(ImGui::GetWindowDrawList(), ImGui::GetWindowPos(),
                            ImVec2(ImGui::GetWindowPos().x + ImGui::GetWindowWidth(),
                                   ImGui::GetWindowPos().y + ImGui::GetWindowHeight()),
                            pal, false);
        float w = ImGui::GetContentRegionAvail().x;
        float colW = (w - 64.0f * dpi_scale_) / 3.0f;

        int srcIdx = 0;
        for (int i = 0; i < static_cast<int>(std::size(kSrcLangs)); ++i)
            if (cfg_.source_lang == kSrcLangs[i].code) srcIdx = i;

        ImGui::SetNextItemWidth(colW);
        if (ImGui::BeginCombo("##SrcLang", kSrcLangs[srcIdx].label)) {
            for (int i = 0; i < static_cast<int>(std::size(kSrcLangs)); ++i) {
                if (ImGui::Selectable(kSrcLangs[i].label, i == srcIdx)) {
                    cfg_.source_lang = kSrcLangs[i].code;
                    SaveAndApplyConfig();
                }
            }
            ImGui::EndCombo();
        }

        ImGui::SameLine();
        if (ImGui::Button("##SwapLang", ImVec2(32.0f * dpi_scale_, ImGui::GetFrameHeight()))) {
            if (cfg_.source_lang != "auto") {
                std::swap(cfg_.source_lang, cfg_.target_lang);
                SaveAndApplyConfig();
            }
        }
        {
            // Draw crisp vector double-swap arrows inside button (zero font glyph "?" issues!)
            ImVec2 bMin = ImGui::GetItemRectMin();
            ImVec2 bMax = ImGui::GetItemRectMax();
            float cx = (bMin.x + bMax.x) * 0.5f;
            float cy = (bMin.y + bMax.y) * 0.5f;
            float ar = 6.0f * dpi_scale_;
            ImU32 ac = ImGui::ColorConvertFloat4ToU32(pal.is_holiday ? pal.accent_alt : pal.accent_hover);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            // Top right-pointing arrow
            dl->AddLine(ImVec2(cx - ar, cy - 3.0f * dpi_scale_), ImVec2(cx + ar, cy - 3.0f * dpi_scale_), ac, 1.5f);
            dl->AddLine(ImVec2(cx + ar - 3.2f * dpi_scale_, cy - 6.0f * dpi_scale_), ImVec2(cx + ar, cy - 3.0f * dpi_scale_), ac, 1.5f);
            // Bottom left-pointing arrow
            dl->AddLine(ImVec2(cx + ar, cy + 3.0f * dpi_scale_), ImVec2(cx - ar, cy + 3.0f * dpi_scale_), ac, 1.5f);
            dl->AddLine(ImVec2(cx - ar + 3.2f * dpi_scale_, cy + 6.0f * dpi_scale_), ImVec2(cx - ar, cy + 3.0f * dpi_scale_), ac, 1.5f);
        }
        ImGui::SameLine();

        int tgtIdx = 0;
        for (int i = 0; i < static_cast<int>(std::size(kTgtLangs)); ++i)
            if (cfg_.target_lang == kTgtLangs[i].code) tgtIdx = i;

        ImGui::SetNextItemWidth(colW * 0.88f);
        if (ImGui::BeginCombo("##TgtLang", kTgtLangs[tgtIdx].label)) {
            for (int i = 0; i < static_cast<int>(std::size(kTgtLangs)); ++i) {
                if (ImGui::Selectable(kTgtLangs[i].label, i == tgtIdx)) {
                    cfg_.target_lang = kTgtLangs[i].code;
                    SaveAndApplyConfig();
                }
            }
            ImGui::EndCombo();
        }

        ImGui::SameLine();
        static const char* kEngines[] = {
            "Google HTTP/2 (Hızlı & Ücretsiz)",
            "Gemini AI (Bağlamlı)",
            "OpenAI / Groq / Ollama",
            "DeepL API",
        };
        int engIdx = std::clamp(static_cast<int>(cfg_.backend), 0, 3);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        if (ImGui::BeginCombo("##QuickEng", kEngines[engIdx])) {
            for (int i = 0; i < 4; ++i) {
                if (ImGui::Selectable(kEngines[i], i == engIdx)) {
                    cfg_.backend = static_cast<TranslatorBackend>(i);
                    SaveAndApplyConfig();
                }
            }
            ImGui::EndCombo();
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    ImGui::Spacing();

    // 3 Crisp KPI Stat Pills (OCR ms | Translation ms | Persistent Cache)
    float statW = (fullW - gap * 2.0f) / 3.0f;
    float statH = 54.0f * dpi_scale_;
    char ocrVal[32], trVal[32], cacheVal[48];
    snprintf(ocrVal, sizeof(ocrVal), "%d ms  (WinRT)", last_ocr_ms_ > 0 ? last_ocr_ms_ : 5);
    snprintf(trVal, sizeof(trVal), "%d ms  (HTTP/2)", last_trans_ms_ > 0 ? last_trans_ms_ : 80);
    snprintf(cacheVal, sizeof(cacheVal), "%zu kayıt  (0 ms)", controller_ ? controller_->GetTranslator().GetCacheCount() : 0);

    ui::DrawStatBadge("OCR Hızı", ocrVal, pal.success, statW, statH, pal, font_mono_);
    ImGui::SameLine(0.0f, gap);
    ui::DrawStatBadge("Çeviri Gecikmesi", trVal, pal.accent, statW, statH, pal, font_mono_);
    ImGui::SameLine(0.0f, gap);
    ui::DrawStatBadge("Kalıcı Önbellek", cacheVal, pal.accent_alt, statW, statH, pal, font_mono_);

    ImGui::Spacing();

    // Two Hero Mode Cards Side-by-Side
    float cardW = (fullW - gap) * 0.5f;
    float cardH = 166.0f * dpi_scale_;

    // CARD 1: Smart Cursor Mode
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f * dpi_scale_, 14.0f * dpi_scale_));
    ImGui::BeginChild("##CardCursor", ImVec2(cardW, cardH), true, ImGuiWindowFlags_NoScrollbar);
    {
        bool curActive = controller_ && controller_->IsCursorModeRunning();
        ui::DecorateCardTop(ImGui::GetWindowDrawList(), ImGui::GetWindowPos(),
                            ImVec2(ImGui::GetWindowPos().x + ImGui::GetWindowWidth(),
                                   ImGui::GetWindowPos().y + ImGui::GetWindowHeight()),
                            pal, curActive);

        ImGui::PushFont(font_semibold_);
        ImGui::TextUnformatted("Fare Üstü Akıllı Çeviri");
        ImGui::PopFont();
        ImGui::SameLine(ImGui::GetWindowWidth() - 60.0f * dpi_scale_);
        if (ui::ToggleSwitch("##TglCursor", &curActive, pal)) {
            OnToggleCursorMode();
        }

        ImGui::PushStyleColor(ImGuiCol_Text, pal.text_muted);
        ImGui::TextWrapped("Sadece imlecin altındaki cümleyi okur; FPS, sayı ve gereksiz UI yazılarını otomatik atlar.");
        ImGui::PopStyleColor();

        ImGui::PushFont(font_mono_);
        ImGui::PushStyleColor(ImGuiCol_Text, pal.is_holiday ? pal.accent_alt : pal.accent_hover);
        ImGui::Text("Bekleme: %d ms  •  Kutu: %dx%d", cfg_.cursor_dwell_ms, cfg_.cursor_box_w, cfg_.cursor_box_h);
        ImGui::PopStyleColor();
        ImGui::PopFont();

        ImGui::SetCursorPosY(cardH - 46.0f * dpi_scale_);
        float bw = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
        if (ui::GradientButton("Şimdi Oku (Alt+Q)", ImVec2(bw, 34.0f * dpi_scale_), pal.accent, pal.accent_alt)) {
            if (controller_) controller_->TranslateUnderCursorNow();
        }
        ImGui::SameLine();
        if (ImGui::Button("Önizle", ImVec2(bw, 34.0f * dpi_scale_))) {
            OnDemoPreview();
        }
    }
    ImGui::EndChild();

    ImGui::SameLine(0.0f, gap);

    // CARD 2: Fixed Region & Quick Snap (1:1 Physical DPI)
    ImGui::BeginChild("##CardRegion", ImVec2(cardW, cardH), true, ImGuiWindowFlags_NoScrollbar);
    {
        bool regActive = controller_ && controller_->IsRegionModeRunning();
        ui::DecorateCardTop(ImGui::GetWindowDrawList(), ImGui::GetWindowPos(),
                            ImVec2(ImGui::GetWindowPos().x + ImGui::GetWindowWidth(),
                                   ImGui::GetWindowPos().y + ImGui::GetWindowHeight()),
                            pal, regActive);

        ImGui::PushFont(font_semibold_);
        ImGui::TextUnformatted("Sabit Bölge (Steam / Altyazı)");
        ImGui::PopFont();
        ImGui::SameLine(ImGui::GetWindowWidth() - 60.0f * dpi_scale_);
        if (ui::ToggleSwitch("##TglRegion", &regActive, pal)) {
            OnToggleRegionMode();
        }

        ImGui::PushStyleColor(ImGuiCol_Text, pal.text_muted);
        ImGui::TextWrapped("1:1 fiziksel piksel seçimiyle sıfır kayma. Oyun diyalog kutusu veya YouTube altyazısı için ideal.");
        ImGui::PopStyleColor();

        int rw = cfg_.fixed_region.right - cfg_.fixed_region.left;
        int rh = cfg_.fixed_region.bottom - cfg_.fixed_region.top;
        ImGui::PushFont(font_mono_);
        ImGui::PushStyleColor(ImGuiCol_Text, pal.is_holiday ? pal.accent_alt : pal.accent_hover);
        ImGui::Text("Alan: (%ld, %ld)  %dx%d px", cfg_.fixed_region.left, cfg_.fixed_region.top, rw, rh);
        ImGui::PopStyleColor();
        ImGui::PopFont();

        ImGui::SetCursorPosY(cardH - 46.0f * dpi_scale_);
        float bw = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
        if (ui::GradientButton("Bölge Seç (Alt+R)", ImVec2(bw, 34.0f * dpi_scale_),
                               pal.is_holiday ? ImVec4(0.06f, 0.58f, 0.42f, 1.0f) : ImVec4(0.31f, 0.27f, 0.90f, 1.0f),
                               pal.is_holiday ? ImVec4(0.10f, 0.76f, 0.54f, 1.0f) : ImVec4(0.50f, 0.38f, 0.96f, 1.0f))) {
            OnSelectFixedRegion();
        }
        ImGui::SameLine();
        if (ImGui::Button("Tek Sefer (Alt+S)", ImVec2(bw, 34.0f * dpi_scale_))) {
            OnQuickSnap();
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    ImGui::Spacing();

    // Bottom Row: Live Latency Telemetry Graph + Latest Translation Card
    float bottomH = std::max(122.0f * dpi_scale_, ImGui::GetContentRegionAvail().y - 4.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f * dpi_scale_, 12.0f * dpi_scale_));

    ImGui::BeginChild("##CardTelemetry", ImVec2(cardW, bottomH), true, ImGuiWindowFlags_NoScrollbar);
    {
        ImGui::PushFont(font_semibold_);
        ImGui::TextUnformatted("Canlı Hız Grafiği (ms)");
        ImGui::PopFont();
        ImGui::SameLine();
        ImGui::PushFont(font_mono_);
        ImGui::PushStyleColor(ImGuiCol_Text, pal.text_muted);
        ImGui::Text("  %d+%d ms", last_ocr_ms_, last_trans_ms_);
        ImGui::PopStyleColor();
        ImGui::PopFont();

        std::vector<float> vals(latency_samples_.begin(), latency_samples_.end());
        if (vals.empty()) vals = {5.0f, 82.0f, 0.0f, 76.0f, 0.0f, 90.0f, 5.0f, 84.0f};
        float graphH = std::max(54.0f * dpi_scale_, ImGui::GetContentRegionAvail().y - 4.0f);
        ui::DrawLatencyTelemetry(vals.data(), static_cast<int>(vals.size()), graphH, pal);
    }
    ImGui::EndChild();

    ImGui::SameLine(0.0f, gap);

    ImGui::BeginChild("##CardLatest", ImVec2(cardW, bottomH), true);
    {
        ImGui::PushFont(font_semibold_);
        ImGui::TextUnformatted("Son Anlık Çeviri");
        ImGui::PopFont();
        if (!history_.empty()) {
            ImGui::SameLine(ImGui::GetWindowWidth() - 88.0f * dpi_scale_);
            if (ImGui::SmallButton("Kopyala")) {
                CopyToClipboardUtf8(history_.front().original_utf8 + "\r\n" + history_.front().translated_utf8);
                status_utf8_ = "Son çeviri panoya kopyalandı.";
            }
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Text, pal.is_holiday ? pal.accent_alt : pal.accent_hover);
            ImGui::TextWrapped("%s", history_.front().original_utf8.c_str());
            ImGui::PopStyleColor();
            ImGui::Spacing();
            ImGui::PushFont(font_semibold_);
            ImGui::TextWrapped("%s", history_.front().translated_utf8.c_str());
            ImGui::PopFont();
        } else {
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Text, pal.text_muted);
            ImGui::TextWrapped("İmlecinizi herhangi bir yabancı yazının üzerine getirin. Önbellekteki ifadeler 0 ms, yeni cümleler ~80 ms içinde anında çevrilir.");
            ImGui::PopStyleColor();
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

void MainWindow::DrawTabSpeedCursor() {
    const auto pal = ui::GetPalette(cfg_.accent_preset);
    float fullW = ImGui::GetContentRegionAvail().x;

    ImGui::PushFont(font_title_);
    ImGui::TextUnformatted("Hız & Fare (OCR) Ayarları");
    ImGui::PopFont();
    ImGui::Spacing();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f * dpi_scale_, 14.0f * dpi_scale_));
    ImGui::BeginChild("##SpeedCard", ImVec2(fullW, 298.0f * dpi_scale_), true, ImGuiWindowFlags_NoScrollbar);
    {
        bool changed = false;

        ImGui::PushFont(font_semibold_);
        ImGui::TextUnformatted("Fare Üstü Tepki Süresi (ms Optimizasyonu)");
        ImGui::PopFont();
        ImGui::Spacing();

        if (ImGui::Button("Turbo (60 ms)")) { cfg_.cursor_dwell_ms = 60; cfg_.region_interval_ms = 140; changed = true; }
        ImGui::SameLine();
        if (ImGui::Button("Dengeli (110 ms)")) { cfg_.cursor_dwell_ms = 110; cfg_.region_interval_ms = 220; changed = true; }
        ImGui::SameLine();
        if (ImGui::Button("Rahat (250 ms)")) { cfg_.cursor_dwell_ms = 250; cfg_.region_interval_ms = 350; changed = true; }

        ImGui::Spacing();
        ImGui::SetNextItemWidth(fullW * 0.50f);
        if (ImGui::SliderInt("Fare Duraksama Süresi (ms)", &cfg_.cursor_dwell_ms, 40, 600, "%d ms")) changed = true;

        ImGui::SetNextItemWidth(fullW * 0.50f);
        if (ImGui::SliderInt("Okuma Kutusu Genişliği (px)", &cfg_.cursor_box_w, 280, 820, "%d px")) changed = true;

        ImGui::SetNextItemWidth(fullW * 0.50f);
        if (ImGui::SliderInt("Okuma Kutusu Yüksekliği (px)", &cfg_.cursor_box_h, 110, 340, "%d px")) changed = true;

        ImGui::Spacing();
        float col2X = fullW * 0.52f;
        ImGui::TextUnformatted("Fare durduğunda otomatik oku");
        ImGui::SameLine(col2X - 58.0f * dpi_scale_);
        if (ui::ToggleSwitch("##TglHoverAuto", &cfg_.cursor_hover_auto, pal)) changed = true;

        ImGui::SameLine(col2X);
        ImGui::TextUnformatted("Kalıcı 0ms Disk Önbelleği");
        ImGui::SameLine(fullW - 64.0f * dpi_scale_);
        if (ui::ToggleSwitch("##TglDiskCache", &cfg_.disk_cache_enabled, pal)) changed = true;

        ImGui::TextUnformatted("Akıllı Gürültü Filtresi (FPS / sayı / TR atla)");
        ImGui::SameLine(col2X - 58.0f * dpi_scale_);
        if (ui::ToggleSwitch("##TglNoise", &cfg_.smart_noise_filter, pal)) changed = true;

        if (changed) SaveAndApplyConfig();
    }
    ImGui::EndChild();

    ImGui::Spacing();

    ImGui::BeginChild("##OcrLangCard", ImVec2(fullW, std::max(148.0f * dpi_scale_, ImGui::GetContentRegionAvail().y - 4.0f)), true, ImGuiWindowFlags_NoScrollbar);
    {
        ImGui::PushFont(font_semibold_);
        ImGui::TextUnformatted("Windows Yerel OCR Motoru & Sabit Bölge");
        ImGui::PopFont();
        ImGui::Spacing();

        std::string curLabel = "Otomatik (İngilizce Öncelikli)";
        for (const auto& l : ocr_langs_) {
            if (l.tag == cfg_.ocr_lang_tag) curLabel = WideToUtf8(l.display_name) + " (" + l.tag + ")";
        }

        ImGui::SetNextItemWidth(fullW * 0.52f);
        if (ImGui::BeginCombo("OCR Dil Paketi", curLabel.c_str())) {
            if (ImGui::Selectable("Otomatik (İngilizce Öncelikli)", cfg_.ocr_lang_tag == "auto")) {
                cfg_.ocr_lang_tag = "auto";
                SaveAndApplyConfig();
            }
            for (const auto& l : ocr_langs_) {
                std::string lbl = WideToUtf8(l.display_name) + " (" + l.tag + ")";
                if (ImGui::Selectable(lbl.c_str(), cfg_.ocr_lang_tag == l.tag)) {
                    cfg_.ocr_lang_tag = l.tag;
                    SaveAndApplyConfig();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("+ Dil Paketi Ekle")) {
            ShellExecuteW(nullptr, L"open", L"ms-settings:regionlanguage", nullptr, nullptr, SW_SHOWNORMAL);
        }

        ImGui::SetNextItemWidth(fullW * 0.52f);
        if (ImGui::SliderInt("Sabit Bölge Tarama Aralığı", &cfg_.region_interval_ms, 100, 1200, "%d ms")) {
            SaveAndApplyConfig();
        }

        ImGui::Spacing();
        if (ImGui::Button("Önbelleği Temizle")) {
            if (controller_) controller_->GetTranslator().ClearCache(true);
            status_utf8_ = "RAM ve disk önbelleği temizlendi.";
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

void MainWindow::DrawTabAiEngines() {
    const auto pal = ui::GetPalette(cfg_.accent_preset);
    float fullW = ImGui::GetContentRegionAvail().x;

    ImGui::PushFont(font_title_);
    ImGui::TextUnformatted("Çeviri & Yapay Zeka Motorları");
    ImGui::PopFont();
    ImGui::Spacing();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f * dpi_scale_, 16.0f * dpi_scale_));
    ImGui::BeginChild("##AiCard", ImVec2(fullW, ImGui::GetContentRegionAvail().y - 6.0f), true);
    {
        ImGuiInputTextFlags keyFlags = show_keys_ ? 0 : ImGuiInputTextFlags_Password;

        static const char* kEngNames[] = {
            "Google HTTP/2 (Ücretsiz, 3-Host Hızlı Havuz)",
            "Gemini AI (Bağlamlı Oyun & Diyalog Çevirisi)",
            "OpenAI / Groq / Ollama / LM Studio",
            "DeepL API (Yüksek Doğruluk)",
        };
        int eng = std::clamp(static_cast<int>(cfg_.backend), 0, 3);
        ImGui::SetNextItemWidth(fullW * 0.62f);
        if (ImGui::BeginCombo("Aktif Motor", kEngNames[eng])) {
            for (int i = 0; i < 4; ++i) {
                if (ImGui::Selectable(kEngNames[i], i == eng)) {
                    cfg_.backend = static_cast<TranslatorBackend>(i);
                    SaveAndApplyConfig();
                }
            }
            ImGui::EndCombo();
        }

        ImGui::SameLine();
        ImGui::Checkbox("Anahtarları Göster", &show_keys_);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        float fieldW = fullW * 0.58f;
        ImGui::SetNextItemWidth(fieldW);
        ImGui::InputTextWithHint("Gemini API Key", "AIza... (Ücretsiz Google AI Studio)", buf_gemini_key_, sizeof(buf_gemini_key_), keyFlags);

        ImGui::SetNextItemWidth(fieldW);
        ImGui::InputText("Gemini Model", buf_gemini_model_, sizeof(buf_gemini_model_));

        ImGui::Spacing();
        ImGui::SetNextItemWidth(fieldW);
        ImGui::InputTextWithHint("OpenAI / Ollama URL", "http://localhost:11434/v1", buf_openai_url_, sizeof(buf_openai_url_));

        ImGui::SetNextItemWidth(fieldW);
        ImGui::InputTextWithHint("OpenAI / Groq Key", "Yerel Ollama için boş bırakabilirsiniz", buf_openai_key_, sizeof(buf_openai_key_), keyFlags);

        ImGui::SetNextItemWidth(fieldW);
        ImGui::InputText("OpenAI / Ollama Model", buf_openai_model_, sizeof(buf_openai_model_));

        ImGui::Spacing();
        ImGui::SetNextItemWidth(fieldW);
        ImGui::InputTextWithHint("DeepL API Key", "DeepL Free veya Pro anahtarı", buf_deepl_key_, sizeof(buf_deepl_key_), keyFlags);
        ImGui::SameLine();
        if (ImGui::Checkbox("Free API", &cfg_.deepl_free_api)) SaveAndApplyConfig();

        ImGui::Spacing();
        ImGui::SetNextItemWidth(fieldW);
        ImGui::InputTextWithHint("Groq Key (Canlı Ses)", "gsk_... (YouTube/Oyun WASAPI ses çevirisi)", buf_groq_key_, sizeof(buf_groq_key_), keyFlags);

        ImGui::Spacing();
        if (ui::AccentButton("Kaydet ve Uygula", ImVec2(170.0f * dpi_scale_, 36.0f * dpi_scale_), pal.accent, pal.accent_hover)) {
            SaveAndApplyConfig();
            status_utf8_ = "API ve motor ayarları kaydedildi.";
        }
        ImGui::SameLine();
        if (ImGui::Button(test_running_ ? "Test Ediliyor..." : "Bağlantıyı Test Et", ImVec2(165.0f * dpi_scale_, 36.0f * dpi_scale_)) && !test_running_) {
            SaveAndApplyConfig();
            OnTestConnectionAsync();
        }

        if (!test_banner_utf8_.empty()) {
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Text, test_banner_ok_ ? pal.success : pal.danger);
            ImGui::TextWrapped("%s", test_banner_utf8_.c_str());
            ImGui::PopStyleColor();
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

void MainWindow::DrawTabOverlayStyle() {
    const auto pal = ui::GetPalette(cfg_.accent_preset);
    float fullW = ImGui::GetContentRegionAvail().x;

    ImGui::PushFont(font_title_);
    ImGui::TextUnformatted("Overlay & Tema Görünümü");
    ImGui::PopFont();
    ImGui::Spacing();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f * dpi_scale_, 16.0f * dpi_scale_));

    // Live interactive mini preview of the overlay right inside the menu!
    ImGui::BeginChild("##OverlayPreviewBox", ImVec2(fullW, 118.0f * dpi_scale_), true, ImGuiWindowFlags_NoScrollbar);
    {
        ImVec2 p = ImGui::GetCursorScreenPos();
        float pw = ImGui::GetContentRegionAvail().x;
        float ph = ImGui::GetContentRegionAvail().y;
        ImDrawList* dl = ImGui::GetWindowDrawList();

        float alpha = std::clamp(cfg_.bg_opacity, 40, 255) / 255.0f;
        dl->AddRectFilled(p, ImVec2(p.x + pw, p.y + ph), ImGui::ColorConvertFloat4ToU32(ImVec4(0.043f, 0.067f, 0.133f, alpha)), 11.0f);
        dl->AddRect(p, ImVec2(p.x + pw, p.y + ph), ImGui::ColorConvertFloat4ToU32(pal.accent), 11.0f, 0, 1.5f);
        dl->AddRectFilled(ImVec2(p.x + 5.0f, p.y + 10.0f), ImVec2(p.x + 8.5f, p.y + ph - 10.0f),
                          ImGui::ColorConvertFloat4ToU32(pal.accent), 2.0f);

        // Live preview holiday snowflake sparkle inside preview pill
        if (pal.is_holiday) {
            ui::DrawSnowflake(dl, ImVec2(p.x + pw - 20.0f * dpi_scale_, p.y + 18.0f * dpi_scale_), 6.0f * dpi_scale_,
                              ImGui::ColorConvertFloat4ToU32(pal.accent_alt), 1.4f);
        }

        ImGui::SetCursorScreenPos(ImVec2(p.x + 20.0f, p.y + 10.0f));
        ImGui::BeginGroup();
        ImGui::PushFont(font_mono_);
        ImGui::PushStyleColor(ImGuiCol_Text, pal.text_muted);
        ImGui::TextUnformatted("Fare • Google HTTP/2 (5+80 ms)");
        ImGui::PopStyleColor();
        ImGui::PopFont();

        if (cfg_.show_original) {
            ImGui::PushStyleColor(ImGuiCol_Text, pal.is_holiday ? pal.accent_alt : pal.accent_hover);
            ImGui::TextUnformatted("Press E to open the Ancient Gate. A powerful Boss awaits!");
            ImGui::PopStyleColor();
        }
        ImGui::PushFont(font_title_);
        ImGui::TextUnformatted("Antik Kapıyı açmak için E tuşuna basın. Güçlü bir Boss bekliyor!");
        ImGui::PopFont();
        ImGui::EndGroup();
    }
    ImGui::EndChild();

    ImGui::Spacing();

    ImGui::BeginChild("##OverlaySettingsCard", ImVec2(fullW, ImGui::GetContentRegionAvail().y - 6.0f), true, ImGuiWindowFlags_NoScrollbar);
    {
        bool changed = false;

        // 5 Themes (Noel Gecesi default!) + Kar Yağışı & Işıklar toggle on same line
        ImGui::PushFont(font_semibold_);
        ImGui::TextUnformatted("Noel & Vurgu Teması");
        ImGui::PopFont();
        ImGui::SameLine(fullW - 240.0f * dpi_scale_);
        ImGui::TextUnformatted("Kar Yağışı & Işıklar");
        ImGui::SameLine(fullW - 70.0f * dpi_scale_);
        if (ui::ToggleSwitch("##TglSnow", &cfg_.holiday_snow_enabled, pal)) changed = true;

        ImGui::Spacing();

        const char* themeNames[5] = {"Noel Gecesi", "Kuzey Işıkları", "Altın Yılbaşı", "Elektrik Cyan", "Neon Mor"};
        ImVec4 themeColsL[5] = {
            ImVec4(0.88f, 0.15f, 0.28f, 1.0f),
            ImVec4(0.10f, 0.65f, 0.92f, 1.0f),
            ImVec4(0.92f, 0.62f, 0.10f, 1.0f),
            ImVec4(0.05f, 0.64f, 0.91f, 1.0f),
            ImVec4(0.54f, 0.36f, 0.96f, 1.0f),
        };
        ImVec4 themeColsR[5] = {
            ImVec4(0.96f, 0.72f, 0.18f, 1.0f),
            ImVec4(0.06f, 0.76f, 0.52f, 1.0f),
            ImVec4(0.82f, 0.18f, 0.30f, 1.0f),
            ImVec4(0.32f, 0.45f, 0.95f, 1.0f),
            ImVec4(0.88f, 0.28f, 0.60f, 1.0f),
        };
        float tBtnW = (ImGui::GetContentRegionAvail().x - 24.0f * dpi_scale_) / 5.0f;
        for (int i = 0; i < 5; ++i) {
            if (i > 0) ImGui::SameLine(0.0f, 6.0f * dpi_scale_);
            bool sel = (cfg_.accent_preset == i);
            ImVec4 cL = sel ? themeColsL[i] : ImVec4(themeColsL[i].x * 0.26f, themeColsL[i].y * 0.26f, themeColsL[i].z * 0.28f, 1.0f);
            ImVec4 cR = sel ? themeColsR[i] : ImVec4(themeColsR[i].x * 0.24f, themeColsR[i].y * 0.24f, themeColsR[i].z * 0.26f, 1.0f);
            if (ui::GradientButton(themeNames[i], ImVec2(tBtnW, 32.0f * dpi_scale_), cL, cR)) {
                cfg_.accent_preset = i;
                changed = true;
            }
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        static const char* kPlacements[] = {"Fare Yanında Akıllı Baloncuk", "Sabit Altyazı Barı"};
        int pl = std::clamp(static_cast<int>(cfg_.placement), 0, 1);
        ImGui::SetNextItemWidth(fullW * 0.48f);
        if (ImGui::BeginCombo("Overlay Konumu", kPlacements[pl])) {
            for (int i = 0; i < 2; ++i) {
                if (ImGui::Selectable(kPlacements[i], i == pl)) {
                    cfg_.placement = static_cast<OverlayPlacement>(i);
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }

        ImGui::SetNextItemWidth(fullW * 0.48f);
        if (ImGui::SliderInt("Yazı Boyutu", &cfg_.font_size, 13, 36, "%d pt")) changed = true;

        ImGui::SetNextItemWidth(fullW * 0.48f);
        if (ImGui::SliderInt("Arka Plan Opaklığı", &cfg_.bg_opacity, 45, 255)) changed = true;

        ImGui::Spacing();
        float c2 = fullW * 0.50f;
        ImGui::TextUnformatted("Orijinal metni üstte göster");
        ImGui::SameLine(c2 - 62.0f * dpi_scale_);
        if (ui::ToggleSwitch("##TglOrig", &cfg_.show_original, pal)) changed = true;

        ImGui::SameLine(c2);
        ImGui::TextUnformatted("Tıklama Geçirgen (Alt+L)");
        ImGui::SameLine(fullW - 64.0f * dpi_scale_);
        if (ui::ToggleSwitch("##TglLock", &cfg_.click_through, pal)) {
            overlay_.SetClickThrough(cfg_.click_through);
            changed = true;
        }

        ImGui::TextUnformatted("OCR'dan Gizle (WDA_EXCLUDE)");
        ImGui::SameLine(c2 - 62.0f * dpi_scale_);
        if (ui::ToggleSwitch("##TglExcl", &cfg_.exclude_from_capture, pal)) changed = true;

        ImGui::SameLine(c2);
        ImGui::TextUnformatted("Windows Açılışında Başlat");
        ImGui::SameLine(fullW - 64.0f * dpi_scale_);
        if (ui::ToggleSwitch("##TglAutoStart", &cfg_.start_with_windows, pal)) {
            AppConfig::ApplyWindowsAutoStart(cfg_.start_with_windows);
            changed = true;
        }

        ImGui::Spacing();
        if (ui::AccentButton("Ekranda Önizle", ImVec2(160.0f * dpi_scale_, 34.0f * dpi_scale_), pal.accent, pal.accent_hover)) {
            OnDemoPreview();
        }

        if (changed) SaveAndApplyConfig();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

void MainWindow::DrawTabAudioHistory() {
    const auto pal = ui::GetPalette(cfg_.accent_preset);
    float fullW = ImGui::GetContentRegionAvail().x;

    ImGui::PushFont(font_title_);
    ImGui::TextUnformatted("Canlı Ses (YouTube/Oyun) & Geçmiş");
    ImGui::PopFont();
    ImGui::Spacing();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f * dpi_scale_, 14.0f * dpi_scale_));

    // WASAPI Loopback Live Audio Card
    ImGui::BeginChild("##AudioCard", ImVec2(fullW, 114.0f * dpi_scale_), true, ImGuiWindowFlags_NoScrollbar);
    {
        bool audActive = controller_ && controller_->IsAudioModeRunning();
        ImGui::PushFont(font_semibold_);
        ImGui::TextUnformatted("YouTube & Oyun Sesi Canlı Altyazı (WASAPI Loopback)");
        ImGui::PopFont();
        ImGui::SameLine(ImGui::GetWindowWidth() - 60.0f * dpi_scale_);
        if (ui::ToggleSwitch("##TglAudio", &audActive, pal)) {
            OnToggleAudioMode();
        }

        ImGui::PushStyleColor(ImGuiCol_Text, pal.text_muted);
        ImGui::TextUnformatted("Bilgisayarın ses çıkışını sanal kablo olmadan yakalar (Ayarlar'dan Groq veya Gemini Key gerektirir).");
        ImGui::PopStyleColor();
        ImGui::Spacing();

        float lvl = std::clamp(audio_level_pct_ / 100.0f, 0.0f, 1.0f);
        char vuLbl[32];
        snprintf(vuLbl, sizeof(vuLbl), "Ses Seviyesi: %%%d", audio_level_pct_);
        ImGui::ProgressBar(lvl, ImVec2(fullW - 36.0f * dpi_scale_, 18.0f * dpi_scale_), vuLbl);
    }
    ImGui::EndChild();

    ImGui::Spacing();

    // History list with live search & 1-click copy
    ImGui::BeginChild("##HistoryCard", ImVec2(fullW, ImGui::GetContentRegionAvail().y - 6.0f), true);
    {
        ImGui::SetNextItemWidth(fullW * 0.55f);
        ImGui::InputTextWithHint("##HistSearch", "Geçmişte ara...", buf_hist_search_, sizeof(buf_hist_search_));
        ImGui::SameLine();
        if (ImGui::Button("Son Çeviriyi Kopyala") && !history_.empty()) {
            CopyToClipboardUtf8(history_.front().original_utf8 + "\r\n" + history_.front().translated_utf8);
            status_utf8_ = "Panoya kopyalandı.";
        }
        ImGui::SameLine();
        if (ImGui::Button("Temizle")) {
            history_.clear();
        }
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        std::string filter = buf_hist_search_;
        std::transform(filter.begin(), filter.end(), filter.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        for (size_t i = 0; i < history_.size(); ++i) {
            const auto& row = history_[i];
            if (!filter.empty()) {
                std::string hay = row.original_utf8 + " " + row.translated_utf8;
                std::transform(hay.begin(), hay.end(), hay.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (hay.find(filter) == std::string::npos) continue;
            }

            ImGui::PushID(static_cast<int>(i));
            ImGui::PushFont(font_mono_);
            ImGui::PushStyleColor(ImGuiCol_Text, pal.text_muted);
            ImGui::Text("[%s] %s", row.time_str.c_str(), row.badge_utf8.c_str());
            ImGui::PopStyleColor();
            ImGui::PopFont();
            ImGui::SameLine();
            if (ImGui::SmallButton("Kopyala")) {
                CopyToClipboardUtf8(row.original_utf8 + "\r\n" + row.translated_utf8);
            }

            ImGui::PushStyleColor(ImGuiCol_Text, pal.accent_hover);
            ImGui::TextWrapped("%s", row.original_utf8.c_str());
            ImGui::PopStyleColor();
            ImGui::PushFont(font_semibold_);
            ImGui::TextWrapped("%s", row.translated_utf8.c_str());
            ImGui::PopFont();
            ImGui::Separator();
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

// ------------------------------------------------------------------ Actions & System
void MainWindow::RegisterGlobalHotkeys() {
    RegisterHotKey(hwnd_, HK_CURSOR_MODE, MOD_ALT | MOD_NOREPEAT, 'M');
    RegisterHotKey(hwnd_, HK_CURSOR_NOW, MOD_ALT | MOD_NOREPEAT, 'Q');
    RegisterHotKey(hwnd_, HK_SELECT_REG, MOD_ALT | MOD_NOREPEAT, 'R');
    RegisterHotKey(hwnd_, HK_REGION_MODE, MOD_ALT | MOD_NOREPEAT, 'T');
    RegisterHotKey(hwnd_, HK_QUICK_SNAP, MOD_ALT | MOD_NOREPEAT, 'S');
    RegisterHotKey(hwnd_, HK_AUDIO_MODE, MOD_ALT | MOD_NOREPEAT, 'A');
    RegisterHotKey(hwnd_, HK_LOCK_OV, MOD_ALT | MOD_NOREPEAT, 'L');
    RegisterHotKey(hwnd_, HK_HIDE_OV, MOD_ALT | MOD_NOREPEAT, 'H');
}

void MainWindow::UnregisterGlobalHotkeys() {
    for (int id = HK_CURSOR_MODE; id <= HK_HIDE_OV; ++id) UnregisterHotKey(hwnd_, id);
}

void MainWindow::AddTrayIcon() {
    if (tray_added_) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd_;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_APP_TRAY;
    nid.hIcon = LoadIconW(hInst_, MAKEINTRESOURCEW(101));
    wcscpy_s(nid.szTip, L"LuminaTrans AI v3.0 — Anlık Fare & Ekran Çevirmeni");
    tray_added_ = (Shell_NotifyIconW(NIM_ADD, &nid) == TRUE);
}

void MainWindow::RemoveTrayIcon() {
    if (!tray_added_) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd_;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    tray_added_ = false;
}

void MainWindow::ShowTrayMenu() {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, ID_TRAY_OPEN, L"Kontrol Panelini Aç");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_TRAY_CURSOR,
                controller_->IsCursorModeRunning() ? L"Fare Modunu Durdur (Alt+M)" : L"Fare Modunu Başlat (Alt+M)");
    AppendMenuW(menu, MF_STRING, ID_TRAY_REGION,
                controller_->IsRegionModeRunning() ? L"Bölge İzlemeyi Durdur (Alt+T)" : L"Bölge İzlemeyi Başlat (Alt+T)");
    AppendMenuW(menu, MF_STRING, ID_TRAY_AUDIO,
                controller_->IsAudioModeRunning() ? L"Canlı Sesi Durdur (Alt+A)" : L"Canlı Sesi Başlat (Alt+A)");
    AppendMenuW(menu, MF_STRING, ID_TRAY_LOCK,
                cfg_.click_through ? L"Overlay Kilidini Aç (Alt+L)" : L"Overlay'i Kilitle (Alt+L)");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Çıkış");

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd_);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd_, nullptr);
    DestroyMenu(menu);
}

void MainWindow::OnToggleCursorMode() {
    SaveAndApplyConfig();
    if (controller_->IsCursorModeRunning()) {
        controller_->StopCursorMode();
        status_utf8_ = "Fare Üstü Çeviri durduruldu.";
    } else {
        controller_->StartCursorMode();
    }
}

void MainWindow::OnToggleRegionMode() {
    SaveAndApplyConfig();
    if (controller_->IsRegionModeRunning()) {
        controller_->StopRegionMode();
        status_utf8_ = "Sabit Bölge İzleme durduruldu.";
    } else {
        controller_->StartRegionMode();
    }
}

void MainWindow::OnSelectFixedRegion() {
    overlay_.Hide();
    selector_.Start(
        hInst_,
        L"Sabit izlenecek oyun diyalog / altyazı alanını sürükleyip seçin (1:1 Fiziksel Piksel)  •  İptal: ESC",
        [this](bool ok, const RECT& r) {
            if (!ok) {
                status_utf8_ = "Bölge seçimi iptal edildi.";
                return;
            }
            cfg_.fixed_region = r;
            SaveAndApplyConfig();
            if (controller_) controller_->TriggerRegionRescan();
            status_utf8_ = "Yeni sabit bölge seçildi (" + std::to_string(r.right - r.left) + "x" +
                           std::to_string(r.bottom - r.top) + " px)";
        });
}

void MainWindow::OnQuickSnap() {
    SaveAndApplyConfig();
    overlay_.Hide();
    selector_.Start(
        hInst_,
        L"Tek seferlik anlık çeviri için ekrandan alan seçin  •  İptal: ESC",
        [this](bool ok, const RECT& r) {
            if (ok && controller_) controller_->TranslateRectOnce(r);
        });
}

void MainWindow::OnToggleAudioMode() {
    SaveAndApplyConfig();
    if (controller_->IsAudioModeRunning()) {
        controller_->StopAudioMode();
        audio_level_pct_ = 0;
        status_utf8_ = "Canlı ses çevirisi durduruldu.";
    } else {
        if (!controller_->StartAudioMode()) {
            status_utf8_ = "Canlı ses için Çeviri & AI sekmesinden Groq veya Gemini API anahtarı girin.";
        }
    }
}

void MainWindow::OnToggleClickThrough() {
    cfg_.click_through = !cfg_.click_through;
    SaveAndApplyConfig();
    status_utf8_ = cfg_.click_through ? "Overlay kilitlendi (Tıklama geçirgen)." : "Overlay kilidi açıldı.";
}

void MainWindow::OnToggleOverlayVisible() {
    if (overlay_.IsVisible()) {
        overlay_.Hide();
        status_utf8_ = "Overlay gizlendi.";
    } else {
        OnDemoPreview();
    }
}

void MainWindow::OnDemoPreview() {
    SaveAndApplyConfig();
    POINT pt{GetSystemMetrics(SM_CXSCREEN) / 2, GetSystemMetrics(SM_CYSCREEN) / 2};
    GetCursorPos(&pt);
    RECT r{pt.x - 160, pt.y - 20, pt.x + 160, pt.y + 20};
    if (cfg_.placement == OverlayPlacement::NearCursor) {
        overlay_.ShowNearRect(
            r,
            L"Press E to open the Ancient Gate. Warning: A powerful Boss awaits!",
            L"Antik Kapıyı açmak için E tuşuna basın. Uyarı: İçeride güçlü bir Boss bekliyor!",
            L"Önizleme • 12+78 ms");
    } else {
        overlay_.ShowFixed(
            L"Press E to open the Ancient Gate. Warning: A powerful Boss awaits!",
            L"Antik Kapıyı açmak için E tuşuna basın. Uyarı: İçeride güçlü bir Boss bekliyor!",
            L"Önizleme • 12+78 ms");
    }
}

void MainWindow::OnTestConnectionAsync() {
    test_running_ = true;
    test_banner_utf8_.clear();
    std::thread([this]() {
        auto res = controller_->GetTranslator().TestConnection();
        auto* payload = new TestResultPayload{res.first, WideToUtf8(res.second)};
        if (!PostMessageW(hwnd_, WM_APP_TEST_DONE, 0, reinterpret_cast<LPARAM>(payload))) {
            delete payload;
        }
    }).detach();
}

void MainWindow::CopyToClipboardUtf8(const std::string& utf8) {
    std::wstring w = Utf8ToWide(utf8);
    if (OpenClipboard(hwnd_)) {
        EmptyClipboard();
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * sizeof(wchar_t));
        if (hMem) {
            memcpy(GlobalLock(hMem), w.c_str(), (w.size() + 1) * sizeof(wchar_t));
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
        CloseClipboard();
    }
}

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam)) return true;

    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT MainWindow::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_NCHITTEST: {
            // Smooth native Windows dragging anywhere along the custom 44px top titlebar (excluding min/close buttons!)
            POINT pt{static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))};
            ScreenToClient(hwnd_, &pt);
            RECT cr{};
            GetClientRect(hwnd_, &cr);
            int barH = static_cast<int>(std::round(44.0f * dpi_scale_));
            int rightBtnsW = static_cast<int>(std::round(88.0f * dpi_scale_));
            if (pt.y >= 0 && pt.y < barH && pt.x < (cr.right - rightBtnsW)) {
                return HTCAPTION;
            }
            return HTCLIENT;
        }
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                resize_w_ = LOWORD(lParam);
                resize_h_ = HIWORD(lParam);
                pending_resize_ = true;
            }
            return 0;
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            switch (id) {
                case ID_TRAY_OPEN:
                    ShowWindow(hwnd_, SW_RESTORE);
                    SetForegroundWindow(hwnd_);
                    return 0;
                case ID_TRAY_CURSOR: OnToggleCursorMode(); return 0;
                case ID_TRAY_REGION: OnToggleRegionMode(); return 0;
                case ID_TRAY_AUDIO: OnToggleAudioMode(); return 0;
                case ID_TRAY_LOCK: OnToggleClickThrough(); return 0;
                case ID_TRAY_EXIT:
                    really_quitting_ = true;
                    DestroyWindow(hwnd_);
                    return 0;
                case 1009:  // Automated demo trigger hook
                    OnDemoPreview();
                    return 0;
                case 1011:  // Automated tab switch for verification
                    active_tab_ = std::clamp(static_cast<int>(lParam), 0, 4);
                    return 0;
                default:
                    break;
            }
            break;
        }
        case WM_HOTKEY: {
            switch (static_cast<int>(wParam)) {
                case HK_CURSOR_MODE: OnToggleCursorMode(); break;
                case HK_CURSOR_NOW:
                    if (controller_) controller_->TranslateUnderCursorNow();
                    break;
                case HK_SELECT_REG: OnSelectFixedRegion(); break;
                case HK_REGION_MODE: OnToggleRegionMode(); break;
                case HK_QUICK_SNAP: OnQuickSnap(); break;
                case HK_AUDIO_MODE: OnToggleAudioMode(); break;
                case HK_LOCK_OV: OnToggleClickThrough(); break;
                case HK_HIDE_OV: OnToggleOverlayVisible(); break;
                default: break;
            }
            return 0;
        }
        case WM_APP_TRANSLATION: {
            auto* ev = reinterpret_cast<TranslationEvent*>(lParam);
            if (ev) {
                if (ev->use_tooltip) {
                    overlay_.ShowNearRect(ev->anchor_rect, ev->original, ev->translated, ev->badge);
                } else {
                    overlay_.ShowFixed(ev->original, ev->translated, ev->badge);
                }
                last_orig_ = ev->original;
                last_trans_ = ev->translated;
                last_ocr_ms_ = ev->ocr_ms;
                last_trans_ms_ = ev->trans_ms;
                last_was_cached_ = ev->cached;

                latency_samples_.push_back(static_cast<float>(ev->latency_ms));
                if (latency_samples_.size() > 24) latency_samples_.pop_front();

                std::time_t now = std::time(nullptr);
                std::tm tmBuf{};
                localtime_s(&tmBuf, &now);
                char timeStr[16] = {};
                strftime(timeStr, sizeof(timeStr), "%H:%M:%S", &tmBuf);

                HistoryRow row;
                row.time_str = timeStr;
                row.original_utf8 = WideToUtf8(ev->original);
                row.translated_utf8 = WideToUtf8(ev->translated);
                row.badge_utf8 = WideToUtf8(ev->badge);
                row.ocr_ms = ev->ocr_ms;
                row.trans_ms = ev->trans_ms;
                row.cached = ev->cached;
                history_.push_front(std::move(row));
                if (history_.size() > 120) history_.pop_back();

                status_utf8_ = WideToUtf8(ev->badge);
                delete ev;
            }
            return 0;
        }
        case WM_APP_HIDE_TOOLTIP:
            if (cfg_.placement == OverlayPlacement::NearCursor &&
                controller_ && !controller_->IsRegionModeRunning() && !controller_->IsAudioModeRunning()) {
                overlay_.Hide();
            }
            return 0;
        case WM_APP_STATUS: {
            auto* s = reinterpret_cast<std::wstring*>(lParam);
            if (s) {
                status_utf8_ = WideToUtf8(*s);
                delete s;
            }
            return 0;
        }
        case WM_APP_AUDIO_LEVEL:
            audio_level_pct_ = static_cast<int>(wParam);
            return 0;
        case WM_APP_TEST_DONE: {
            auto* p = reinterpret_cast<TestResultPayload*>(lParam);
            if (p) {
                test_banner_ok_ = p->ok;
                test_banner_utf8_ = p->text;
                test_running_ = false;
                delete p;
            }
            return 0;
        }
        case WM_APP_TRAY:
            if (lParam == WM_LBUTTONDBLCLK) {
                ShowWindow(hwnd_, SW_RESTORE);
                SetForegroundWindow(hwnd_);
            } else if (lParam == WM_RBUTTONUP) {
                ShowTrayMenu();
            }
            return 0;
        case WM_CLOSE:
            if (!really_quitting_ && cfg_.minimize_to_tray) {
                ShowWindow(hwnd_, SW_HIDE);
                return 0;
            }
            DestroyWindow(hwnd_);
            return 0;
        case WM_DESTROY:
            UnregisterGlobalHotkeys();
            RemoveTrayIcon();
            if (controller_) controller_->StopAll();
            overlay_.Destroy();
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

}  // namespace lt
