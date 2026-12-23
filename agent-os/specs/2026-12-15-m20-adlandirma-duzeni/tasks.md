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
- [x] 5 İç adlar, test adları ve test verisi: kişi adı yerine işin adı (`FollowModeParams.qml`, `GovdeDogrultusuYon`, `takip_ayar_*`); kutu renklerinin anahtarları `sim` / `vision` / `follow`
  - Bu sırada bulunan hata: kart gelmeden önce `govde_dogrultusu` seçeneğinin kutusu yanlış renkteydi; düzeldi, testi eklendi
  - 521 Python testi geçti; arayüzde 313 testin 311'i ilk koşuda, testte eski ad kalmış 2'si düzeltildikten sonra geçti
- [x] 6 Yorumlar: kişi adları, çalışma sırasındaki takma adlar, sohbet alıntıları ve kişisel yollar çıktı; gerekçeler kaldı
  - Her dosyada yorum dışındaki kodun aynı kaldığı betikle karşılaştırıldı; m10 ve Pi programının dosyalarına dokunulmadı
  - Yorumlardaki "K6", "K12" göndermelerinin karşılığı artık depoda: `../2026-11-27-m20-genel-arayuz/kararlar.md`
  - Kartların "Sorumlu" satırı ve örnek blokların yazarı `Ahmet Kazal`; yapay zekâ kullanımı README'nin "Geliştirme yöntemi" bölümünde yazıyor
- [x] İnceleme: birleşen kod ana kopyada kuruldu (`sim_kur --denetle` 15 ✓, 0 uyarı); düzen dosyasında (`arayuz.ini`) adı değişen anahtar yok, kayıtlı düzen korunur
- [ ] "Kendin dene" (aşağıda; ~5 dk, sim gerekmez)

**Kendin dene**

1. Terminalde `auto-follow-arayuz` yaz. Görürsün: arayüz açılır, düzenin eskisi gibidir; üst şeritte "Takeoff" ve "Land" yazar.
2. **Bloklar** → **2 · İnsanı bul**. Görürsün: seçeneklerin yanında "Ahmet Kazal · m08" yazar.
3. **Preset ▾**. Görürsün: "kusursuz" yerine "ground_truth" ile başlayan adlar.
4. **Kayıtlar**. Görürsün: eski denemelerin hepsi listede (o gün kaydedilen "kusursuz" adı onlarda aynen durur). Birini seç, **Özeti aç**: özeti açılır.
5. Terminalde `ozet --help` yaz. Görürsün: ilk satır yeni adın `sim_ozet` olduğunu söyler, komut yine çalışır.
