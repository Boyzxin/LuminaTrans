#pragma once

#include <algorithm>
#include <cwctype>
#include <set>
#include <string>
#include <vector>

namespace lt {

class TextFilter {
public:
    // Clean OCR artifacts (duplicate spaces, border bars, stray junk)
    static std::wstring Clean(const std::wstring& input) {
        std::wstring out;
        out.reserve(input.size());
        bool prev_space = true;
        for (wchar_t ch : input) {
            if (ch == L'\r' || ch == L'\n' || ch == L'\t') ch = L' ';
            // Drop common UI border OCR artifacts like lone vertical bars/boxes
            if (ch == L'|' || ch == L'¦' || ch == L'_' || ch == L'~') ch = L' ';
            if (iswspace(ch)) {
                if (!prev_space) {
                    out.push_back(L' ');
                    prev_space = true;
                }
            } else {
                out.push_back(ch);
                prev_space = false;
            }
        }
        while (!out.empty() && iswspace(out.back())) out.pop_back();
        return out;
    }

    // Strict noise filter to prevent translating random HUD garbage, FPS counters, numbers, icons, or already-Turkish text
    static bool IsWorthTranslating(const std::wstring& text, const std::string& target_lang, bool strict_hover) {
        if (text.size() < 2) return false;

        int letters = 0;
        int digits = 0;
        int symbols = 0;
        int turkish_specific = 0;
        int cjk_kana_hangul = 0;

        for (wchar_t ch : text) {
            if (iswspace(ch)) continue;
            if ((ch >= 0x3040 && ch <= 0x30FF) || (ch >= 0x4E00 && ch <= 0x9FFF) || (ch >= 0xAC00 && ch <= 0xD7AF)) {
                ++cjk_kana_hangul;
                ++letters;
            } else if (iswalpha(ch) || (ch >= 0x00C0 && ch <= 0x024F) || (ch >= 0x0400 && ch <= 0x04FF)) {
                ++letters;
                if (ch == L'ğ' || ch == L'Ğ' || ch == L'ş' || ch == L'Ş' ||
                    ch == L'ı' || ch == L'İ' || ch == L'ç' || ch == L'Ç' ||
                    ch == L'ö' || ch == L'Ö' || ch == L'ü' || ch == L'Ü') {
                    ++turkish_specific;
                }
            } else if (iswdigit(ch)) {
                ++digits;
            } else {
                ++symbols;
            }
        }

        // Must contain actual words, not pure numbers/symbols/timers ("12:45", "100/100", "98%")
        if (cjk_kana_hangul == 0 && letters < 2) return false;
        int non_space = letters + digits + symbols;
        if (non_space == 0) return false;
        if (cjk_kana_hangul == 0 && static_cast<double>(letters) / non_space < 0.42) return false;

        // Uppercase normalized check for common HUD / keycap / FPS junk
        std::wstring up;
        up.reserve(text.size());
        for (wchar_t ch : text) up.push_back(static_cast<wchar_t>(towupper(ch)));

        // Reject FPS / ping / resolution / hotkey labels
        if (up.size() <= 10) {
            if (up.find(L"FPS") != std::wstring::npos ||
                up.find(L"MS") == up.size() - 2 ||
                up.find(L"HZ") == up.size() - 2 ||
                up.find(L"MB") != std::wstring::npos ||
                up.find(L"GB") != std::wstring::npos ||
                up.find(L"PX") != std::wstring::npos) {
                return false;
            }
        }

        if (strict_hover) {
            static const std::set<std::wstring> kIgnoredShortUi = {
                L"OK", L"NO", L"YES", L"ON", L"OFF", L"ESC", L"TAB", L"ALT", L"CTRL",
                L"SHIFT", L"WIN", L"DEL", L"END", L"HOME", L"F1", L"F2", L"F3", L"F4",
                L"F5", L"F6", L"F7", L"F8", L"F9", L"F10", L"F11", L"F12", L"HP", L"MP",
                L"XP", L"LV", L"LVL", L"VS", L"HD", L"4K", L"LIVE", L"REC", L"PRO", L"AI"
            };
            if (kIgnoredShortUi.count(up) > 0) return false;
            // In hover mode, ignore tiny 2-char ASCII tokens unless CJK
            if (cjk_kana_hangul == 0 && letters < 3 && text.find(L' ') == std::wstring::npos) return false;
        }

        // Skip translating text that is already clearly Turkish when target is Turkish!
        if (target_lang == "tr" && cjk_kana_hangul == 0) {
            if (turkish_specific >= 2) return false;
            if (turkish_specific == 1 && (text.find(L'ğ') != std::wstring::npos ||
                                          text.find(L'Ğ') != std::wstring::npos ||
                                          text.find(L'ş') != std::wstring::npos ||
                                          text.find(L'Ş') != std::wstring::npos ||
                                          text.find(L'ı') != std::wstring::npos ||
                                          text.find(L'İ') != std::wstring::npos)) {
                return false;
            }
        }

        return true;
    }

    // Fast normalized similarity [0..1] via Levenshtein on lowercase compact strings
    static double Similarity(const std::wstring& a, const std::wstring& b) {
        auto norm = [](const std::wstring& s) {
            std::wstring r;
            r.reserve(s.size());
            for (wchar_t ch : s) {
                if (!iswspace(ch)) r.push_back(static_cast<wchar_t>(towlower(ch)));
            }
            return r;
        };
        std::wstring na = norm(a);
        std::wstring nb = norm(b);
        if (na.empty() && nb.empty()) return 1.0;
        if (na.empty() || nb.empty()) return 0.0;
        if (na == nb) return 1.0;

        // Clamp length for O(N*M) speed
        if (na.size() > 240) na.resize(240);
        if (nb.size() > 240) nb.resize(240);

        const size_t n = na.size();
        const size_t m = nb.size();
        std::vector<size_t> prev(m + 1), curr(m + 1);
        for (size_t j = 0; j <= m; ++j) prev[j] = j;
        for (size_t i = 1; i <= n; ++i) {
            curr[0] = i;
            for (size_t j = 1; j <= m; ++j) {
                size_t cost = (na[i - 1] == nb[j - 1]) ? 0 : 1;
                curr[j] = std::min({prev[j] + 1, curr[j - 1] + 1, prev[j - 1] + cost});
            }
            std::swap(prev, curr);
        }
        size_t maxLen = std::max(n, m);
        return 1.0 - (static_cast<double>(prev[m]) / static_cast<double>(maxLen));
    }
};

}  // namespace lt
