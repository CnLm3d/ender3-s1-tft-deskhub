# USART HMI ile `deskhub.tft` Derleme ve SD Kart Yükleme Rehberi

Ender 3 S1 ekranına (`TJC4827X243_011N` / `P04`) sadece **ilk kurulumda 1 kez** microSD kart üzerinden `.tft` ekran yazılımı yüklenir. Sonraki tüm uygulama güncellemeleri ESP32 Wi-Fi OTA ile yapılır.

## Yöntem A — Hazır Proje Dosyasını Açıp Dışa Aktarma (En Hızlı)
1. **USART HMI** programını açın (`1.68.x` veya üzeri).
2. `File → Open` (Ctrl+O) ile repodaki [`tjc_hmi/deskhub.HMI`](../../tjc_hmi/deskhub.HMI) dosyasını açın.
   - İçinde `page0`, 4 adet 384-karakter UTF-8 font (`0..3`) ve 40 adet stüdyo PNG (`00..39`) hazır gelir.
3. Üst araç çubuğundan **`Compile`** (`编译`) butonuna tıklayın (`0 Error` görmelisiniz).
4. **`File → TFT file output`** (`文件 → TFT文件输出`) menüsünden `deskhub.tft` (~513 KB) dosyasını kaydedin.
5. `deskhub.tft` dosyasını **FAT32** formatlı boş microSD kartın ana dizinine kopyalayın (kartta başka `.tft` olmasın).
6. Ekranın gücünü kesin, microSD kartı arka yuvaya takın ve güç verin.
7. Ekranda **`Update Successed`** yazısı çıkınca gücü kesin, **microSD kartı çıkarın** ve tekrar açın.

---

## Yöntem B — Sıfırdan Kendi Projenizi Oluşturma
Eğer farklı font veya özel ikonlarla sıfırdan derlemek isterseniz:
1. `File → New` → Seri/Model: **`TJC4827X243_011`** (`480×272`), Yön: **`0` (Yatay / 横屏)**.
2. **Karakter Kodlaması:** `Ayarlar → Ekran (设置 → 显示)` altında **`字符编码`** değerini **`utf-8`** yapın.
3. **4 Türkçe UTF-8 Font Üretin (`Tools → Font Generator`):**
   - Kodlama (`编码`): **`utf-8`**
   - **`☑ Anti-aliasing (字体抗锯齿)`** açık
   - **ÖNEMLİ:** Kapsamı `所有字符` bırakmayın! **`所有语言`** linkine tıklayıp yalnızca **`01`, `02`, `03`** kutularını seçin (`Selectchars: 384`).
   - Sırasıyla `16 px` (`f16`), `20 px` (`f20`), `24 px` (`f24`), `32 px` (`f32`) üretip projeye ekleyin (`Font ID: 0..3`).
4. **40 PNG İçe Aktarın:** Sol alttaki **Pictures (`图片`)** sekmesinden `+` ile [`tjc_hmi/pics/`](../../tjc_hmi/pics) içindeki 40 dosyayı (`00_mario_bg.png` .. `39_wx_storm.png`) **ada göre sıralı** ekleyin (Picture ID'ler birebir `0..39` kalmalıdır).
5. `Compile` → `TFT file output` → SD kart ile yükleyin.

![Font Seçimi](../../docs/media/usart_hmi_fonts_guide.png)
