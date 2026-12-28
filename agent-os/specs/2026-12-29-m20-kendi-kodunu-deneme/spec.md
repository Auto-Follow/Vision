# Kendi kodunu deneyene dört küçük iyileştirme (öneri Ö7)

**Madde:** m20 · **Tarih:** 29.12.2026 · **Onay:** Ahmet, 29.12

## Amaç

26.12'deki kullanıcı denemesinde (Kurt ve Ortatepe'nin yerine geçilerek) dört yerde yanılma ya da zaman kaybı görüldü.

## Yapılacaklar

1. **Hata iletisinde satır numarası.** Kullanıcının blok dosyası hata verince ileti dosya adı ve satırla başlar:
   `algilayici_benim.py satır 14: ValueError: ...`. Satır, hatanın o dosyadan geçtiği son yerdir; hata dosyanın içinden geçmiyorsa
   (ör. döndürdüğü değer geçersiz) satır yazılmaz. Başta durur, çünkü durum paketi iletinin ilk 200 karakterini taşır.
   Takma denemesinde, çalışan blokta ve canlı karşılaştırmanın B bloğunda aynıdır.
2. **Aynı ileti kartta bir kez.** Zincirin cevabı Yeni blok kutusunda ya da ayarın kendi satırında yazıyorsa, Model yükle'nin altındaki
   genel "zincir: ..." satırı onu yinelemez.
3. **Karşılaştırma eskiden yeniye.** Denemeler hangi sırayla seçilirse seçilsin `sim_karsilastir`'a tarih sırasıyla gider; "önce → sonra"
   farkı ters okunmaz.
4. **Kutu insandan kayınca uyarı.** IoU ortancası 0,60'ın altındaysa İnsanı bul kutusunun metrik satırı turuncu olur, kartta nedeni yazar.
   Son 30 saniyede en az 30 bulunan kare gerekir.

## 0,60 eşiği nereden

30 saniyelik IoU ortancası, `Deneme/2026-12-29-kendi-kodunu-deneme/iou_esigi_oku.py` ve 26.12 denemesi:

| Durum | IoU |
|---|---|
| v0.2, kayıttaki en düşük pencere | 0,67 |
| COCO modeli, kayıttaki en düşük pencere | 0,74 |
| Dolgusu geri alınmayan blok (bulma yine %96,9) | 0,51 |

Eşik az sayıda kayda dayanır. Çok uzaktaki insanda kutu küçülünce iyi bir modelin de 0,60'ın altına inip inmediği ölçülmedi.

## Kapsam dışı

`sim_karsilastir`, metriklerin hesabı ve uçuş kodu değişmez.
