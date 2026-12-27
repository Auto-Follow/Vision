# Bulgular (27.12.2026)

Kaynak: ekransız senaryoların resimleri (228) ve aynı günkü canlı sim denemesinin resimleri.

## A. Açık kusurlar (doğrudan düzeltildi)

| No | Ekran | Bulgu | Neden önemli | Düzeltme |
|---|---|---|---|---|
| A1 | Uçuş, Üstten görünüm | Sim kapalıyken ve gerçek uçuşta dron bağlı değilken "Altitude 9,0 m" yazıyor; bu bir ölçüm değil, çizim için sabit sayı | Olmayan ölçüm gerçekmiş gibi okunur | Yükseklik "—"; alan soluk çizilir ve "örnek: kameranın 9 m'den gördüğü alan" yazar. Durum'daki Motorlar satırı ve Dron kartı da aynı kurala uyar |
| A2 | Uçuş, Üstten görünüm | Yerde "Altitude -0,0 m" | Anlamsız eksi | Yuvarlanınca sıfır olan sayının eksisi yazılmaz (bütün arayüzde) |
| A3 | Uçuş, Rota | "rotanın %42'i bitti": ek sayıya uymuyor | Yazım | "rota %42 · kalan 21 sn" |
| A4 | Uçuş, Rota | İpucu ve insan boyu yazısı 1920 px'te bile "…" ile kesiliyor | Okunmuyor | Kısaltıldı; boyun nasıl değiştirileceği ipucunda. Küçük pencerede ipucu yazısı yerine bölümün kendi ipucu |
| A5 | Uçuş, Rota | Kalıbın boyut hatası kesiliyor: "kare için 5…" (izin verilen aralık görünmüyor) | Hatanın işe yarayan yarısı yok | "5–60 m olmalı"; hatanın tamamı ipucunda |
| A6 | Uçuş, Kamera | "arayüz 2 FPS": görüntü yokken ya da duraklatılmışken çizecek şey az olduğu için sayı düşük, donma gibi okunuyor | Yanıltıyor | Yalnız canlı görüntünün yanında yazar; Ctrl+D her zaman gösterir |
| A7 | Bloklar, Pipeline | Kartların durum satırı 1920 px'te bile kesiliyor (Hedefi seç, Gecikme, PX4'e gönder, Takip modu, Dron) | Kartın asıl bilgisi okunmuyor | Kutuda kısa satır (kısalan bilgi zaten okta ya da alt satırda); tamamı kartta ve ipucunda |
| A8 | Bloklar, İnsanı bul | `ground_truth` algılayıcısında etkisi olmayan Confidence eşiği kaydırıcısı görünüyor | Çalışmayan denetim | Çalışan seçeneğin eşiği yoksa kaydırıcı görünmez |
| A10 | Kayıtlar | Son sütun pencere kenarında "…" olmadan kesiliyor; model sütunu geniş pencerede yer varken de kesiliyor | Okunmuyor | Tablo 1370 px'e sığar; geniş pencerede model sütunu genişler; kısalan yazının ipucu var |
| A11 | Kurulum | "QGC'nin MAVLink yönlendirmesi (po…" | Okunmuyor | "QGC'nin MAVLink portu", "Gerçek uçuş görüntüsü (port)" |
| A12 | Sağlık | Sınır sayısı (0,5 ve 4,9) çubuğun arkasında kalıyor | Okunmuyor | Çubuk sayının üstüne çıkınca sayı beyaz |
| A13 | Uçuş, Rota | Kayıttan oynatırken panel canlı simin rotasını gösteriyor, bunu söylemiyor | Kaydın bölümü sanılır | "canlı simin rotası (kaydın değil)" |
| A14 | Bloklar, SİM satırı | "◆" olan kutunun yazısı komşularından yukarıda | Dağınık görünüyor | Hepsi aynı satır çizgisinde |
| A15 | Kayıttan oynatma | Zaman çubuğundaki turuncu parçanın anlamı yazmıyor | Anlaşılmıyor | Üstüne gelince "insanın yarısından azı görüntüde" |
| A16 | Kayıtlar | Yön kaynağı bilinmeyince satır "— ·" ile başlıyor; onay kutusu yazıdan 3 px aşağıda | Dağınık görünüyor | Yalnız bilinenler yazılır; aynı hizada |

"m/sn" ile "m/s" karışıklığı kusur değildi: yalnız testlerin eski örnek kartlarında var, gerçek kartlar m/s yazıyor.

## B. Görünüşü değiştirenler (önce / sonra resmiyle seçilir)

| No | Ekran | Bulgu | Öneri |
|---|---|---|---|
| B1 | Uçuş, Değerler | Panel açılışta yalnız iki büyük göstergeyi, onları da yarım gösteriyor; insana uzaklık, sağ-sol açısı, görünen kısım ve son kayıp kaydırınca görünüyor. Üstünde Üstten görünümün üst yarısı boş | Sağ sütunun bölünmesi: Değerler bütün göstergeleri kaydırmadan gösterecek kadar yer alır |
| B2 | Uçuş, Rota | Rota seçimi satırın ortasında, kalıbın ayarı ondan önce, solda | Sırayla: rota, (kalıbın ayarı), Baştan başlat, Durdur, dosya; durum yazısı en sağda |
| B3 | Yardım | İlk bölüm 8 satırlık tek paragraf | Aynı bilgi, konu başına bir satır |
