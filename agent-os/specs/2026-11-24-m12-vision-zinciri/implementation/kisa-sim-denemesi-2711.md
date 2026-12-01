# Kısa sim denemesi — Görev grupları 2–5 (27.11.2026, vz)

GG6'nın ölçümü (`sim-dogrulama.md`) değildir: zincirin parçalarının gerçek simde çalıştığını gösteren tek bir koşu.
Göz kararı değil; sayılar zincirin kendi kayıtlarından ve durum JSON'undan.

## Düzen

| | |
|---|---|
| Vision | yerel kopya, dal `deney/m12-vision-zinciri`, commit `fd1c595` (koşu bu commit'in `git archive` kopyasından) |
| Autopilot | kt'nin yerel dalı `deney/m06-sim-kutu` (`a2c5a481f9`, worktree `Autopilot-insan-boyu`; kusursuz kutu yayıncısı `kutu_paylas.py` orada); Kurt'un modu **yok** (AUTO FOLLOW denenmedi) |
| Sim | yalıtılmış ve penceresiz: `GZ_PARTITION=claude_vz`, `GZ_IP=127.0.0.1`, `HEADLESS=1`, PX4 instance 7 (dron `x500_kamera_35_7`, AF_LOS kapısı 14547), yer istasyonu yerine `pilot.py`; dron 9 m'de, insan `model_testi` rotasında |
| Zincir | tarif `kusursuz` + instance 7'nin değerleri (`kare_kaynagi.dron`, `mavlink.baglanti`); durum UDP 25617, ayar kanalı 25618; istekler `komut.istek_gonder` ile (`vision_ayar`'ın kullandığı işlev) |
| Betikler | Follow `3_m06_Simulasyon/Deneme/vision_zinciri_kod/olcum/gg234_sim.sh`, `ozetle.py`; çıktılar `olcum/gg234_1841/` |

## Sonuçlar

| Ne | Ölçülen |
|---|---|
| Kamera denetimi | `camera_info` ↔ `sitl.yaml`: **AYNI** (en büyük fark 0,000 px) |
| İşlenen kare | 2655 kare, 0 atlanan, 0 hatalı; saniyede 30–31 kare; ilk 17 kare `bekle` (sim saati henüz bilinmiyordu, ~0,5 s) |
| Gölge (sim-yon 14547'yi tutarken) | 1784 sanal mesaj, yaş ortancası 16 ms |
| `gecikme 80` isteği (5 s) | kabul; o 5 s'deki 154 mesajın yaşı 80–84 ms; `gecikme 0` ile geri döndü |
| `kip etkin`, sim-yon açıkken | ret: "14547 kullanımda: sim-yon ya da başka bir gönderici çalışıyor; önce onu kapat; gölgede kalındı" |
| Ö2, m10 yönüyle | `golge_fark_deg` 2195 değer, en çok 0,0000° (tanım gereği) |
| Ö2, `yon_egimsiz.py` takılınca (gölgede) | sınama 0,2 s, kabul; `golge_fark_deg` 457 değer, ortanca 32,9°, en çok 35,0°; takıldıktan 5,0 s sonra (sim saati) terminalde UYARI (10 s ortancası 16,7° > 1°) ve olay; `yerlesik`'e dönünce 5,0 s sonra "yeniden 1°'nin altında" |
| `yon_bozuk.py` | ret: "ValueError: yön sonlu ve uzunluğu 1 olmalı ..."; m10 yönü sürdü |
| Gölge → etkin (sim-yon durdurulunca) | `baglaniyor` → kalp atışı 0,7 s → `susuyor` 0,6 s → `etkin`; istekten cevaba ~1,3 s. sim-yon'un durmasından zincirin ilk mesajına ~2,3 s (betikteki rota komutu ve istek sürecinin açılışı dahil; elle takas 1,5 s'yi aşar, tasarım 3.5 ile aynı) |
| Etkin kip | 854 AF_LOS PX4'e gitti; sıra 1 … 854, **hep +1**; 30,3 mesaj/s (sim saati); yaş (`data[3]`) ortanca 16 ms, p95 20 ms, en çok 24 ms; zincire gelişten gönderime (duvar) ortanca 1,8 ms |
| PX4 tarafı | `listener debug_array`: `name: "AF_LOS"`, `data[4]` 91 → 122 (1 s arayla), `data[5]` 1 |
| Ö1 `kayit` isteği (etkindeyken) | kabul; kayıt yeni klasörde sürdü, gönderim ve sıra kesilmedi; eski klasörün `olaylar.txt`'sinde "kayıt klasörü değişti" |
| `kip golge` | kabul; bağlantı kapandı |
| Durum JSON'u | 2653 paket, en büyüğü 1468 bayt; alanlar spec 8 + `gecis`, `kayit`, `golge_*` |
| Kapanış | Ctrl+C (SIGINT) ile çıkış 0; özet satırı; sim, PX4 ve zincir süreçleri kalmadı |

Yaşın `sim-yon`'unkiyle aynı çıkması (16 ms): yaş sim saatiyle ölçülür ve karenin damgasından gönderime kadar
geçen sim süresidir; kusursuz kutuda algılayıcı yok, Gazebo → Python görüntü taşıması (~duvar saatinde onlarca ms)
sim saati 4 ms'lik fizik adımlarıyla ilerlediği için çoğu zaman bir iki adım içinde kalıyor. Model algılayıcılarıyla
(m08) bu sayı büyür.

## Denenmeyenler (GG6'ya)

- Kurt'un AUTO FOLLOW modunu zincirle uçurmak (`deney/m06-m15-birlesik` + kusursuz kutu yayıncısı gerekir).
- "Hedef YOK": bu koşuda insan kadrajdan çıkmadı (`model_testi`'nin başı); birim testiyle sınanıyor.
- Yön farkının gerçek `los_*`'a karşı ölçümü, sim hızı (RTF) zincirli/zincirsiz, `takip_testi`.
- Pi profili ve `picamera2` (m23).
