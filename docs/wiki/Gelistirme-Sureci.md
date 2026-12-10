# Geliştirme Günlüğü: Ender 3 S1 Ekranı Tersine Mühendislik, USART HMI X2 & `v2.0.0` MUSE Proto

Bu sayfa, Creality Ender 3 S1 yazıcının `TJC4827X243_011_P04` ekranının stok DWIN protokolünden `921600` baud native **USART HMI X2** mimarisine dönüştürülme sürecini ve **`v2.0.0` ESP MUSE Proto + AI Sesli Asistan** evrimini belgeler.

![DWIN vs USART HMI](../../docs/media/dev_journey_before_after.png)

## 1. Stok DWIN Dönemi ve Tespit Edilen Sınırlar
- Stok Creality DWIN yazılımı `115200` baud hızında ikili (`0xAA ... CC 33 C3 3C`) komut seti kabul ediyordu.
- Fiziksel panel `272×480` dikey yönlendirmeye kilitlenmişti; yazıları ve dikdörtgenleri yatay çevirmek için yazılımsal piksel döndürme (`dir` + koordinat dönüşümü) gerekiyordu.
- `0x23 ICON_Show` çağrısında ekran siyah kalıp `0x23 ICON TEST` hatası verdi; tam kare çizim süresi `250–500 ms` bandına çıkıyordu.

## 2. Özel `TJC4827X243_011` USART HMI X2 Geçişi
- Kartın arka yüzündeki MicroSD yuvasına `TJC4827X243_011` (Nextion X2 eşleniği) ile derlenmiş `.tft` atıldığında `Update Successed` mesajıyla ekran native **USART HMI X2** işletim sistemine geçti.
- Doğal çözünürlük doğrudan **480×272 yatay** (rotary encoder sağda) açıldı ve `pic`, `picq`, `xstr`, `fill`, `draw`, `cir`, `cirs`, `line`, `dim` komutları donanım hızlandırmalı çalışmaya başladı.

## 3. Çoklu-Baud Otomatik El Sıkışma (`9600 → 921600`)
- Yeni derlenen `.tft` dosyaları varsayılan olarak `9600` baud ile başlar.
- `tjcInit()` açılışta `921600 → 256000 → 115200 → 9600 → 57600 → 38400` sırasıyla tarayıp `"comok ... TJC4827X243_011N"` yanıtı aldıktan sonra hızı `921600` baud'a yükseltir (`3–20 ms` kare çizimi).

## 4. `24,1 MB → 513 KB` UTF-8 Font Optimizasyonu
- Tüm Unicode karakter kümesi (`56.338` karakter) seçildiğinde `24,1 MB` oluşan dosya ekran flash'ına sığmadı.
- Yalnızca ilk 3 blok (`01` ASCII + `02` Latin-1 + `03` Latin Genişletilmiş-A = **`384` karakter**, `utf-8`) seçilerek final `deskhub.tft` **`513 KB`** boyutuna indirildi.

![Font 384 Karakter Seçimi](../../docs/media/usart_hmi_fonts_guide.png)

## 5. `v2.0.0` ESP MUSE Proto v1.5, AI Asistan & Ekosistem Evrimi
1. **MUSE Proto Entegrasyonu & Donanım Doğrulama (`muse_proto_hwtest`):** `ESP32-WROVER` üzerinde `UART2 (GPIO 36/4)`, `Encoder (18/19/32)`, `MAX98357A (5/25/26, EN=21, GAIN=23)`, `MEMS Mic (35)` ve harici `WS2812B (GPIO 27)` uçtan uca doğrulandı.
2. **Pre-Volume Stereo dBFS VU Metre & Otomatik WLED:** Hoparlör kazancından bağımsız gerçek zamanlı RMS dBFS hesabı + ortadan-dışa stereo VU dağılımı eklendi. Radyo açılınca WLED otomatik VU moduna geçer, kapatılınca Web UI'daki son efekti geri yükler.
3. **AI Bas-Konuş (OpenAI + Gemini `ListModels` + TTS):** Sabit model adı 404 riskine karşı `v1beta/models` üzerinden aktif Flash & TTS modelleri (`gemini-flash-lite-latest`, `gemini-flash-tts`) dinamik keşfedilir; OpenAI + Gemini seçenekleri hem ekranda yazılı özet hem I2S sesli cevap verir. `ai_assistant.cpp` doğrudan cihaz menü ve aksiyonlarını tetikleyebilir.
4. **Harici Butonlar, Radyo Brifingi & Konuşan Saat:** `ext_buttons.cpp` (`VOL+`, `VOL−`, global `AI PTT`), `%20 → %100` `120 sn` fade-in radyo alarmları, alarm kapanışında `%70` sesli günlük brifing, saat başı sesli anons ve TJC parlaklık (`dim=`) eklendi.
5. **Çoklu Wi-Fi (`6` Ağ), Mobil Uygulama (`mobile/`) & 3D Buton Kaidesi (`enclosure/button_pod/`):** RSSI sıralı otomatik Wi-Fi geçişi, Expo SDK 58 iOS/Android sesli komut uygulaması (`XMLHttpRequest` multipart ses yükleme) ve `6×6×3.1 mm` SMD switchli **Tasarım A** kasa üstü buton kaidesi tamamlandı.
