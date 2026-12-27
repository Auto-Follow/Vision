# Bulgular (27.12.2026)

Kaynak: ekransız senaryoların resimleri (228) ve aynı günkü canlı sim denemesinin resimleri.

## A. Açık kusurlar (doğrudan düzeltilir)

| No | Ekran | Bulgu | Neden önemli |
|---|---|---|---|
| A1 | Uçuş, Üstten görünüm | Sim kapalıyken ve gerçek uçuşta dron bağlı değilken "Altitude 9,0 m" yazıyor; bu bir ölçüm değil, çizim için sabit sayı | Olmayan ölçüm gerçekmiş gibi okunur |
| A2 | Uçuş, Üstten görünüm | Yerde "Altitude -0,0 m" | Anlamsız eksi |
| A3 | Uçuş, Rota | "rotanın %42'i bitti": ek sayıya uymuyor | Yazım |
| A4 | Uçuş, Rota | İpucu ve insan boyu yazısı 1920 px'te bile "…" ile kesiliyor | Okunmuyor |
| A5 | Uçuş, Rota | Kalıbın boyut hatası kesiliyor: "kare için 5…" (izin verilen aralık görünmüyor) | Hatanın işe yarayan yarısı yok |
| A6 | Uçuş, Kamera | "arayüz 2 FPS": görüntü yokken ya da duraklatılmışken çizecek şey az olduğu için sayı düşük, donma gibi okunuyor | Yanıltıyor |
| A7 | Bloklar, Pipeline | Kartların durum satırı 1920 px'te bile kesiliyor (Hedefi seç, Gecikme, PX4'e gönder, Takip modu, Dron) | Kartın asıl bilgisi okunmuyor |
| A8 | Bloklar, İnsanı bul | `ground_truth` algılayıcısında etkisi olmayan Confidence eşiği kaydırıcısı görünüyor | Çalışmayan denetim |
| A9 | Bloklar, blok kartı | Aynı kartta "m/sn" ve "m/s" birlikte | Tutarsız birim |
| A10 | Kayıtlar | Son sütun pencere kenarında "…" olmadan kesiliyor; model sütunu geniş pencerede yer varken de kesiliyor | Okunmuyor |
| A11 | Kurulum | "QGC'nin MAVLink yönlendirmesi (po…" | Okunmuyor |
| A12 | Sağlık | Sınır sayısı (0,5 ve 4,9) çubuğun arkasında kalıyor | Okunmuyor |

## B. Görünüşü değiştirenler (önce / sonra resmiyle seçilir)

| No | Ekran | Bulgu | Öneri |
|---|---|---|---|
| B1 | Uçuş, Değerler | Panel açılışta yalnız iki büyük göstergeyi, onları da yarım gösteriyor; hız, yükseklik ve batarya kaydırınca görünüyor. Üstünde Üstten görünümün üst yarısı boş | Sağ sütunun bölünmesi: Değerler bütün göstergeleri kaydırmadan gösterecek kadar yer alır |
| B2 | Uçuş, Rota | Rota seçimi satırın ortasında, kalıbın ayarı ondan önce, solda | Sırayla: rota, (kalıbın ayarı), Baştan başlat, Durdur, dosya; durum yazısı en sağda |
| B3 | Yardım | İlk bölüm 8 satırlık tek paragraf | Aynı bilgi, konu başına bir satır |
