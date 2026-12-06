#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "config.hpp"
#include "translator.hpp"

namespace lt {

class WasapiAudioTranslator {
public:
    using SubtitleCallback = std::function<void(const std::wstring& orig, const std::wstring& trans, const std::string& meta, int ms)>;
    using LevelCallback = std::function<void(float level01)>;
    using StatusCallback = std::function<void(const std::wstring& status)>;

    WasapiAudioTranslator(TranslatorEngine& translator);
    ~WasapiAudioTranslator();

    bool Start(const AppConfig& cfg, SubtitleCallback on_sub, LevelCallback on_lvl, StatusCallback on_status);
    void Stop();
    bool IsRunning() const { return running_.load(); }

private:
    void WorkerLoop();
    std::string TranscribeViaGroq(const std::vector<uint8_t>& wav_bytes, const AppConfig& cfg, std::string& err);
    std::string TranscribeViaGemini(const std::vector<uint8_t>& wav_bytes, const AppConfig& cfg, std::string& err);
    static std::vector<uint8_t> EncodeWav16kMono(const std::vector<float>& pcm16k);

    TranslatorEngine& translator_;
    AppConfig cfg_;
    SubtitleCallback on_sub_;
    LevelCallback on_lvl_;
    StatusCallback on_status_;
    std::atomic<bool> running_{false};
    std::thread worker_;
};

}  // namespace lt
