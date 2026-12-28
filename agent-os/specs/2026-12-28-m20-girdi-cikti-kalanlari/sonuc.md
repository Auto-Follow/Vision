# Sonuç (28.12.2026)

On maddenin onu da yapıldı. Penceresiz, gerçek PX4, gerçek Gazebo ve gerçek modelle denendi
(`Follow/3_m06_Simulasyon/Deneme/2026-12-28-girdi-cikti-kalanlari/canli.py`, 73 sn, bütün denetimler geçti).

**Canlı denemede çıkan hata (madde 10).** Hedef yokken Pikselden yön kartında iki kırmızı "biçim uymuyor" satırı vardı. Zincir o
karede bloğu çağırmıyor, `input` ve `output` alanını bütünüyle boş yolluyor. Testlerin örnek mesajı bu hâli taklit
etmediğinden hata görünmemişti; örnek artık gerçek zincirin biçiminde ve bunu bir Python testi gerçek zincirden denetliyor.

- **O4:** incelemenin 6 bozulması yeniden yapıldı, altısı da yakalandı (`scenario_block_closed_warnings`,
  `scenario_block_closed_real`).
- **K1, K2, K7:** canlıda "gz topic …/imager/image (gz.msgs.Image)", "MAVLink 2, UDP 14030" ve "lamba motor komutuna değil,
  ölçülen hız ve eğime bakar". Gerçek uçuş kipinde Kamera "CSI, libcamera (Picamera2)" diyor (senaryo).
- **K3:** açıklaması olan metriğin yanında soluk "?".
- **K4:** Follow Target uçarken kapalı kartta durum makinesi yok, Ayrıntılar'da açıklamasıyla duruyor.
- **K5:** hedef yokken lamba "hedef yok" / "yön yok", mesaj gelmeyince "yok".
- **K6:** yazılamayan klasörle gerçek zincir şablonu reddetti, kutu kapalı kartta göründü.
- **K8:** kazanç küçük. Takip modu kartında yenileme başına 40 µs yerine 17 µs, Dron kartında 12 µs yerine 0 (saniyede 5
  yenileme).

**Test düzeni:** iki senaryo aynı port kümesini alınca ara sıra düşüyor; bu işte iki yeni senaryoda oldu. Aynı numara artık
derleme ayarında reddediliyor.

**Denenmeyen:** gerçek uçuş kipi gerçek Pi ve telsizle.

**Testler (birleşmiş ana kopya):** arayüz 343, zincir 534 (2 atlandı), sim 1216; hepsi geçti. `test_yazi_sozcukleri` bugünkü önceki
işten beri bir dosya adı yüzünden düşüyordu; istisna yazıldı. `test_zincir_gonderici` bir kez, `test_zincir_preset_kaydet` bir
kez yoğun koşuda düştü; tek başlarına (5 ve 3 kez) ve sonraki üç bütün koşuda geçtiler, neden araştırılmadı.
