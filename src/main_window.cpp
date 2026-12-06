#include "main_window.hpp"

#include <commctrl.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <uxtheme.h>

#include <algorithm>
#include <ctime>
#include <iomanip>
#include <iterator>
#include <sstream>

#include "json_mini.hpp"
#include "ocr_winrt.hpp"

namespace lt {

namespace {

constexpr wchar_t kMainClassName[] = L"LuminaTransMainWindowClass_v2";
constexpr UINT WM_APP_TRAY = WM_APP + 50;

// Control IDs
enum CtrlId : int {
    ID_BTN_CURSOR = 1001,
    ID_BTN_CURSOR_NOW,
    ID_BTN_REGION,
    ID_BTN_SELECT_REGION,
    ID_BTN_SNAP,
    ID_BTN_AUDIO,
    ID_BTN_LOCK,
    ID_BTN_HIDE_OV,
    ID_BTN_DEMO,
    ID_BTN_SAVE,
    ID_BTN_TEST,
    ID_BTN_COPY,
    ID_BTN_CLEAR,
    ID_BTN_OCR_PACKS,
    ID_CMB_SRC,
    ID_CMB_TGT,
    ID_CMB_ENGINE,
    ID_CMB_OCR_LANG,
    ID_CMB_PLACEMENT,
    ID_CHK_HOVER_AUTO,
    ID_CHK_NOISE,
    ID_CHK_ORIG,
    ID_CHK_EXCLUDE,
    ID_CHK_AUTOSTART,
    ID_TRAY_OPEN = 2001,
    ID_TRAY_CURSOR,
    ID_TRAY_REGION,
    ID_TRAY_AUDIO,
    ID_TRAY_LOCK,
    ID_TRAY_EXIT,
};

// Global Hotkey IDs
enum HotkeyId : int {
    HK_CURSOR_MODE = 1,  // Alt+M
    HK_CURSOR_NOW = 2,   // Alt+Q
    HK_SELECT_REG = 3,   // Alt+R
    HK_REGION_MODE = 4,  // Alt+T
    HK_QUICK_SNAP = 5,   // Alt+S
    HK_AUDIO_MODE = 6,   // Alt+A
    HK_LOCK_OV = 7,      // Alt+L
    HK_HIDE_OV = 8,      // Alt+H
};

struct LangOption {
    const char* code;
    const wchar_t* label;
};

constexpr LangOption kSourceLangs[] = {
    {"auto", L"Otomatik Algıla"},
    {"en", L"İngilizce (English)"},
    {"ja", L"Japonca (日本語)"},
    {"ko", L"Korece (한국어)"},
    {"zh-CN", L"Çince (中文)"},
    {"ru", L"Rusça (Русский)"},
    {"de", L"Almanca (Deutsch)"},
    {"fr", L"Fransızca (Français)"},
    {"es", L"İspanyolca (Español)"},
    {"it", L"İtalyanca (Italiano)"},
    {"pt", L"Portekizce (Português)"},
    {"tr", L"Türkçe"},
};

constexpr LangOption kTargetLangs[] = {
    {"tr", L"Türkçe"},
    {"en", L"İngilizce (English)"},
    {"de", L"Almanca (Deutsch)"},
    {"fr", L"Fransızca (Français)"},
    {"es", L"İspanyolca (Español)"},
    {"ru", L"Rusça (Русский)"},
    {"ja", L"Japonca (日本語)"},
    {"ko", L"Korece (한국어)"},
    {"ar", L"Arapça (العربية)"},
};

constexpr COLORREF kColBg = RGB(11, 17, 32);       // #0B1120
constexpr COLORREF kColCard = RGB(19, 28, 49);     // #131C31
constexpr COLORREF kColInput = RGB(15, 23, 42);    // #0F172A
constexpr COLORREF kColBorder = RGB(38, 54, 86);   // #263656
constexpr COLORREF kColText = RGB(226, 232, 240);  // #E2E8F0
constexpr COLORREF kColMuted = RGB(148, 163, 184); // #94A3B8
constexpr COLORREF kColCyan = RGB(2, 132, 199);    // #0284C7
constexpr COLORREF kColIndigo = RGB(79, 70, 229);  // #4F46E5
constexpr COLORREF kColPurple = RGB(124, 58, 237); // #7C3AED
constexpr COLORREF kColDanger = RGB(220, 38, 38);  // #DC2626
constexpr COLORREF kColBtn = RGB(30, 41, 59);      // #1E293B

std::wstring GetEditText(HWND h) {
    int len = GetWindowTextLengthW(h);
    if (len <= 0) return {};
    std::wstring buf(static_cast<size_t>(len), L'\0');
    GetWindowTextW(h, buf.data(), len + 1);
    return buf;
}

int GetEditInt(HWND h, int fallback, int minV, int maxV) {
    try {
        int v = std::stoi(GetEditText(h));
        return std::clamp(v, minV, maxV);
    } catch (...) {
        return fallback;
    }
}

void DrawRoundedRect(HDC hdc, const RECT& r, int radius, COLORREF fill, COLORREF border, int borderW = 1) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, borderW, border);
    HGDIOBJ ob = SelectObject(hdc, br);
    HGDIOBJ op = SelectObject(hdc, pen);
    RoundRect(hdc, r.left, r.top, r.right, r.bottom, radius, radius);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(br);
    DeleteObject(pen);
}

}  // namespace

MainWindow::MainWindow() = default;

MainWindow::~MainWindow() {
    UnregisterGlobalHotkeys();
    RemoveTrayIcon();
    if (controller_) controller_->StopAll();
    overlay_.Destroy();
    if (br_bg_) DeleteObject(br_bg_);
    if (br_card_) DeleteObject(br_card_);
    if (br_input_) DeleteObject(br_input_);
    if (font_title_) DeleteObject(font_title_);
    if (font_bold_) DeleteObject(font_bold_);
    if (font_reg_) DeleteObject(font_reg_);
    if (font_small_) DeleteObject(font_small_);
}

int MainWindow::S(int px) const { return MulDiv(px, static_cast<int>(dpi_), 96); }

bool MainWindow::Create(HINSTANCE hInst, bool start_minimized) {
    hInst_ = hInst;
    cfg_ = AppConfig::Load();

    br_bg_ = CreateSolidBrush(kColBg);
    br_card_ = CreateSolidBrush(kColCard);
    br_input_ = CreateSolidBrush(kColInput);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &MainWindow::WndProc;
    wc.hInstance = hInst_;
    wc.lpszClassName = kMainClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = br_bg_;
    wc.hIcon = LoadIconW(hInst_, MAKEINTRESOURCEW(101));
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);

    // Get primary monitor DPI so window opens crisp at 100%, 125%, 150%, etc.
    HDC tmpDC = GetDC(nullptr);
    if (tmpDC) {
        dpi_ = static_cast<UINT>(GetDeviceCaps(tmpDC, LOGPIXELSX));
        ReleaseDC(nullptr, tmpDC);
    }

    int winW = S(960);
    int winH = S(710);
    int sx = (GetSystemMetrics(SM_CXSCREEN) - winW) / 2;
    int sy = std::max(20, (GetSystemMetrics(SM_CYSCREEN) - winH) / 2);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    hwnd_ = CreateWindowExW(
        0,
        kMainClassName,
        L"LuminaTrans AI v2.0 — Native C++ Anlık Fare & Ekran Çevirmeni",
        style,
        sx,
        sy,
        winW,
        winH,
        nullptr,
        nullptr,
        hInst_,
        this);

    if (!hwnd_) return false;

    // Enable Windows 10/11 Dark Title Bar
    BOOL darkMode = TRUE;
    DwmSetWindowAttribute(hwnd_, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &darkMode, sizeof(darkMode));
    DwmSetWindowAttribute(hwnd_, 19, &darkMode, sizeof(darkMode));

    font_title_ = CreateFontW(-S(20), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    font_bold_ = CreateFontW(-S(13), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    font_reg_ = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    font_small_ = CreateFontW(-S(11), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

    CreateControls();
    LoadConfigToControls();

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

    // Auto-start Smart Cursor Hover Mode on launch so it's immediately useful!
    controller_->StartCursorMode();
    UpdateModeButtons();

    if (!start_minimized) {
        ShowWindow(hwnd_, SW_SHOW);
        UpdateWindow(hwnd_);
    }
    return true;
}

void MainWindow::CreateControls() {
    auto mkLabel = [&](const wchar_t* text, int x, int y, int w, int h, HFONT f) -> HWND {
        HWND c = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_NOPREFIX, S(x), S(y), S(w), S(h), hwnd_, nullptr, hInst_, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE);
        return c;
    };
    auto mkBtn = [&](const wchar_t* text, int id, int x, int y, int w, int h) -> HWND {
        HWND c = CreateWindowExW(
            0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
            S(x), S(y), S(w), S(h), hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst_, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_bold_), TRUE);
        return c;
    };
    auto mkCombo = [&](int id, int x, int y, int w, int h) -> HWND {
        HWND c = CreateWindowExW(
            0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
            S(x), S(y), S(w), S(h), hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst_, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_reg_), TRUE);
        SetWindowTheme(c, L"DarkMode_CFD", nullptr);
        return c;
    };
    auto mkEdit = [&](int x, int y, int w, int h, DWORD extra = 0) -> HWND {
        HWND c = CreateWindowExW(
            WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP | extra,
            S(x), S(y), S(w), S(h), hwnd_, nullptr, hInst_, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_reg_), TRUE);
        SetWindowTheme(c, L"DarkMode_Explorer", nullptr);
        return c;
    };
    auto mkCheck = [&](const wchar_t* text, int id, int x, int y, int w, int h) -> HWND {
        HWND c = CreateWindowExW(
            0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP,
            S(x), S(y), S(w), S(h), hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst_, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_reg_), TRUE);
        SetWindowTheme(c, L"", L"");  // Allows crisp custom WM_CTLCOLORSTATIC dark text
        return c;
    };

    // Header
    mkLabel(L"⚡ LuminaTrans AI", 20, 12, 260, 28, font_title_);
    mkLabel(L"Native C++20  •  Fare Üstü Akıllı Çeviri, 1:1 DPI Sabit Bölge & Canlı Ses Altyazısı", 20, 42, 620, 18, font_small_);

    // ---- Row 1: 3 Primary Action Cards (Y = 74..192) ----
    // Card 1: Cursor Spotlight Mode
    mkLabel(L"🎯 Fare Üstü Akıllı Çeviri (Önerilen)", 32, 84, 280, 20, font_bold_);
    mkLabel(L"Sadece imlecin altındaki yazıyı okur, gereksiz UI atlar.", 32, 105, 290, 18, font_small_);
    btn_cursor_ = mkBtn(L"▶ Fare Modu (Alt+M)", ID_BTN_CURSOR, 32, 132, 178, 38);
    btn_cursor_now_ = mkBtn(L"⚡ Şimdi (Alt+Q)", ID_BTN_CURSOR_NOW, 218, 132, 114, 38);

    // Card 2: Fixed Screen Region (1:1 Physical DPI)
    mkLabel(L"🖥️ Sabit Bölge (Steam / Altyazı)", 356, 84, 280, 20, font_bold_);
    lbl_region_ = mkLabel(L"Bölge: 360, 760 (1200×200 px)", 356, 105, 278, 18, font_small_);
    btn_region_ = mkBtn(L"▶ Bölge İzle (Alt+T)", ID_BTN_REGION, 356, 132, 146, 38);
    btn_select_region_ = mkBtn(L"📐 Seç (Alt+R)", ID_BTN_SELECT_REGION, 508, 132, 118, 38);

    // Card 3: Quick Snap & Live Audio
    mkLabel(L"🎧 Canlı Ses & Tek Sefer Yakala", 652, 84, 265, 20, font_bold_);
    lbl_audio_lvl_ = mkLabel(L"YouTube / Oyun WASAPI: Hazır", 652, 105, 265, 18, font_small_);
    btn_audio_ = mkBtn(L"▶ Canlı Ses (Alt+A)", ID_BTN_AUDIO, 652, 132, 142, 38);
    btn_snap_ = mkBtn(L"📸 Alan (Alt+S)", ID_BTN_SNAP, 800, 132, 116, 38);

    // ---- Row 2: Languages, Engine & Overlay Controls (Y = 200..312) ----
    mkLabel(L"Kaynak Dil:", 32, 212, 80, 20, font_bold_);
    cmb_src_ = mkCombo(ID_CMB_SRC, 112, 208, 170, 220);
    for (const auto& l : kSourceLangs) SendMessageW(cmb_src_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(l.label));

    mkLabel(L"➔ Hedef Dil:", 296, 212, 84, 20, font_bold_);
    cmb_tgt_ = mkCombo(ID_CMB_TGT, 382, 208, 155, 220);
    for (const auto& l : kTargetLangs) SendMessageW(cmb_tgt_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(l.label));

    mkLabel(L"Çeviri Motoru:", 550, 212, 95, 20, font_bold_);
    cmb_engine_ = mkCombo(ID_CMB_ENGINE, 648, 208, 268, 180);
    SendMessageW(cmb_engine_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Google Çeviri (Ücretsiz & Anında)"));
    SendMessageW(cmb_engine_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Gemini AI (Bağlamlı Oyun Çevirisi)"));
    SendMessageW(cmb_engine_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"OpenAI / Groq / Ollama / LM Studio"));
    SendMessageW(cmb_engine_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"DeepL API"));

    mkLabel(L"Windows OCR:", 32, 248, 95, 20, font_bold_);
    cmb_ocr_lang_ = mkCombo(ID_CMB_OCR_LANG, 130, 244, 190, 180);
    ocr_lang_tags_.clear();
    ocr_lang_tags_.push_back("auto");
    SendMessageW(cmb_ocr_lang_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Otomatik (İngilizce Öncelikli)"));
    for (const auto& item : WinRtOcrEngine::ListInstalledLanguages()) {
        ocr_lang_tags_.push_back(item.tag);
        std::wstring lbl = item.display_name + L" (" + Utf8ToWide(item.tag) + L")";
        SendMessageW(cmb_ocr_lang_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(lbl.c_str()));
    }
    btn_ocr_packs_ = mkBtn(L"+ Dil Paketi", ID_BTN_OCR_PACKS, 326, 244, 92, 26);

    mkLabel(L"Overlay Konumu:", 430, 248, 112, 20, font_bold_);
    cmb_placement_ = mkCombo(ID_CMB_PLACEMENT, 544, 244, 185, 120);
    SendMessageW(cmb_placement_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Fare Yanında Baloncuk"));
    SendMessageW(cmb_placement_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Sabit Altyazı Barı"));

    btn_lock_ = mkBtn(L"🔒 Kilit (Alt+L)", ID_BTN_LOCK, 738, 244, 94, 26);
    btn_hide_ov_ = mkBtn(L"👁️ Alt+H", ID_BTN_HIDE_OV, 838, 244, 78, 26);

    // Checkboxes & numeric tweaks
    chk_hover_auto_ = mkCheck(L"Fare durduğunda otomatik oku", ID_CHK_HOVER_AUTO, 32, 282, 210, 22);
    mkLabel(L"Bekleme (ms):", 246, 284, 92, 20, font_small_);
    edt_dwell_ = mkEdit(340, 281, 56, 23, ES_NUMBER);

    chk_noise_filter_ = mkCheck(L"Akıllı Gürültü Filtresi (FPS/sayı/TR atla)", ID_CHK_NOISE, 408, 282, 268, 22);
    chk_show_orig_ = mkCheck(L"Orijinali göster", ID_CHK_ORIG, 684, 282, 118, 22);
    btn_demo_ = mkBtn(L"🧪 Önizle", ID_BTN_DEMO, 814, 279, 102, 27);

    // ---- Row 3: AI Keys & Appearance (Y = 324..462) ----
    mkLabel(L"🧠 Yapay Zeka & Ses API Anahtarları (Ücretsiz Google için boş bırakabilirsiniz)", 32, 334, 540, 20, font_bold_);

    mkLabel(L"Gemini API Key:", 32, 362, 105, 20, font_small_);
    edt_gemini_key_ = mkEdit(140, 359, 280, 24, ES_PASSWORD);

    mkLabel(L"Groq Key (Canlı Ses):", 438, 362, 128, 20, font_small_);
    edt_groq_key_ = mkEdit(570, 359, 346, 24, ES_PASSWORD);

    mkLabel(L"OpenAI/Ollama URL:", 32, 394, 125, 20, font_small_);
    edt_openai_url_ = mkEdit(160, 391, 260, 24);

    mkLabel(L"Model:", 438, 394, 48, 20, font_small_);
    edt_openai_model_ = mkEdit(490, 391, 145, 24);

    mkLabel(L"DeepL Key:", 648, 394, 72, 20, font_small_);
    edt_deepl_key_ = mkEdit(724, 391, 192, 24, ES_PASSWORD);

    // Appearance mini row + Save/Test
    mkLabel(L"Yazı Boyutu:", 32, 428, 80, 20, font_small_);
    edt_font_size_ = mkEdit(114, 425, 48, 24, ES_NUMBER);

    mkLabel(L"Opaklık (0-255):", 172, 428, 98, 20, font_small_);
    edt_opacity_ = mkEdit(272, 425, 52, 24, ES_NUMBER);

    chk_exclude_cap_ = mkCheck(L"OCR'dan gizle", ID_CHK_EXCLUDE, 336, 427, 118, 22);
    chk_autostart_ = mkCheck(L"Windows'ta başlat", ID_CHK_AUTOSTART, 458, 427, 142, 22);

    btn_save_ = mkBtn(L"💾 Ayarları Kaydet", ID_BTN_SAVE, 616, 422, 152, 30);
    btn_test_ = mkBtn(L"🔌 Bağlantı Testi", ID_BTN_TEST, 776, 422, 140, 30);

    // ---- Row 4: Live Translation History (Y = 472..634) ----
    mkLabel(L"💬 Anlık Çeviri Akışı & Geçmiş", 32, 480, 280, 20, font_bold_);
    btn_copy_ = mkBtn(L"📋 Son Çeviriyi Kopyala", ID_BTN_COPY, 636, 475, 166, 26);
    btn_clear_ = mkBtn(L"🗑️ Temizle", ID_BTN_CLEAR, 810, 475, 106, 26);

    edt_history_ = CreateWindowExW(
        WS_EX_CLIENTEDGE,
        L"EDIT",
        L"LuminaTrans AI hazır!\r\nİmlecinizi herhangi bir İngilizce veya yabancı metnin üzerinde yarım saniye bekletin — sadece o cümle anında çevrilip farenizin yanında görünecektir.\r\n",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
        S(32),
        S(508),
        S(884),
        S(118),
        hwnd_,
        nullptr,
        hInst_,
        nullptr);
    SendMessageW(edt_history_, WM_SETFONT, reinterpret_cast<WPARAM>(font_reg_), TRUE);
    SetWindowTheme(edt_history_, L"DarkMode_Explorer", nullptr);

    // Bottom status bar
    lbl_status_ = mkLabel(
        L"Hazır  •  Kısayollar: Alt+M Fare Modu • Alt+Q İmleci Çevir • Alt+R Bölge Seç • Alt+T Bölge İzle • Alt+S Tek Sefer • Alt+L Kilitle",
        20, 642, 910, 22, font_small_);
}

void MainWindow::LoadConfigToControls() {
    auto selectLang = [](HWND cmb, const LangOption* arr, size_t count, const std::string& code) {
        for (size_t i = 0; i < count; ++i) {
            if (code == arr[i].code) {
                SendMessageW(cmb, CB_SETCURSEL, i, 0);
                return;
            }
        }
        SendMessageW(cmb, CB_SETCURSEL, 0, 0);
    };
    selectLang(cmb_src_, kSourceLangs, std::size(kSourceLangs), cfg_.source_lang);
    selectLang(cmb_tgt_, kTargetLangs, std::size(kTargetLangs), cfg_.target_lang);
    SendMessageW(cmb_engine_, CB_SETCURSEL, static_cast<WPARAM>(cfg_.backend), 0);
    SendMessageW(cmb_placement_, CB_SETCURSEL, static_cast<WPARAM>(cfg_.placement), 0);

    size_t ocrIdx = 0;
    for (size_t i = 0; i < ocr_lang_tags_.size(); ++i) {
        if (ocr_lang_tags_[i] == cfg_.ocr_lang_tag) {
            ocrIdx = i;
            break;
        }
    }
    SendMessageW(cmb_ocr_lang_, CB_SETCURSEL, ocrIdx, 0);

    SendMessageW(chk_hover_auto_, BM_SETCHECK, cfg_.cursor_hover_auto ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chk_noise_filter_, BM_SETCHECK, cfg_.smart_noise_filter ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chk_show_orig_, BM_SETCHECK, cfg_.show_original ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chk_exclude_cap_, BM_SETCHECK, cfg_.exclude_from_capture ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chk_autostart_, BM_SETCHECK, cfg_.start_with_windows ? BST_CHECKED : BST_UNCHECKED, 0);

    SetWindowTextW(edt_dwell_, std::to_wstring(cfg_.cursor_dwell_ms).c_str());
    SetWindowTextW(edt_font_size_, std::to_wstring(cfg_.font_size).c_str());
    SetWindowTextW(edt_opacity_, std::to_wstring(cfg_.bg_opacity).c_str());

    SetWindowTextW(edt_gemini_key_, Utf8ToWide(cfg_.gemini_api_key).c_str());
    SetWindowTextW(edt_groq_key_, Utf8ToWide(cfg_.groq_api_key).c_str());
    SetWindowTextW(edt_openai_url_, Utf8ToWide(cfg_.openai_base_url).c_str());
    SetWindowTextW(edt_openai_model_, Utf8ToWide(cfg_.openai_model).c_str());
    SetWindowTextW(edt_deepl_key_, Utf8ToWide(cfg_.deepl_api_key).c_str());

    int rw = cfg_.fixed_region.right - cfg_.fixed_region.left;
    int rh = cfg_.fixed_region.bottom - cfg_.fixed_region.top;
    std::wstring regInfo = L"Bölge: X=" + std::to_wstring(cfg_.fixed_region.left) + L", Y=" +
                           std::to_wstring(cfg_.fixed_region.top) + L" (" + std::to_wstring(rw) + L"×" +
                           std::to_wstring(rh) + L" px)";
    SetWindowTextW(lbl_region_, regInfo.c_str());
}

void MainWindow::SaveControlsToConfig() {
    int srcSel = static_cast<int>(SendMessageW(cmb_src_, CB_GETCURSEL, 0, 0));
    if (srcSel >= 0 && srcSel < static_cast<int>(std::size(kSourceLangs))) cfg_.source_lang = kSourceLangs[srcSel].code;

    int tgtSel = static_cast<int>(SendMessageW(cmb_tgt_, CB_GETCURSEL, 0, 0));
    if (tgtSel >= 0 && tgtSel < static_cast<int>(std::size(kTargetLangs))) cfg_.target_lang = kTargetLangs[tgtSel].code;

    int engSel = static_cast<int>(SendMessageW(cmb_engine_, CB_GETCURSEL, 0, 0));
    if (engSel >= 0 && engSel <= 3) cfg_.backend = static_cast<TranslatorBackend>(engSel);

    int ocrSel = static_cast<int>(SendMessageW(cmb_ocr_lang_, CB_GETCURSEL, 0, 0));
    if (ocrSel >= 0 && ocrSel < static_cast<int>(ocr_lang_tags_.size())) cfg_.ocr_lang_tag = ocr_lang_tags_[ocrSel];

    int plSel = static_cast<int>(SendMessageW(cmb_placement_, CB_GETCURSEL, 0, 0));
    if (plSel >= 0 && plSel <= 1) cfg_.placement = static_cast<OverlayPlacement>(plSel);

    cfg_.cursor_hover_auto = (SendMessageW(chk_hover_auto_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    cfg_.smart_noise_filter = (SendMessageW(chk_noise_filter_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    cfg_.show_original = (SendMessageW(chk_show_orig_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    cfg_.exclude_from_capture = (SendMessageW(chk_exclude_cap_, BM_GETCHECK, 0, 0) == BST_CHECKED);

    bool newAutoStart = (SendMessageW(chk_autostart_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    if (newAutoStart != cfg_.start_with_windows) {
        cfg_.start_with_windows = newAutoStart;
        AppConfig::ApplyWindowsAutoStart(newAutoStart);
    }

    cfg_.cursor_dwell_ms = GetEditInt(edt_dwell_, cfg_.cursor_dwell_ms, 120, 1500);
    cfg_.font_size = GetEditInt(edt_font_size_, cfg_.font_size, 13, 38);
    cfg_.bg_opacity = GetEditInt(edt_opacity_, cfg_.bg_opacity, 40, 255);

    cfg_.gemini_api_key = WideToUtf8(GetEditText(edt_gemini_key_));
    cfg_.groq_api_key = WideToUtf8(GetEditText(edt_groq_key_));
    cfg_.openai_base_url = WideToUtf8(GetEditText(edt_openai_url_));
    cfg_.openai_model = WideToUtf8(GetEditText(edt_openai_model_));
    cfg_.deepl_api_key = WideToUtf8(GetEditText(edt_deepl_key_));

    cfg_.Save();
    if (controller_) controller_->UpdateConfig(cfg_);
    overlay_.ApplyConfig(cfg_);
    SetStatusText(L"💾 Ayarlar kaydedildi ve anında uygulandı.");
}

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
    for (int id = HK_CURSOR_MODE; id <= HK_HIDE_OV; ++id) {
        UnregisterHotKey(hwnd_, id);
    }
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
    wcscpy_s(nid.szTip, L"LuminaTrans AI — Anlık Fare & Ekran Çevirmeni");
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
                controller_->IsCursorModeRunning() ? L"⏹ Fare Modunu Durdur (Alt+M)" : L"▶ Fare Modunu Başlat (Alt+M)");
    AppendMenuW(menu, MF_STRING, ID_TRAY_REGION,
                controller_->IsRegionModeRunning() ? L"⏹ Bölge İzlemeyi Durdur (Alt+T)" : L"▶ Bölge İzlemeyi Başlat (Alt+T)");
    AppendMenuW(menu, MF_STRING, ID_TRAY_AUDIO,
                controller_->IsAudioModeRunning() ? L"⏹ Canlı Sesi Durdur (Alt+A)" : L"▶ Canlı Sesi Başlat (Alt+A)");
    AppendMenuW(menu, MF_STRING, ID_TRAY_LOCK,
                cfg_.click_through ? L"🔓 Overlay Kilidini Aç (Alt+L)" : L"🔒 Overlay'i Kilitle (Alt+L)");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Çıkış");

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd_);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd_, nullptr);
    DestroyMenu(menu);
}

void MainWindow::UpdateModeButtons() {
    bool cRun = controller_ && controller_->IsCursorModeRunning();
    bool rRun = controller_ && controller_->IsRegionModeRunning();
    bool aRun = controller_ && controller_->IsAudioModeRunning();

    SetWindowTextW(btn_cursor_, cRun ? L"⏹ Fare Aktif (Alt+M)" : L"▶ Fare Modu (Alt+M)");
    SetWindowTextW(btn_region_, rRun ? L"⏹ İzleme Durdur (Alt+T)" : L"▶ Bölge İzle (Alt+T)");
    SetWindowTextW(btn_audio_, aRun ? L"⏹ Sesi Durdur (Alt+A)" : L"▶ Canlı Ses (Alt+A)");
    SetWindowTextW(btn_lock_, cfg_.click_through ? L"🔒 Kilitli" : L"🔓 Serbest");

    InvalidateRect(btn_cursor_, nullptr, TRUE);
    InvalidateRect(btn_region_, nullptr, TRUE);
    InvalidateRect(btn_audio_, nullptr, TRUE);
    InvalidateRect(btn_lock_, nullptr, TRUE);
}

void MainWindow::SetStatusText(const std::wstring& text) {
    if (lbl_status_) SetWindowTextW(lbl_status_, text.c_str());
}

void MainWindow::AppendHistory(const std::wstring& orig, const std::wstring& trans, const std::wstring& badge) {
    last_orig_ = orig;
    last_trans_ = trans;
    if (!edt_history_) return;

    std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
    localtime_s(&tmBuf, &now);
    wchar_t timeStr[16] = {};
    wcsftime(timeStr, 16, L"%H:%M:%S", &tmBuf);

    std::wstring line = L"[" + std::wstring(timeStr) + L"] " + badge + L"\r\n  " + orig + L"\r\n  ➔ " + trans + L"\r\n\r\n";

    std::wstring current = GetEditText(edt_history_);
    if (current.size() > 14000) current = current.substr(current.size() - 8000);
    current += line;
    SetWindowTextW(edt_history_, current.c_str());
    int len = GetWindowTextLengthW(edt_history_);
    SendMessageW(edt_history_, EM_SETSEL, len, len);
    SendMessageW(edt_history_, EM_SCROLLCARET, 0, 0);
}

void MainWindow::OnToggleCursorMode() {
    SaveControlsToConfig();
    if (controller_->IsCursorModeRunning()) {
        controller_->StopCursorMode();
        SetStatusText(L"Fare Üstü Çeviri durduruldu.");
    } else {
        controller_->StartCursorMode();
    }
    UpdateModeButtons();
}

void MainWindow::OnToggleRegionMode() {
    SaveControlsToConfig();
    if (controller_->IsRegionModeRunning()) {
        controller_->StopRegionMode();
        SetStatusText(L"Sabit Bölge İzleme durduruldu.");
    } else {
        controller_->StartRegionMode();
    }
    UpdateModeButtons();
}

void MainWindow::OnSelectFixedRegion() {
    overlay_.Hide();
    selector_.Start(
        hInst_,
        L"Sabit izlenecek oyun diyalog / altyazı alanını sürükleyip seçin (1:1 Fiziksel Piksel)  •  İptal: ESC",
        [this](bool ok, const RECT& r) {
            if (!ok) {
                SetStatusText(L"Bölge seçimi iptal edildi.");
                return;
            }
            cfg_.fixed_region = r;
            cfg_.Save();
            if (controller_) {
                controller_->UpdateConfig(cfg_);
                controller_->TriggerRegionRescan();
            }
            LoadConfigToControls();
            SetStatusText(L"Yeni sabit bölge seçildi (" + std::to_wstring(r.right - r.left) + L"×" +
                          std::to_wstring(r.bottom - r.top) + L" px) — Alt+T ile izlemeyi başlatabilirsiniz.");
        });
}

void MainWindow::OnQuickSnap() {
    SaveControlsToConfig();
    overlay_.Hide();
    selector_.Start(
        hInst_,
        L"Tek seferlik anlık çeviri için ekrandan alan seçin  •  İptal: ESC",
        [this](bool ok, const RECT& r) {
            if (ok && controller_) controller_->TranslateRectOnce(r);
        });
}

void MainWindow::OnToggleAudioMode() {
    SaveControlsToConfig();
    if (controller_->IsAudioModeRunning()) {
        controller_->StopAudioMode();
        SetWindowTextW(lbl_audio_lvl_, L"YouTube / Oyun WASAPI: Durduruldu");
    } else {
        if (!controller_->StartAudioMode()) {
            MessageBoxW(
                hwnd_,
                L"Canlı ses çevirisi için ücretsiz bir Groq (console.groq.com) veya Gemini API anahtarı girip Kaydet'e basın.",
                L"Canlı Ses Çevirisi",
                MB_ICONINFORMATION | MB_OK);
        }
    }
    UpdateModeButtons();
}

void MainWindow::OnToggleClickThrough() {
    cfg_.click_through = !cfg_.click_through;
    cfg_.Save();
    overlay_.SetClickThrough(cfg_.click_through);
    UpdateModeButtons();
    SetStatusText(cfg_.click_through
                      ? L"🔒 Overlay KİLİTLENDİ (Tıklamalar doğrudan oyuna geçer)."
                      : L"🔓 Overlay SERBEST (Sabit altyazı barını sürükleyebilirsiniz).");
}

void MainWindow::OnToggleOverlayVisible() {
    if (overlay_.IsVisible()) {
        overlay_.Hide();
        SetStatusText(L"Overlay gizlendi (Alt+H ile geri açın).");
    } else {
        overlay_.ShowFixed(
            last_orig_.empty() ? L"LuminaTrans AI" : last_orig_,
            last_trans_.empty() ? L"Hazır — Alt+M Fare Modu, Alt+Q Anlık İmleç Çevirisi" : last_trans_,
            L"LuminaTrans AI");
    }
}

void MainWindow::OnTestConnection() {
    SaveControlsToConfig();
    SetStatusText(L"Bağlantı test ediliyor...");
    auto res = controller_->GetTranslator().TestConnection();
    SetStatusText(res.first ? L"Bağlantı testi başarılı!" : L"Bağlantı testi uyarısı.");
    MessageBoxW(hwnd_, res.second.c_str(), res.first ? L"Bağlantı Başarılı" : L"Uyarı",
                res.first ? MB_ICONINFORMATION : MB_ICONWARNING);
}

void MainWindow::OnCopyLast() {
    if (last_trans_.empty()) return;
    std::wstring txt = last_orig_ + L"\r\n" + last_trans_;
    if (OpenClipboard(hwnd_)) {
        EmptyClipboard();
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, (txt.size() + 1) * sizeof(wchar_t));
        if (hMem) {
            memcpy(GlobalLock(hMem), txt.c_str(), (txt.size() + 1) * sizeof(wchar_t));
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
        CloseClipboard();
        SetStatusText(L"📋 Son çeviri panoya kopyalandı.");
    }
}

void MainWindow::OnClearHistory() {
    SetWindowTextW(edt_history_, L"");
    if (controller_) controller_->GetTranslator().ClearCache();
    SetStatusText(L"Geçmiş ve çeviri önbelleği temizlendi.");
}

void MainWindow::OnOpenWindowsOcrSettings() {
    ShellExecuteW(nullptr, L"open", L"ms-settings:regionlanguage", nullptr, nullptr, SW_SHOWNORMAL);
}

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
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
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd_, &ps);
            RECT cr{};
            GetClientRect(hwnd_, &cr);
            FillRect(hdc, &cr, br_bg_);

            // Paint sleek dark dashboard cards
            DrawRoundedRect(hdc, {S(20), S(74), S(340), S(186)}, S(14), kColCard, RGB(29, 78, 216), 1);
            DrawRoundedRect(hdc, {S(348), S(74), S(634), S(186)}, S(14), kColCard, RGB(14, 116, 144), 1);
            DrawRoundedRect(hdc, {S(642), S(74), S(926), S(186)}, S(14), kColCard, RGB(109, 40, 217), 1);

            DrawRoundedRect(hdc, {S(20), S(196), S(926), S(316)}, S(14), kColCard, kColBorder, 1);
            DrawRoundedRect(hdc, {S(20), S(324), S(926), S(462)}, S(14), kColCard, kColBorder, 1);
            DrawRoundedRect(hdc, {S(20), S(470), S(926), S(634)}, S(14), kColCard, kColBorder, 1);

            EndPaint(hwnd_, &ps);
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            HWND ctrl = reinterpret_cast<HWND>(lParam);
            SetBkMode(hdc, TRANSPARENT);
            if (ctrl == lbl_status_ || ctrl == lbl_region_ || ctrl == lbl_audio_lvl_) {
                SetTextColor(hdc, RGB(56, 189, 248));
            } else {
                SetTextColor(hdc, kColText);
            }
            // Match card background for checkboxes / labels inside cards
            RECT r{};
            GetWindowRect(ctrl, &r);
            MapWindowPoints(nullptr, hwnd_, reinterpret_cast<LPPOINT>(&r), 2);
            return reinterpret_cast<LRESULT>((r.top >= S(74) && r.bottom <= S(634)) ? br_card_ : br_bg_);
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetTextColor(hdc, kColText);
            SetBkColor(hdc, kColInput);
            return reinterpret_cast<LRESULT>(br_input_);
        }
        case WM_DRAWITEM: {
            auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
            if (dis && dis->CtlType == ODT_BUTTON) {
                int id = static_cast<int>(dis->CtlID);
                bool pressed = (dis->itemState & ODS_SELECTED) != 0;
                COLORREF fill = kColBtn;
                COLORREF border = kColBorder;

                if (id == ID_BTN_CURSOR) {
                    bool run = controller_ && controller_->IsCursorModeRunning();
                    fill = run ? kColDanger : kColCyan;
                    border = run ? RGB(248, 113, 113) : RGB(56, 189, 248);
                } else if (id == ID_BTN_REGION) {
                    bool run = controller_ && controller_->IsRegionModeRunning();
                    fill = run ? kColDanger : kColIndigo;
                    border = run ? RGB(248, 113, 113) : RGB(129, 140, 248);
                } else if (id == ID_BTN_AUDIO) {
                    bool run = controller_ && controller_->IsAudioModeRunning();
                    fill = run ? kColDanger : kColPurple;
                    border = run ? RGB(248, 113, 113) : RGB(167, 139, 250);
                } else if (id == ID_BTN_SAVE) {
                    fill = kColCyan;
                    border = RGB(56, 189, 248);
                }

                if (pressed) {
                    fill = RGB(GetRValue(fill) * 3 / 4, GetGValue(fill) * 3 / 4, GetBValue(fill) * 3 / 4);
                }

                FillRect(dis->hDC, &dis->rcItem, br_card_);
                DrawRoundedRect(dis->hDC, dis->rcItem, S(10), fill, border, 1);

                wchar_t text[128] = {};
                GetWindowTextW(dis->hwndItem, text, 128);
                SetBkMode(dis->hDC, TRANSPARENT);
                SetTextColor(dis->hDC, RGB(255, 255, 255));
                HGDIOBJ of = SelectObject(dis->hDC, font_bold_);
                DrawTextW(dis->hDC, text, -1, &dis->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(dis->hDC, of);
                return TRUE;
            }
            break;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);
            switch (id) {
                case ID_BTN_CURSOR:
                case ID_TRAY_CURSOR: OnToggleCursorMode(); return 0;
                case ID_BTN_CURSOR_NOW:
                    SaveControlsToConfig();
                    if (controller_) controller_->TranslateUnderCursorNow();
                    return 0;
                case ID_BTN_REGION:
                case ID_TRAY_REGION: OnToggleRegionMode(); return 0;
                case ID_BTN_SELECT_REGION: OnSelectFixedRegion(); return 0;
                case ID_BTN_SNAP: OnQuickSnap(); return 0;
                case ID_BTN_AUDIO:
                case ID_TRAY_AUDIO: OnToggleAudioMode(); return 0;
                case ID_BTN_LOCK:
                case ID_TRAY_LOCK: OnToggleClickThrough(); return 0;
                case ID_BTN_HIDE_OV: OnToggleOverlayVisible(); return 0;
                case ID_BTN_DEMO: {
                    SaveControlsToConfig();
                    POINT pt{};
                    GetCursorPos(&pt);
                    RECT r{pt.x - 160, pt.y - 20, pt.x + 160, pt.y + 20};
                    if (cfg_.placement == OverlayPlacement::NearCursor) {
                        overlay_.ShowNearRect(
                            r,
                            L"Press E to open the Ancient Gate. Warning: A powerful Boss awaits!",
                            L"Antik Kapıyı açmak için E tuşuna basın. Uyarı: İçeride güçlü bir Boss bekliyor!",
                            L"🧪 Önizleme • 18 ms");
                    } else {
                        overlay_.ShowFixed(
                            L"Press E to open the Ancient Gate. Warning: A powerful Boss awaits!",
                            L"Antik Kapıyı açmak için E tuşuna basın. Uyarı: İçeride güçlü bir Boss bekliyor!",
                            L"🧪 Önizleme • 18 ms");
                    }
                    return 0;
                }
                case ID_BTN_SAVE: SaveControlsToConfig(); return 0;
                case ID_BTN_TEST: OnTestConnection(); return 0;
                case ID_BTN_COPY: OnCopyLast(); return 0;
                case ID_BTN_CLEAR: OnClearHistory(); return 0;
                case ID_BTN_OCR_PACKS: OnOpenWindowsOcrSettings(); return 0;
                case ID_TRAY_OPEN:
                    ShowWindow(hwnd_, SW_RESTORE);
                    SetForegroundWindow(hwnd_);
                    return 0;
                case ID_TRAY_EXIT:
                    really_quitting_ = true;
                    DestroyWindow(hwnd_);
                    return 0;
                case ID_CMB_SRC:
                case ID_CMB_TGT:
                case ID_CMB_ENGINE:
                case ID_CMB_OCR_LANG:
                case ID_CMB_PLACEMENT:
                    if (code == CBN_SELCHANGE) SaveControlsToConfig();
                    return 0;
                case ID_CHK_HOVER_AUTO:
                case ID_CHK_NOISE:
                case ID_CHK_ORIG:
                case ID_CHK_EXCLUDE:
                case ID_CHK_AUTOSTART:
                    if (code == BN_CLICKED) SaveControlsToConfig();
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
                AppendHistory(ev->original, ev->translated, ev->badge);
                SetStatusText(ev->badge + L"  •  " + ev->translated);
                delete ev;
            }
            return 0;
        }
        case WM_APP_HIDE_TOOLTIP:
            if (cfg_.placement == OverlayPlacement::NearCursor && !controller_->IsRegionModeRunning() && !controller_->IsAudioModeRunning()) {
                overlay_.Hide();
            }
            return 0;
        case WM_APP_STATUS: {
            auto* s = reinterpret_cast<std::wstring*>(lParam);
            if (s) {
                SetStatusText(*s);
                delete s;
            }
            return 0;
        }
        case WM_APP_AUDIO_LEVEL: {
            int pct = static_cast<int>(wParam);
            std::wstring s = L"Canlı Ses Seviyesi: %" + std::to_wstring(pct);
            SetWindowTextW(lbl_audio_lvl_, s.c_str());
            return 0;
        }
        case WM_APP_TRAY: {
            if (lParam == WM_LBUTTONDBLCLK) {
                ShowWindow(hwnd_, SW_RESTORE);
                SetForegroundWindow(hwnd_);
            } else if (lParam == WM_RBUTTONUP) {
                ShowTrayMenu();
            }
            return 0;
        }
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
