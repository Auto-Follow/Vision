# Kayıttan oynatma ve Karşılaştır: gerçek kayıtta doğrulama (GG20, 29.11.2026, ko)

Spec §26'nın ölçümü. Claude ölçtü (ko ajanı); betikler, ham çıktılar ve rapor repo dışında:
`~/Desktop/Follow/3_m06_Simulasyon/Deneme/kayittan_oynatma/` (`betikler/`, `kosular/`, `rapor.md`). Sim
açılmadı (gerekmedi); ağır koşular ortak kilitle ve `nice -n 19` ile, başka ajanların simleri sürerken (yük 7–12).

## Düzen

| | |
|---|---|
| Deneme | bi'nin 28.11 02:11 denemesi `2026-11-28_02-11-31_bi_deneme` (rota `takip_testi`, 3 662 kare, `yayin` videosu 2304×1296 30 FPS, kartta yayın gecikmesi yok → `yayin_varsayilani` 60 ms; kartta Vision zinciri yok, yön kaynağı `sim_yon_paylas` → ground truth preset'i `kusursuz`). Tek kalıcı kopyası Follow'da; yalnız okundu (koşulardan sonra dosyaların sha256'sı kartınkiyle aynı) |
| Kod | bu dal: koşu 1 `9216eed` (GG19), koşu 2–3 `c4a6ab2` (16.6 düzeltmesi); Python asıl Vision'ın `.venv`'i (`PYTHONPATH=src`), `HOME` SP'de (modeller `~/auto-follow-modeller/` → `Deneme/modeller/onnx_resmi_2711/` bağları; kayıtlar SP'de) |
| Modeller | `yolov8s_384x640.onnx@40d460009912` (`coco_onnx`), `v0.2_384x640.onnx` (`v02_onnx`); OpenCV DNN |
| Karşılaştırma | p1'in `degerlendir.py`'si (`Bloklar_Arastirmasi/p1_prototip/olcum/`) aynı koşuların kopyalarında; m8'in 27.11 `cevrimdisi_2` CSV'leri |

## 1. Metrik katmanı ↔ m8 ve p1 (20.1, 20.3)

- m8'in 411 karelik karşılaştırması (7 koşu, `kosu_1919/cevrimdisi_2`; videosu yok, CSV'leri var):
  `kayit_metrikleri` m8'in `ozet.json`'larıyla **532 / 532 sayı aynı** (algılama oranları, yanlış alarm, yanlış
  kutu / dk, IoU, model ms, yön hatası, dört kırılımın hücreleri). Tek fark bilinçli: "görünürken hedef yok"
  (91 hücreden 73'ü): `degerlendir.py` zincirin `yok` kararını saymıyor (m8'in tablosunda hep 0), Vision sayıyor.
- Koşu 1'in iki koşusu (`a/`, `b/`) `degerlendir.py --rota takip_testi` ile: **90 / 90 sayı aynı**; 62 yön hücresi
  tasarım gereği `null` (aşağıda), "görünürken hedef yok" 25 hücre (aynı neden).

## 2. Gerçek komut, istekler, PX4'e 0 mesaj (koşu 1; 20.2, 20.4)

`python -m vision.zincir <deneme> --duraklat --hiz kare` (`sim` profili: durum 5610 + 5614, ayar 5611) `strace -f
--seccomp-bpf -e trace=network` altında; istekler `python -m vision.zincir.ayar` ile; 5610 ve 5614'te dinleyici.

| istek | cevap |
|---|---|
| `vision_ayar` | `kayıttan oynatma: 2026-11-28_02-11-31_bi_deneme, kare 0 / 3662, duraklatildi, hız kare` |
| `oynat` (5 s) / `duraklat` | `oynatılıyor (kare kare ...)` / `duraklatıldı (kare 631)` (durum 633: 16.6'nın bulgusu) |
| `git 1234` | `gidildi: kare 1234 / 3662, t = 107,532 s`; durum `duraklatildi`, kare 1234 (duraklatılmışken bir kez işlendi) |
| `git t=107.97` | `gidildi: kare 1248 / 3662, t = 107,980 s` |
| `git 99999` | ret: `kare_no 0 ile 3661 arasında olmalı` |
| `hiz gercek`, `oynat` (5 s) | gerçek zaman hızında; 5 s'de kare 1248 → 1407, `atlanan` 0 |
| `kip etkin` | ret: `kayıttan oynatmada PX4'e hiçbir şey gönderilmez; shadow mode'da kalındı` |
| `karsilastir algilayici coco_onnx v02_onnx` | `karşılaştırma başladı: ... → .../karsilastirmalar/2026-11-29_00-32-12_..._coco_onnx_v02_onnx` |
| ikinci `karsilastir ...` | ret: `bir karşılaştırma zaten sürüyor (durdurmak için dur: true)` |
| (karşılaştırma bitince) `git 3650`, `oynat` | durum `bitti`, kare 3661 / 3662 |

- **PX4'e 0 mesaj:** zincir süreci yalnız iki UDP soketi açtı (durum, ayar kanalı); `sendto` hedefleri: 5610'a 1 499
  durum paketi + `vision_ayar`'ın 17 isteğinin cevabı (16 istek + 1 hazır mı yoklaması; geçici portlar); **14540'a 0, 5614'e 0** çağrı; `bind` yalnız 5611.
  strace karşılaştırma sürecini (`vision.zincir.karsilastir`) ve onun algılayıcı süreçlerini de izledi: **hiç ağ
  çağrısı yok**. Dinleyiciler: 5610'da 1 499, 5614'te 0 paket (kayıttan oynatma yalnız ilk adrese). `af_los.csv`'de
  `gonderildi = 1`: zincirin kaydında 0 / 813 kare, karşılaştırmanın iki koşusunda 0 / 3 662. Durumda PX4'e gönder
  slotu `status: off`, `reason` "kayıttan oynatma: PX4'e hiçbir şey gönderilmez; Takip modu ve Dron o uçuşun kaydı
  (px4.ulg)"; `oynatma.px4_kaydi` `["px4.ulg", "px4_2.ulg"]`.
- Zincirin açılışı (strace altında): 15,9 s.

## 3. `compare algilayici coco_onnx v02_onnx` (koşu 1, zincirin isteğiyle; 20.3)

Öbür slotlar denemenin preset'i `kusursuz` (Hedefi seç `en_guvenli`, Pikselden yön `sim_gercek_yon`). Süre 667 s
(A 340 s, B 328 s; 3 662 kare ×2, ~11 kare/s, model ortanca 89 / 87 ms; `nice -n 19`, yük 7–12). Kapsam `rota`
(`takip_testi`, sim 75,88–183,36 s, 3 257 kare):

| | A `coco_onnx` | B `v02_onnx` |
|---|---|---|
| görünür kare | 2 427 | 2 427 |
| bulma oranı (recall, IoU ≥ 0,3) | 0,993 | 0,950 |
| IoU ≥ 0,5 | 0,977 | 0,932 |
| yanlış alarm (yanlış kutulu kare payı) | 0,025 | 0,038 |
| yanlış kutu / dk | 45,8 | 68,1 |
| IoU ortancası | 0,79 | 0,78 |
| seçilen kutu doğru insan | 0,985 | 0,968 |
| görünürken "hedef yok" | 0,007 | 0,047 |
| yön hatası | `null` (uygulanmaz) | `null` (uygulanmaz) |

Bölüm bölüm bulma oranı (A / B): `daire` 1,00 / 0,85 (107 kare), `donus` 1,00 / 0,94, `dur_kalk` 1,00 / 0,94,
`duz` 0,99 / 1,00, `slalom` 1,00 / 0,91, `yerinde` 0,98 / 0,97. Kısmi görünürken 0,95 / 0,88, tam 1,00 / 0,95.
B'nin kaçırıp A'nın bulduğu 125 kare, tersi 15 (listeler bütün koşunun karelerini kapsar: zaman çizgisi için).

- **m8 ile tutarlılık:** aynı sıra (coco > v02); m8'in `model_testi` rotasında (uzak, ≥ 25 m'ye dek) v02 0,666,
  burada (`takip_testi`, takip eden dron, 0–20 m) 0,950: fark rotadan ve uzaklıktan (m8'de v02 ≥ 25 m'de 0,47).
- **Yanlış kutular:** coco'nun ikinci kutusu çoğunlukla insanın **gölgesi** (insanın kutusunun hemen altında,
  confidence 0,28–0,41; kare 381'in kesiti raporda). `en_guvenli` insanı seçiyor (seçilen doğru %98,5). m8'in uzak
  rotasında görülmemişti.

## 4. Yönün etkisi: taban `coco_onnx` (koşu 2)

`vision_karsilastir <deneme> algilayici coco_onnx v02_onnx --taban coco_onnx` (komut satırından; öbür slotlar
`coco_onnx` preset'inden: Hedefi seç `en_guvenli`, Pikselden yön `ortatepe_m10`). Süre 504 s (A 247 s, B 257 s;
model ortanca 65 / 68 ms, yük 5–8).

- **Algılama koşu 1 ile kare kare aynı:** iki seçeneğin `algilama.csv`'sinde her karenin kutuları koşu 1'inkiyle
  aynı; `kareler.csv`'nin yön ve karar dışı sütunları 3 662 satırda aynı (ayrı süreçler, biri zincirin isteğiyle biri
  komut satırından: kare kare oynatma belirlenimci). Yalnız yön slotu değişince yalnız yön sayıları değişti.
- Yön hatası (rota, "hedef var" denen kareler): A ortanca **0,273°**, p95 1,58°, en çok 28,9°; B ortanca **0,302°**,
  p95 2,41°, en çok 60,3°. Bölüm bölüm ortanca (A / B): `duz` 0,24 / 0,24, `donus` 0,27 / 0,27, `dur_kalk`
  0,28 / 0,35, `daire` 0,28 / 0,36, `slalom` 0,32 / 0,40, `yerinde` 0,36 / 0,45.
- p1'in `degerlendir.py`'si ile **152 / 152 sayı aynı** (yön sayıları dahil; "görünürken hedef yok" 25 hücre aynı
  nedenle farklı).
- A'nın 5°'yi aşan 35 yön hatası hep `dur_kalk`'ta, insan görüntüde yokken (`visible` 0): coco **dronun kendi
  gölgesini** insan buluyor, zincir "hedef var" ve ~28° yanlış yön veriyor (~1,2 s; kare 1650'nin kesiti raporda).
  Seçilen kutunun yanlış olduğu bu kareler ground truth preset'iyle uçulmuş bir denemede ancak kayıttan görülebilir.

## 5. Oynatma: iki hız, ground truth eşlemesi (koşu 3; 20.2)

Kütüphane yoluyla (`oynatma_ayari` + `zincir_kur`, soketsiz; betik `oynatma_olc.py`), her biri ayrı kilitle;
metrikler zincirin kendi kaydından (`kayit_metrikleri`, rota kapsamı 3 257 kare, 2 427 görünür):

| koşu | hız | slotlar | süre | işlenen / atlanan | recall | IoU ortanca | yön hatası ortanca / p95 |
|---|---|---|---|---|---|---|---|
| 3a | kare kare | ground truth preset'i (`kusursuz`) | 24,6 s (149 kare/s) | 3 662 / 0 | 1,000 | 1,00 | 0 / 0 (`sim_gercek_yon`) |
| 3b | kare kare | taban `kusursuz_kutu_m10` (yön m10) | 24,5 s | 3 662 / 0 | 1,000 | 1,00 | **0,145° / 0,369°** |
| 3c | gerçek zaman | `kusursuz` | **120,9 s** (video 120,8 s) | 3 662 / 0 | 1,000 | 1,00 | 0 / 0 |
| 3d | gerçek zaman | `kusursuz` + `--yuva algilayici=coco_onnx` | 121,0 s | 1 744 / **1 918** | 0,993 | 0,79 | (`sim_gercek_yon`) |
| 3e | `compare pikselden_yon sim_gercek_yon ortatepe_m10` | `kusursuz` | 44,4 s (22 + 22) | 3 662 ×2 | 1,000 | 1,00 | A `null` (uygulanmaz), B 0,14° / 0,37° |

- **Ground truth kayıttan doğru eşleniyor:** her görünür karede ground truth satırı var (recall 1,0, IoU 1,0); m10'un
  ground truth kutusundaki yön hatası 0,145° (p95 0,37°): kare zamanı (`t_sim − 60 ms`) ve satır eşlemesi tutarlı
  (k2'nin ölçtüğü kalan ±10 ms'lik yayın gecikmesi payı H28 ile uyumlu).
- **Gerçek zaman hızı:** video 120,8 s'lik, oynatma 120,9 s. coco ile (model ~67 ms) zincir ~14,7 kare/s işliyor,
  yetişemediği 1 918 kare atlandı ve sayıldı (`atlanan`), Kamera slotunun canlı metriklerinde `fps` 14,7,
  `dropped` 468 / 30 s, `latency_ms` 17,5 (oynarken kaynağın saati duvar saatiyle akıyor). Bulma oranı kare kare
  koşuyla aynı (0,993): atlama örnekleme, sonuç değil.
- `af_los.csv`'de `gonderildi = 1`: beş koşunun hepsinde 0. 3d'nin ilk denemesi ölçüm betiğinin hatasıyla
  (`__main__` koruması yoktu, algılayıcı süreci `spawn` ile betiği yeniden çalıştırdı) başlamadı; betik düzeltilip
  yeniden koşuldu (zincirin kendi komutunda bu koruma var).

## Bulgular ve sınırlar

- **16.6 (düzeltildi):** `pause` kare kare'de iki kare geç tutuyordu; gerçek zaman hızında okuyucu duvar zamanını
  beklerken gelen `pause` sonrası bütün kareler bir sonraki karenin resmiyle geliyordu. Kod `c4a6ab2`, test eklendi.
- **Kaydın başında aynı `t_sim`:** bi'nin kaydında 10–12. karelerin `t_sim`'i aynı (67,160 s) ama resimleri farklı.
  rd'nin (m06) incelemesi: kopya kare yok; m06'nın `kamera_kaydi`'si kaydın başında sim saatini ~90 ms bayat okuyor
  (yalnız kaydın ilk ~0,5 s'si; kök düzeltme m06'da). Zincir bu kareleri sırayla işler (üçü de `algilama.csv`'de);
  PX4'e gönder kuralı ilkinden sonrakini "daha yeni değil" diye göndermez (shadow'da `denetim`). Etkisi: bu karelerde
  ground truth eşlemesinde en çok ~90 ms hata; `kayit_metrikleri` kararları `t_kare`'ye göre eşlediği için üç kare
  aynı kararı paylaşır. Rotadan önce oldukları için `rota` kapsamını etkilemez.
- Algılama süresi bu koşularda ~88 ms (m8'in 27.11'deki 65 ms'sinden yavaş): `nice -n 19` ve başka ajanların simleri
  (yük 7–12). Karşılaştırmanın süresi buna bağlı; sonuçlar (kare kare) bağlı değil.
