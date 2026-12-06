#pragma once

#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "config.hpp"

namespace lt {

struct TranslationOutput {
    std::wstring source;
    std::wstring translated;
    std::string engine_label;
    int latency_ms = 0;
    bool cached = false;
    std::string error;
};

struct HttpResponse {
    int status_code = 0;
    std::string body;
    std::string error;
};

class WinHttpClient {
public:
    static HttpResponse Request(
        const std::wstring& method,
        const std::string& url,
        const std::string& body = "",
        const std::vector<std::wstring>& extra_headers = {},
        int timeout_ms = 12000);
};

class TranslatorEngine {
public:
    void UpdateConfig(const AppConfig& cfg);
    void ClearCache();

    TranslationOutput Translate(const std::wstring& text, const std::string& source_override = "");
    std::pair<bool, std::wstring> TestConnection();

private:
    std::string TranslateGoogleCascade(const std::string& utf8, const std::string& src, const std::string& tgt, std::string& err);
    std::string TranslateGemini(const std::string& utf8, const AppConfig& cfg, std::string& err);
    std::string TranslateOpenAICompat(const std::string& utf8, const AppConfig& cfg, std::string& err);
    std::string TranslateDeepL(const std::string& utf8, const std::string& src, const AppConfig& cfg, std::string& err);
    std::string BuildAiSystemPrompt(const AppConfig& cfg);

    std::mutex mu_;
    AppConfig cfg_;
    std::unordered_map<std::string, std::wstring> cache_;
    std::deque<std::string> cache_order_;
    std::deque<std::pair<std::string, std::string>> history_;
};

}  // namespace lt
