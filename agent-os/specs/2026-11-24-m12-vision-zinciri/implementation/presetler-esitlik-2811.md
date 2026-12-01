# Preset'ler: ground truth preset'i = `sim_yon_paylas` mı? (GG13–GG14, 28.11.2026, ps)

Spec §19'un ölçümü. Claude ölçtü (ps ajanı); betikler, ham veri ve rapor repo dışında:
`~/Desktop/Follow/3_m06_Simulasyon/Deneme/presetler/` (`betikler/`, `kosular/`, `analiz/`, `rapor.md`).

## Düzen (iki ölçüm için de)

| | |
|---|---|
| Sim | yalıtılmış, penceresiz deneme simi: `GZ_PARTITION=claude_ps`, `GZ_IP=127.0.0.1`, PX4 instance 14, yer istasyonu bağlantısı 24564, onboard (AF_LOS) 24574; video yok; ortak sim kilidi (koşu başına) |
| PX4 + Gazebo | `Autopilot-m15-deneme` `59798201a1` (m06 + Kurt'un özgün AUTO FOLLOW'u) derlemesi; `bin/` kopyası, px4 md5 `8cb73111…` (g1'inkiyle aynı); yalnız okundu |
| Sim betikleri | `sim_kutu_paylas` (8 değer), `sim_yon_paylas`, `gercek_degerler.py`: `Autopilot-birlesim` `deney/m06-acik-bloklar` (`bb5e1304af`; betiklerin md5'i koşu klasörlerinde `surumler.txt`), dosya yoluyla, yalnız okundu |
| Vision zinciri | bu dal, commit `abf15d8`'in anlık kopyası (`git archive`); preset dosyası git'tekinin aynısı + yalnız instance ve port satırları (`kare_kaynagi.dron`, `mavlink.baglanti`, `durum`, `komut`) |
| Eşleme | kareler **damgayla**: `sim_kutu_paylas`'ın her karenin damgasıyla yayınladığı mesaj kare listesi; `sim_yon_paylas`'ın `time_usec`'i karenin eşlendiği pozun zamanı (karenin damgasından 0–16 ms önce, ortanca 8 ms); bir mesaj, zamanından sonraki ilk kareye aittir. Yönle eşlenmez |

## GG13 — açık döngü (28.11 03:10–03:19)

Dron 9 m'de Hold (takip modu yok). `sim_yon_paylas` AF_LOS'u PX4'e değil, PX4 gibi kalp atışı yollayan bir
kaydediciye (`yakala.py`) gönderdi; zincir aynı anda shadow mode'da kendi kaydını (`af_los.csv`: her karenin kararı)
ve durum mesajını yazdı. İki çift, aynı simde art arda:

| | `kusursuz` ↔ `sim_yon_paylas` | `kusursuz_gecikmeli` ↔ `sim_yon_paylas --gecikme 130 --her 3` |
|---|---|---|
| rota | `model_testi` + `takip_testi` (sim 307 s) | `model_testi` (sim 154 s) |
| kare (zincirin işlediği; atladığı) | 9 321; 0 | 4 653; 0 |
| eşlenen kare | 9 321 / 9 321 | 1 551 (`sim_yon_paylas`'ın gönderdiği her kare) |
| "hedef var / yok" aynı | **9 321 / 9 321** (3 977 var, 5 344 yok; ayrışan 0) | **1 551 / 1 551** (1 104 var, 447 yok; ayrışan 0) |
| yön farkı, hedef var (ortanca / en çok) | **2,2e-5° / 4,6e-5°** (kabul ölçütü 0,01°; aşan 0) | **2,2e-5° / 4,8e-5°** (aşan 0) |
| gönderirken gecikme `data[3]` ortanca (p95): zincir / `sim_yon_paylas` | 28 (36) / 8 (20) ms | 132 (140) / 132 (136) ms |
| aynı karenin gönderilme anı farkı (zincir − `sim_yon_paylas`) | ortanca 28 ms, p95 32 ms | ortak gönderilen kare yok (aşağıda); ortalama ~8 ms |
| RTF (1 = gerçek zaman hızı) | 0,995 (`model_testi`), 0,951 (`takip_testi`) | 0,996 |

- **Yön:** iki yol aynı hesap (`seen_by_camera`, insanın ortası = ayaklar + boyun yarısı; `sim_kutu_paylas` yönü
  `float32` yayınlar, zincir normalleştirir). Ölçülen fark zincirin kaydındaki 6 basamaktan (≤ ~5e-5°); `sim_yon_paylas`'ın
  yönü ile karenin ground truth mesajı bit bit aynı (fark 0). Durum mesajındaki `yon` ve `hedef_var` (9 464 paket)
  kayıtla birebir aynı; en büyük paket 3 483 B.
- **"Hedef var / yok":** iki yol da insanın en az yarısı görüntüdeyken "var" diyor (zincirde İnsanı bul'un görünen
  eşiği 0,5, `sim_yon_paylas --gorunen 0.5`). Kutu mesajının 50 ms'de gelmediği kare olmadı.
- **Gecikme farkı (gecikmesiz preset):** zincir aynı kareyi ~28 ms sonra gönderiyor. Neden kare eşleme: `sim_yon_paylas`
  kareyi küçük `camera_info` mesajından (karenin çekildiği adımda) öğreniyor; zincir 2304 × 1296'lık resmin kendisini
  (~9 MB) Gazebo'dan alıyor, karar ancak resim gelince. Gecikmenin ölçüldüğü an da ayrı: `sim_yon_paylas` pozun
  zamanından (karenin 8 ms öncesi), zincir karenin damgasından sayıyor. **Düzeltilmedi, gerekçe:** ground truth
  preset'inin Kamera slotu model preset'lerininkiyle aynı (Gazebo kamerası, resim): `kusursuz` ↔ `coco_onnx` farkı
  yalnız algılayıcıdan gelsin (tasarım §1.1'in alt satırı). `camera_info`'dan kare alan bir Kamera seçeneği yazılabilir
  ama o, preset'ler arasında kamerayı da değiştirirdi. Kapalı döngüdeki etkisi GG14'te ölçüldü.
- **Gecikmeli preset:** gecikme iki yolda da 130 ms + 4 ms'lik fizik adımı (ortanca 132 ms); zincir sayacı karenin
  damgasından başlattığı için aynı kareyi ortalama ~8 ms (poz ile kare arasındaki fark) sonra gönderir.
- **"Her 3" hangi kareleri seçiyor:** iki program sayacı kendi ilk karesinden başlatıyor; bu koşuda üçte birlerin
  ikisi ayrı düştü (ortak gönderilen kare 0). Karşılaştırma bu yüzden `sim_yon_paylas`'ın gönderdiği karelerde
  zincirin o kare için verdiği kararla (`af_los.csv`'deki `atla` satırı karenin yönünü ve "hedef"ini taşır) yapıldı.
  Faz iki programın açıldığı ana bağlı ve gerçek uçuşta da rastgele; hizalamak `sim_yon_paylas`'ı da değiştirmeyi
  isterdi (Autopilot'a yazılmadı).
- RTF'nin `takip_testi`'nde 0,951'e düşmesi: o sırada (03:13–03:14) bu makinede test takımı koştu (alan adları işi) ve
  1 dk yük 11'e çıktı; zincirin gecikmesindeki 68 ms'lik tepe aynı an. Kare kaçırılmadı, eşitlik etkilenmedi.

![Açık döngü](05-presetler-acik-dongu.png)

`05-presetler-acik-dongu.png`: üstte her karede yön farkı (hedef var denen kareler; log eksen, kesikli çizgi 0,01°'lik
kabul ölçütü), altta iki yolun gönderirken gecikmesi (`data[3]`; `sim_yon_paylas` pozun zamanından, zincir karenin
damgasından sayar).

## GG14 — kapalı döngü (28.11 03:24–04:32)

Kurt'un özgün AUTO FOLLOW'u, `AF_VEL_MAX` 5, `AF_K_FF` 1 (geri kalanı airframe ve modül varsayılanı), `takip_testi`; her
koşu taze sim, mod Hold'a geçince koşu 3 s sonra biter. **İki yolda aynı süreçler** çalıştı (`sim_kutu_paylas`,
`sim_yon_paylas`, zincir, kaydediciler); yalnız PX4'e hangisinin gittiği değişti, öbürü kaydediciye ya da shadow mode'a.
Koşular iç içe sırayla, koşu başına kilit ve 30 s ara; ölçüler g1'in `ozet.py`'si (değiştirilmeden).

| ayar | PX4'e giden | Hold anı, rota s (bölüm) | kayıp geçişi | PX4'te gecikme ms | RTF |
|---|---|---|---|---|---|
| (a) gecikmesiz | `sim_yon_paylas` | 114,9 (daire) · 117,6 (daire) · 114,9 (daire) | 14 · 16 · 15 | 20 | 0,99 |
| (a) gecikmesiz | zincir `kusursuz` (active mode) | 77,0 (dönüş) · 88,5 (slalom) · 77,0 (dönüş) | 5 · 8 · 5 | 40 · 28 · 28 | 0,98 |
| (a) denetim | `sim_yon_paylas --gecikme 20` | 88,5 (slalom) · 77,8 (slalom) | 8 · 6 | 32 | 0,98 |
| (b) 130 ms, her 3 | `sim_yon_paylas` | 69,9 (dönüş) · 34,6 (ani durma) | 5 · 1 | 144 | 0,97 |
| (b) 130 ms, her 3 | zincir `kusursuz_gecikmeli` | 35,0 (ani durma) · 34,7 (ani durma) | 1 · 1 | 144 | 0,96–0,97 |
| g1 (27–28.11) | `sim_yon_paylas` 0 ms / 130 ms, her 3 | bitirdi · 115,0 · 156,8 / 34,8 · 34,8 · 35,0 | | 16–24 / 148–152 | 0,96–0,99 |

- **Uçarken kararlar aynı:** zincirin uçurduğu dört koşuda yanında koşan `sim_yon_paylas`'la 3 596 / 3 938 / 778 / 767
  karede "hedef var / yok" hepsinde aynı, yön farkı ≤ 4,8e-5°; `sim_yon_paylas`'ın uçurduğu koşularda zincirin shadow
  kararı her karenin ground truth mesajıyla aynı (4 852 / 4 921 / 3 476 / 2 388 kare). İki yolun farkı yalnız zamanlama.
- **(a):** zincir aynı kareyi 16–28 ms sonra gönderiyor (resmin taşınması, yüke göre), PX4'te gecikme 28–40 ms ↔ 20 ms.
  Kurt'un modu bu farka duyarlı: üç koşunun üçünde zincir daha erken (77–88 s) Hold'a geçti, `sim_yon_paylas` üçünde de
  daire bölümünde (115–118 s). **Denetim:** `sim_yon_paylas`'a 20 ms gecikme verilince (PX4'te 32 ms) o da zincir gibi
  erken kaybetti (88,5 ve 77,8 s, slalom): (a)'daki fark yönden ya da "hedef var"dan değil, bu ~20 ms'den. Zincirin
  gecikmesizdeki fazlası Kamera slotunun (resmin Gazebo'dan taşınması) payı; GG13'teki gerekçeyle bırakıldı.
- **(b):** iki yolda da PX4'te 144 ms. Ani durmada insan kadrajdan 0,90–1,26 s çıkıyor, `AF_LOST_T` 1 s: modun "hedef
  yok"u 1 s'yi bulursa Hold. Dört koşunun üçü g1 gibi ~35 s'de Hold; biri (`sim_yon_paylas`, 0,90 s) atlattı ve
  dönüşte (69,9 s) kaybetti. Kadraj dışı süre "her 3"ün fazına bağlı; iki program fazı ayrı seçiyor. 130 ms ölçütü
  bıçak sırtında: tek koşu yanıltır, en az 3 koşunun dağılımı okunmalı (K10).
- Bütün koşularda yük (1 dk ortanca) 1,8–5,4 (sınır 6), RTF 0,96–0,99; geçersiz koşu çıkmadı (kilit bekleyen ve hiç
  başlamamış bir ilk deneme `a_simyon_1_gecersiz1` olarak ayrıldı).

![Kapalı döngü](06-presetler-kapali-dongu.png)

`06-presetler-kapali-dongu.png`: her koşunun Hold anı; gri çizgiler g1'in aynı ayardaki koşuları.

## Sonuç (A2)

Ground truth preset'i kare kare `sim_yon_paylas`'ın aynısı (yön ve "hedef var / yok"; açık döngüde ve uçarken). Kapalı
döngüde aynı sonucu 130 ms / her 3 ölçütünde veriyor (iki yol aynı bölgede, ikisi de bıçak sırtında); gecikmesizde
vermiyor, çünkü zincir Kamera slotundan geçtiği için ~20 ms daha geç ve Kurt'un modu bu farka duyarlı (denetimle
gösterildi). Öneri: A2 geçerli: `sim_yon_paylas` kıyas aracı olarak kalır (kameranın taşıma süresi olmayan tek yön
kaynağı; g1'in ölçümleri ve Kurt'a giden belge onunla); 130 ms ölçütü için ikisi de kullanılabilir, gecikmesiz
ölçümde hangisinin kullanıldığı yazılmalı.
