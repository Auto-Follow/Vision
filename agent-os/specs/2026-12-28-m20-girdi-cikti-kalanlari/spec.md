# Blok kartı: girdi/çıktı incelemesinden kalanlar

**Madde:** m20 (yer istasyonu arayüzü) · **Tarih:** 28.12.2026

## Amaç

21.12 incelemesinde ertelenen dokuz bulguyu kapatmak: kapalı kartın uyarılarını koruyan test (O4) ve kartın yanlış ya da
eksik söylediği sekiz küçük yer (K1–K8). Yeni özellik yok.

## Yapılacaklar

1. **Kapalı kartın uyarıları teste bağlanır (O4).** Biçim uymuyor, "durdu · son değerler", karşılaştırma sonucu, çalışan
   kendi dosyasının ayarları, gerçek uçuşun taşıyıcısı ve metrik açıklaması: biri kapalı kartta kaybolursa bir senaryo düşer.
2. **Kamera'nın girdisi (K1).** Gerçek uçuşta "gz.msgs.Image" yazmaz; mesaj türü simin taşıyıcısına geçer.
3. **Konum kaynağı (K2, Autopilot).** Taşıyıcı "MAVLink 2, UDP 14030"; önce gerçek PX4 ile denetlenir.
4. **Metrik açıklaması (K3).** Açıklaması olan metriğin adının yanında soluk "?" durur.
5. **Follow Target uçarken (K4).** AUTO FOLLOW'un durum makinesi kapalı kartta görünmez; Ayrıntılar'da açıklamasıyla durur.
6. **"yok" iki şey demesin (K5).** Mesaj gelirken değer boşsa lamba "hedef yok", "yön yok" der; "yok" yalnız mesaj
   gelmiyorken kalır.
7. **Şablon reddi (K6).** "Takılmadı: …" kutusu Ayrıntılar kapanınca da görünür.
8. **Dron'un çıktı lambası (K7, Autopilot + Vision).** İpucu, lambanın motor komutuna değil ölçülen hıza ve eğime baktığını
   söyler.
9. **Kapalı kart boşuna hesap yapmaz (K8).** Adım kutuları, Dron satırları, Follow Target satırları ve önizleme kutuları
   yalnız Ayrıntılar açıkken hesaplanır. AF_LOS reddinin nedeni kapalı kartta da hesaplanır.

10. **Hedef yokken haksız "biçim uymuyor" (canlı denemede bulundu).** Zincir hedefsiz karede Pikselden yön'ün `input` ve
   `output` alanını bütünüyle boş yollar; kart bunu "kartın yazdığı yer mesajda yok" diye iki kırmızı satırla gösteriyordu.
   Bütünüyle boş gelen bölüm boş değerdir; gerçekten eksik olan yer yine kırmızı yazılır.

## Kararlar

- K5: rapor etiketin altına satır öneriyordu. Hedef kısa sürelerle kaybolup dönünce kart her seferinde kayardı; söz lambanın
  yerine yazılır, kart yerinden oynamaz.
- K5 ve K7 kartta iki yeni alan ister: `lamp_empty` (boş değerde lambanın sözü) ve `lamp_note` (lambanın neye baktığı). İkisi
  de isteğe bağlıdır; alan yoksa kart bugünkü gibidir.
- K4: Hold'da makine kapalı kartta kalır, çünkü Hold'un neden istendiğini o gösterir.

## Varsayımlar

- Pi ↔ Pixhawk taşıyıcısı (TELEM2, UART) ortak spec'te kesinleşmedi; test yalnız kartın yazdığının göründüğünü denetler.
