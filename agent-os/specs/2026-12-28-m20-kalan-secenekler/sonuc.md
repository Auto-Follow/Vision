# Sonuç (28.12.2026)

Penceresiz canlı simde, gerçek zincir ve gerçek `sim_kayit` / `sim_ozet` / `sim_karsilastir` ile denendi (`Follow/3_m06_Simulasyon/Deneme/2026-12-28-kalan-secenekler/canli.py`):

- **Sınıf seçimi:** COCO yolov8s'in "person" sınıfının adı "insan" yapıldı. Zincir modeli reddetti, kartta 80 sınıflık liste çıktı, "insan" önceden seçiliydi; "Bu sınıfla yükle" ile model yüklendi (sınıf 0). Dron yerdeydi, insanı bulma başarısı bu denemede ölçülmedi.
- **Kayıt videosu:** 720p seçilen kayıtta 1280×720 video, "Videosuz"da video yok.
- **Özeti yeniden yaz:** var olan özet yeniden yazıldı.
- **Videosuz karşılaştırma:** rapor, grafikler ve PlotJuggler dosyası yazıldı, video yok.

**Karar:** `sim_karsilastir` her çalışmada kendi klasöründeki eski çıktıları siler. Videosu olan bir karşılaştırma videosuz yeniden yapılırsa video kaybolurdu; o durumda "Videosuz karşılaştır" kapalıdır ve nedenini söyler.

**Bilinmesi gereken:** model "Son kullanılanlar"dan yeniden yüklenirse sınıf yine sorulur. Kalıcı olması için preset kaydedilir ("Farklı kaydet…"): preset'in algılayıcı bölümüne sınıf numarası da yazılır (`preset.py::blok_bolumu` ile denendi; kaydedilen preset'le canlı açılış denenmedi).

**Testler:** 331 (yeni: `scenario_model_class`, `scenario_record_options`).
