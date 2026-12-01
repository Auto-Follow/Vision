# Açık bloklar: kısa sim denemesi (28.11.2026, vb)

GG11.4. GG6'nın ölçümü değildir: durum mesajı sürüm 2'nin, canlı metriklerin ve "simin gerçek yönü" seçeneğinin gerçek
simde çalıştığını gösteren tek bir oturum. Ham veri ve betikler repo dışında:
`~/Desktop/Follow/3_m06_Simulasyon/Deneme/acik_bloklar_vision/olcum/` (`vb_sim.sh`, `analiz.py`, `grafik.py`,
`kosu_0243/`).

## Düzen

- Yalıtılmış, penceresiz deneme simi: `GZ_PARTITION=claude_vb`, `GZ_IP=127.0.0.1`, PX4 instance 9, `HEADLESS=1`,
  ortak sim kilidi (02:43:47–02:56:27). PX4 ve Gazebo kt'nin `Autopilot-insan-boyu` derlemesi (`a2c5a481f9`, salt okunur);
  dron 9 m'de Hold, insan her koşuda bir kez `model_testi` (133 s). `sim_yon_paylas` her koşuda açık (aynı yük).
- Zincir `7f6e295`'in anlık kopyasından (git archive), shadow mode; durum paketleri UDP'den dosyaya.
- Ground truth yayıncısı: `zincirsiz_1` ve `coco`'da kt'nin `kutu_paylas.py`'si (5 değer); `coco_yonlu`, `gt`,
  `zincirsiz_2`'de m06'nın `deney/m06-acik-bloklar` `43c06db656` sürümünün anlık kopyası (8 değer: gerçek yön).
- Koşular (iç içe A/B): `zincirsiz_1` · `coco` (COCO yolov8s `.onnx` + en_guvenli + m10) · `coco_yonlu` (aynısı, 8 değer)
  · `gt` (kusursuz_kutu + en_guvenli + **sim_gercek_yon**: ground truth preset'inin blokları) · `zincirsiz_2`.

## Sonuçlar

| koşu | RTF (rota) | FPS | recall (IoU ≥ 0,3) | yanlış alarm | IoU ort. | yön hatası ortanca / p95 [°] | gecikme ortanca [ms] |
|---|---|---|---|---|---|---|---|
| zincirsiz_1 | 1,000 | — | — | — | — | — | — |
| coco | 1,000 | 12,8 | 0,985 | 0,001 | 0,778 | 0,174 / 0,744 | 112 |
| coco_yonlu | 0,992 ¹ | 13,2 | 0,976 | 0,000 | 0,777 | 0,177 / 0,737 | 108 |
| gt | 0,999 | 30,3 | 1,000 | 0,000 | 0,979 | 0,000 / 0,149 ² | 16 |
| zincirsiz_2 | 1,000 | — | — | — | — | — | — |

(p1'in `degerlendir.py`'si, rotanın tamamı, kayıttan.) m8'in 27.11 canlı COCO koşusuyla tutarlı: recall %98,6 → %98,5,
yön p95 0,73° → 0,74°, gecikme 104 → 108–112 ms.
¹ `coco_yonlu`'da Gazebo'nun RTF'si bir anlık 0,107'ye düştü: o an (02:49:31–49) aynı makinede bu dalın test takımı
koştu (Claude'un hatası: sim sürerken ağır iş). Zincirsiz koşularla zincirli `coco` / `gt` 0,999–1,000.
² Kayıttan hesap gerçek yönü `gercek_degerler.csv`'nin en yakın satırından (50 Hz, ≤ 10 ms uzak) alıyor; canlı metrik
karenin kendi mesajından: canlıda 0,000°.

**Durum mesajı sürüm 2:** `coco` 1 698 paket (en büyük 4 817 B, ortanca 4 775 B; 80 sınıflı model kartı dahil),
`coco_yonlu` 1 760 (en büyük 4 754 B), `gt` 4 086 (3 460 B). Hepsi `surum: 2`, hep 6 slot, sıra spec §11'deki gibi;
slot durumları `running` (bozucu `off`). `ground_truth`: 5 değerle `{box: true, direction: false}` ve Pikselden yön'ün
`reason`'ı "simin gerçek yönü gelmiyor"; 8 değerle `{box: true, direction: true}`.

**Canlı metrik ↔ kayıttan aynı 30 sn** (her 30 sn'de bir paket; `analiz.json`): recall 14 / 15 noktada 3 basamak aynı, birinde
0,001 fark (0,975 ↔ 0,974; ör. 0,933 ↔ 0,933, 0,978 ↔ 0,978), yanlış alarm aynı ya da 0,002 fark, IoU ortancası ≤ 0,015, yön hatası ortancası
≤ 0,03° fark. Farkın nedeni ground truth'un kaynağı: canlıda karenin kendi mesajı (damga eşleşmesi), kayıttan 50 Hz'lik
CSV'nin en yakın satırı.

**Pikselden yön, `coco_yonlu`:** takım içinde (COCO + m10) ortanca 0,13–0,33°, p95 0,3–2,0°; **tek başına** (m10'a gerçek
kutunun ortası) ortanca 0,04–0,11°. Tek başına hata a2'nin 0,001–0,002°'sinden büyük, çünkü sınav kutunun ortasını veriyor
(insanın ortasının izdüşümü değil): kutu ortası ile nişan noktası arasındaki geometrik fark m10'un hatası değildir. m06
gerçek kutunun yanında insanın ortasının pikselini de yayınlarsa (ör. 9. ve 10. değer) "tek başına" m10'u tam ölçer
(öneri, sözleşmede yok).

**Simin gerçek yönü (`gt`):** 4 085 kare, hepsi hedef var; zincirin yönü ile gerçek yön arasında 0,000° (canlı). Ground truth
preset'inin bloklarının sim_yon_paylas'la aynı AF_LOS'u verdiğinin sınaması yapım sırası 3'tür (yapılmadı).

**Ek iş:** kare başına döngü süresi (kusursuz kutu, 30 sn pencere dolu) ortanca 0,43 ms; metrikler 0,5 sn'de bir
yeniden hesaplanırken ~7 ms (900 kare). `gt`'de duvar gecikmesi ortanca 1,7 ms (vz'nin 27.11 ölçümüyle aynı düzey).
