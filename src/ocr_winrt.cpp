#include "ocr_winrt.hpp"

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Globalization.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Ocr.h>
#include <winrt/Windows.Storage.Streams.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <queue>

#include "json_mini.hpp"

namespace lt {

using winrt::Windows::Globalization::Language;
using winrt::Windows::Graphics::Imaging::BitmapAlphaMode;
using winrt::Windows::Graphics::Imaging::BitmapPixelFormat;
using winrt::Windows::Graphics::Imaging::SoftwareBitmap;
using winrt::Windows::Media::Ocr::OcrEngine;
using winrt::Windows::Storage::Streams::DataWriter;

namespace {

OcrEngine CreateBestOcrEngine(const std::string& lang_tag) {
    if (!lang_tag.empty() && lang_tag != "auto") {
        try {
            Language lang(Utf8ToWide(lang_tag));
            if (OcrEngine::IsLanguageSupported(lang)) {
                auto eng = OcrEngine::TryCreateFromLanguage(lang);
                if (eng) return eng;
            }
        } catch (...) {
        }
    }

    // Prefer English (en-US / en) first for Steam games & YouTube since it reads all Latin scripts accurately
    try {
        for (const auto& lang : OcrEngine::AvailableRecognizerLanguages()) {
            std::wstring tag = lang.LanguageTag().c_str();
            if (tag.rfind(L"en", 0) == 0) {
                auto eng = OcrEngine::TryCreateFromLanguage(lang);
                if (eng) return eng;
            }
        }
    } catch (...) {
    }

    auto eng = OcrEngine::TryCreateFromUserProfileLanguages();
    if (eng) return eng;

    // Last resort: first available recognizer
    auto langs = OcrEngine::AvailableRecognizerLanguages();
    if (langs.Size() > 0) {
        return OcrEngine::TryCreateFromLanguage(langs.GetAt(0));
    }
    return nullptr;
}

float RectDistanceToPoint(const RECT& r, POINT pt) {
    float dx = 0.0f;
    if (pt.x < r.left) dx = static_cast<float>(r.left - pt.x);
    else if (pt.x > r.right) dx = static_cast<float>(pt.x - r.right);

    float dy = 0.0f;
    if (pt.y < r.top) dy = static_cast<float>(r.top - pt.y);
    else if (pt.y > r.bottom) dy = static_cast<float>(pt.y - r.bottom);

    return std::sqrt(dx * dx + dy * dy);
}

bool ShouldClusterLines(const RECT& a, const RECT& b) {
    float hA = static_cast<float>(std::max<LONG>(10, a.bottom - a.top));
    float hB = static_cast<float>(std::max<LONG>(10, b.bottom - b.top));
    float ratio = hA / hB;
    // Reject merging wildly different font sizes (e.g. tiny HUD counter vs dialogue)
    if (ratio < 0.58f || ratio > 1.72f) return false;

    float avgH = 0.5f * (hA + hB);

    // Check vertical proximity
    float vGap = 0.0f;
    if (b.top > a.bottom) vGap = static_cast<float>(b.top - a.bottom);
    else if (a.top > b.bottom) vGap = static_cast<float>(a.top - b.bottom);
    else vGap = 0.0f;  // vertically overlapping (same line split into two chunks)

    if (vGap > std::max(18.0f, avgH * 1.55f)) return false;

    // Check horizontal overlap or alignment
    LONG overlapX = std::min(a.right, b.right) - std::max(a.left, b.left);
    bool leftAligned = std::abs(a.left - b.left) <= static_cast<LONG>(std::max(55.0f, avgH * 2.5f));
    bool centerAligned = std::abs(((a.left + a.right) / 2) - ((b.left + b.right) / 2)) <=
                         static_cast<LONG>(std::max(80.0f, avgH * 4.0f));
    bool sameRowNearby = (vGap <= avgH * 0.4f) && (overlapX >= -static_cast<LONG>(avgH * 2.2f));

    return (overlapX > -24) || leftAligned || centerAligned || sameRowNearby;
}

}  // namespace

std::vector<OcrLanguageItem> WinRtOcrEngine::ListInstalledLanguages() {
    std::vector<OcrLanguageItem> items;
    try {
        for (const auto& lang : OcrEngine::AvailableRecognizerLanguages()) {
            OcrLanguageItem item;
            item.tag = WideToUtf8(lang.LanguageTag().c_str());
            item.display_name = lang.DisplayName().c_str();
            items.push_back(std::move(item));
        }
    } catch (...) {
    }
    return items;
}

std::vector<OcrLineBox> WinRtOcrEngine::RecognizeLines(const CapturedFrame& frame, const std::string& lang_tag, int& out_ms) {
    out_ms = 0;
    std::vector<OcrLineBox> lines;
    if (!frame.IsValid()) return lines;

    auto t0 = std::chrono::steady_clock::now();
    try {
        auto engine = CreateBestOcrEngine(lang_tag);
        if (!engine) return lines;

        DataWriter writer;
        writer.WriteBytes(winrt::array_view<const uint8_t>(frame.bgra.data(), frame.bgra.data() + frame.bgra.size()));
        auto buffer = writer.DetachBuffer();

        auto bitmap = SoftwareBitmap::CreateCopyFromBuffer(
            buffer,
            BitmapPixelFormat::Bgra8,
            frame.width,
            frame.height,
            BitmapAlphaMode::Premultiplied);

        auto result = engine.RecognizeAsync(bitmap).get();
        if (!result) return lines;

        const float invScale = (frame.scale > 0.0f) ? (1.0f / frame.scale) : 1.0f;

        for (const auto& line : result.Lines()) {
            std::wstring txt = line.Text().c_str();
            if (txt.empty()) continue;

            float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
            bool hasWord = false;
            for (const auto& word : line.Words()) {
                auto r = word.BoundingRect();
                minX = std::min(minX, r.X);
                minY = std::min(minY, r.Y);
                maxX = std::max(maxX, r.X + r.Width);
                maxY = std::max(maxY, r.Y + r.Height);
                hasWord = true;
            }
            if (!hasWord) continue;

            OcrLineBox box;
            box.text = std::move(txt);
            box.screen_rect.left = frame.origin_x + static_cast<LONG>(std::floor(minX * invScale));
            box.screen_rect.top = frame.origin_y + static_cast<LONG>(std::floor(minY * invScale));
            box.screen_rect.right = frame.origin_x + static_cast<LONG>(std::ceil(maxX * invScale));
            box.screen_rect.bottom = frame.origin_y + static_cast<LONG>(std::ceil(maxY * invScale));
            lines.push_back(std::move(box));
        }
    } catch (...) {
    }

    auto t1 = std::chrono::steady_clock::now();
    out_ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count());
    return lines;
}

OcrExtraction WinRtOcrEngine::ExtractNearCursor(const CapturedFrame& frame, POINT cursor_phys, const std::string& lang_tag) {
    OcrExtraction res;
    auto lines = RecognizeLines(frame, lang_tag, res.latency_ms);
    if (lines.empty()) return res;

    // Step 1: Find the exact line directly under or immediately touching the mouse cursor!
    int seedIdx = -1;
    float bestDist = 1e9f;
    constexpr float kMaxCursorDistPx = 28.0f;  // Strict proximity: if cursor is on empty space, DO NOT read distant junk!

    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        float d = RectDistanceToPoint(lines[i].screen_rect, cursor_phys);
        if (d < bestDist) {
            bestDist = d;
            seedIdx = i;
        }
    }

    if (seedIdx < 0 || bestDist > kMaxCursorDistPx) {
        return res;  // Nothing actually under the mouse!
    }

    // Step 2: Expand ONLY to visually cohesive paragraph lines connected to the hovered seed line
    std::vector<bool> visited(lines.size(), false);
    std::vector<int> cluster;
    std::queue<int> q;
    q.push(seedIdx);
    visited[seedIdx] = true;

    while (!q.empty() && cluster.size() < 6) {
        int cur = q.front();
        q.pop();
        cluster.push_back(cur);
        for (int j = 0; j < static_cast<int>(lines.size()); ++j) {
            if (visited[j]) continue;
            if (ShouldClusterLines(lines[cur].screen_rect, lines[j].screen_rect)) {
                visited[j] = true;
                q.push(j);
            }
        }
    }

    // Step 3: Sort cluster in natural top-to-bottom, left-to-right reading order
    std::sort(cluster.begin(), cluster.end(), [&](int a, int b) {
        const auto& ra = lines[a].screen_rect;
        const auto& rb = lines[b].screen_rect;
        LONG cyA = (ra.top + ra.bottom) / 2;
        LONG cyB = (rb.top + rb.bottom) / 2;
        LONG avgH = std::max<LONG>(10, ((ra.bottom - ra.top) + (rb.bottom - rb.top)) / 2);
        if (std::abs(cyA - cyB) <= avgH / 2) {
            return ra.left < rb.left;
        }
        return cyA < cyB;
    });

    RECT bounds = lines[cluster[0]].screen_rect;
    std::wstring combined;
    for (size_t i = 0; i < cluster.size(); ++i) {
        const auto& ln = lines[cluster[i]];
        bounds.left = std::min(bounds.left, ln.screen_rect.left);
        bounds.top = std::min(bounds.top, ln.screen_rect.top);
        bounds.right = std::max(bounds.right, ln.screen_rect.right);
        bounds.bottom = std::max(bounds.bottom, ln.screen_rect.bottom);
        if (i > 0) combined += L" ";
        combined += ln.text;
    }

    res.text = std::move(combined);
    res.text_screen_rect = bounds;
    res.hit = !res.text.empty();
    return res;
}

OcrExtraction WinRtOcrEngine::ExtractRegion(const CapturedFrame& frame, const std::string& lang_tag) {
    OcrExtraction res;
    auto lines = RecognizeLines(frame, lang_tag, res.latency_ms);
    if (lines.empty()) return res;

    std::sort(lines.begin(), lines.end(), [](const OcrLineBox& a, const OcrLineBox& b) {
        LONG cyA = (a.screen_rect.top + a.screen_rect.bottom) / 2;
        LONG cyB = (b.screen_rect.top + b.screen_rect.bottom) / 2;
        LONG avgH = std::max<LONG>(10, ((a.screen_rect.bottom - a.screen_rect.top) + (b.screen_rect.bottom - b.screen_rect.top)) / 2);
        if (std::abs(cyA - cyB) <= avgH / 2) return a.screen_rect.left < b.screen_rect.left;
        return cyA < cyB;
    });

    RECT bounds = lines[0].screen_rect;
    std::wstring combined;
    for (size_t i = 0; i < lines.size(); ++i) {
        bounds.left = std::min(bounds.left, lines[i].screen_rect.left);
        bounds.top = std::min(bounds.top, lines[i].screen_rect.top);
        bounds.right = std::max(bounds.right, lines[i].screen_rect.right);
        bounds.bottom = std::max(bounds.bottom, lines[i].screen_rect.bottom);
        if (i > 0) combined += L"\n";
        combined += lines[i].text;
    }

    res.text = std::move(combined);
    res.text_screen_rect = bounds;
    res.hit = !res.text.empty();
    return res;
}

}  // namespace lt
