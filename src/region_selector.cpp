#include "region_selector.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace lt {

namespace {
constexpr wchar_t kSelectorClassName[] = L"LuminaTransRegionSelectorClass";
}

RegionSelector::RegionSelector() = default;

RegionSelector::~RegionSelector() {
    Cancel();
    CleanupBitmaps();
}

void RegionSelector::CleanupBitmaps() {
    if (bmp_bright_) { DeleteObject(bmp_bright_); bmp_bright_ = nullptr; }
    if (bmp_dim_) { DeleteObject(bmp_dim_); bmp_dim_ = nullptr; }
}

void RegionSelector::Start(HINSTANCE hInst, const std::wstring& banner, ResultCallback callback) {
    Cancel();
    CleanupBitmaps();

    banner_ = banner;
    callback_ = std::move(callback);
    selecting_ = false;

    // Exact physical virtual screen spanning all monitors (1:1 pixels under PerMonitorV2!)
    virtual_rect_.left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    virtual_rect_.top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    virtual_rect_.right = virtual_rect_.left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
    virtual_rect_.bottom = virtual_rect_.top + GetSystemMetrics(SM_CYVIRTUALSCREEN);

    int vw = virtual_rect_.right - virtual_rect_.left;
    int vh = virtual_rect_.bottom - virtual_rect_.top;

    // Capture crisp frozen bright desktop + darkened dim desktop for zero-flicker punch-out selection
    HDC screenDC = GetDC(nullptr);
    HDC memDC = CreateCompatibleDC(screenDC);

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = vw;
    bmi.bmiHeader.biHeight = -vh;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* brightBits = nullptr;
    void* dimBits = nullptr;
    bmp_bright_ = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &brightBits, nullptr, 0);
    bmp_dim_ = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &dimBits, nullptr, 0);

    if (bmp_bright_ && brightBits && bmp_dim_ && dimBits) {
        HGDIOBJ old = SelectObject(memDC, bmp_bright_);
        BitBlt(memDC, 0, 0, vw, vh, screenDC, virtual_rect_.left, virtual_rect_.top, SRCCOPY | CAPTUREBLT);
        SelectObject(memDC, old);

        size_t totalBytes = static_cast<size_t>(vw) * vh * 4;
        const uint8_t* src = static_cast<const uint8_t*>(brightBits);
        uint8_t* dst = static_cast<uint8_t*>(dimBits);
        // Darken dim buffer by ~55% with slight navy tint
        for (size_t i = 0; i < totalBytes; i += 4) {
            dst[i + 0] = static_cast<uint8_t>((src[i + 0] * 115) >> 8);  // B
            dst[i + 1] = static_cast<uint8_t>((src[i + 1] * 102) >> 8);  // G
            dst[i + 2] = static_cast<uint8_t>((src[i + 2] * 95) >> 8);   // R
            dst[i + 3] = 255;
        }
    }

    DeleteDC(memDC);
    ReleaseDC(nullptr, screenDC);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &RegionSelector::WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = kSelectorClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_CROSS);
    RegisterClassExW(&wc);

    hwnd_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        kSelectorClassName,
        L"RegionSelector",
        WS_POPUP,
        virtual_rect_.left,
        virtual_rect_.top,
        vw,
        vh,
        nullptr,
        nullptr,
        hInst,
        this);

    if (hwnd_) {
        ShowWindow(hwnd_, SW_SHOW);
        SetForegroundWindow(hwnd_);
        SetFocus(hwnd_);
    }
}

void RegionSelector::Cancel() {
    if (hwnd_) {
        HWND h = hwnd_;
        hwnd_ = nullptr;
        DestroyWindow(h);
    }
}

void RegionSelector::Paint(HDC hdc) {
    int vw = virtual_rect_.right - virtual_rect_.left;
    int vh = virtual_rect_.bottom - virtual_rect_.top;

    HDC backDC = CreateCompatibleDC(hdc);
    HBITMAP backBmp = CreateCompatibleBitmap(hdc, vw, vh);
    HGDIOBJ oldBack = SelectObject(backDC, backBmp);

    HDC srcDC = CreateCompatibleDC(hdc);
    if (bmp_dim_) {
        HGDIOBJ oldSrc = SelectObject(srcDC, bmp_dim_);
        BitBlt(backDC, 0, 0, vw, vh, srcDC, 0, 0, SRCCOPY);
        SelectObject(srcDC, oldSrc);
    }

    if (selecting_) {
        int x1 = std::min(start_pt_.x, end_pt_.x);
        int y1 = std::min(start_pt_.y, end_pt_.y);
        int x2 = std::max(start_pt_.x, end_pt_.x);
        int y2 = std::max(start_pt_.y, end_pt_.y);
        int sw = x2 - x1;
        int sh = y2 - y1;

        if (sw > 2 && sh > 2 && bmp_bright_) {
            HGDIOBJ oldSrc = SelectObject(srcDC, bmp_bright_);
            BitBlt(backDC, x1, y1, sw, sh, srcDC, x1, y1, SRCCOPY);
            SelectObject(srcDC, oldSrc);

            // Cyan border
            HPEN pen = CreatePen(PS_SOLID, 2, RGB(56, 189, 248));
            HGDIOBJ oldPen = SelectObject(backDC, pen);
            HGDIOBJ oldBrush = SelectObject(backDC, GetStockObject(NULL_BRUSH));
            Rectangle(backDC, x1, y1, x2, y2);
            SelectObject(backDC, oldBrush);
            SelectObject(backDC, oldPen);
            DeleteObject(pen);

            // Live exact physical dimension pill
            std::wstring dimText = std::to_wstring(sw) + L" × " + std::to_wstring(sh) + L" px";
            RECT pill = {x1, std::max(72, y1 - 30), x1 + 140, std::max(72, y1 - 30) + 24};
            HBRUSH pillBrush = CreateSolidBrush(RGB(2, 132, 199));
            FillRect(backDC, &pill, pillBrush);
            DeleteObject(pillBrush);

            SetBkMode(backDC, TRANSPARENT);
            SetTextColor(backDC, RGB(255, 255, 255));
            HFONT f = CreateFontW(16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            HGDIOBJ oldF = SelectObject(backDC, f);
            DrawTextW(backDC, dimText.c_str(), -1, &pill, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(backDC, oldF);
            DeleteObject(f);
        }
    }

    // Top helper banner centered on primary monitor
    int primW = GetSystemMetrics(SM_CXSCREEN);
    int bannerW = std::min(760, primW - 40);
    int bx = (-virtual_rect_.left) + (primW - bannerW) / 2;
    RECT bannerRc = {bx, (-virtual_rect_.top) + 22, bx + bannerW, (-virtual_rect_.top) + 64};

    HBRUSH bgB = CreateSolidBrush(RGB(15, 23, 42));
    HPEN bdP = CreatePen(PS_SOLID, 2, RGB(56, 189, 248));
    HGDIOBJ oB = SelectObject(backDC, bgB);
    HGDIOBJ oP = SelectObject(backDC, bdP);
    RoundRect(backDC, bannerRc.left, bannerRc.top, bannerRc.right, bannerRc.bottom, 12, 12);
    SelectObject(backDC, oB);
    SelectObject(backDC, oP);
    DeleteObject(bgB);
    DeleteObject(bdP);

    SetBkMode(backDC, TRANSPARENT);
    SetTextColor(backDC, RGB(248, 250, 252));
    HFONT bf = CreateFontW(18, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    HGDIOBJ oldBf = SelectObject(backDC, bf);
    DrawTextW(backDC, banner_.c_str(), -1, &bannerRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(backDC, oldBf);
    DeleteObject(bf);

    BitBlt(hdc, 0, 0, vw, vh, backDC, 0, 0, SRCCOPY);

    DeleteDC(srcDC);
    SelectObject(backDC, oldBack);
    DeleteObject(backBmp);
    DeleteDC(backDC);
}

LRESULT CALLBACK RegionSelector::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    RegionSelector* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<RegionSelector*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<RegionSelector*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT RegionSelector::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd_, &ps);
            Paint(hdc);
            EndPaint(hwnd_, &ps);
            return 0;
        }
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                auto cb = std::move(callback_);
                Cancel();
                CleanupBitmaps();
                if (cb) cb(false, {});
                return 0;
            }
            break;
        case WM_RBUTTONDOWN: {
            auto cb = std::move(callback_);
            Cancel();
            CleanupBitmaps();
            if (cb) cb(false, {});
            return 0;
        }
        case WM_LBUTTONDOWN:
            selecting_ = true;
            SetCapture(hwnd_);
            start_pt_.x = static_cast<short>(LOWORD(lParam));
            start_pt_.y = static_cast<short>(HIWORD(lParam));
            end_pt_ = start_pt_;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        case WM_MOUSEMOVE:
            if (selecting_) {
                end_pt_.x = static_cast<short>(LOWORD(lParam));
                end_pt_.y = static_cast<short>(HIWORD(lParam));
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            break;
        case WM_LBUTTONUP:
            if (selecting_) {
                selecting_ = false;
                ReleaseCapture();
                end_pt_.x = static_cast<short>(LOWORD(lParam));
                end_pt_.y = static_cast<short>(HIWORD(lParam));

                RECT phys{};
                phys.left = virtual_rect_.left + std::min(start_pt_.x, end_pt_.x);
                phys.top = virtual_rect_.top + std::min(start_pt_.y, end_pt_.y);
                phys.right = virtual_rect_.left + std::max(start_pt_.x, end_pt_.x);
                phys.bottom = virtual_rect_.top + std::max(start_pt_.y, end_pt_.y);

                bool valid = (phys.right - phys.left >= 20) && (phys.bottom - phys.top >= 14);
                auto cb = std::move(callback_);
                Cancel();
                CleanupBitmaps();
                if (cb) cb(valid, phys);
                return 0;
            }
            break;
        default:
            break;
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

}  // namespace lt
