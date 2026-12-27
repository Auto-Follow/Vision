# Sonuç (27.12.2026)

- **Açık kusurlar (A1–A16; A9 kusur çıkmadı):** 15 düzeltme bitti, her birinin testi var. Liste ve ne yapıldığı: `bulgular.md`.
- **Görünüş önerileri (B1–B3):** `ozellik/m20-arayuz-gorunus-onerileri` dalında çalışıyor, birleştirilmedi; seçim arayüz sorumlusunun. Önce / sonra resimleri `Follow/3_m06_Simulasyon/Deneme/2026-12-27-arayuz-gozden-gecirme/resimler/`.
  - B1: Değerler açılışta 530 px (1920 × 1080'de altı göstergenin hepsi kaydırmadan görünür). Küçük pencerede yalnız iki büyük gösterge tam sığar, sağ sütun 395 yerine 456 px olur; kamera görüntüsünün boyu değişmez. Kenar elle sürüklenirse kullanıcının boyu geçerlidir, eski kayıtlı düzen de korunur.
  - B2: Rota satırı soldan sağa: rota, kalıbın ayarı, Baştan başlat, Durdur, dosya; ipucu ve durum sağda.
  - B3: Yardım'ın ilk paragrafı konu başına bir satır.
- **Yeniden dizerken kaybolan uyarı:** B2'nin ilk hâlinde oynatmadaki "canlı simin rotası (kaydın değil)" yazısı düşmüştü ve hiçbir test fark etmedi; resimde görüldü. Yazı geri kondu, `replay.json` artık bunu denetliyor (yazı yokken düştüğü görüldü).
- **Canlı sim denemesi:** birleşmiş hâl iki ekransız koşuda arayüzün kendi düğmeleriyle denendi (`Follow/3_m06_Simulasyon/Deneme/2026-12-27-arayuz-gozden-gecirme/`): rota kalıpları ve bölümün içinden başlatma; kalkış, zincir, kayıt, Follow Target, kaydırıcılar, iniş, kayıttan oynatma. Bütün denetimler geçti. Zincir yarısının ilk koşusu yarıda kesilmişti (aynı anda koşan testlerin sahte PX4'ü yüzünden); tek başına yeniden koştu. Arayüzün işlemci yükü değişmedi (0,50 → 0,48 çekirdek).
- **Testler:** arayüz 326 / 326 (son hâl), zincir 531 (2 atlandı).
- **Kararsız test:** `test_sim_helpers` (`startsOnceAndStopsWithCtrlC`) bütün takımın bir koşusunda düştü: sahte yardımcı Ctrl+C'den sonra 5 sn içinde kapanmadı. Tek başına 3, yük altında 40 kez geçti; neden bulunamadı. Bu işte o koda dokunulmadı.
- **Sim hızı:** canlı koşuda sim gerçek zamanın 0,67'sinde kaldı; aynı gün, değişiklikten önceki kodla da 0,64 ve 0,73'tü. Büyük olasılıkla nedeni bilgisayar: o açılışta güçlü ekran kartı sistemde görünmüyordu (önceki açılışlarda vardı), Gazebo zayıf kartla çizdi. 26.12'deki 0,99 güçlü kartla ölçülmüştü.
