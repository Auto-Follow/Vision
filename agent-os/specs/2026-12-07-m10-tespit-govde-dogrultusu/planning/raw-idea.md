# Ham Fikir

Tarih: 2026-12-07
Yol haritası maddesi: m10

## Kullanıcının sözleri

"repoda bir güncelleme varsa onları al; sırada yapmamız gereken kısım ise dönüşüm yaptığımız (m10) branch'i main'e merge edilmiş olmalı. Sıradaki adım deploy kodunun içerisine bu dönüşümlerin de aktarılması; yani AI'dan gelen çıktı dönüşüm yapılarak body frame'e kadar gelecek ve kamera açısının 35 derecede olduğunu ekleyebiliriz (şu an için en azından)."

## Özet (Claude)

m10 dönüşümünün (piksel → body frame, `vision.gorus_dogrultusu.pikselden_govde_dogrultusu`) Pi'deki insan tespiti döngüsüne (`vision.insan_tespiti`, PR #11 ile main'e girdi) bağlanması: Hailo/YOLOv8 çıktısındaki kutular 1920x1080 ana akış pikselinden m10 kamera profilinin çözünürlüğüne (2304x1296) dönüştürülüp her kutu için body FRD birim görüş doğrultusu hesaplanır; kamera montajı 35° aşağı (şimdilik, `config/kamera/pi.yaml`).
