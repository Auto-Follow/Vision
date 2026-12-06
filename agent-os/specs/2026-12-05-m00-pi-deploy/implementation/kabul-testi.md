# Pi kabul testi — Görev Grubu 12

Pi: `dronepi.local` (Raspberry Pi 5, Raspberry Pi OS Trixie, Python 3.13.5, Camera Module 3 / imx708, Hailo-8). Kök dosya sistemi: SanDisk Cruzer Blade USB flash bellek (`/dev/sda2`, ext4).

Durum: tespit döngüsü takılmaları incelendi ve düzeltildi (`e564290`). `kur.sh`, yeniden başlatma ve kabul adımları 1–8 henüz yapılmadı.

## Ön inceleme: tespit döngüsü takılmaları (2026-12-06)

Grup 11'deki test videosunda tespit döngüsü 49 saniyenin 18'inde 29 FPS'in altına düşmüştü (`pi-dogrulama.md`). Grup 12'nin ölçümlerinden önce nedeni arandı.

### Yeniden üretme (`6c822fb`)

Komut (pencere ve kayıt açık, 60 s, başka iş yok):

```
timeout -s INT 60 .venv/bin/python -m vision.insan_tespiti --ayar config/tespit/pi.yaml --ekran acik --ayarla kamera.dondur_180=true
```

- **Tespit döngüsü:** 1763 kareden 1688'i işlendi; 55 özet saniyesinin 8'i 29 FPS'in altında (en düşük 10 FPS).
- **Ham kayıt:** `pts.txt` 1764 kare, en uzun aralık 33.3 ms, **kare kaybı yok**. Sorun yalnızca tespit döngüsünde.
- **Kare aralıkları:** JSONL'deki `sensor_ts_ns` aralıklarında 10 boşluk var (66–700 ms). Boşluktan sonraki karenin `kare_alma` süresi ~1 ms: kare zaten bekliyordu, yani döngü ölçülen aşamaların (kare alma, ön işleme, çıkarım, son işleme) **dışında** bloke oldu. Boşluklar düzenli olarak 93 karede bir geldi.
- **Yük ve kernel:** CPU ~%71 boşta, sıcaklık ~65 °C, `throttled=0x0`. `dmesg`'deki `hailo_vdma_buffer_map` → `find_vma` WARN'ları (17 adet) yalnızca açılışta, Hailo'nun ilk buffer eşlemesinde, aynı 15 ms içinde geliyor; takılmalarla ilgisiz.

### Neden (strace)

`strace -f -T` ile ana döngü iş parçacığında 30 ms'yi aşan çağrılar:

1. **JSONL `fsync`'i:** `tespit_kaydi.py` saniyede bir ana döngüde `flush` + `os.fsync` yapıyordu. USB bellekte bir çağrı 100–760 ms sürdü; 45 s'de toplam 5.4 s. A/B denemesi (repo dışı sarmalayıcıyla yalnız JSONL `fsync`'i kapatıldı): atlanan kare ~77 → ~30.
2. **Kilit çekişmesi:** `fsync` kapalıyken kalan takılmalarda ana iş parçacığı `futex`'te 70–270 ms bekledi. Bekleyişler, kayıt iş parçacığının 9–10 baytlık `pts.txt` `write`'larının bittiği anda (µs farkla) bitiyordu. `ParcaliMjpegYazici.kare_yaz` diske yazarken `_kilit`'i tutuyor, ana döngü de her karede `olaylari_al()` ile aynı kilidi bekliyordu.

Kök neden yavaş USB flash bellek. Kayıt ~1.7 MB/s yazıyor; bu bellekte tek bir `write` bile yüzlerce ms takılabiliyor.

### Düzeltme (`e564290`, kullanıcı kararı: "ikisini de düzelt")

- **`tespit_kaydi.py`:** Satırlar bellekte birikir ve saniyede bir tek blok halinde ayrı bir yazıcı iş parçacığına (`tespit-kaydi-yazici`) verilir. `write` + `flush` + `fsync` orada yapılır.
  - Güç kesintisinde en çok ~1 s'lik satır kaybı garantisi korunur.
  - `kayit` olayları beklemeden kuyruğa girer, böylece satır sırası korunur; `baslik` ve `bitis` diske inene kadar beklenir.
  - Yazıcıdaki `OSError` bir sonraki çağrıda ana iş parçacığında yükselir. Davranış önceki gibi ana döngüden "çalışma hatası" ile çıkmaktır.
- **`ham_kayit.py`:** Olay kuyruğu ayrı ve kısa tutulan `_olay_kilidi` ile korunur (kilit sırası `_kilit` → `_olay_kilidi`). `olaylari_al()` disk I/O'sunu beklemez.
- **Testler:** 3 yeni test eklendi (yavaş `fsync` döngüyü bekletmez ve sıra korunur; yazıcı hatası yükselir ve kapanış takılmaz; `olaylari_al` dosya kilidi tutulurken beklemez). Üçü de eski kodda başarısız oluyor. Laptopta 123 passed, 1 skipped; Pi deploy'u `no=0006`: 124 passed, skipped 0.

### Doğrulama (`e564290`)

| Ölçüm | `6c822fb` (60 s) | `e564290` (60 s) | `e564290` (150 s, 2 parça geçişi) |
|---|---|---|---|
| Tespit döngüsü kare / beklenen | 1688 / 1763 | 1764 / 1763 | 4461 / 4462 |
| 29 FPS altı özet saniyesi | 8 / 55 (en düşük 10) | 0 / 57 | 0 / 145 (en düşük 29) |
| 40 ms üstü kare aralığı | 10 (en uzun 700 ms) | 1 (66 ms, açılıştaki 2. kare) | 2 (66 ms, 133 ms) |
| Ham kayıt kare kaybı | 0 | 0 | 0 (4465 kare) |
| CPU (vmstat ort.) | us 13 / sy 3 / wa 5 | us 15 / sy 3 / wa 8 | — |
| Sıcaklık, throttled | 65 °C, 0x0 | — | 69.7 °C, 0x0 |

- **Kalan küçük gecikme:** 150 s'deki 133 ms'lik boşluk 30 s'lik `DURUM` satırıyla aynı anda geldi. `HamKayit.periyodik` ana döngüde `vcgencmd` çağırıyor, klasör boyutunu hesaplıyor ve `kayit.log`'u `flush` ediyor. 30 s'de bir ~1–4 kare kayıp; düzeltilmedi, açık nokta.
- **Parça geçişleri:** Geçişte eski parçanın `fsync`'i kodlayıcı iş parçacığında yapılıyor. Ana döngüyü bekletmedi, ham kayıtta da kare kaybı olmadı.
- **Donanım önerisi (karar repo sorumlusunda):** Kayıtların ve kök dosya sisteminin USB 2.0 flash bellek yerine daha hızlı bir ortamda (NVMe/SSD ya da A2 sınıfı microSD) olması bu tür takılmaları kökten azaltır.

Ölçüm betikleri repo dışında, Pi'de `~/auto-follow-araclar/` altında: `jsonl_analiz.py` (kare aralıkları), `fsyncsiz_calistir.py` (A/B sarmalayıcısı), `skor_karsilastir.py` (11.5).
