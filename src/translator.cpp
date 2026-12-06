#include "translator.hpp"

#include <windows.h>
#include <winhttp.h>

#include <chrono>
#include <sstream>
#include <vector>

#include "json_mini.hpp"

namespace lt {

namespace {

std::string LangNameEnglish(const std::string& code) {
    if (code == "tr") return "Turkish";
    if (code == "en") return "English";
    if (code == "ja") return "Japanese";
    if (code == "ko") return "Korean";
    if (code == "zh-CN") return "Simplified Chinese";
    if (code == "ru") return "Russian";
    if (code == "de") return "German";
    if (code == "fr") return "French";
    if (code == "es") return "Spanish";
    if (code == "it") return "Italian";
    if (code == "pt") return "Portuguese";
    if (code == "ar") return "Arabic";
    return code;
}

std::string DeepLLangCode(const std::string& code) {
    if (code == "tr") return "TR";
    if (code == "en") return "EN";
    if (code == "ja") return "JA";
    if (code == "ko") return "KO";
    if (code == "zh-CN") return "ZH";
    if (code == "ru") return "RU";
    if (code == "de") return "DE";
    if (code == "fr") return "FR";
    if (code == "es") return "ES";
    if (code == "it") return "IT";
    if (code == "pt") return "PT-BR";
    return "TR";
}

}  // namespace

HttpResponse WinHttpClient::Request(
    const std::wstring& method,
    const std::string& url,
    const std::string& body,
    const std::vector<std::wstring>& extra_headers,
    int timeout_ms) {
    HttpResponse resp;
    std::wstring wurl = Utf8ToWide(url);

    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t hostBuf[256] = {};
    wchar_t pathBuf[4096] = {};
    wchar_t extraBuf[4096] = {};
    uc.lpszHostName = hostBuf;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = pathBuf;
    uc.dwUrlPathLength = 4096;
    uc.lpszExtraInfo = extraBuf;
    uc.dwExtraInfoLength = 4096;

    if (!WinHttpCrackUrl(wurl.c_str(), static_cast<DWORD>(wurl.size()), 0, &uc)) {
        resp.error = "Gecersiz URL";
        return resp;
    }

    HINTERNET hSession = WinHttpOpen(
        L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 Chrome/126.0.0.0 Safari/537.36",
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);
    if (!hSession) {
        resp.error = "WinHttpOpen basarisiz";
        return resp;
    }

    WinHttpSetTimeouts(hSession, timeout_ms, timeout_ms, timeout_ms, timeout_ms);

    std::wstring host(uc.lpszHostName, uc.dwHostNameLength);
    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), uc.nPort, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        resp.error = "Sunucuya baglanilamadi";
        return resp;
    }

    std::wstring path(uc.lpszUrlPath, uc.dwUrlPathLength);
    if (uc.dwExtraInfoLength > 0 && uc.lpszExtraInfo) {
        path.append(uc.lpszExtraInfo, uc.dwExtraInfoLength);
    }
    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        method.c_str(),
        path.c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        flags);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        resp.error = "Istek olusturulamadi";
        return resp;
    }

    for (const auto& hdr : extra_headers) {
        WinHttpAddRequestHeaders(hRequest, hdr.c_str(), static_cast<DWORD>(hdr.size()),
                                 WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    }

    LPVOID postData = body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(body.data());
    DWORD postLen = static_cast<DWORD>(body.size());

    BOOL ok = WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, postData, postLen, postLen, 0);
    if (ok) ok = WinHttpReceiveResponse(hRequest, nullptr);

    if (ok) {
        DWORD statusCode = 0;
        DWORD statusSize = sizeof(statusCode);
        WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);
        resp.status_code = static_cast<int>(statusCode);

        DWORD avail = 0;
        while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
            std::vector<char> chunk(avail);
            DWORD read = 0;
            if (!WinHttpReadData(hRequest, chunk.data(), avail, &read) || read == 0) break;
            resp.body.append(chunk.data(), read);
        }
    } else {
        resp.error = "HTTP istegi zaman asimina ugradi veya baglanti kesildi";
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return resp;
}

void TranslatorEngine::UpdateConfig(const AppConfig& cfg) {
    std::lock_guard<std::mutex> lock(mu_);
    cfg_ = cfg;
}

void TranslatorEngine::ClearCache() {
    std::lock_guard<std::mutex> lock(mu_);
    cache_.clear();
    cache_order_.clear();
    history_.clear();
}

std::string TranslatorEngine::BuildAiSystemPrompt(const AppConfig& cfg) {
    std::ostringstream oss;
    oss << "You are a real-time PC game & YouTube subtitle translator. "
        << "Translate naturally, concisely, and accurately into " << LangNameEnglish(cfg.target_lang) << ". "
        << "Output ONLY the translated text with no quotes, markdown, or extra explanation.";

    std::lock_guard<std::mutex> lock(mu_);
    if (!history_.empty()) {
        oss << "\n\nRecent context:\n";
        for (const auto& kv : history_) {
            oss << "- " << kv.first << " => " << kv.second << "\n";
        }
    }
    return oss.str();
}

std::string TranslatorEngine::TranslateGoogleCascade(
    const std::string& utf8, const std::string& src, const std::string& tgt, std::string& err) {
    std::string q = UrlEncode(utf8);

    // Tier 1: clients5.google.com/translate_a/t (reliable, fast JSON)
    {
        std::string url = "https://clients5.google.com/translate_a/t?client=dict-chrome-ex&sl=" + src + "&tl=" + tgt + "&q=" + q;
        auto r = WinHttpClient::Request(L"GET", url);
        if (r.status_code == 200 && !r.body.empty()) {
            JsonValue j;
            if (JsonParser::Parse(r.body, j) && j.IsArray() && !j.arr_val.empty()) {
                std::string out;
                for (const auto& item : j.arr_val) {
                    if (item.IsString() && !item.str_val.empty()) {
                        if (!out.empty()) out += " ";
                        out += item.str_val;
                    } else if (item.IsArray() && !item.arr_val.empty() && item.arr_val[0].IsString()) {
                        if (!out.empty()) out += " ";
                        out += item.arr_val[0].str_val;
                    }
                }
                if (!out.empty()) return out;
            }
        }
    }

    // Tier 2: translate.googleapis.com/translate_a/single
    {
        std::string url = "https://translate.googleapis.com/translate_a/single?client=gtx&sl=" + src + "&tl=" + tgt + "&dt=t&q=" + q;
        auto r = WinHttpClient::Request(L"GET", url);
        if (r.status_code == 200 && !r.body.empty()) {
            JsonValue j;
            if (JsonParser::Parse(r.body, j) && j.IsArray() && !j.arr_val.empty() && j.arr_val[0].IsArray()) {
                std::string out;
                for (const auto& seg : j.arr_val[0].arr_val) {
                    if (seg.IsArray() && !seg.arr_val.empty() && seg.arr_val[0].IsString()) {
                        out += seg.arr_val[0].str_val;
                    }
                }
                if (!out.empty()) return out;
            }
        }
    }

    // Tier 3: MyMemory free fallback
    {
        std::string mm_src = (src == "auto") ? "en" : src.substr(0, 2);
        std::string mm_tgt = tgt.substr(0, 2);
        if (mm_src != mm_tgt) {
            std::string trimmed = utf8.size() > 450 ? utf8.substr(0, 450) : utf8;
            std::string url = "https://api.mymemory.translated.net/get?q=" + UrlEncode(trimmed) + "&langpair=" + mm_src + "|" + mm_tgt;
            auto r = WinHttpClient::Request(L"GET", url);
            if (r.status_code == 200 && !r.body.empty()) {
                JsonValue j;
                if (JsonParser::Parse(r.body, j) && j.IsObject()) {
                    if (const auto* rd = j.Get("responseData")) {
                        std::string t = rd->GetString("translatedText");
                        if (!t.empty() && t.find("MYMEMORY WARNING") == std::string::npos) return t;
                    }
                }
            }
        }
    }

    err = "Ucretsiz ceviri servislerine ulasilamadi.";
    return {};
}

std::string TranslatorEngine::TranslateGemini(const std::string& utf8, const AppConfig& cfg, std::string& err) {
    if (cfg.gemini_api_key.empty()) {
        err = "Gemini API anahtari bos.";
        return {};
    }
    std::string model = cfg.gemini_model.empty() ? "gemini-2.5-flash-lite" : cfg.gemini_model;
    std::string url = "https://generativelanguage.googleapis.com/v1beta/models/" + model +
                      ":generateContent?key=" + UrlEncode(cfg.gemini_api_key);
    std::string sysPrompt = BuildAiSystemPrompt(cfg);

    std::string body =
        "{\"system_instruction\":{\"parts\":[{\"text\":\"" + JsonEscape(sysPrompt) +
        "\"}]},\"contents\":[{\"role\":\"user\",\"parts\":[{\"text\":\"" + JsonEscape(utf8) +
        "\"}]}],\"generationConfig\":{\"temperature\":0.2,\"maxOutputTokens\":512}}";

    auto r = WinHttpClient::Request(L"POST", url, body, {L"Content-Type: application/json"});
    if (r.status_code != 200) {
        err = "Gemini HTTP " + std::to_string(r.status_code);
        return {};
    }
    JsonValue j;
    if (JsonParser::Parse(r.body, j)) {
        const auto* cands = j.Get("candidates");
        if (cands && cands->IsArray() && !cands->arr_val.empty()) {
            const auto* content = cands->arr_val[0].Get("content");
            const auto* parts = content ? content->Get("parts") : nullptr;
            if (parts && parts->IsArray()) {
                std::string out;
                for (const auto& p : parts->arr_val) out += p.GetString("text");
                if (!out.empty()) return out;
            }
        }
    }
    err = "Gemini yaniti ayristirilamadi.";
    return {};
}

std::string TranslatorEngine::TranslateOpenAICompat(const std::string& utf8, const AppConfig& cfg, std::string& err) {
    std::string base = cfg.openai_base_url.empty() ? "http://localhost:11434/v1" : cfg.openai_base_url;
    while (!base.empty() && base.back() == '/') base.pop_back();
    std::string url = base + "/chat/completions";
    std::string model = cfg.openai_model.empty() ? "qwen2.5:7b" : cfg.openai_model;
    std::string sysPrompt = BuildAiSystemPrompt(cfg);

    std::string body =
        "{\"model\":\"" + JsonEscape(model) +
        "\",\"temperature\":0.2,\"max_tokens\":512,\"messages\":["
        "{\"role\":\"system\",\"content\":\"" + JsonEscape(sysPrompt) + "\"},"
        "{\"role\":\"user\",\"content\":\"" + JsonEscape(utf8) + "\"}]}";

    std::vector<std::wstring> hdrs = {L"Content-Type: application/json"};
    if (!cfg.openai_api_key.empty()) {
        hdrs.push_back(L"Authorization: Bearer " + Utf8ToWide(cfg.openai_api_key));
    }
    auto r = WinHttpClient::Request(L"POST", url, body, hdrs);
    if (r.status_code != 200) {
        err = "OpenAI/Ollama HTTP " + std::to_string(r.status_code);
        return {};
    }
    JsonValue j;
    if (JsonParser::Parse(r.body, j)) {
        const auto* choices = j.Get("choices");
        if (choices && choices->IsArray() && !choices->arr_val.empty()) {
            const auto* msg = choices->arr_val[0].Get("message");
            if (msg) {
                std::string out = msg->GetString("content");
                if (!out.empty()) return out;
            }
        }
    }
    err = "OpenAI/Ollama yaniti bos.";
    return {};
}

std::string TranslatorEngine::TranslateDeepL(
    const std::string& utf8, const std::string& src, const AppConfig& cfg, std::string& err) {
    if (cfg.deepl_api_key.empty()) {
        err = "DeepL API anahtari bos.";
        return {};
    }
    std::string host = cfg.deepl_free_api ? "https://api-free.deepl.com" : "https://api.deepl.com";
    std::string url = host + "/v2/translate";
    std::string body = "{\"text\":[\"" + JsonEscape(utf8) + "\"],\"target_lang\":\"" + DeepLLangCode(cfg.target_lang) + "\"";
    if (src != "auto") body += ",\"source_lang\":\"" + DeepLLangCode(src).substr(0, 2) + "\"";
    body += "}";

    std::vector<std::wstring> hdrs = {
        L"Content-Type: application/json",
        L"Authorization: DeepL-Auth-Key " + Utf8ToWide(cfg.deepl_api_key),
    };
    auto r = WinHttpClient::Request(L"POST", url, body, hdrs);
    if (r.status_code != 200) {
        err = "DeepL HTTP " + std::to_string(r.status_code);
        return {};
    }
    JsonValue j;
    if (JsonParser::Parse(r.body, j)) {
        const auto* trs = j.Get("translations");
        if (trs && trs->IsArray() && !trs->arr_val.empty()) {
            std::string out = trs->arr_val[0].GetString("text");
            if (!out.empty()) return out;
        }
    }
    err = "DeepL yaniti ayristirilamadi.";
    return {};
}

TranslationOutput TranslatorEngine::Translate(const std::wstring& text, const std::string& source_override) {
    TranslationOutput out;
    out.source = text;
    if (text.empty()) return out;

    auto t0 = std::chrono::steady_clock::now();
    AppConfig cfg;
    {
        std::lock_guard<std::mutex> lock(mu_);
        cfg = cfg_;
    }

    std::string utf8 = WideToUtf8(text);
    std::string src = source_override.empty() ? cfg.source_lang : source_override;
    std::string tgt = cfg.target_lang.empty() ? "tr" : cfg.target_lang;
    std::string cacheKey = std::to_string(static_cast<int>(cfg.backend)) + "|" + src + "|" + tgt + "|" + utf8;

    {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = cache_.find(cacheKey);
        if (it != cache_.end()) {
            out.translated = it->second;
            out.cached = true;
            out.engine_label = "Önbellek";
            out.latency_ms = 0;
            return out;
        }
    }

    std::string resultUtf8;
    std::string err;

    switch (cfg.backend) {
        case TranslatorBackend::GeminiAI:
            resultUtf8 = TranslateGemini(utf8, cfg, err);
            out.engine_label = "Gemini AI";
            break;
        case TranslatorBackend::OpenAICompat:
            resultUtf8 = TranslateOpenAICompat(utf8, cfg, err);
            out.engine_label = "AI/Ollama";
            break;
        case TranslatorBackend::DeepL:
            resultUtf8 = TranslateDeepL(utf8, src, cfg, err);
            out.engine_label = "DeepL";
            break;
        case TranslatorBackend::GoogleFree:
        default:
            resultUtf8 = TranslateGoogleCascade(utf8, src, tgt, err);
            out.engine_label = "Google";
            break;
    }

    // Automatic fallback to free Google cascade if an AI API fails so gaming never stalls
    if (resultUtf8.empty() && cfg.backend != TranslatorBackend::GoogleFree) {
        std::string fbErr;
        resultUtf8 = TranslateGoogleCascade(utf8, src, tgt, fbErr);
        if (!resultUtf8.empty()) {
            out.engine_label = "Google (Yedek)";
        }
    }

    auto t1 = std::chrono::steady_clock::now();
    out.latency_ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count());
    out.error = err;

    // Trim whitespace/newlines
    while (!resultUtf8.empty() && (resultUtf8.back() == '\n' || resultUtf8.back() == '\r' || resultUtf8.back() == ' ')) {
        resultUtf8.pop_back();
    }

    if (!resultUtf8.empty()) {
        out.translated = Utf8ToWide(resultUtf8);
        std::lock_guard<std::mutex> lock(mu_);
        if (cache_.size() >= 500 && !cache_order_.empty()) {
            cache_.erase(cache_order_.front());
            cache_order_.pop_front();
        }
        cache_[cacheKey] = out.translated;
        cache_order_.push_back(cacheKey);
        history_.emplace_back(utf8, resultUtf8);
        if (history_.size() > 5) history_.pop_front();
    }

    return out;
}

std::pair<bool, std::wstring> TranslatorEngine::TestConnection() {
    auto res = Translate(L"Press E to open the Ancient Gate. A powerful Boss awaits inside!", "en");
    if (!res.translated.empty() && res.error.empty()) {
        return {true, L"Başarılı (" + Utf8ToWide(res.engine_label) + L", " +
                          std::to_wstring(res.latency_ms) + L" ms):\n" + res.translated};
    }
    if (!res.translated.empty()) {
        return {false, L"Ana motor hata verdi (" + Utf8ToWide(res.error) + L"), yedek çalıştı:\n" + res.translated};
    }
    return {false, L"Bağlantı hatası: " + Utf8ToWide(res.error)};
}

}  // namespace lt
