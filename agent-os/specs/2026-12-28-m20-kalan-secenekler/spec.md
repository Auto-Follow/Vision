# Arayüzde eksik kalan dört seçenek (m20)

**Neden:** programlar bunları yapabiliyor, arayüz sunmuyor (kaynak: `arayuz_eksikler` raporu, "sonraya"). İlki ekibin kendi eğiteceği model gelince şart: sınıfının adı "person" değilse ("insan" gibi) zincir modeli reddediyor ve arayüz çıkış yolu göstermiyor.

## Gereksinimler

1. **Model yükle, sınıf seçimi:** zincir modeli "hangi sınıf insan, bilinmiyor" diye reddedip sınıf listesini yollayınca İnsanı bul kartında liste çıkar; seçilen sınıfla model yeniden yüklenir. Adı insanı andıran sınıf önceden seçili gelir ama yükleme her zaman kullanıcının tıklamasıyla olur. Adsız modelde numaralar seçilir. Geç gelen cevap, sonradan seçilen başka bir modelin listesini bozmaz.
2. **Videosuz karşılaştırma:** Kayıtlar'da ikinci düğme; rapor ve grafikler yazılır, yan yana video yazılmaz.
3. **Özeti yeniden yaz:** özeti olan denemede; sim güncellenince eski denemeye yeni ölçüler gelir.
4. **Kayıt videosunun seçeneği:** "Denemeyi kaydet" penceresinde. Seçenekler ve adları blok kataloğundan (`kayit` kartı); varsayılan yayın, her açılışta ona döner; seçilen, gösterilen terminal komutunda da yazar.

Zincirde ve sim programlarında değişiklik yok.
