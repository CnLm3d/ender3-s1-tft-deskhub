# Ender 3 S1 TFT DeskHub (`v2.0.1`) — ESP MUSE Proto & ESP32 AI Bilgi İstasyonu, MP3 Radyo, WLED & Mobil Uygulama

<p align="center">
  <img src="https://img.shields.io/badge/Amiral%20Gemisi-ESP%20MUSE%20Proto%20v1.5%20(PSRAM)-00C2D1?style=for-the-badge&logo=espressif" alt="ESP MUSE Proto v1.5">
  <img src="https://img.shields.io/badge/Klasik%20Hedef-ESP32%20DevKit%20%2B%20PCM5102A-00979D?style=for-the-badge" alt="ESP32 DevKit">
  <img src="https://img.shields.io/badge/AI%20Sesli%20Asistan-OpenAI%20%2B%20Gemini%20TTS-8B5CF6?style=for-the-badge" alt="AI Assistant">
  <img src="https://img.shields.io/badge/Mobil%20Uygulama-Expo%20iOS%20%26%20Android-2563EB?style=for-the-badge" alt="Expo Mobile App">
  <img src="https://img.shields.io/badge/UART-921600%20Baud%20USART%20HMI%20X2-2DD264?style=for-the-badge" alt="921600 Baud">
  <img src="https://img.shields.io/badge/Release-v2.0.1%20OTA%20%26%20WebFlasher-FFA400?style=for-the-badge" alt="v2.0.1">
</p>

Creality **Ender 3 S1** yazıcılardan çıkan **4.3" `480×272` (`TJC4827X243_011N` / `P04`)** rotary encoder'lı ekran modülünü, stok DWIN kısıtlarını aşarak **özel `USART HMI X2` (`.tft`) + `921600` baud UART** üzerinden **RaspiAudio ESP MUSE Proto v1.5** (veya klasik **ESP32 DevKit + PCM5102A**) ile **Sesli Yapay Zeka Asistanına**, **MP3 İnternet Radyosuna**, **Doğal Stereo VU Metreli WLED Ambilight** kontrolcüsüne ve **iOS/Android Yerel Ağ Uygulamasına** dönüştüren eksiksiz açık kaynak proje.

> 🌐 **[İnteraktif `v2.0.1` Wiki, Adım Adım Devre Kurulumu & Tek Tıkla USB Web Flasher → `cnlm3d.github.io/ender3-s1-tft-deskhub`](https://cnlm3d.github.io/ender3-s1-tft-deskhub/)**
> Chrome veya Microsoft Edge üzerinden derleme yapmadan doğrudan USB kablosuyla hem **ESP MUSE Proto v1.5** hem de **ESP32 DevKit** yazılımını yükleyebilir, kablo şemasını adım adım inceleyebilirsiniz.

---

## `v2.0.1` Yenilikleri — ESP MUSE Proto v1.5 Amiral Gemisi

`v2.0.x` sürümüyle birlikte **RaspiAudio ESP MUSE Proto v1.5** (`ESP32-WROVER + PSRAM`, dahili `MAX98357A` amfi/hoparlör, dahili I2S MEMS mikrofon, NeoPixel + LiPo pil ölçümü) projenin **varsayılan ana donanım platformu** (`muse_proto_ender3s1`) haline getirildi:

| Yenilik | Özet Yetenek |
|:---|:---|
| 🎙️ **AI Bas-Konuş & Sesli Yanıt (OpenAI + Gemini)** | Dahili mikrofondan veya iOS/Android uygulamadan bas-konuş sesli soru; **Gemini `ListModels` otomatik model keşfi** + **OpenAI GPT/TTS** veya **Gemini Flash + Flash-TTS** ile hem ekranda yazılı özet hem hoparlörden sesli yanıt. Cihaz komutlarıyla radyo, alarm, LED ve saat teması sesle kontrol edilir. |
| 🎚️ **Gerçek Pre-Volume dBFS Stereo VU & Otomatik WLED** | Ses düzeyi %5'te de olsa hoparlör sesinden bağımsız **RMS dBFS** dinamikleriyle ortadan-dışa (`center-out`) stereo VU metre. Radyo çalarken WLED otomatik VU moda geçer, radyo durunca Web UI'da seçili efekti geri yükler. |
| ⏰ **Radyolu Fade-In Alarm, Brifing & Konuşan Saat** | Her alarm için özel zil veya seçili **radyo kanalı (`%20 → %100` `120 sn` yumuşak artış)**. Alarm durdurulduğunda **`%70` sesle karşılama + hava/piyasa/haber günlük brifingi**. Saat başında sade bildirim (*"Saat 15."*, `tam` kelimesiz) + `MAX98357A` DMA boşaltmalı sessiz kapatma (bildirim sonrası hışırtısız). |
| 📱 **iOS & Android Mobil Uygulama (`mobile/`)** | Expo SDK 58 (React Native TypeScript) yerel ağ uygulaması: canlı durum paneli, radyo & 16 kanal yönetimi, telefondan sesli bas-konuş AI komutu (`POST /api/ai/audio`), WLED efektleri, alarm, parlaklık ve Wi-Fi yönetimi. |
| 📡 **Çoklu Wi-Fi Hafızası (`6` Ağ) & `15 sn` Çevrimdışı Uyarı** | NVS çoklu ağ okuma düzeltildi (`6` ağa kadar kalıcı hatırlama, RSSI öncelikli bağlanma). Ağa bağlanamazsa `15 sn` geri sayımlı uyarı ekranı açılır — düğmeye basarak Wi-Fi ayarlarına geçilebilir, süre bitince çevrimdışı menüler açılır. |
| 🎛️ **3 Harici Fiziksel Buton & 3D Buton Kaidesi** | Aktif-LOW **`VOL+` (`GPIO 14`)**, **`VOL−` (`GPIO 13`)** ve global **`AI Bas-Konuş` (`GPIO 0`)**; alarm çalarken **AI kısa bas = `5 dk Ertele`, uzun bas (`~0.9 sn`) = `Durdur + Brifing`** + [`enclosure/button_pod/`](enclosure/button_pod/README.md) **Tasarım A** STL seti. |
| 💡 **Ekran Parlaklık Ayarı & Donanım Testi** | TJC ekran arka ışığı (`dim=`) Web UI ve mobilden ayarlanır; saf donanım doğrulama için ayrı `muse_proto_hwtest` PlatformIO hedefi içerir. |

---

## Donanım ve Bağlantı Haritaları

### 1. Önerilen Platform: RaspiAudio ESP MUSE Proto v1.5 (`muse_proto_ender3s1`)

`ESP MUSE Proto` kartında **I2S amfi (`MAX98357A`)**, **I2S mikrofon**, **NeoPixel (`GPIO 22`)** ve **pil ölçümü (`GPIO 33`)** kart üzerinde hazır gelir. Ender 3 S1 ekranına, harici WLED şeridine ve fiziksel butonlara yalnızca şu kablolar bağlanır:

| Pin / İşlev | ESP MUSE Proto Pini | Karşı Taraf / Not |
|:---|:---:|:---|
| **Ekran Güç (`VCC` / `GND`)** | `5V / VBUS` *(veya 12V→5V reg.)* & `GND` | Ender 3 S1 `VCC`: `5V` veya **`12V`** *(önerilen: `12V` ekran + `5V` regülatör; ortak `GND` şart)* |
| **Ekran UART TX (`Ekran RX`)** | **`GPIO 4`** (`TX2`) | 10-Pin IDC `RX` pini (`921600` baud çapraz bağlantı) |
| **Ekran UART RX (`Ekran TX`)** | **`GPIO 36`** (`RX2` — input-only) | 10-Pin IDC `TX` pini |
| **Rotary Encoder `A` / `B`** | **`GPIO 18`** / **`GPIO 19`** | 10-Pin IDC `A` & `B` pinleri (`TJC_ENCODER_REVERSE=0`) |
| **Rotary Encoder Buton (`ENT`)** | **`GPIO 32`** | 10-Pin IDC `ENT` pini |
| **Harici `WS2812B` WLED Şeridi** | **`GPIO 27`** *(Web UI'dan seçilebilir)* | `VLED/5V` besleme + `330Ω` direnç önerilir (16–60 LED; dahili NeoPixel: `GPIO 22`) |
| **Harici Butonlar (`VOL+` / `VOL−` / `AI PTT`)** | **`GPIO 14`** / **`GPIO 13`** / **`GPIO 0`** | Diğer uç `GND`'ye bağlanır (`INPUT_PULLUP`, 3D buton kaidesi ile uyumlu) |
| **Kart İçi Sabit Pinler** | `5, 25, 26` (`I2S`), `21, 23` (`Amp`), `35` (`Mic`), `33` (`Bat`) | Kodda hazır tanımlıdır — harici kablo çekilmez |

| ESP MUSE Proto v1.5 Pinout | Harici WLED Şerit Bağlantısı |
|:---:|:---:|
| ![MUSE Proto v1.5 Pinout](docs/media/muse_proto_v15_pinout.png) | ![MUSE Proto WLED Şeması](docs/media/muse_proto_v15_wled.png) |

---

### ⚡ Kritik Güç Beslemesi Uyarısı: 5V Açılış Döngüsü & 12V + 5V Regülatör Çözümü

> [!WARNING]
> **Ekran açılışta sürekli reset / beyaz ekran döngüsüne giriyorsa (Voltage Drop / Boot-Loop):**
> - Zayıf `5V` adaptörlerde veya ince USB/jumper kablolarda Ender 3 S1 ekranı açılış anında anlık yüksek akım çektiğinde `5V` hattı düşüp ekranı **açılış döngüsüne** sokabilir.
> - **Kararlı Çözüm (`12V` + `5V` Regülatör):** Tek bir **`12V` adaptörden** besleme yapın:
>   1. **`+12V`** hattını **doğrudan** Ender 3 S1 ekranın 10-Pin IDC **`VCC`** girişine verin.
>   2. **`+12V`** çıkışının bir kolunu da harici bir **`5V` voltaj regülatörüne** (`LM2596` / `MP1584` vb. DC-DC buck) bağlayıp temiz **`+5V`** çıkışıyla **ESP MUSE Proto / ESP32 (`5V / VIN`)** ve **WS2812B LED** şeridini besleyin; **tüm `GND` (şase) hatlarını birleştirin**.
> - **ÖNEMLİ KONTROL (`Yanma Riski`):** `+12V` vermeden önce ekran arka PCB'sinde **`VCC=5-12V`** yazısını ve 10-Pin soketin **sol üstündeki voltaj düşürücü (Buck entegre + bobin + diyot) parçalarının lehimli olduğunu** mutlaka doğrulayın. Bazı klon/revizyon kartlarda bu bölge boş olabilir — boşsa kesinlikle `12V` vermeyin! Ayrıca **ESP MUSE Proto, ESP32 ve WS2812B LED'lere ASLA `+12V` bağlamayın.**

![Ender 3 S1 12V Besleme ve Voltaj Düşürücü Bölgesi](docs/media/s1_power_12v_guide.png)

---

### 2. Klasik Platform: ESP32 DevKit + Opsiyonel PCM5102A (`esp32dev_ender3s1`)

Standart 30/38-pin **ESP32 DevKit** kullanan kurulumlar tam destekle devam etmektedir. Ender 3 S1 ekranın arka yüzündeki **2×5 10-Pin IDC** soket doğrudan bağlanır:

![PCB Arka Yüz ve Pinout](docs/media/pcb_back_pinout.png)

| Ekran 10-Pin IDC | İşlev | ESP32 DevKit Pini | Not |
|:---:|:---|:---:|:---|
| **`VCC`** / **`GND`** | Besleme | **`VIN` / `5V`** & **`GND`** | Ekran regülatörü lehimliyse `5–12V` *(önerilen: `12V` ekran + `5V` regülatör)* |
| **`TX`** / **`RX`** | UART2 (`921600` Baud) | **`GPIO 16` (`RX2`)** / **`GPIO 17` (`TX2`)** | Çapraz bağlantı (`TX ↔ RX2`, `RX ↔ TX2`) |
| **`A`** / **`B`** / **`ENT`** | Rotary Encoder | **`GPIO 18`** / **`GPIO 19`** / **`GPIO 23`** | `IRAM_ATTR` kesmeli okuma |
| **`BEEP`** | Dahili Buzzer | **`GPIO 27`** | Tuş sesi + alarm tonu |
| **PCM5102A DAC** *(Opsiyonel)* | `BCK` / `LCK` / `DIN` | **`GPIO 26`** / **`GPIO 25`** / **`GPIO 22`** | `XSMT → 3.3V`, I2S MP3 çıkışı |
| **WS2812B LED** *(Opsiyonel)* | `DIN` (`330Ω`) | **`GPIO 4`** | 1–60 LED (`+5V` / `GND`), 16 WLED efekti |

![Sistem Bağlantı Şeması](docs/media/wiring_diagram.png)

---

## Canlı Animasyonlar & 5 Farklı Saat Teması (`480×272`)

| Yaprak Saat (8-Adımlı Mekanik Katlanma) | Mario Saat (12-Kare Zıplama & Altın) | Tetris Saat (Parlak 3B Tetromino Düşüşü) |
|:---:|:---:|:---:|
| ![Yaprak Saat Animasyonu](docs/media/anim_flip_clock.gif) | ![Mario Saat Animasyonu](docs/media/anim_mario_clock.gif) | ![Tetris Saat Animasyonu](docs/media/anim_tetris_clock.gif) |

1. **Yaprak Saat (Flip Clock):** 8 adımlı mekanik katlanma ve menteşe parlaması, 60 sn bar, Türkçe tarih + sıcaklık alt şeridi.
2. **Nixie Tüp (IN-18):** Gerçekçi cam tüp fotoğraf/PNG varlıkları (`14..24`), sıcak neon parıltı ve çift nokta göstergesi.
3. **Dijital 7-Segment LED:** Saniye rakamlı camgöbeği LED (Aydınlık modda klasik Casio-LCD görünümü).
4. **Mario Saat:** Orijinal oranlı `62×62` `?` blokları (`00..13`), dakika değişiminde zıplama ve altın animasyonu.
5. **Tetris Saat:** Her değişen haneyi `18×18` 3B Tetromino bloklarıyla oluşturan sahne (`25..31`) + canlı `SONRAKI` kutusu.

![5 Saat Teması](docs/media/clock_themes_all.png)

### Bilgi, Medya ve Akıllı Kontrol Sayfaları
- **Hava Durumu (Open-Meteo):** Güncel sıcaklık, hissedilen, nem, rüzgar, anti-aliased ikonlar (`32..39`), 4 günlük özet ve **24 saatlik saatlik tahmin grafiği**.
- **Piyasa (TCMB & Altın):** `USD/TRY`, `EUR/TRY`, `GBP/TRY`, `Gram Altın` ve `Ons Altın` + `%` değişim rozetleri.
- **Dünya Saatleri & Haberler:** Ayarlanabilir 4 şehir + 5 kategorili Google Haberler TR RSS (`Gündem, Teknoloji, Ekonomi, Bilim, Spor`).
- **3 Bağımsız Alarm + Radyo + Konuşan Saat:** Her alarmda buzzer veya radyo kanalı (`%20 → %100` fade-in), durdurunca `%70` günlük brifing, gece sessizliği korumalı saat başı sesli anons.
- **İnternet Radyosu (`libhelix` MP3):** 8 varsayılan + Web UI / Mobil Uygulamadan **16 kanala kadar** özel MP3/ICY akışı, stereo VU metre ve AI Asistan sayfası.

![Tüm Sayfalar](docs/media/pages_showcase.png)

---

## Geliştirme Süreci: Stok DWIN → `921600` Baud USART HMI X2 → MUSE Proto AI

![DWIN vs USART HMI Dönüşümü](docs/media/dev_journey_before_after.png)

1. **Stok Creality DWIN Sınırları:** Orijinal ekran `115200` baud ikili DWIN protokolüyle `272×480` dikey yöne kilitliydi ve font/ikon çizimi ~250–500 ms sürüyordu.
2. **`TJC4827X243_011` USART HMI X2 + `921600` Baud:** Ekran arka MicroSD yuvasına yüklenen `.tft` ile doğal `480×272` yatay moda geçildi (`3–20 ms` çizim); ESP32 açılışta `9600 → 921600` baud el sıkışmasını otomatik yapar.
3. **`24,1 MB → 513 KB` UTF-8 Font Optimizasyonu:** `01 + 02 + 03` (**`384` karakter**, `utf-8`) Latin/Türkçe blokları seçilerek 40 stüdyo PNG varlıklı final `deskhub.tft` **`513 KB`** boyutuna indirildi ([Detaylı Rehber](docs/wiki/USART-HMI-TFT-Derleme.md)).
4. **`v2.0.0` MUSE Proto + AI Mimarisi:** `ESP32-WROVER` PSRAM üzerinde mikrofon kaydı, HTTPS Gemini/OpenAI JSON/TTS streaming, otomatik WLED VU önceliği ve 512 KB PSRAM ses upload endpoint'i (`/api/ai/audio`) eklendi ([Geliştirme Günlüğü](docs/wiki/Gelistirme-Sureci.md)).

![UTF-8 384 Karakter Font Seçimi](docs/media/usart_hmi_fonts_guide.png)

---

## Kontrol Kılavuzu (Rotary Encoder + Harici Butonlar)

### Rotary Encoder
| Bulunulan Ekran | Çevirme (`CW / CCW`) | Tek Tık (`CLICK`) | Çift Tık (`2x`) | Basılı Tut + Sola (`PRESS_CCW`) | Uzun Bas (`LONG`) |
|:---|:---|:---|:---|:---|:---|
| **Saat / Hava / Piyasa / Dünya** | Doğrudan Sayfa Değiş | Saat: Tema • Hava: 24s • Piyasa: Yenile | Saat: Gece Modu • Piyasa: Satır | — | **Ana Menü** |
| **Alarm / Haber / Radyo** *(Pasif)* | Doğrudan Sayfa Değiş | **Sayfa Kontrolünü Aç (`AKTİF`)** | — | — | **Ana Menü** |
| **Alarmlar / Haberler** *(`AKTİF`)* | Seçim / Gezinti | Aç-Kapa / Kategori | Saat Düzenle / Yenile | **Kontrolden Çık** | Ana Menü |
| **İnternet Radyosu** *(`AKTİF`)* | Kanal Seç / Ses Ayarla | Çal / Durdur | **Ses Modunu Aç/Kapat** | **Kontrolden Çık** | Ana Menü |
| **AI Sesli Asistan** | — | **Basılı Tutup Konuş** | — | **Ana Ekrana Çık** | Ana Menü |

### Harici Butonlar (`MUSE Proto` Varsayılan / Yapılandırılabilir)
- **`VOL+` (`GPIO 14`):** Hangi ekranda olursa olsun sesi artırır (basılı tutunca seri artış).
- **`VOL−` (`GPIO 13`):** Sesi azaltır.
- **`AI PTT` (`GPIO 0`):** Herhangi bir ekrandayken basılı tutulduğunda AI Sesli Asistanı başlatır; **alarm çalarken** kısa basınca **`5 dk Ertele`**, `~0.9 sn` basılı tutunca **`Durdur + %70 Brifing`** çalıştırır.

> 💡 **Çoklu Wi-Fi & `15 sn` Çevrimdışı Uyarı:** Cihaz açılışta kayıtlı `6` Wi-Fi ağı arasından en güçlü (`RSSI`) olana otomatik bağlanır. Ağa bağlanamazsa `15 sn` geri sayımlı uyarı açılır (düğmeye basınca `192.168.4.1` Wi-Fi portalı, süre bitince çevrimdışı menüler açılır). Açılırken **Encoder butonuna** veya **`BOOT` (`GPIO 0`)** tuşuna ~1.5 sn basılı tutarak da portalı zorlayabilirsiniz.

---

## Hızlı Kurulum (2 Adım)

### Adım 1 — ESP Firmware Yükleme (En Hızlı: Tarayıcıdan Tek Tık)
1. **[USB Web Flasher & `v2.0.1` Wiki](https://cnlm3d.github.io/ender3-s1-tft-deskhub/#flasher)** sayfasını **Chrome** veya **Edge** ile açın.
2. Kartınızı seçin (**ESP MUSE Proto v1.5** veya **ESP32 DevKit**) → USB ile bağlayıp **"USB ile Tarayıcıdan Yükle"** butonuna tıklayın.
3. Hazır ikili dosyaları indirmek isterseniz **[GitHub Releases `v2.0.1`](https://github.com/CnLm3d/ender3-s1-tft-deskhub/releases/tag/v2.0.1)** sayfasından doğrudan `FULL_USB_0x0.bin`, `OTA.bin`, `deskhub.tft` ve `STL` paketini alabilirsiniz.

### Adım 2 — Ekran `.tft` Yazılımını Yükleme (Sadece 1 Kez — 10 Saniye)
1. Doğrudan [`tjc_hmi/deskhub.tft`](tjc_hmi/deskhub.tft) dosyasını (veya Releases'tan `deskhub.tft` — `513 KB`) indirin.
2. Boş **FAT32 microSD** kartın ana dizinine kopyalayıp ekranın arka yuvasına takın ve güç verin.
3. Ekranda **`Update Successed`** çıkınca gücü kesin, **SD kartı çıkarın** ve tekrar açın.

---

## iOS & Android Mobil Uygulama (`mobile/`)

Yerel Wi-Fi ağı (`deskhub.local` veya cihaz IP'si) üzerinden DeskHub'ı yöneten açık kaynak **Expo SDK 58 (React Native TypeScript)** uygulaması:
- **Panel:** Canlı durum, parlaklık (`dim`), ekran döndürme, tarih/saat/şehir kontrolü.
- **Radyo & WLED:** Tek tıkla kanal değiştirme, kanal ekleme/silme, 16 WLED efekti, renk ve VU metre önceliği.
- **Telefondan AI Bas-Konuş:** Telefon mikrofonuyla basılı tutup konuştuğunuz ses (`POST /api/ai/audio`) doğrudan DeskHub'a gider ve yanıt hoparlörden okunur.
- **Ayarlar:** `6` ağlı Wi-Fi yönetimi, harici GPIO buton atamaları, 3 alarm (radyolu fade-in + brifing) ve Konuşan Saat ayarları.

```bash
cd mobile
npm install
npx expo start
```

---

## 3D Baskı Masaüstü Kasa & Tasarım A Buton Kaidesi (`enclosure/`)

| Ana Kasa Seti (`157.5 × 108 × 60 mm`) | Yeni: Tasarım A Kasa Üstü Buton Kaidesi (`136 × 30 × 10.5 mm`) |
|:---:|:---:|
| ![3D Baskı Kasa Önizleme](docs/media/enclosure_preview.png) | ![Tasarım A Buton Kaidesi](docs/media/button_pod_preview.png) |

- **Ana Kasa ([`enclosure/`](enclosure/README.md)):** `ender3_s1_tft_case.stl`, `ender3_s1_tft_case_lid.stl`, `ender3_s1_tft_base.stl` (`0.2 mm`, destek yok/minimal).
- **Yeni — Kasa Üstü 3 Tuşlu Buton Kaidesi ([`enclosure/button_pod/`](enclosure/button_pod/README.md)):** `3 adet 6×6×3.1 mm` 4 bacaklı SMD switch (`VOL−`, `VOL+`, `AI Bas-Konuş`) için **PCB gerektirmeyen**, **sıfır destekli** Tasarım A STL seti (`deskhub_pod_base.stl`, `deskhub_pod_top.stl`, `deskhub_caps_set.stl`, `deskhub_ai_accent_ring.stl`) + parametrik [`generate_button_pod.py`](enclosure/button_pod/generate_button_pod.py).
- **Tüm STL Paketi:** [Releases `v2.0.1` (`ender3_s1_deskhub_enclosure_and_button_pod_stl_v2.0.1.zip`)](https://github.com/CnLm3d/ender3-s1-tft-deskhub/releases/tag/v2.0.1)

---

## Web Kontrol Paneli (`http://deskhub.local`)

Aynı ağdaki tarayıcıdan açılan yerleşik panel:
- **Radyo & WLED:** `16` MP3 kanalı, `1–60` LED, `16` WLED efekti, pin seçimi (`GPIO 27` / `GPIO 22` / `GPIO 4` / `GPIO 1`).
- **AI Asistan & Ses:** Gemini / OpenAI API anahtarı, sesli/yazılı yanıt modu, saat başı anons aralığı.
- **Sistem & Ağ:** Çoklu Wi-Fi listesi (`6` ağ), `81` il & saat dilimi, `3` radyo/brifing alarmı, ekran parlaklığı (`dim`), harici buton pinleri, `.bin` OTA ve GitHub güncelleme denetimi.

---

## PlatformIO ile Kaynak Koddan Derleme

```bash
git clone https://github.com/CnLm3d/ender3-s1-tft-deskhub.git
cd ender3-s1-tft-deskhub

# Varsayılan hedef: ESP MUSE Proto v1.5
pio run -e muse_proto_ender3s1
pio run -e muse_proto_ender3s1 -t upload

# Klasik ESP32 DevKit hedefi
pio run -e esp32dev_ender3s1 -t upload

# Donanım pin doğrulama testi (opsiyonel)
pio run -e muse_proto_hwtest -t upload
```

<details>
<summary>Sistem Mimarisi & Dosya Yapısı (Tıklayıp Genişlet)</summary>

```mermaid
flowchart LR
    subgraph Core0["ESP32 Core 0 (Ağ, Ses & AI)"]
        NET["net_services.cpp<br/>Open-Meteo • TCMB XML • Google RSS • GitHub OTA"]
        RAD["audio_radio.cpp<br/>ICY/MP3 Stream + libhelix Decode + I2S MAX98357A/DAC + dBFS VU"]
        AI["ai_assistant.cpp<br/>I2S Mic + OpenAI / Gemini Flash & TTS + Cihaz Komutları"]
    end
    subgraph Core1["ESP32 Core 1 (Arayüz, UART & Donanım)"]
        ENC["encoder_input.cpp + ext_buttons.cpp<br/>Rotary Encoder + VOL+/VOL-/AI PTT Harici Butonlar"]
        UI["ui_tjc.cpp<br/>5 Saat Teması + Sayfalar + AI Ekranı + Parlaklık"]
        TJC["tjc_display.cpp<br/>Multi-Baud 9600->921600 + USART HMI X2"]
        WEB["web_ui.cpp + storage_portal.cpp<br/>deskhub.local + Mobil API + 6'lı Wi-Fi NVS + OTA"]
        LED["led_strip.cpp<br/>RMT 1-60 WS2812B + 16 WLED + Oto Stereo VU"]
    end
    MOB["mobile/ (Expo iOS & Android)<br/>Sesli Komut + Canlı Kontrol"] -->|"LAN HTTP"| WEB
    NET --> UI
    RAD --> UI
    AI --> RAD
    AI --> UI
    ENC --> UI
    UI --> TJC -->|"UART2 921600 Baud"| SCR["Ender 3 S1 TJC4827X243_011N (480x272)"]
```

- [`src/ai_assistant.cpp`](src/ai_assistant.cpp) — I2S mikrofon kaydı, Gemini `ListModels` + Flash/TTS ve OpenAI sohbet/TTS motoru
- [`src/ext_buttons.cpp`](src/ext_buttons.cpp) — Yapılandırılabilir harici `VOL+`, `VOL−`, `AI PTT` fiziksel buton sürücüsü
- [`src/audio_radio.cpp`](src/audio_radio.cpp) — `libhelix` MP3 dekoder, pre-volume RMS dBFS stereo VU, radyo alarm fade-in & konuşan saat
- [`src/storage_portal.cpp`](src/storage_portal.cpp) — `6` kayıtlı Wi-Fi ağı (`RSSI` öncelikli tarama & failover), NVS ayar deposu ve captive portal
- [`src/web_ui.cpp`](src/web_ui.cpp) — `deskhub.local` Web arayüzü + mobil `/api/state`, `/api/ai/audio`, `/api/wifi` API'leri
- [`mobile/`](mobile/) — Expo SDK 58 iOS & Android yerel ağ kontrol ve bas-konuş uygulaması
- [`enclosure/button_pod/`](enclosure/button_pod/README.md) — `6×6×3.1 mm` SMD switchler için Tasarım A 3D buton kaidesi STL seti

</details>

---

## Lisans
Bu proje [MIT Lisansı](LICENSE) altında paylaşılmaktadır — **2026 CnLm3d**.
