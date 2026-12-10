# Donanım Bağlantısı, Pinout ve Kontrol Kılavuzu (`v2.0.0`)

## 1. Önerilen Donanım: RaspiAudio ESP MUSE Proto v1.5 (`muse_proto_ender3s1`)

`v2.0.0` sürümünden itibaren varsayılan hedef **ESP MUSE Proto v1.5 (`ESP32-WROVER + PSRAM`)** kartıdır. Amfi (`MAX98357A`), hoparlör çıkışı, I2S MEMS mikrofon, NeoPixel ve LiPo pil ölçümü kart üzerinde gömülü olduğu için harici ses modülü gerekmez.

![MUSE Proto v1.5 Pinout](../../docs/media/muse_proto_v15_pinout.png)

| Ekran / Modül | İşlev | ESP MUSE Proto Pini | Not |
|:---|:---|:---:|:---|
| **10-Pin IDC `VCC` / `GND`** | Güç & Ortak Şase | `5V / VBUS` & `GND` | Ortak toprak tüm çevresel modüllerle birleşmelidir |
| **10-Pin IDC `TX` → Kart `RX`** | Ekran UART Çıkışı | **`GPIO 36`** (`RX2` input) | `921600` baud USART HMI X2 |
| **10-Pin IDC `RX` ← Kart `TX`** | Ekran UART Girişi | **`GPIO 4`** (`TX2`) | Çapraz bağlantı |
| **10-Pin IDC `A` / `B` / `ENT`** | Rotary Encoder | **`GPIO 18`** / **`GPIO 19`** / **`GPIO 32`** | `TJC_ENCODER_REVERSE=0` |
| **Harici `WS2812B` LED** | `DIN` (`VLED → 5V`) | **`GPIO 27`** *(Web UI'dan ayarlanır)* | `330Ω` veri direnci önerilir (dahili NeoPixel: `GPIO 22`) |
| **Harici `VOL+` / `VOL−` / `AI PTT`** | Fiziksel Butonlar | **`GPIO 14`** / **`GPIO 13`** / **`GPIO 0`** | Aktif `LOW` (`INPUT_PULLUP`), diğer uç `GND` |
| **Kart İçi Sabit Pinler** | I2S Amp / Mic / Bat | `5, 25, 26, 21, 23` / `35` / `33` | Hazır gömülü, harici pin bağlanmaz |

![MUSE Proto WLED Şeması](../../docs/media/muse_proto_v15_wled.png)

---

## 2. Klasik Donanım: ESP32 DevKit + PCM5102A (`esp32dev_ender3s1`)

![PCB Pinout](../../docs/media/pcb_back_pinout.png)

### 10-Pin IDC Soket Detayı (Ender 3 S1 Ekran Arka Yüz)

Sokete arkadan, çentik yukarı bakacak şekilde bakıldığında 2 sıra × 5 pin:

| Üst Sıra | Sağdan Sola / Sıra | Alt Sıra |
|:---:|:---|:---:|
| `GND` → ESP32 `GND` | Pin 1–2 | `VCC` → ESP32 `VIN / 5V` |
| `B` → ESP32 `GPIO 19` | Pin 3–4 | `A` → ESP32 `GPIO 18` |
| `ENT` → ESP32 `GPIO 23` | Pin 5–6 | `BEEP` → ESP32 `GPIO 27` |
| `RX` → ESP32 `GPIO 17 (TX2)` | Pin 7–8 | `TX` → ESP32 `GPIO 16 (RX2)` |
| `NC` (Boş) | Pin 9–10 | `NC` (Boş) |

### Opsiyonel Modüller (ESP32 DevKit)
- **PCM5102A I2S DAC:** `BCK → GPIO 26`, `LCK → GPIO 25`, `DIN → GPIO 22`, `XSMT → 3.3V`
- **WS2812B LED Şeridi:** `DIN → GPIO 4` (`330Ω` direnç + `5V/GND`)

![Bağlantı Şeması](../../docs/media/wiring_diagram.png)

## Sorun Giderme
- **Ekranda sadece siyah/beyaz arka plan veya çizim yoksa:** `TX/RX` kablolarının çapraz olduğunu (`MUSE Proto`: ekran TX=`GPIO 36`, ekran RX=`GPIO 4`; `DevKit`: `GPIO 16/17`) ve ekranın `.tft` ile güncellendiğini doğrulayın.
- **Döner düğme ters yöne gidiyorsa:** `include/config.h` içindeki `TJC_ENCODER_REVERSE` değerini (`0` / `1`) değiştirin veya `muse_proto_ender3s1` derleme bayrağını kullanın.
- **Türkçe karakterler `?` görünüyorsa:** `.tft` derlenirken proje kodlaması `utf-8` ve fontlarda `01+02+03` (`384` karakter) seçili olmalıdır.
- **4 bacaklı `6×6×3.1 mm` harici switch kısa devre yapıyorsa:** Aynı eksendeki iki bacak içeriden köprülüdür; her switchte mutlaka **çapraz iki bacak** (`Ön-Sol → GND`, `Arka-Sağ → GPIO`) kullanın.
