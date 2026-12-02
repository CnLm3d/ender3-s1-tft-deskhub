# Ender 3 S1 TFT DeskHub (`v1.0.0`) — ESP32 Bilgi İstasyonu, MP3 İnternet Radyosu & WLED

<p align="center">
  <img src="https://img.shields.io/badge/Platform-ESP32%20DevKit%20(Arduino)-00979D?style=for-the-badge&logo=espressif" alt="ESP32">
  <img src="https://img.shields.io/badge/Ekran-Ender%203%20S1%20TJC4827X243__011N-3893FF?style=for-the-badge" alt="TJC4827X243_011N">
  <img src="https://img.shields.io/badge/UART-921600%20Baud%20USART%20HMI%20X2-2DD264?style=for-the-badge" alt="921600 Baud">
  <img src="https://img.shields.io/badge/Radyo-PCM5102A%20I2S%20MP3-1DB954?style=for-the-badge" alt="PCM5102A Radio">
  <img src="https://img.shields.io/badge/LED-WS2812B%20(1--60)%20%2B%2016%20WLED-FFA400?style=for-the-badge" alt="WS2812B WLED">
  <img src="https://img.shields.io/badge/OTA-Wi--Fi%20%26%20GitHub%20OTA%20v1.0.0-A870FF?style=for-the-badge" alt="OTA">
</p>

Creality **Ender 3 S1** yazıcılardan çıkan **4.3" `480×272` (`TJC4827X243_011N` / `P04`)** rotary encoder'lı ekran modülünü, stok DWIN kısıtlarını aşarak **özel `USART HMI X2` (.tft) + `921600` baud UART** üzerinden **ESP32** ile tam zamanlı masaüstü bilgi istasyonuna, **PCM5102A I2S MP3 İnternet Radyosuna** ve **WS2812B WLED Ambilight** kontrolcüsüne dönüştüren eksiksiz açık kaynak proje.

> 🌐 **[İnteraktif Wiki, Adım Adım Devre Kurulum Animasyonu & Tek Tıkla USB Web Flasher → `cnlm3d.github.io/ender3-s1-tft-deskhub`](https://cnlm3d.github.io/ender3-s1-tft-deskhub/)**
> Chrome veya Microsoft Edge üzerinden derleme yapmadan doğrudan USB kablosuyla ESP32 yazılımını yükleyebilir, etkileşimli kablo şemasını adım adım izleyebilirsiniz.

---

## Canlı Animasyonlar (480×272 Gerçek Varlıklar)

| Yaprak Saat (8-Adımlı Mekanik Katlanma) | Mario Saat (12-Kare Zıplama & Altın) | Tetris Saat (Parlak 3B Tetromino Düşüşü) |
|:---:|:---:|:---:|
| ![Yaprak Saat Animasyonu](docs/media/anim_flip_clock.gif) | ![Mario Saat Animasyonu](docs/media/anim_mario_clock.gif) | ![Tetris Saat Animasyonu](docs/media/anim_tetris_clock.gif) |

---

## Öne Çıkan Özellikler

### 1. 5 Farklı Saat Teması (Stüdyo PNG + Donanım Hızlandırmalı Çizim)
1. **Yaprak Saat (Flip Clock):** 8 adımlı mekanik katlanma ve orta menteşe parlaması (`animateFlipCardTjc`), sayfa açılışında 350 ms sonra otomatik önizleme, 60 sn dikey bar, Türkçe tarih + sıcaklık alt şeridi.
2. **Nixie Tüp (IN-18):** Gerçekçi cam tüp fotoğraf/PNG varlıkları (`14..24`), sıcak neon parıltı ve çift nokta göstergesi.
3. **Dijital 7-Segment LED:** Saniye rakamlı yüksek kontrastlı camgöbeği LED (Aydınlık modda klasik Casio-LCD görünümü).
4. **Mario Saat:** Orijinal oranlı `62×62` `?` blokları ve arka plan (`00..13`); dakika değişiminde 12 kare parabolik zıplama, kutu vuruşu ve zıplayan altın animasyonu.
5. **Tetris Saat:** Her değişen haneyi `18×18` parlak 3B Tetromino bloklarını yukarıdan düşürerek oluşturan sahne (`25..31`) ve sağda canlı `SONRAKI` parça kutusu.

![5 Saat Teması](docs/media/clock_themes_all.png)

### 2. Bilgi, Medya ve Akıllı Kontrol Sayfaları
- **Hava Durumu (Open-Meteo):** Güncel sıcaklık, durum, hissedilen, nem (`%`), rüzgar (`km/s`), anti-aliased hava ikonları (`32..39`) ve 4 günlük özet; tıkla → **24 saatlik saatlik tahmin grafiği**.
- **Piyasa (TCMB & Altın):** `USD/TRY`, `EUR/TRY`, `GBP/TRY`, `Gram Altın` (24 Ayar) ve `Ons Altın` (`XAU/USD`) otomatik/manuel satır vurgusu ve `%` değişim rozetleri.
- **Dünya Saatleri:** Ayarlanabilir 4 şehir için canlı saat, gündüz/gece göstergesi ve `Bugün / Yarın / Dün • UTC+...`.
- **3 Bağımsız Alarm:** `Her Gün / Hafta İçi / Hafta Sonu`, dahili buzzer veya I2S melodi, ekranda yanıp sönen `DURDUR` / `5 DK ERTELE`.
- **Google Haberler TR RSS:** 5 kategori (`Gündem, Teknoloji, Ekonomi, Bilim, Spor`), otomatik kaydırma.
- **İnternet Radyosu (`PCM5102A` I2S + `libhelix` MP3):** 8 varsayılan + Web UI'dan **16 kanala kadar** özel MP3/ICY akışı, canlı 16 segment stereo VU metre, encoder ses ayarı.
- **Sistem Ayarları, Gece Modu & OTA:** Wi-Fi Portalı, Aydınlık/Karanlık tema, akıllı `15 dk + 45/45 sn` oto döngü, `0°/180°` yön çevirme ve cihaz içi **GitHub HTTPS OTA** güncellemesi.

![Tüm Sayfalar](docs/media/pages_showcase.png)

---

## Geliştirme Süreci: Stok Creality DWIN → `921600` Baud USART HMI X2

Bu projenin arkasındaki tüm mühendislik ve tersine mühendislik yolculuğu:

![DWIN vs USART HMI Dönüşümü](docs/media/dev_journey_before_after.png)

1. **Stok Creality DWIN Sınırı:** Orijinal ekran `115200` baud DWIN ikili protokolü (`0xAA ... CC 33 C3 3C`) çalıştırıyordu; donanım `272×480` dikey yön kilitliydi ve canlı yetenek taramasında `0x23 ICON_Show` ile yerel yüksek çözünürlüklü fontlar reddediliyordu. Yalnızca yazılımsal piksel döndürme ve küçük bit-harita fontlarıyla çerçeve çizimi ~250–500 ms sürüyordu.
2. **Özgürlük — `TJC4827X243_011` USART HMI X2 Geçişi:** Ekranın arka yüzündeki MicroSD yuvası üzerinden temiz bir Nextion/TJC `TJC4827X243_011` X2 `.tft` yazılımı yüklendiğinde ekran doğal `480×272` yatay moda ve `FF FF FF` sonlandırıcılı donanım hızlandırmalı komut setine geçti (`cls`, `fill`, `draw`, `pic`, `picq`, `xstr`).
3. **Otomatik Çoklu-Baud El Sıkışma (`9600 → 921600`):** Yeni `.tft` ilk açılışta `9600` baud başlasa bile ESP32 sürücüsü ([`tjc_display.cpp`](src/tjc_display.cpp)) açılışta `{921600, 256000, 115200, 9600, 57600, 38400}` hızlarını tarayıp ekranı tespit eder ve tek adımda **`baud=921600`** hızına çıkarır (`[TJC] init handshake=OK baud=921600 model='TJC4827X243_011N'`). Kare çizim süresi **`98 ms` → `3–20 ms`** seviyesine düşmüştür.
4. **40 Stüdyo PNG + `24,1 MB → 513 KB` UTF-8 Font Optimizasyonu:**
   - [`tools/gen_tjc_assets.py`](tools/gen_tjc_assets.py) betiği ile Mario, IN-18 Nixie, 3B Tetris ve anti-aliased hava durumu simgeleri (`00..39`) üretildi.
   - İlk font denemesinde tüm Unicode aralığı (`56.338` karakter) seçildiği için `.tft` dosyası **`24,1 MB`** olmuş ve ekranın 8 MB flash'ında `files is too large` hatası vermiştir.
   - `字库制作工具` üzerinde yalnızca ilk 3 Latin/Türkçe bloğu (**`01` + `02` + `03` = `384` karakter**, `utf-8`) seçilerek 4 font toplamda ~22 KB'a indirildi ve final `deskhub.tft` **`513 KB`** olarak sorunsuz yüklendi.

![UTF-8 384 Karakter Font Seçimi](docs/media/usart_hmi_fonts_guide.png)

5. **Canlı Saha Testi Düzeltmeleri (`f299da4`):** Gerçek cihaz testinden sonra Yaprak Saat 8 adımlı gerçekçi mekanik katlanma animasyonu, Hava Durumu 4-satır taşma önleyici kart düzeni ve `Alarm / Haber / Radyo` sayfaları için **Tek Tıkla Kontrol Aç (`AKTİF`) + Basılı Tut & Sola Çevir (`PRESS_CCW`) ile Çık** ergonomisi eklendi.

> Detaylı teknik notlar ve adım adım geliştirme günlüğü için: [Geliştirme Günlüğü Wiki](docs/wiki/Gelistirme-Sureci.md)

---

## Donanım ve 10-Pin IDC Bağlantı Haritası

Ender 3 S1 ekranının arka yüzündeki standart **2×5 10-Pin IDC** soketi ekranı, rotary encoder'ı ve buzzer'ı tek kabloda toplar:

![PCB Arka Yüz ve Pinout](docs/media/pcb_back_pinout.png)

### Zorunlu Bağlantılar (Ekran + Rotary Encoder + Buzzer)

| Ekran 10-Pin IDC | İşlev | ESP32 DevKit Pini | Not |
|:---:|:---|:---:|:---|
| **`VCC`** | Ana Besleme | **`VIN` / `5V`** | Ekran regülatörü `5–12V` destekler |
| **`GND`** | Ortak Toprak | **`GND`** | ESP32 ve tüm modüllerle ortak şase |
| **`TX`** | Ekran UART Çıkışı | **`GPIO 16` (`RX2`)** | Çapraz bağlantı (`921600` baud) |
| **`RX`** | Ekran UART Girişi | **`GPIO 17` (`TX2`)** | Çapraz bağlantı (`3.3V TTL`) |
| **`A`** | Rotary Encoder A | **`GPIO 18`** | `IRAM_ATTR` quadrature kesme |
| **`B`** | Rotary Encoder B | **`GPIO 19`** | `IRAM_ATTR` quadrature kesme |
| **`ENT`** | Encoder Buton | **`GPIO 23`** | `CLICK` / `2x` / `PRESS+CCW` / `LONG` |
| **`BEEP`** | Dahili Buzzer | **`GPIO 27`** | Tuş sesi + alarm tonu |

### Opsiyonel Modüller (İnternet Radyosu & Ambilight LED)

| Modül | Pin / Bağlantı | ESP32 DevKit Pini | Açıklama |
|:---|:---|:---:|:---|
| **PCM5102A DAC** | `BCK` / `LCK` / `DIN` | `GPIO 26` / `GPIO 25` / `GPIO 22` | `XSMT → 3.3V`, kulaklık/hoparlör MP3 çıkışı |
| **WS2812B LED** | `DIN` (`330Ω` önerilir) | **`GPIO 4`** | 1–60 LED (`+5V` / `GND`), 16 WLED efekti |

![Sistem Bağlantı Şeması](docs/media/wiring_diagram.png)

---

## Rotary Encoder Kontrol Kılavuzu

| Bulunulan Ekran | Çevirme (`CW / CCW`) | Tek Tık (`CLICK`) | Çift Tık (`2x`) | Basılı Tut + Sola (`PRESS_CCW`) | Uzun Bas (`LONG`) |
|:---|:---|:---|:---|:---|:---|
| **Saat / Hava / Piyasa / Dünya** | Doğrudan Sayfa Değiş | Saat: Tema Değiş • Hava: 24s Grafik • Piyasa: Yenile | Saat: Gece Modu • Piyasa: Satır Vurgu | — | **Ana Menü** |
| **Alarm / Haber / Radyo** *(Pasif)* | Doğrudan Sayfa Değiş | **Sayfa Kontrolünü Aç (`AKTİF`)** | — | — | **Ana Menü** |
| **Alarmlar** *(`AKTİF`)* | Alarm Seç (`1..3`) | Aç / Kapa (`AÇIK` / `KAPALI`) | Alarm Saati Düzenle | **Kontrolden Çık** *(pasif moda dön)* | Ana Menü |
| **Haberler** *(`AKTİF`)* | Haberler Arası Gez | Kategori Değiştir | Yenile | **Kontrolden Çık** | Ana Menü |
| **İnternet Radyosu** *(`AKTİF`)* | Kanal Seç / Ses Ayarla | Çal / Durdur *(veya Ses Modundan Çık)* | **Ses Modunu Aç/Kapat** | **Kontrolden Çık** | Ana Menü |
| **Ana Menü / Ayarlar** | İmleç Hareketi | Seç / Değiştir | Menü: Hızlı Tema • Ayar: Saat | — | Saat / Menü |

> 💡 **İlk Kurulum / Wi-Fi Sıfırlama:** Cihaz açılırken **Encoder butonuna** veya ESP32 üzerindeki **BOOT (`GPIO 0`)** tuşuna ~1.5 sn basılı tutun → `ESP32-DeskHub` Wi-Fi kurulum portalı açılır (`192.168.4.1`).

---

## Hızlı Kurulum (2 Adım)

### Adım 1 — ESP32 Firmware Yükleme (Önerilen: Tarayıcıdan Tek Tık)
1. **[USB Web Flasher & Wiki](https://cnlm3d.github.io/ender3-s1-tft-deskhub/#flasher)** sayfasını **Chrome** veya **Edge** ile açın.
2. ESP32'yi USB kablosuyla bağlayın → **"USB ile Tarayıcıdan Yükle"** butonuna tıklayın (`*_FULL_USB_0x0.bin` `0x0` adresinden Bootloader + Partition + Uygulama olarak yazılır).
3. İsterseniz [Releases v1.0.0](https://github.com/CnLm3d/ender3-s1-tft-deskhub/releases/tag/v1.0.0) içinden `.bin` dosyalarını indirip `esptool` veya Web UI OTA (`/api/ota`) ile de yükleyebilirsiniz.

### Adım 2 — Ekran `.tft` Yazılımını Yükleme (Sadece 1 Kez — 10 Saniye!)
1. **En Hızlı Yol (Derleme Gerektirmez):** Doğrudan [`tjc_hmi/deskhub.tft`](tjc_hmi/deskhub.tft) dosyasını (veya [Releases v1.0.0](https://github.com/CnLm3d/ender3-s1-tft-deskhub/releases/tag/v1.0.0) içinden `deskhub.tft` — `513 KB`) indirin.
2. Boş **FAT32 microSD** kartın ana dizinine `deskhub.tft` dosyasını kopyalayın (kartta başka `.tft` olmasın) ve ekranın arka yuvasına takıp güç verin.
3. Ekranda **`Update Successed`** yazısı çıkınca gücü kesin, **SD kartı çıkarın** ve tekrar açın.

> 🛠️ **Özelleştirmek İsteyenler İçin:** [Releases v1.0.0](https://github.com/CnLm3d/ender3-s1-tft-deskhub/releases/tag/v1.0.0) içindeki **`USARTHMIsetup_1.68.3.zip`** kurulum paketini indirip repodaki [`tjc_hmi/deskhub.HMI`](tjc_hmi/deskhub.HMI) projesini düzenleyebilirsiniz ([Detaylı Rehber](docs/wiki/USART-HMI-TFT-Derleme.md)).

---

## 3D Baskı Masaüstü Kasa (`enclosure/`)

Ender 3 S1 `4.3"` ekranını + ESP32 DevKit kartını şık, panjur havalandırmalı bir masaüstü istasyonuna dönüştüren 3 parçalı STL seti:

![3D Baskı Kasa Önizleme](docs/media/enclosure_preview.png)

| Dosya | Parça | Boyut (`X × Y × Z`) | Önerilen Baskı |
|:---|:---|:---:|:---|
| [`enclosure/ender3_s1_tft_case.stl`](enclosure/ender3_s1_tft_case.stl) | Ana Gövde | `157.5 × 91.5 × 60.0 mm` | PLA / PETG, `0.2 mm`, `%15–20` |
| [`enclosure/ender3_s1_tft_case_lid.stl`](enclosure/ender3_s1_tft_case_lid.stl) | Arka Kapak | `152.5 × 85.5 × 2.4 mm` | Düz yatırarak, `0.2 mm` |
| [`enclosure/ender3_s1_tft_base.stl`](enclosure/ender3_s1_tft_base.stl) | Masaüstü Taban | `139.5 × 17.4 × 57.0 mm` | `0.2 mm`, `%20` dolgu |

- **Toplam Kasa + Taban Boyutu:** `157.5 × 108 × 60 mm` • **Paket İndir:** [Releases v1.0.0 (`ender3_s1_deskhub_enclosure_stl_v1.0.0.zip`)](https://github.com/CnLm3d/ender3-s1-tft-deskhub/releases/tag/v1.0.0) • [Kasa Detayları](enclosure/README.md)

---

## Web Kontrol Paneli (`http://deskhub.local`)

ESP32 Wi-Fi ağına bağlandıktan sonra aynı ağdaki bilgisayar/telefondan **`http://deskhub.local`** (veya **Ayarlar** menüsündeki yerel IP) üzerinden açılır:
- **Radyo:** Canlı şarkı takibi, ses kontrolü, 16 özel MP3 kanalı ekleme/silme
- **WS2812B LED:** `1–60` LED, 16 WLED efekti, hız/parlaklık, pin seçimi (`GPIO 4` / `GPIO 1`)
- **Sistem:** 5 saat teması, 81 il & koordinat seçimi, 3 alarm, 4 dünya şehri, oto döngü, ekran döndürme, tarayıcıdan `.bin` OTA ve GitHub güncelleme denetimi.

---

## PlatformIO ile Kaynak Koddan Derleme

```bash
git clone https://github.com/CnLm3d/ender3-s1-tft-deskhub.git
cd ender3-s1-tft-deskhub
pio run -e esp32dev_ender3s1
pio run -e esp32dev_ender3s1 -t upload
```

<details>
<summary>Sistem Mimarisi & Dosya Yapısı (Tıklayıp Genişlet)</summary>

```mermaid
flowchart LR
    subgraph Core0["ESP32 Core 0 (Ağ & Ses)"]
        NET["net_services.cpp<br/>Open-Meteo • TCMB XML • Google RSS • GitHub OTA"]
        RAD["audio_radio.cpp<br/>ICY/MP3 Stream + libhelix Decode + I2S DAC"]
    end
    subgraph Core1["ESP32 Core 1 (Arayüz, UART & Donanım)"]
        ENC["encoder_input.cpp<br/>IRAM ISR A/B + Click/2x/Press+CCW/Long + Buzzer"]
        UI["ui_tjc.cpp<br/>5 Saat Teması + Bilgi/Medya Kartları + AKTİF Mod"]
        TJC["tjc_display.cpp<br/>Multi-Baud 9600->921600 + USART HMI X2 ASCII + pic/picq/xstr"]
        WEB["web_ui.cpp + storage_portal.cpp<br/>deskhub.local Web UI • Wi-Fi Portal • NVS"]
        LED["led_strip.cpp<br/>RMT 1-60 WS2812B + 16 WLED Efekti"]
    end
    NET --> UI
    RAD --> UI
    ENC --> UI
    UI --> TJC -->|"UART2 921600 Baud"| SCR["Ender 3 S1 TJC4827X243_011N (480x272)"]
```

- [`src/tjc_display.cpp`](src/tjc_display.cpp) — Çoklu-baud otomatik anlaşmalı USART HMI X2 sürücüsü (`9600 → 921600`)
- [`src/ui_tjc.cpp`](src/ui_tjc.cpp) — 5 saat teması, 8-adımlı flip animasyonu, 12-kare Mario, Tetris ve sayfalar
- [`src/encoder_input.cpp`](src/encoder_input.cpp) — Quadrature kesme + `CLICK / DOUBLE_CLICK / LONG_PRESS / PRESS_CCW / PRESS_CW`
- [`tools/gen_tjc_assets.py`](tools/gen_tjc_assets.py) — 40 stüdyo PNG varlığı (`tjc_hmi/pics/00..39`) üreticisi
- [`tjc_hmi/deskhub.tft`](tjc_hmi/deskhub.tft) — SD kartla tek seferlik yüklemeye hazır `513 KB` ekran yazılımı
- [`tjc_hmi/deskhub.HMI`](tjc_hmi/deskhub.HMI) — Derlemeye hazır USART HMI proje dosyası + [`tjc_hmi/fonts/`](tjc_hmi/fonts)
- [`enclosure/`](enclosure) — 3 parçalı masaüstü 3D baskı STL dosyaları + [`tools/gen_enclosure_preview.py`](tools/gen_enclosure_preview.py)

</details>

---

## Lisans
Bu proje [MIT Lisansı](LICENSE) altında paylaşılmaktadır — **2026 CnLm3d**.
