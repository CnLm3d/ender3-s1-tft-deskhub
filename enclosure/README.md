# 3D Baskı Masaüstü Kasa (`enclosure/`)

Ender 3 S1 `4.3"` ekran kasasını (`TJC4827X243_011N`) + ESP32 DevKit kartını şık ve havalandırmalı bir masaüstü istasyonuna dönüştüren 3 parçalı STL seti.

![3D Baskı Kasa Önizleme](../docs/media/enclosure_preview.png)

## Parça Listesi

| Dosya | Açıklama | Boyut (`X × Y × Z`) | Baskı Ayarları |
|:---|:---|:---:|:---|
| [`ender3_s1_tft_case.stl`](ender3_s1_tft_case.stl) | Yandan panjur havalandırmalı ana gövde | `157.5 × 91.5 × 60.0 mm` | `0.2 mm` katman, `%15–20` dolgu |
| [`ender3_s1_tft_case_lid.stl`](ender3_s1_tft_case_lid.stl) | Güç/USB çıkış pencereli arka kapak | `152.5 × 85.5 × 2.4 mm` | Düz yatırarak (`0.2 mm`) |
| [`ender3_s1_tft_base.stl`](ender3_s1_tft_base.stl) | Masaüstü eğimli taban ayağı | `139.5 × 17.4 × 57.0 mm` | `0.2 mm` katman, `%20` dolgu |

- **Önerilen Filament:** PLA, PLA+ veya PETG.
- **Toplam Birleşik Boyut:** `157.5 × 108 × 60 mm`.
- **Hazır ZIP İndirme:** [Releases v1.0.0 (`ender3_s1_deskhub_enclosure_stl_v1.0.0.zip`)](https://github.com/CnLm3d/ender3-s1-tft-deskhub/releases/tag/v1.0.0)

## Ek Modül: Kasa Üstü 3 Tuşlu Buton Kaidesi (`button_pod/`)

- [`button_pod/`](button_pod/README.md) altında `3 adet` `6×6×3.1 mm` 4 bacaklı SMD tactile switch (`VOL−`, `VOL+`, `AI Bas-Konuş`) için **PCB'siz ve desteksiz** basılabilen Tasarım A kaide STL seti bulunur (`136 × 30 × 10.5 mm`).
