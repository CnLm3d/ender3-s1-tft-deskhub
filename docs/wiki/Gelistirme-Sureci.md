# Geliştirme Günlüğü: Ender 3 S1 Ekranı Tersine Mühendislik & USART HMI X2 Geçişi

Bu sayfa, Creality Ender 3 S1 yazıcının `TJC4827X243_011_P04` ekranının stok DWIN protokolünden `921600` baud native **USART HMI X2** mimarisine dönüştürülme sürecindeki gerçek donanım bulgularını belgeler.

![DWIN vs USART HMI](../../docs/media/dev_journey_before_after.png)

## 1. Stok DWIN Dönemi ve Tespit Edilen Sınırlar
- Stok Creality DWIN yazılımı `115200` baud hızında ikili (`0xAA ... CC 33 C3 3C`) komut seti kabul ediyordu.
- Fiziksel panel `272×480` dikey yönlendirmeye kilitlenmişti; yazıları ve dikdörtgenleri yatay çevirmek için yazılımsal piksel döndürme (`dir` + koordinat dönüşümü) gerekiyordu.
- Canlı komut taramasında:
  - `0x02` çizim komutu desteklenmiyordu.
  - `0x23 ICON_Show` çağrısında ekran siyah kalıp yalnızca `0x23 ICON TEST` hatası verdi (ikon kütüphanesi kilitli/boş).
  - Büyük fontlar olmadığı için her 7-segment ve ikon yüzlerce küçük `fillRect` paketiyle çiziliyor, tam kare süresi `250–500 ms` bandına çıkıyordu.

## 2. Özel `TJC4827X243_011` USART HMI X2 Geçişi
- Kartın arka yüzündeki MicroSD yuvasına `TJC4827X243_011` (Nextion X2 eşleniği) ile derlenmiş boş bir `.tft` atıldığında `Update Successed` mesajıyla ekran native **USART HMI X2** işletim sistemine geçti.
- Doğal çözünürlük doğrudan **480×272 yatay** (rotary encoder sağda) açıldı.
- Flash üzerinde `pic`, `picq`, `xstr`, `fill`, `draw`, `cir`, `cirs`, `line`, `dim` komutları donanım hızlandırmalı çalışmaya başladı.

## 3. Çoklu-Baud Otomatik El Sıkışma (`9600 → 921600`)
- Yeni derlenen `.tft` dosyaları varsayılan olarak **`9600` baud** ile başlar.
- `tjcInit()` fonksiyonu açılışta şu sırayla `connect` yoklaması yapar:
  `921600 → 256000 → 115200 → 9600 → 57600 → 38400`
- `9600` üzerinden `"comok ... TJC4827X243_011N"` yanıtı alındıktan sonra ESP32 ekrana `baud=921600` gönderir ve UART hızını `921600` baud'a yükseltir.
- Ölçülen UART kare süreleri:
  - `921600` baud: normal sahne **`3–4 ms`**, yoğun ilk çizim **`20 ms`** (115200'de `98 ms`).

## 4. `24,1 MB → 513 KB` UTF-8 Font Optimizasyonu
- İlk denemede USART HMI Font Generator (`字库制作工具`) tüm karakter kümesini (`所有字符 = 56.338 karakter`) dahil ettiği için 4 font toplamda `24,1 MB` oldu ve ekran flash'ında **`files is too large for destination device`** hatası alındı.
- `语言选择` penceresinden yalnızca ilk 3 blok (`01` ASCII + `02` Latin-1 + `03` Latin Genişletilmiş-A = **`384` karakter**, `utf-8`) seçilerek 4 font dosyası (`0.zi..3.zi`) toplam ~22 KB boyutuna düşürüldü ve nihai `deskhub.tft` **`513 KB`** çıktı.

![Font 384 Karakter Seçimi](../../docs/media/usart_hmi_fonts_guide.png)

## 5. Gerçek Donanım İnce Ayarları
1. **Yaprak Saat Animasyonu:** Eski 2-karelik soluk geçiş yerine 8 adımlı (`45ms/35ms`) katlanma + metalik kenar parlaması eklendi.
2. **Hava Durumu Hero Kartı:** `Nem` ve `Rüzgar` metni aynı satırda çerçeveden taşıyordu; sağ sütun 4 ayrı satıra ayrıldı.
3. **Encoder Kontrol Ergonomisi:** `Alarm / Haber / Radyo` sayfalarında dönerken sıkışmamak için varsayılan mod **sayfa gezintisi** yapıldı; **`1x Tık`** ile sağ üstte yeşil **`AKTİF`** mod açılır, **`Basılı Tut + Sola Çevir (PRESS_CCW)`** ile tekrar sayfa gezintisine çıkılır.
