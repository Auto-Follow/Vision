# Sonuç

- **Rota (2), üstten görünümde yol (3), kareyi kaydet (4), zincir kaydırıcıları (5), oynatmada telemetri (6), küçükler (7):** bitti, her birinin testi var.
- **Oynatmada telemetri:** değerler denemenin `px4.ulg`'sinden okunur (`src/flight_log`). İki gerçek kayıtta pyulog ile karşılaştırıldı (165 an): hız en çok 0,14 m/s, yükseklik en çok 0,06 m farklı (değerler seyreltildiği için). 13 MB'lık kayıt ~7 ms'de okundu. `px4.ulg`'de delik olan anda (2026-12-05_14-03-39, 2,4 s) değer gösterilmez.
- **Testin yakaladığı hatalar:** aynı saniyede kaydedilen iki kare birbirinin üstüne yazılıyordu; bir kaydırıcının reddi öbürünün altında da görünüyordu. İkisi de düzeltildi.
- **Kararsız testler (1):** test portları Linux'un geçici port aralığının (32768–60999) altına alındı (24445, 25610, 26613, 27612, 28611 + kayma). Sonra bütün takım `ctest -j30` ile altı kez koştu: 6 × 324 testin hepsi geçti. Daha önce düşen üç test (`test_processes`, `scenario_stop_app_nothing`, `test_mavlink`) 48 boş döngünün yükünde 25'er kez geçti; hata yeniden üretilemedi, yani ilk ikisinin o günkü nedeni kanıtlanmadı. İkisindeki sabit süreler yine de koşula çevrildi (süreç gerçekten açılınca devam eder; pencere kapanışına 4 yerine 15 sn).
- **Canlı sim denemesi (8), 27.12.2026:** iki kapalı sim yan yana, ekransız, arayüzün kendi düğmeleriyle; `Follow/3_m06_Simulasyon/Deneme/2026-12-27-arayuz-ozellikleri/` (`betikler/canli.py <n> rota|zincir`).
  - 10 m'lik kare kalıbı seçildi, yürüdü; kalan süre ve üstten görünümdeki yol doğru. Çubuğun ortasına tıklamak `kenar_2 50`, sürükleyip 0,7'ye bırakmak `kenar_3 49` gönderdi; insan oralardan başladı.
  - Gecikme 0 → 500 → 0 ms, Her N kare 1 → 16 → 1, Görünen eşiği 0,9: çalışan zincir hepsini aldı.
  - Kareyi kaydet 1920 × 1080 PNG yazdı.
  - Kayıttan oynatmada hız, yükseklik, pitch, roll ve batarya kaydın üç anında pyulog ile karşılaştırıldı: hız en çok 0,14 m/s, yükseklik 0,05 m, açılar 0,1° farklı. Kayıt iki ULog parçasından oluşuyordu; ikisi de okundu.
- **Canlı denemenin yakaladığı hatalar (düzeltildi, testi var):**
  - Kalıplar ve kendi rotalar listeye sonradan eklenince rota listesi seçili rotayı değil ilk rotayı yazıyordu (`takip_testi` yürürken `model_testi`).
  - Kaydırıcı her bırakılışta terminale QML uyarısı (`restoreMode`) yazıyordu; senaryolar artık bu uyarıda düşer.
  - Birimi olmayan ayarın yanında boş "-" vardı; zincirin cevabı iki yerde birden yazıyordu.
- **Senaryolara yeni adım:** `slide_item` (basar, sürükler, bırakır); önceki `drag_item` yalnız panel kenarı içindir.
- **Bilinen sınır:** Görünen eşiği yalnız `ground_truth` algılayıcısında vardır; model algılayıcılarında kaydırıcısı çıkmaz.
