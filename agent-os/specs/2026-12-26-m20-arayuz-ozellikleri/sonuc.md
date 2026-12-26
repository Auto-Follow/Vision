# Sonuç (yarım: Görev grubu 1 ve 8 sürüyor)

- **Rota (2), üstten görünümde yol (3), kareyi kaydet (4), zincir kaydırıcıları (5), oynatmada telemetri (6), küçükler (7):** bitti, her birinin testi var.
- **Oynatmada telemetri:** değerler denemenin `px4.ulg`'sinden okunur (`src/flight_log`). İki gerçek kayıtta pyulog ile karşılaştırıldı (165 an): hız en çok 0,14 m/s, yükseklik en çok 0,06 m farklı (değerler seyreltildiği için). 13 MB'lık kayıt ~7 ms'de okundu. `px4.ulg`'de delik olan anda (2026-12-05_14-03-39, 2,4 s) değer gösterilmez.
- **Testin yakaladığı hatalar:** aynı saniyede kaydedilen iki kare birbirinin üstüne yazılıyordu; bir kaydırıcının reddi öbürünün altında da görünüyordu. İkisi de düzeltildi.
- **Kararsız testler (1):** test portları Linux'un geçici port aralığının (32768–60999) altına alındı (24445, 25610, 26613, 27612, 28611 + kayma). `ctest -j30` yarıda kesildi: koşan 115 testin hepsi geçti. **Kalan:** bütün takımı `-j30` ile birkaç kez koşmak; `test_processes` ve `scenario_stop_app_nothing`'in yük altında neden düştüğü bulunmadı.
- **Kalan (8):** canlı sim denemesi, README, bütün testler.
