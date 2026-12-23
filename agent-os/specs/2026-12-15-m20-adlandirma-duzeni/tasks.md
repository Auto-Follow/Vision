# Görevler

Her grup ayrı commit; önce düşen test, sonra değişiklik. Grup bitince testler yeşil, sonra ortak sim dalına birleşir.

- [x] 1 Yazılar: arayüz, kartlar, preset açıklamaları, zincirin iletileri, README, spec'lerdeki kişisel yollar ve alıntılar; sözcük testi; her görünümün önce/sonra resmi
- [x] 2 Klavye hızı 1,4 / 3,5 m/s
- [x] 3 Kayıtlı veri: `govde_dogrultusu`, `ground_truth…` preset'leri, tireli klasörler; eski adları okuma — 519 Python, 313 arayüz testi geçti
  - Eski adlar tek yerde: `tarif.ESKI_TARIF_ADLARI`, `tarif.ESKI_TUR_ADLARI`; yalnız okunur. Eski adla başlatınca zincir yenisini söyler
  - Eski klasörden açılan preset'te Kaydet yeni klasöre yazar; orada aynı adlı başka bir preset varsa üstüne yazmaz
  - Arayüzün ölçüm dosyasında bilgisayarın adı (`makine`) yerine işlemcinin adı (`islemci`)
  - Bir bilgisayardaki 7 eski kayıt yeni kodla açıldı (4'ünün kartında `kusursuz` yazıyor)
- [x] 4 Seçenekler, uygulama adı, ortam değişkenleri; eski adların geçiş süresi (`tests/test_zincir_eski_adlar.py`)
  - Eskisi de çalışır ve yenisini söyler (bir sonraki etiketten sonra kalkar): `vision_zinciri --hiz`, `--yuva`; `vision_karsilastir --cikti`; `af_arayuz`
  - Kimse kullanmadığı için doğrudan değişti: `--kamera-konusu` → `--kamera-topic`; `AF_ARAYUZ_EKRAN`, `AF_PORTAL_KAPALI` → `AUTO_FOLLOW_…`; `AF_H264_BORU` → `AUTO_FOLLOW_H264_HATTI`
  - Arayüz eski Autopilot'la da çalışır: `sim_ozet` ve `sim_karsilastir` yoksa `ozet` ve `karsilastir` aranır; yardımcı programlara PX4 değişkeni iki adıyla verilir. `sim_konum_paylas`'a yalnız `--seed` verilir — 521 Python, 313 arayüz testi geçti
- [ ] 5 İç adlar, test adları ve test verisi
- [ ] 6 Yorumlar
- [ ] Bağımsız inceleme, "Kendin dene" adımları
