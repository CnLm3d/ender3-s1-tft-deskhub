# Tasarım A — Kasa Üstü Buton Kaidesi (`enclosure/button_pod/`)

Ender 3 S1 DeskHub ana kasasının (`../ender3_s1_tft_case.stl`) düz üst yüzeyine yapıştırılmak üzere tasarlanmış, **PCB gerektirmeyen**, **desteksiz (support-free)** basılabilir `3` tuşlu kaide seti:
- **Sol grup:** `VOL−` ve `VOL+` (`18 mm` merkez aralığı)
- **Sağ grup:** `AI Bas-Konuş` (hap form + opsiyonel renkli vurgu halkası)
- **Switch uyumu:** `3 adet` `6 × 6 × 3.1 mm` **4 bacaklı SMD** tactile switch (`press-fit` yuva)
- **Kablo çıkışı:** Kaide tabanındaki ön/arka kanallardan orta odaya toplanır, kasa üstüne açılacak tek delikten doğrudan içeri iner.

![Tasarım A CAD Doğrulama Önizleme](button_pod_preview.png)

---

## Dosya ve Baskı Tablosu (`0.2 mm` Katman, `0.4 mm` Nozzle, Destek Yok)

| Dosya | Açıklama | Ölçü (`mm`) | Baskı Yönü |
|:---|:---|:---:|:---|
| [`deskhub_pod_base.stl`](deskhub_pod_base.stl) | Switch yuvaları + alt kablo kanallı taban | `131.4 × 25.4 × 7.5` | Düz taban alta (kablo kanalları 45° çatılı, desteksiz) |
| [`deskhub_pod_top.stl`](deskhub_pod_top.stl) | Üst kapak + geçme tırnakları + AI çerçeve kanalı | `136.0 × 30.0 × 10.5` | **Ters çevrilmiş hazır:** üst yüzeyi tablaya yapışık |
| [`deskhub_caps_set.stl`](deskhub_caps_set.stl) | `3` tuş başlığı tek tablada (`−`, `+`, `Mic`) | `68.0 × 16.7 × 6.2` | Alt etek tablaya düz |
| [`deskhub_cap_minus.stl`](deskhub_cap_minus.stl) | Tekli `VOL−` tuş başlığı | `16.3 × 16.3 × 6.2` | Alt etek tablaya düz |
| [`deskhub_cap_plus.stl`](deskhub_cap_plus.stl) | Tekli `VOL+` tuş başlığı | `16.3 × 16.3 × 6.2` | Alt etek tablaya düz |
| [`deskhub_cap_ai.stl`](deskhub_cap_ai.stl) | Tekli `AI Bas-Konuş` tuş başlığı | `23.7 × 16.7 × 6.2` | Alt etek tablaya düz |
| [`deskhub_ai_accent_ring.stl`](deskhub_ai_accent_ring.stl) | Opsiyonel çift renkli AI halka süsü | `25.5 × 18.5 × 0.75` | Düz (`PLA`, cyan/turuncu filamentle şık görünür) |
| [`generate_button_pod.py`](generate_button_pod.py) | Parametrik CAD üreteci (`manifold3d`) | — | Yeniden boyutlandırma / tolerans ayarı için |

> **Önerilen baskı ayarları:** `0.2 mm` katman, `3` duvar (wall), `%20` dolgu, `PLA` / `PLA+` / `PETG`. **Hiçbir parçada destek (`support`) açmayın.**

---

## Kasa Üstü Kablo Deliği Ölçüleri (`ender3_s1_tft_case.stl`)

Ana kasada üst duvarın hemen altında (`Z_case = 21.6..28.4 mm` aralığında) ekran kızağına ait ince bir bölge vardır. Bu yüzden deliği bunun **arkasına** açmak en temiz ve güvenli sonucu verir:

- **Kaide konumu:** Kasanın düz üst yüzeyine ortalı (`sağ/soldan ~1.75 mm` pay kalır), ön kenardan `16 mm` içeride başlayıp arka `46 mm` çizgisinde biter (`30 mm` derinlik).
- **Delik merkezi (ön üst kenardan ölçün):**
  - **Sağ/sol merkez:** Kasa tam ortası (`X = 78.75 mm`, yani düz üst alanın iki yanından `~69.75 mm`).
  - **Derinlik:** Ön üst kenardan **`35 mm` geride** (`Z_case = 35 mm`, kaidenin tam ortasındaki `12 × 16 mm` alt çıkış odasının içine denk gelir).
- **Delik çapı:** `Ø6 mm` veya `Ø7 mm` matkap ucu (`4` ince kablo — `VOL−`, `VOL+`, `AI`, ortak `GND` — rahatça geçer).

---

## 4 Bacaklı `6×6×3.1 mm` SMD Switch Bağlantı & Montaj Adımları

> **Önemli (`4` Bacaklı Switch Kuralı):** `6×6` switchlerde aynı taraftaki iki bacak veya karşı-karşıya iki bacak içeriden köprülüdür. Kısa devre olmaması için her switchte mutlaka **çapraz iki bacak** kullanın (ör. **Ön-Sol bacak → `GND`**, **Arka-Sağ bacak → `GPIO`**). Kullanılmayan diğer `2` bacak yine yuvadaki mekanik pin boşluğuna oturup switchi sabitler.

1. **Kablo lehimleme (yuvaya takmadan önce):**
   - Önce `4` adet ince esnek tel (`26–30 AWG` veya eski jumper içi çok damarlı tel) hazırlayın.
   - Her switchin **Ön-Sol** bacağına ortak `GND` zincirini, **Arka-Sağ** bacağına ise kendi sinyal kablosunu lehimleyin (lehimi bacak ucunun içine doğru kısa tutun):
     - Sol `VOL−` → **`GPIO 13`**
     - Orta-Sol `VOL+` → **`GPIO 14`**
     - Sağ `AI Bas-Konuş` → **`GPIO 0`**
     - Ortak → **`GND`** (ön kanal boyunca tek tel şeklinde atlanabilir)
2. **Switchleri tabana oturtma:** Switchlerin 4 SMD bacağını `deskhub_pod_base.stl` üzerindeki pin boşluklarına denk getirip çıt diye yerine bastırın. Fazla kablo boylarını ön (`−Y`), arka (`+Y`) ve merkez alt kanallara yatırın.
3. **Kabloyu geçirip yapıştırma:** `4` teli kasanın üstüne açtığınız `Ø6–7 mm` delikten aşağı sarkıtın. `deskhub_pod_base.stl` tabanının düz çevresine (kanalları tıkamadan) CA/japon yapıştırıcı, sıcak silikon veya ince güçlü çift taraflı bant uygulayıp kaideyi kasa üstüne ortalayarak yapıştırın.
4. **Tuş başlıkları ve üst kapak:** `deskhub_pod_top.stl` kapağını ters tutun (`deskhub_ai_accent_ring.stl` kullanacaksanız dış oluğa önce damla yapıştırıcı/press-fit ile takın). Tuş başlıklarını (`−`, `+`, `Mic`) içeriden yuvalarına bırakın ve alt tabanın üstüne bastırıp yan tırnakları kilitleyin (`çıt`).
5. **ESP32 bağlantısı:** İçeri inen `VOL+`, `VOL−`, `AI`, `GND` tellerini Muse Proto / ESP32 pinlerinize bağlayın (varsayılan firmware ayarında `GPIO 14 / 13 / 0` aktif, Web UI → *Donanım Ayarları* üzerinden de değiştirilebilir).
