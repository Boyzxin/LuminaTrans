#include "overlay_d2d.hpp"

#include <algorithm>
#include <cmath>

namespace lt {

namespace {
constexpr DWORD kWdaNone = 0x00000000;
constexpr DWORD kWdaExcludeFromCapture = 0x00000011;
constexpr wchar_t kOverlayClassName[] = L"LuminaTransD2DOverlayClass";
}  // namespace

OverlayWindowD2D::OverlayWindowD2D() = default;

OverlayWindowD2D::~OverlayWindowD2D() { Destroy(); }

void OverlayWindowD2D::EnsureD2D() {
    if (!d2d_factory_) {
        D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d_factory_);
    }
    if (!dwrite_factory_) {
        DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                            reinterpret_cast<IUnknown**>(&dwrite_factory_));
    }
    if (d2d_factory_ && !dc_rt_) {
        D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            96.0f,
            96.0f);
        d2d_factory_->CreateDCRenderTarget(&props, &dc_rt_);
    }
}

void OverlayWindowD2D::ReleaseD2D() {
    if (dc_rt_) { dc_rt_->Release(); dc_rt_ = nullptr; }
    if (dwrite_factory_) { dwrite_factory_->Release(); dwrite_factory_ = nullptr; }
    if (d2d_factory_) { d2d_factory_->Release(); d2d_factory_ = nullptr; }
}

bool OverlayWindowD2D::Create(HINSTANCE hInst, const AppConfig& cfg) {
    cfg_ = cfg;
    EnsureD2D();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &OverlayWindowD2D::WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = kOverlayClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_SIZEALL);
    RegisterClassExW(&wc);

    DWORD exStyle = WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    if (cfg_.click_through) exStyle |= WS_EX_TRANSPARENT;

    hwnd_ = CreateWindowExW(
        exStyle,
        kOverlayClassName,
        L"LuminaTrans Overlay",
        WS_POPUP,
        cfg_.overlay_x,
        cfg_.overlay_y,
        std::max(300, cfg_.overlay_w),
        std::max(76, cfg_.overlay_h),
        nullptr,
        nullptr,
        hInst,
        this);

    if (!hwnd_) return false;

    SetWindowDisplayAffinity(hwnd_, cfg_.exclude_from_capture ? kWdaExcludeFromCapture : kWdaNone);
    return true;
}

void OverlayWindowD2D::Destroy() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    ReleaseD2D();
}

void OverlayWindowD2D::ApplyConfig(const AppConfig& cfg) {
    cfg_ = cfg;
    if (!hwnd_) return;
    SetWindowDisplayAffinity(hwnd_, cfg_.exclude_from_capture ? kWdaExcludeFromCapture : kWdaNone);
    SetClickThrough(tooltip_mode_ ? true : cfg_.click_through);
    if (IsVisible()) RenderLayered();
}

void OverlayWindowD2D::SetClickThrough(bool enabled) {
    if (!hwnd_) return;
    LONG_PTR ex = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
    ex |= WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    if (enabled) ex |= WS_EX_TRANSPARENT;
    else ex &= ~WS_EX_TRANSPARENT;
    SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ex);
}

SIZE OverlayWindowD2D::MeasureTooltipSize(const std::wstring& original, const std::wstring& translated, int max_w) {
    EnsureD2D();
    SIZE sz{420, 90};
    if (!dwrite_factory_) return sz;

    float contentMaxW = static_cast<float>(max_w - 40);
    float totalH = 26.0f;  // top + bottom padding + badge
    float maxUsedW = 240.0f;

    auto measureBlock = [&](const std::wstring& txt, float fontPt, bool bold) {
        if (txt.empty()) return 0.0f;
        IDWriteTextFormat* fmt = nullptr;
        dwrite_factory_->CreateTextFormat(
            L"Segoe UI",
            nullptr,
            bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL,
            fontPt,
            L"tr-TR",
            &fmt);
        if (!fmt) return 0.0f;
        fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);

        IDWriteTextLayout* layout = nullptr;
        dwrite_factory_->CreateTextLayout(txt.c_str(), static_cast<UINT32>(txt.size()), fmt, contentMaxW, 400.0f, &layout);
        float h = 0.0f;
        if (layout) {
            DWRITE_TEXT_METRICS m{};
            if (SUCCEEDED(layout->GetMetrics(&m))) {
                h = m.height;
                maxUsedW = std::max(maxUsedW, m.widthIncludingTrailingWhitespace);
            }
            layout->Release();
        }
        fmt->Release();
        return h;
    };

    float mainPx = static_cast<float>(std::clamp(cfg_.font_size, 13, 38)) * 1.25f;
    if (cfg_.show_original && !original.empty()) {
        totalH += measureBlock(original, mainPx * 0.68f, false) + 6.0f;
    }
    totalH += measureBlock(translated, mainPx, true) + 12.0f;

    sz.cx = std::clamp(static_cast<int>(std::ceil(maxUsedW + 44.0f)), 240, max_w);
    sz.cy = std::clamp(static_cast<int>(std::ceil(totalH + 14.0f)), 68, 360);
    return sz;
}

void OverlayWindowD2D::ShowNearRect(
    const RECT& anchor_screen_rect,
    const std::wstring& original,
    const std::wstring& translated,
    const std::wstring& badge) {
    if (!hwnd_) return;
    tooltip_mode_ = true;
    original_ = original;
    translated_ = translated;
    badge_ = badge;

    // Tooltip is ALWAYS click-through so hovering/clicking in games is 100% seamless!
    SetClickThrough(true);

    POINT center{(anchor_screen_rect.left + anchor_screen_rect.right) / 2,
                 (anchor_screen_rect.top + anchor_screen_rect.bottom) / 2};
    HMONITOR hMon = MonitorFromPoint(center, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    RECT mon = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    if (GetMonitorInfoW(hMon, &mi)) mon = mi.rcWork;

    int maxTooltipW = std::min(740, static_cast<int>((mon.right - mon.left) * 0.55));
    SIZE sz = MeasureTooltipSize(original, translated, maxTooltipW);

    // Place cleanly ABOVE the hovered text; if not enough space above, place cleanly BELOW it
    int x = center.x - sz.cx / 2;
    int y = anchor_screen_rect.top - sz.cy - 12;
    if (y < mon.top + 8) {
        y = anchor_screen_rect.bottom + 14;
    }
    x = std::clamp(x, static_cast<int>(mon.left + 10), static_cast<int>(mon.right - sz.cx - 10));
    y = std::clamp(y, static_cast<int>(mon.top + 10), static_cast<int>(mon.bottom - sz.cy - 10));

    SetWindowPos(hwnd_, HWND_TOPMOST, x, y, sz.cx, sz.cy, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    RenderLayered();
}

void OverlayWindowD2D::ShowFixed(
    const std::wstring& original, const std::wstring& translated, const std::wstring& badge) {
    if (!hwnd_) return;
    tooltip_mode_ = false;
    original_ = original;
    translated_ = translated;
    badge_ = badge;

    SetClickThrough(cfg_.click_through);
    SetWindowPos(
        hwnd_,
        HWND_TOPMOST,
        cfg_.overlay_x,
        cfg_.overlay_y,
        std::max(300, cfg_.overlay_w),
        std::max(76, cfg_.overlay_h),
        SWP_NOACTIVATE | SWP_SHOWWINDOW);
    RenderLayered();
}

void OverlayWindowD2D::Hide() {
    if (hwnd_) ShowWindow(hwnd_, SW_HIDE);
}

bool OverlayWindowD2D::IsVisible() const { return hwnd_ && IsWindowVisible(hwnd_); }

RECT OverlayWindowD2D::GetCurrentRect() const {
    RECT r{};
    if (hwnd_) GetWindowRect(hwnd_, &r);
    return r;
}

void OverlayWindowD2D::RenderLayered() {
    if (!hwnd_) return;
    EnsureD2D();
    if (!dc_rt_ || !dwrite_factory_) return;

    RECT wr{};
    GetWindowRect(hwnd_, &wr);
    int w = wr.right - wr.left;
    int h = wr.bottom - wr.top;
    if (w <= 0 || h <= 0) return;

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
    HBITMAP hBmp = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hBmp || !bits) {
        DeleteDC(memDC);
        ReleaseDC(nullptr, screenDC);
        return;
    }

    HGDIOBJ oldBmp = SelectObject(memDC, hBmp);
    RECT bindRect = {0, 0, w, h};
    if (SUCCEEDED(dc_rt_->BindDC(memDC, &bindRect))) {
        dc_rt_->BeginDraw();
        dc_rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        dc_rt_->Clear(D2D1::ColorF(0, 0, 0, 0));

        float alpha = std::clamp(cfg_.bg_opacity, 30, 255) / 255.0f;
        D2D1_ROUNDED_RECT pill = D2D1::RoundedRect(
            D2D1::RectF(3.0f, 3.0f, static_cast<float>(w - 3), static_cast<float>(h - 3)),
            13.0f,
            13.0f);

        // Dark translucent slate glass panel
        ID2D1SolidColorBrush* bgBrush = nullptr;
        dc_rt_->CreateSolidColorBrush(D2D1::ColorF(0.043f, 0.067f, 0.133f, alpha), &bgBrush);
        if (bgBrush) {
            dc_rt_->FillRoundedRectangle(pill, bgBrush);
            bgBrush->Release();
        }

        // Accent & secondary color based on user theme preset
        // 0=Noel Gecesi, 1=Kuzey Işıkları, 2=Altın Yılbaşı, 3=Elektrik Cyan, 4=Neon Mor
        D2D1_COLOR_F accentCol = D2D1::ColorF(0.882f, 0.145f, 0.282f, 0.90f);  // Noel Crimson
        D2D1_COLOR_F stripeCol = D2D1::ColorF(0.961f, 0.718f, 0.176f, 0.95f);  // Festive Gold
        bool isHoliday = true;
        if (cfg_.accent_preset == 1) {
            accentCol = D2D1::ColorF(0.149f, 0.745f, 0.965f, 0.90f);
            stripeCol = D2D1::ColorF(0.063f, 0.765f, 0.525f, 0.92f);
        } else if (cfg_.accent_preset == 2) {
            accentCol = D2D1::ColorF(0.945f, 0.651f, 0.114f, 0.92f);
            stripeCol = D2D1::ColorF(0.882f, 0.180f, 0.310f, 0.92f);
        } else if (cfg_.accent_preset == 3) {
            accentCol = D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.85f);
            stripeCol = accentCol;
            isHoliday = false;
        } else if (cfg_.accent_preset == 4) {
            accentCol = D2D1::ColorF(0.545f, 0.361f, 0.965f, 0.88f);
            stripeCol = accentCol;
            isHoliday = false;
        }

        ID2D1SolidColorBrush* borderBrush = nullptr;
        dc_rt_->CreateSolidColorBrush(accentCol, &borderBrush);
        if (borderBrush) {
            dc_rt_->DrawRoundedRectangle(pill, borderBrush, 1.6f);
            borderBrush->Release();
        }

        // Subtle left accent stripe
        ID2D1SolidColorBrush* stripeBrush = nullptr;
        dc_rt_->CreateSolidColorBrush(stripeCol, &stripeBrush);
        if (stripeBrush) {
            dc_rt_->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(6.0f, 12.0f, 9.5f, static_cast<float>(h - 12)), 2.0f, 2.0f),
                stripeBrush);
            // Delicate festive snowflake sparkle in top-right corner on holiday themes
            if (isHoliday) {
                float sx = static_cast<float>(w - 20);
                float sy = 18.0f;
                float sr = 5.5f;
                for (int i = 0; i < 3; ++i) {
                    float a = static_cast<float>(i) * 1.0471975f;
                    float dx = std::cos(a) * sr;
                    float dy = std::sin(a) * sr;
                    dc_rt_->DrawLine(D2D1::Point2F(sx - dx, sy - dy), D2D1::Point2F(sx + dx, sy + dy), stripeBrush, 1.2f);
                }
            }
            stripeBrush->Release();
        }

        ID2D1SolidColorBrush* shadowBrush = nullptr;
        ID2D1SolidColorBrush* origBrush = nullptr;
        ID2D1SolidColorBrush* mainBrush = nullptr;
        ID2D1SolidColorBrush* badgeBrush = nullptr;
        dc_rt_->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.92f), &shadowBrush);
        dc_rt_->CreateSolidColorBrush(D2D1::ColorF(0.65f, 0.95f, 0.99f, 0.95f), &origBrush);
        dc_rt_->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f), &mainBrush);
        dc_rt_->CreateSolidColorBrush(D2D1::ColorF(0.58f, 0.64f, 0.72f, 0.90f), &badgeBrush);

        auto drawOutlined = [&](const std::wstring& text, D2D1_RECT_F rc, float fontPx, bool bold,
                                ID2D1SolidColorBrush* fill, bool center) -> float {
            if (text.empty() || !fill) return 0.0f;
            IDWriteTextFormat* fmt = nullptr;
            dwrite_factory_->CreateTextFormat(
                L"Segoe UI",
                nullptr,
                bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,
                fontPx,
                L"tr-TR",
                &fmt);
            if (!fmt) return 0.0f;
            fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
            fmt->SetTextAlignment(center ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING);

            IDWriteTextLayout* layout = nullptr;
            dwrite_factory_->CreateTextLayout(
                text.c_str(), static_cast<UINT32>(text.size()), fmt, rc.right - rc.left, rc.bottom - rc.top, &layout);
            float usedH = 0.0f;
            if (layout) {
                DWRITE_TEXT_METRICS m{};
                if (SUCCEEDED(layout->GetMetrics(&m))) usedH = m.height;
                if (shadowBrush) {
                    const float offs[][2] = {{-1.2f, 0.0f}, {1.2f, 0.0f}, {0.0f, -1.2f}, {0.0f, 1.4f}, {1.4f, 1.6f}};
                    for (const auto& o : offs) {
                        dc_rt_->DrawTextLayout(D2D1::Point2F(rc.left + o[0], rc.top + o[1]), layout, shadowBrush);
                    }
                }
                dc_rt_->DrawTextLayout(D2D1::Point2F(rc.left, rc.top), layout, fill);
                layout->Release();
            }
            fmt->Release();
            return usedH;
        };

        float curY = 10.0f;
        float padL = 20.0f;
        float padR = static_cast<float>(w - 18);

        // Tiny subtle top badge (mode + ms)
        if (!badge_.empty()) {
            drawOutlined(badge_, D2D1::RectF(padL, curY, padR, curY + 18.0f), 11.0f, false, badgeBrush, !tooltip_mode_);
            curY += 16.0f;
        }

        float mainPx = static_cast<float>(std::clamp(cfg_.font_size, 13, 38)) * 1.25f;
        if (cfg_.show_original && !original_.empty()) {
            float oh = drawOutlined(
                original_,
                D2D1::RectF(padL, curY, padR, static_cast<float>(h - 10)),
                mainPx * 0.68f,
                false,
                origBrush,
                !tooltip_mode_);
            curY += oh + 5.0f;
        }

        drawOutlined(
            translated_,
            D2D1::RectF(padL, curY, padR, static_cast<float>(h - 10)),
            mainPx,
            true,
            mainBrush,
            !tooltip_mode_);

        if (shadowBrush) shadowBrush->Release();
        if (origBrush) origBrush->Release();
        if (mainBrush) mainBrush->Release();
        if (badgeBrush) badgeBrush->Release();

        dc_rt_->EndDraw();
    }

    POINT ptSrc{0, 0};
    POINT ptDst{wr.left, wr.top};
    SIZE szWnd{w, h};
    BLENDFUNCTION bf{};
    bf.BlendOp = AC_SRC_OVER;
    bf.SourceConstantAlpha = 255;
    bf.AlphaFormat = AC_SRC_ALPHA;

    UpdateLayeredWindow(hwnd_, screenDC, &ptDst, &szWnd, memDC, &ptSrc, 0, &bf, ULW_ALPHA);

    SelectObject(memDC, oldBmp);
    DeleteObject(hBmp);
    DeleteDC(memDC);
    ReleaseDC(nullptr, screenDC);
}

LRESULT CALLBACK OverlayWindowD2D::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    OverlayWindowD2D* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<OverlayWindowD2D*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<OverlayWindowD2D*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT OverlayWindowD2D::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_LBUTTONDOWN:
            if (!tooltip_mode_ && !cfg_.click_through) {
                dragging_ = true;
                SetCapture(hwnd_);
                GetCursorPos(&drag_start_cursor_);
                GetWindowRect(hwnd_, &drag_start_rect_);
                return 0;
            }
            break;
        case WM_MOUSEMOVE:
            if (dragging_) {
                POINT cur{};
                GetCursorPos(&cur);
                int nx = drag_start_rect_.left + (cur.x - drag_start_cursor_.x);
                int ny = drag_start_rect_.top + (cur.y - drag_start_cursor_.y);
                SetWindowPos(hwnd_, HWND_TOPMOST, nx, ny, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
                return 0;
            }
            break;
        case WM_LBUTTONUP:
            if (dragging_) {
                dragging_ = false;
                ReleaseCapture();
                RECT r{};
                GetWindowRect(hwnd_, &r);
                cfg_.overlay_x = r.left;
                cfg_.overlay_y = r.top;
                if (on_geom_changed_) on_geom_changed_(r);
                return 0;
            }
            break;
        default:
            break;
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

}  // namespace lt
