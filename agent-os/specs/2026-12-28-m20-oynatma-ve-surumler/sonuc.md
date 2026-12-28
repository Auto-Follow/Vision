# Sonuç (28.12.2026)

Penceresiz, gerçek zincirle ve gerçek bir kayıtla (05.12, 1376 kare) denendi; sim gerekmedi (`Follow/3_m06_Simulasyon/Deneme/2026-12-28-oynatma-ve-surumler/canli.py`):

- **Kayıtlar ▾:** kayıt seçilen preset'le ilk karesinden açıldı.
- **Oynarken Preset ▾:** 49. karede preset değiştirildi, yeni zincir 49. kareye döndü; canlı zincir hiç açılmadı.
- **Bütün preset'ler:** 11 preset'in 10'u aynı kareyi (201) oynattı. `v02_pt` açılmaz: Ultralytics kurulmuyor (`VERSIONS.md`), nedeni Olaylar'da yazıyor.
- **Uçuştaki modeli olmayan bilgisayar:** "Kayıttan oynat…" nedenini yazıp açılmadı, ▾ `ground_truth` ile açıldı.
- **Kurulum:** iki reponun dalı, commit'i ve ortak etiketi göründü; okuma repo başına 17 ms.

**Denemede bulunup düzeltilenler**

- Pi preset'leri oynatılamıyordu: Pi profili "kayittan" kaynağına izin vermez. Oynatmada `--profil sim` de verilir.
- Gerçek modelli preset'te eski kareye dönülmüyordu: duraklatılmış zincir tek kare yollayıp susuyor, istek ise yeni kare bekliyordu.
- Yeni preset açılamazsa dönülecek kare unutulur; yoksa sonraki oynatma yanlış karede açılabilirdi.
- Kayıtlar'daki menüde seçim işlenmiyordu (menü kapanınca satır siliniyordu).

**Kod dışında bulunan, bu işte düzeltilmeyen:** eski iki kayıtta (01.12 ve 05.12) video, saat listesinden 2,1–2,4 sn geriden geliyor. Böyle bir kaydın oynatılmasında ground truth kutusu insanın üstünde değil, "bulma oranı" ve "yanlış alarm" da yanlış. Neden: PX4'ün yayın kodlayıcısı 2304×1296'da yetişemeyince önündeki iki kuyruk (30 + 30 kare) doluyor; kaydedici saati kare gelince yazıyor. İşareti `deneme.yaml`'daki `eksik_kare` (bu ikisinde %13–14). Bugünkü sürümün 1920×1080 kaydında, sim 0,70 hızdayken de yok (0,04–0,14 sn, eksik kare 0). Ölçüm: aynı klasörde `gecikme.py`.

**Testler:** 337, hepsi geçti (yeni: `test_repo_versions`, `scenario_repo_versions`, `scenario_replay_other_preset`).
