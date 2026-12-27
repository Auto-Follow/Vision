# Sonuç (yarım: Görev grubu 1 ve 8 sürüyor)

- **Rota (2), üstten görünümde yol (3), kareyi kaydet (4), zincir kaydırıcıları (5), oynatmada telemetri (6), küçükler (7):** bitti, her birinin testi var.
- **Oynatmada telemetri:** değerler denemenin `px4.ulg`'sinden okunur (`src/flight_log`). İki gerçek kayıtta pyulog ile karşılaştırıldı (165 an): hız en çok 0,14 m/s, yükseklik en çok 0,06 m farklı (değerler seyreltildiği için). 13 MB'lık kayıt ~7 ms'de okundu. `px4.ulg`'de delik olan anda (2026-12-05_14-03-39, 2,4 s) değer gösterilmez.
- **Testin yakaladığı hatalar:** aynı saniyede kaydedilen iki kare birbirinin üstüne yazılıyordu; bir kaydırıcının reddi öbürünün altında da görünüyordu. İkisi de düzeltildi.
- **Kararsız testler (1):** test portları Linux'un geçici port aralığının (32768–60999) altına alındı (24445, 25610, 26613, 27612, 28611 + kayma). Sonra bütün takım `ctest -j30` ile altı kez koştu: 6 × 324 testin hepsi geçti. Daha önce düşen üç test (`test_processes`, `scenario_stop_app_nothing`, `test_mavlink`) 48 boş döngünün yükünde 25'er kez geçti; hata yeniden üretilemedi, yani ilk ikisinin o günkü nedeni kanıtlanmadı. İkisindeki sabit süreler yine de koşula çevrildi (süreç gerçekten açılınca devam eder; pencere kapanışına 4 yerine 15 sn).
- **Kalan (8):** canlı sim denemesi, README, bütün testler.
