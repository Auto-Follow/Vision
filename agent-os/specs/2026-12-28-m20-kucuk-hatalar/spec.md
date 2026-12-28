# Arayüz: birikmiş küçük hatalar

**Madde:** m20 (yer istasyonu arayüzü) · **Tarih:** 28.12.2026

## Amaç

Eski incelemelerde "küçük" diye bırakılan, ama ekranda yanlış ya da çelişkili bilgi gösterebilen altı yeri düzeltmek.
Yeni özellik yok.

## Yapılacaklar

1. **Batarya yüzdesi tek yerden (inceleme B9).** Değerler'deki Battery göstergesi QGC gibi `BATTERY_STATUS`'ı okuyor, Durum ise `SYS_STATUS`'ı.
   PX4 birini yuvarlıyor, öbürünü yukarı yuvarlıyor; aynı anda biri %19, öbürü %20 yazabiliyor ve kırmızı eşiği (< 20) kaçıyor.
   Durum da batarya 0'ın `BATTERY_STATUS`'ını kullanır. O mesaj hiç gelmediyse, yüzdesi yoksa ya da kesildiyse `SYS_STATUS`'a
   geçer.
2. **Bataryanın "eski" sayılması (B10).** Aralık yalnız yüzdeyi veren mesajdan ölçülür: iki mesaj arka arkaya gelince
   gri ↔ yeşil gidip gelmez. Çok kayıplı telsizde sınır büyümeye devam etmez: en çok 20 sn.
3. **Oynatma başlarken canlı kare (B8).** Kipin değişmesi ile karenin yazılması aynı kilit altında olur. Oynatmaya geçildikten
   sonra işlenmesi biten canlı kare ekrana yazılmaz, tersi de öyle.
4. **Zincir canlı mı, kayıttan mı (14.12 K2).** Karar her zincir için ayrı verilir; göreli yol zincirin kendi klasörüne göre
   çözülür, seçeneklerin değerleri (`--taban x`) ad sanılmaz. "Simi kapat" ve simin kendiliğinden kapanması yalnız canlı
   zinciri durdurur.
5. **Ölçek değişince gelen yanlış soru (14.12 K5).** Arayüz ölçek için kendini yeniden açınca, çalışan sim parçaları
   "önceki oturumdan kalan" diye sorulmaz.
6. **Kutu etiketleri görüntüden taşmaz.** "seçilen · %91" ve "◆ ground truth" yazıları görüntünün içinde kalır.

## Kararlar

- Üst sınır 20 sn: beklenen en yavaş telsizde (6,5 sn'de bir) üç aralık 19,5 sn eder, o yüzden bozulmaz. Batarya 20 sn'de en çok
  2–3 puan düşer.
- PX4'ün uyarı düzeyi (düşük, kritik) `BATTERY_STATUS` kesilince silinmez: batarya bu arada iyileşmez, uyarıyı kaldırmak
  daha tehlikelidir.
- Zincirin değer alan seçenekleri `src/vision/zincir/ana.py`'den alınır; ikisinin aynı kaldığını bir test denetler.

## Kapsam dışı

- Arayüz ilk simde "Dış mod 1" yazıyordu: nedeni bulunmuş ve düzeltilmişti (köprü listeyi istiyor, Durum nedenini yazıyor).
- Gerçek telsiz ve gerçek batarya ile deneme.
