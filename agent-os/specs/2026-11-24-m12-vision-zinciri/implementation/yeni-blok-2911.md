# Yeni blok şablonu ve preset'i kaydetmek: kısa deneme (GG24, 29.11.2026, y7)

Spec §32'nin denemesi. Claude yaptı (y7 ajanı); betik, ham çıktılar ve rapor repo dışında:
`~/Desktop/Follow/3_m06_Simulasyon/Deneme/yeni_blok/` (`betikler/deneme.py`, `kosular/`, `rapor.md`). Sim açılmadı:
kayıttan, ortak kilitle ve `nice -n 19` ile.

## Düzen

| | |
|---|---|
| Deneme | bi'nin 28.11 02:11 denemesi `2026-11-28_02-11-31_bi_deneme` (3 662 kare, ground truth'u var; yalnız okundu) |
| Kod | bu dal, `62b6363` (GG23) + kaydedilen YAML'da satır kırılmasın düzeltmesi (GG24 commit'i) |
| Komut | gerçek zincir: `python -m vision.zincir <deneme> --taban <preset> --hiz kare --duraklat --kayit <klasör>` |
| İstekler | arayüzün göndereceği JSON (`komut.istek_gonder`) ve `vision_ayar`'ın yazdığı (`ayar.main`, bu denemenin adresiyle) |
| Kapılar | taban preset `kusursuz_y7.yaml` = `kusursuz` + durum `127.0.0.1:5720`, ayar `127.0.0.1:5721`: Ahmet'in arayüzü ve simi (5610 / 5611) karışmaz |
| HOME | denemenin kendi klasörü: `~/auto_follow_bloklar/` ve `~/auto_follow_kayitlar/tarifler/` onun altında |

## Adımlar ve sonuç

| adım | istek | cevap / durum |
|---|---|---|
| 1 şablon (zincirsiz) | `vision_ayar sablon yon` | `şablon kopyalandı: ~/auto_follow_bloklar/yon_benim.py; takmak için: vision_ayar yon ...` |
| 1 bir satır | `AYARLAR`'da `egim_duzeltme_deg` varsayılanı 0.0 → 2.0 | (dosya elle değişti) |
| 2 açılış | `durum` | `preset`: `kusursuz_y7`, `dosya`, `degisti: false`; shadow mode farkı ortanca **0,15°** (simin gerçek yönü ↔ m10) |
| 3 blok | `{"komut":"blok","blok":"pikselden_yon","yol":".../yon_benim.py"}` | `pikselden yön yon_benim.py@5a17cc934ffc (0,1 s'de sınandı)`; olay `blok takıldı` · yol + 64 haneli sha256 |
| 3 fark | 3 s kare kare oynat | `golge_fark_deg` 1,98°, ortanca **1,95°**, `golge_uyari: true` (K1: 1°); yön metrikleri `err_median_deg` 1,84° |
| 4 canlı ayar | `{"komut":"ayar","yuva":"pikselden_yon","ad":"egim_duzeltme_deg","deger":3.0}` | satır `canli`, `ayarlar.egim_duzeltme_deg`; sonra ortanca **2,92°**, `err_median_deg` 2,82° |
| 5 Kaydet | `{"komut":"save"}` | ret: `'kusursuz_y7' bir dosyadan açıldı (...): Kaydet yalnız ~/auto_follow_kayitlar/tarifler/ içindeki preset'lere yazar; Farklı kaydet ile kendi adınla kaydet` |
| 5 Farklı kaydet | `ad: kusursuz` / `ad: yön denemesi` | ret + `oneri: kusursuz_benim` / ret + `oneri: yon_denemesi` |
| 5 Farklı kaydet | `{"komut":"save_as","ad":"yon_denemesi"}` | `preset kaydedildi: ~/auto_follow_kayitlar/tarifler/yon_denemesi.yaml (açmak için: vision_zinciri yon_denemesi)`; `preset` → `kendi`, `degisti: false` |
| 5 aynısı yine | `{"komut":"save_as","ad":"yon_denemesi"}` | ret: `zaten var (...): üstüne yazmak için ustune_yaz: true ...`, `var: true`, `oneri: yon_denemesi_2` |
| 5 Kaydet | `vision_ayar kaydet` | `değişiklik yok: ~/auto_follow_kayitlar/tarifler/yon_denemesi.yaml değiştirilmedi` |
| 7 yeniden aç | `vision_zinciri <deneme> --taban yon_denemesi` | `preset`: `yon_denemesi`, `kendi`, `degisti: false`; aynı blok, `egim_duzeltme_deg` 3; ortanca 2,92° |
| 7 aynı sonuç | iki koşunun `af_los.csv`'si, kare 1000'den duraklatılana dek | **528 / 528 karede yön ve karar birebir aynı** (414'ünde hedef var); tekrarında 502 / 502 (388) |
| 8 değiştir | `gecikme_ms` 80, `egim_duzeltme_deg` −4, Hedefi seç → `secici_en_buyuk.py` | 3 satır: Hedefi seç `yeniden_baslar`, Pikselden yön `canli`, Gecikme / gürültü `canli`; `kaydet: true` |
| 9 Geri al | `{"komut":"revert"}` | `geri alındı (preset yon_denemesi): Hedefi seç (yeniden başladı), Pikselden yön (canlı), Gecikme / gürültü (canlı)`; `degisti: false` |
| 9 yine | `vision_ayar geri_al` | `değişiklik yok: yon_denemesi zaten çalışıyor` |
| 10 dosya değişti | dosyaya bir satır, sonra yeniden aç | `UYARI: pikselden_yon: ~/auto_follow_bloklar/yon_benim.py preset kaydedildiğinden beri değişmiş (...)`; olay `blok dosyası değişmiş`; zincir açıldı |

Kayıtta: koşu 1'in `olaylar.txt`'inde `blok takıldı` (tam yol + tam sha256), `preset kaydedildi` (preset dosyasının
yolu + sha256, taban `kusursuz_y7 (dosya)`); koşu 2'de `blok takıldı · hedef_secici: en_guvenli (preset'in kendi
bloğu)` ve `geri alındı`; koşu 2'nin `tarif.yaml`'ının `bloklar.pikselden_yon.sha256`'sı tam. PX4'e 0 AF_LOS.

Deneme iki kez koşuldu (`kosular/kosu_2911`, düzeltmeden sonra `kosu_2911b`, Vision commit `62b6363-dirty`: düzeltme
henüz commit'siz); iki koşunun sayıları aynı (yalnız duraklatılan kare ve saatler farklı).

## Sapmalar

- `vision_ayar presetler` zincirsiz (spec'te istek ve sözcük vardı; zincirsiz olması `sablon` gibi, listeyi okumak için
  zincire sormak gereksiz).
- Kartında Vision zinciri olmayan, yön kaynağı gecikmesiz / `--her`'siz `sim_yon_paylas` olan bir deneme (bi'ninki gibi)
  `--taban`'sız açılınca preset'i git'teki `kusursuz`'un kendisidir: kaynak `git` ("herkeste aynı"; ilk sürüm
  `deneme` diyordu). Kartın gecikmesi varsa `deneme` kalır (dosyanın kendisi değil). Test eklendi.
- Kaydedilen YAML'da `aciklama` 100 harfte kırılıyordu (geçerli YAML ama okunmuyor): satır sınırı kaldırıldı, deneme
  yeniden koşuldu.
