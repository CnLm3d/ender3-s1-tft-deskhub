# Donanım Bağlantısı, Pinout ve Encoder Kılavuzu

![PCB Pinout](../../docs/media/pcb_back_pinout.png)

## 10-Pin IDC Soket Detayı (Ender 3 S1 Ekran Arka Yüz)

Sokete arkadan, çentik yukarı bakacak şekilde bakıldığında 2 sıra × 5 pin:

| Üst Sıra | Sağdan Sola / Sıra | Alt Sıra |
|:---:|:---|:---:|
| `GND` → ESP32 `GND` | Pin 1–2 | `VCC` → ESP32 `VIN / 5V` |
| `B` → ESP32 `GPIO 19` | Pin 3–4 | `A` → ESP32 `GPIO 18` |
| `ENT` → ESP32 `GPIO 23` | Pin 5–6 | `BEEP` → ESP32 `GPIO 27` |
| `RX` → ESP32 `GPIO 17 (TX2)` | Pin 7–8 | `TX` → ESP32 `GPIO 16 (RX2)` |
| `NC` (Boş) | Pin 9–10 | `NC` (Boş) |

![Bağlantı Şeması](../../docs/media/wiring_diagram.png)

## Sorun Giderme
- **Ekranda sadece siyah arka plan veya çizim yoksa:** `TX ↔ GPIO 16` ve `RX ↔ GPIO 17` kablolarının çapraz olduğundan ve ekranın `.tft` ile güncellendiğinden (`Update Successed` sonrası SD kart çıkarılmış olmalı) emin olun.
- **Döner düğme ters yöne gidiyorsa:** `include/config.h` içindeki `TJC_ENCODER_REVERSE` değerini `0` veya `1` yapabilirsiniz.
- **Türkçe karakterler `?` görünüyorsa:** `.tft` derlenirken proje kodlaması `utf-8` ve fontlarda `01+02+03` (`384` karakter) seçili olmalıdır.
