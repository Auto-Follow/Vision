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
