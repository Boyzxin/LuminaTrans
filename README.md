# ⚡ LuminaTrans AI v2.0 (Native C++20 / Win32 / WinRT / Direct2D)

Steam oyunları, YouTube ve masaüstü uygulamaları için **saf C++20** ile geliştirilmiş, **sıfır bağımlılıklı**, düşük kaynak tüketen, kurulumlu (**Install / Uninstall**) anlık ekran & fare çevirmeni.

## ✨ Özellikler
- 🎯 **Fare Üstü Akıllı Çeviri (`Alt+M` / `Alt+Q`)**: Farenin tam altındaki metni Windows 11 Native WinRT OCR (~20 ms) ile okur; yalnızca imlecin dokunduğu satırı ve onun paragrafını alır, çevredeki gereksiz HUD/FPS/menü metinlerini okumaz.
- 📐 **1:1 Fiziksel Piksel DPI Uyumlu Bölge Seçimi (`Alt+R` / `Alt+T`)**: PerMonitorV2 manifest sayesinde %125/%150 ölçekli ekranlarda ve çift monitörde sıfır kayma.
- 🎨 **Direct2D & DirectWrite Şeffaf Katman (`WDA_EXCLUDEFROMCAPTURE`)**: Fare yanında şık cam baloncuk veya sabit altyazı barı. Tıklama geçirgen kilit (`Alt+L`) ve ekran yakalamadan otomatik gizlenme.
- 🧠 **Çoklu Çeviri Motoru (WinHTTP)**: API anahtarsız ücretsiz Google çeviri + Gemini AI + OpenAI/Groq/Ollama + DeepL.
- 🎧 **WASAPI Loopback Canlı Ses (`Alt+A`)**: YouTube ve oyun seslerini sanal kablo gerektirmeden yakalar (Groq Whisper veya Gemini Audio).
- 📦 **Gerçek Windows Kurulum & Kaldırma (`LuminaTrans_Setup.exe`)**: Masaüstü kısayolu, Başlat menüsü, Windows açılışında başlatma ve Windows Ayarlar / Denetim Masası'ndan tek tıkla kaldırma (**Uninstall**).

## ⌨️ Kısayollar
| Kısayol | İşlev |
| :--- | :--- |
| **`Alt + M`** | Fare Üstü Akıllı Çeviri (Hover) Aç / Kapat |
| **`Alt + Q`** | Farenin Altındaki Yazıyı ŞİMDİ Çevir |
| **`Alt + R`** | Sabit Bölge Seç (1:1 Fiziksel Piksel) |
| **`Alt + T`** | Sabit Bölge İzlemeyi Başlat / Durdur |
| **`Alt + S`** | Tek Seferlik Alan Seç & Çevir |
| **`Alt + A`** | Canlı Ses Çevirisini Başlat / Durdur |
| **`Alt + L`** | Overlay Tıklama Geçirgen Kilidi Aç / Kapat |
| **`Alt + H`** | Overlay Gizle / Göster |
