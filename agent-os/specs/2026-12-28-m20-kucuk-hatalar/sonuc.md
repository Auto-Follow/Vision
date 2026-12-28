# Sonuç (28.12.2026)

Altı düzeltmenin altısı da yapıldı. Penceresiz, gerçek PX4, gerçek Gazebo ve iki gerçek zincirle denendi (`Follow/3_m06_Simulasyon/Deneme/2026-12-28-kucuk-hatalar/canli.py`, 82 sn):

- **Batarya:** uçuşta %80'den %50'ye inerken 20 ölçümün 20'sinde Durum ve Değerler aynı yüzdeyi gösterdi, hiç "eski" olmadı.
- **Simi kapat:** simden beslenen zincirin yanında, terminalden göreli yolla açılmış bir oynatma vardı. Soru yalnız ilkini saydı; sim ve ilk zincir durdu, oynatma sürdü.

Yalnız testle denetlenenler:

- **Oynatma başında canlı kare:** kip ile kare aynı kilitte. Aynı test eski düzende (kilitsiz denetim) 20.000 geçişte 431–1057 yanlış kare buldu, yeni düzende 0.
- **Kutu etiketleri:** görüntünün sağından ve üstünden kesilen kutuların etiketleri görüntünün içinde (`scenario_camera_box_edges`, ekran resmine de bakıldı).
- **Ölçek değişince:** yeniden açılan arayüz bunu biliyor ve kalanları sormuyor (`scenario_stop_leftovers_reopened`, `scenario_ui_scale_choice`).
- **Bataryanın en geç 20 sn'de eskimesi** ve `BATTERY_STATUS` kesilince `SYS_STATUS`'a geçiş (`test_mavlink`).

**Zincirin seçenekleri:** arayüz, değer alan seçenekleri kendi listesinden bilir. `ana.py`'ye yeni bir seçenek eklenirse `test_processes` düşer ve listeyi hatırlatır.

**Denenmeyen:** gerçek telsiz ve gerçek batarya.

**Testler:** 339, hepsi geçti (yeni: `scenario_stop_sim_close_two_chains`, `scenario_stop_leftovers_reopened`; birim testlerine 7 yeni denetim).

**Arada düşen test:** `scenario_stop_app_nothing` yoğun koşuda bazen düşüyordu. Neden: arayüz QGC'yi hangi sim açık olursa olsun görür, yanda koşan senaryonun sahte QGC'si "çalışan yok" denetimine sızıyordu. Sahte QGC açıkken iki kez düştü, yokken iki kez geçti. Aynı denetimi yapan üç senaryo artık QGC'yi saymıyor; QGC açıkken de geçiyorlar.
