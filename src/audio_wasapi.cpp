#include "audio_wasapi.hpp"

#include <windows.h>
#include <mmreg.h>
#include <mmdeviceapi.h>
#include <audioclient.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "json_mini.hpp"

namespace lt {

namespace {

constexpr GUID kSubformatIeeeFloat = {
    0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}
};

std::string Base64Encode(const std::vector<uint8_t>& data) {
    static const char* kChars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((data.size() + 2) / 3) * 4);
    size_t i = 0;
    while (i < data.size()) {
        uint32_t a = data[i++];
        uint32_t b = (i < data.size()) ? data[i++] : 0;
        uint32_t c = (i < data.size()) ? data[i++] : 0;
        uint32_t triple = (a << 16) | (b << 8) | c;
        out.push_back(kChars[(triple >> 18) & 0x3F]);
        out.push_back(kChars[(triple >> 12) & 0x3F]);
        out.push_back((i > data.size() + 1) ? '=' : kChars[(triple >> 6) & 0x3F]);
        out.push_back((i > data.size()) ? '=' : kChars[triple & 0x3F]);
    }
    size_t mod = data.size() % 3;
    if (mod == 1 && out.size() >= 2) {
        out[out.size() - 1] = '=';
        out[out.size() - 2] = '=';
    } else if (mod == 2 && !out.empty()) {
        out[out.size() - 1] = '=';
    }
    return out;
}

std::vector<float> ResampleLinearTo16k(const std::vector<float>& in, int srcRate) {
    if (in.empty() || srcRate <= 0) return {};
    if (srcRate == 16000) return in;
    double ratio = static_cast<double>(srcRate) / 16000.0;
    size_t outLen = static_cast<size_t>(in.size() / ratio);
    std::vector<float> out(outLen);
    for (size_t i = 0; i < outLen; ++i) {
        double srcPos = i * ratio;
        size_t idx = static_cast<size_t>(srcPos);
        double frac = srcPos - idx;
        float s0 = in[std::min(idx, in.size() - 1)];
        float s1 = in[std::min(idx + 1, in.size() - 1)];
        out[i] = static_cast<float>(s0 + (s1 - s0) * frac);
    }
    return out;
}

}  // namespace

WasapiAudioTranslator::WasapiAudioTranslator(TranslatorEngine& translator) : translator_(translator) {}

WasapiAudioTranslator::~WasapiAudioTranslator() { Stop(); }

bool WasapiAudioTranslator::Start(
    const AppConfig& cfg, SubtitleCallback on_sub, LevelCallback on_lvl, StatusCallback on_status) {
    Stop();
    cfg_ = cfg;
    on_sub_ = std::move(on_sub);
    on_lvl_ = std::move(on_lvl);
    on_status_ = std::move(on_status);

    if (cfg_.groq_api_key.empty() && cfg_.gemini_api_key.empty()) {
        if (on_status_) {
            on_status_(L"Canlı ses çevirisi için Ayarlar'dan ücretsiz Groq veya Gemini API anahtarı girin.");
        }
        return false;
    }

    running_.store(true);
    worker_ = std::thread(&WasapiAudioTranslator::WorkerLoop, this);
    return true;
}

void WasapiAudioTranslator::Stop() {
    running_.store(false);
    if (worker_.joinable()) worker_.join();
    if (on_lvl_) on_lvl_(0.0f);
}

std::vector<uint8_t> WasapiAudioTranslator::EncodeWav16kMono(const std::vector<float>& pcm16k) {
    uint32_t dataSize = static_cast<uint32_t>(pcm16k.size() * sizeof(int16_t));
    std::vector<uint8_t> wav(44 + dataSize);
    auto put32 = [&](size_t off, uint32_t v) { memcpy(wav.data() + off, &v, 4); };
    auto put16 = [&](size_t off, uint16_t v) { memcpy(wav.data() + off, &v, 2); };

    memcpy(wav.data(), "RIFF", 4);
    put32(4, 36 + dataSize);
    memcpy(wav.data() + 8, "WAVEfmt ", 8);
    put32(16, 16);
    put16(20, 1);      // PCM
    put16(22, 1);      // Mono
    put32(24, 16000);  // 16kHz
    put32(28, 32000);  // ByteRate
    put16(32, 2);      // BlockAlign
    put16(34, 16);     // BitsPerSample
    memcpy(wav.data() + 36, "data", 4);
    put32(40, dataSize);

    int16_t* dst = reinterpret_cast<int16_t*>(wav.data() + 44);
    for (size_t i = 0; i < pcm16k.size(); ++i) {
        float s = std::clamp(pcm16k[i], -1.0f, 1.0f);
        dst[i] = static_cast<int16_t>(s * 32767.0f);
    }
    return wav;
}

std::string WasapiAudioTranslator::TranscribeViaGroq(
    const std::vector<uint8_t>& wav_bytes, const AppConfig& cfg, std::string& err) {
    const std::string boundary = "----LuminaTransAudioBoundary7f3a";
    std::string body;
    body.reserve(wav_bytes.size() + 512);
    body += "--" + boundary + "\r\n";
    body += "Content-Disposition: form-data; name=\"model\"\r\n\r\n";
    body += "whisper-large-v3-turbo\r\n";
    if (cfg.source_lang != "auto") {
        body += "--" + boundary + "\r\n";
        body += "Content-Disposition: form-data; name=\"language\"\r\n\r\n";
        body += cfg.source_lang.substr(0, 2) + "\r\n";
    }
    body += "--" + boundary + "\r\n";
    body += "Content-Disposition: form-data; name=\"file\"; filename=\"speech.wav\"\r\n";
    body += "Content-Type: audio/wav\r\n\r\n";
    body.append(reinterpret_cast<const char*>(wav_bytes.data()), wav_bytes.size());
    body += "\r\n--" + boundary + "--\r\n";

    std::vector<std::wstring> hdrs = {
        L"Content-Type: multipart/form-data; boundary=" + Utf8ToWide(boundary),
        L"Authorization: Bearer " + Utf8ToWide(cfg.groq_api_key),
    };
    auto r = WinHttpClient::Request(L"POST", "https://api.groq.com/openai/v1/audio/transcriptions", body, hdrs, 15000);
    if (r.status_code != 200) {
        err = "Groq Whisper HTTP " + std::to_string(r.status_code);
        return {};
    }
    JsonValue j;
    if (JsonParser::Parse(r.body, j)) {
        return j.GetString("text");
    }
    return {};
}

std::string WasapiAudioTranslator::TranscribeViaGemini(
    const std::vector<uint8_t>& wav_bytes, const AppConfig& cfg, std::string& err) {
    std::string b64 = Base64Encode(wav_bytes);
    std::string model = cfg.gemini_model.empty() ? "gemini-2.5-flash" : cfg.gemini_model;
    std::string url = "https://generativelanguage.googleapis.com/v1beta/models/" + model +
                      ":generateContent?key=" + UrlEncode(cfg.gemini_api_key);
    std::string prompt =
        "Listen to this audio clip. If there is clear human speech, transcribe and translate it directly into natural " +
        cfg.target_lang + ". Output ONLY the final translated subtitle text. If only music/silence/noise, output EMPTY.";

    std::string body =
        "{\"contents\":[{\"parts\":[{\"text\":\"" + JsonEscape(prompt) +
        "\"},{\"inline_data\":{\"mime_type\":\"audio/wav\",\"data\":\"" + b64 + "\"}}]}]}";

    auto r = WinHttpClient::Request(L"POST", url, body, {L"Content-Type: application/json"}, 15000);
    if (r.status_code != 200) {
        err = "Gemini Audio HTTP " + std::to_string(r.status_code);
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
                while (!out.empty() && (out.back() == '\n' || out.back() == '\r' || out.back() == ' ')) out.pop_back();
                if (out == "EMPTY" || out == "empty") return {};
                return out;
            }
        }
    }
    return {};
}

void WasapiAudioTranslator::WorkerLoop() {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool comInit = SUCCEEDED(hr);

    IMMDeviceEnumerator* pEnum = nullptr;
    IMMDevice* pDevice = nullptr;
    IAudioClient* pClient = nullptr;
    IAudioCaptureClient* pCapture = nullptr;
    WAVEFORMATEX* pwfx = nullptr;

    auto cleanup = [&]() {
        if (pClient) {
            pClient->Stop();
            pClient->Release();
        }
        if (pCapture) pCapture->Release();
        if (pwfx) CoTaskMemFree(pwfx);
        if (pDevice) pDevice->Release();
        if (pEnum) pEnum->Release();
        if (comInit) CoUninitialize();
        if (on_lvl_) on_lvl_(0.0f);
        running_.store(false);
    };

    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                reinterpret_cast<void**>(&pEnum)))) {
        if (on_status_) on_status_(L"WASAPI ses aygıtı başlatılamadı.");
        cleanup();
        return;
    }

    if (FAILED(pEnum->GetDefaultAudioEndpoint(eRender, eConsole, &pDevice))) {
        if (on_status_) on_status_(L"Varsayılan hoparlör/kulaklık bulunamadı.");
        cleanup();
        return;
    }

    if (FAILED(pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&pClient))) ||
        FAILED(pClient->GetMixFormat(&pwfx))) {
        if (on_status_) on_status_(L"WASAPI ses akışı açılamadı.");
        cleanup();
        return;
    }

    REFERENCE_TIME hnsRequestedDuration = 10000000;  // 1 second buffer
    if (FAILED(pClient->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, hnsRequestedDuration, 0, pwfx, nullptr)) ||
        FAILED(pClient->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(&pCapture))) ||
        FAILED(pClient->Start())) {
        if (on_status_) on_status_(L"WASAPI Loopback yakalama başlatılamadı.");
        cleanup();
        return;
    }

    bool isFloat = (pwfx->wFormatTag == WAVE_FORMAT_IEEE_FLOAT);
    if (pwfx->wFormatTag == WAVE_FORMAT_EXTENSIBLE && pwfx->cbSize >= 22) {
        auto* ext = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(pwfx);
        isFloat = (IsEqualGUID(ext->SubFormat, kSubformatIeeeFloat) != FALSE);
    }
    int channels = std::max<int>(1, pwfx->nChannels);
    int sampleRate = static_cast<int>(pwfx->nSamplesPerSec);

    if (on_status_) {
        on_status_(L"Canlı sistem sesi dinleniyor (YouTube / Oyun WASAPI Loopback)...");
    }

    std::vector<float> speechBuf;
    bool inSpeech = false;
    double silenceSec = 0.0;
    double speechSec = 0.0;

    while (running_.load()) {
        Sleep(25);
        UINT32 packetLen = 0;
        while (SUCCEEDED(pCapture->GetNextPacketSize(&packetLen)) && packetLen > 0) {
            BYTE* pData = nullptr;
            UINT32 numFrames = 0;
            DWORD flags = 0;
            if (FAILED(pCapture->GetBuffer(&pData, &numFrames, &flags, nullptr, nullptr))) break;

            std::vector<float> mono(numFrames, 0.0f);
            double sumSq = 0.0;
            if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT) && pData) {
                if (isFloat && pwfx->wBitsPerSample == 32) {
                    const float* fp = reinterpret_cast<const float*>(pData);
                    for (UINT32 i = 0; i < numFrames; ++i) {
                        float v = 0.0f;
                        for (int c = 0; c < channels; ++c) v += fp[i * channels + c];
                        v /= channels;
                        mono[i] = v;
                        sumSq += static_cast<double>(v) * v;
                    }
                } else if (pwfx->wBitsPerSample == 16) {
                    const int16_t* ip = reinterpret_cast<const int16_t*>(pData);
                    for (UINT32 i = 0; i < numFrames; ++i) {
                        float v = 0.0f;
                        for (int c = 0; c < channels; ++c) v += ip[i * channels + c] / 32768.0f;
                        v /= channels;
                        mono[i] = v;
                        sumSq += static_cast<double>(v) * v;
                    }
                }
            }
            pCapture->ReleaseBuffer(numFrames);

            double rms = numFrames > 0 ? std::sqrt(sumSq / numFrames) : 0.0;
            if (on_lvl_) on_lvl_(static_cast<float>(std::min(1.0, rms * 8.0)));

            double dur = static_cast<double>(numFrames) / sampleRate;
            if (rms >= cfg_.audio_vad_threshold) {
                inSpeech = true;
                silenceSec = 0.0;
                speechSec += dur;
                speechBuf.insert(speechBuf.end(), mono.begin(), mono.end());
            } else if (inSpeech) {
                silenceSec += dur;
                speechSec += dur;
                speechBuf.insert(speechBuf.end(), mono.begin(), mono.end());
            }

            if (inSpeech && ((silenceSec >= cfg_.audio_silence_sec && speechSec >= 0.7) || speechSec >= cfg_.audio_max_chunk_sec)) {
                auto pcm16k = ResampleLinearTo16k(speechBuf, sampleRate);
                speechBuf.clear();
                inSpeech = false;
                silenceSec = 0.0;
                speechSec = 0.0;

                if (pcm16k.size() >= 8000) {
                    auto t0 = std::chrono::steady_clock::now();
                    auto wav = EncodeWav16kMono(pcm16k);
                    std::string err;

                    if (!cfg_.groq_api_key.empty()) {
                        std::string spoken = TranscribeViaGroq(wav, cfg_, err);
                        if (!spoken.empty()) {
                            auto wSpoken = Utf8ToWide(spoken);
                            auto tr = translator_.Translate(wSpoken);
                            int ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                                          std::chrono::steady_clock::now() - t0)
                                                          .count());
                            if (!tr.translated.empty() && on_sub_) {
                                on_sub_(wSpoken, tr.translated, "Ses:Groq|" + tr.engine_label, ms);
                            }
                        }
                    } else if (!cfg_.gemini_api_key.empty()) {
                        std::string translated = TranscribeViaGemini(wav, cfg_, err);
                        int ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                                      std::chrono::steady_clock::now() - t0)
                                                      .count());
                        if (!translated.empty() && on_sub_) {
                            on_sub_(L"[Canlı Ses]", Utf8ToWide(translated), "Ses:Gemini", ms);
                        }
                    }
                }
            }
        }
    }

    if (on_status_) on_status_(L"Canlı ses çevirisi durduruldu.");
    cleanup();
}

}  // namespace lt
