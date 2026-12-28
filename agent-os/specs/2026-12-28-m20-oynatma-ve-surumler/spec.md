# Kaydı başka preset'le oynatmak, iki reponun sürümü (m20)

**Neden:** kaynak `Bekleyen_Isler.md` bölüm E, kalan iki özellik.

- Bir uçuş kaydı yalnız uçuştaki preset'le oynatılabiliyor. Zincir başkasını biliyor (`vision_zinciri <deneme> --taban <preset>`), arayüz sunmuyor. Uçuştaki modelin dosyası bu bilgisayarda yoksa kayıt hiç oynatılamıyor.
- **Kod okunurken bulunan hata:** kayıt oynatılırken Bloklar'daki Preset menüsünden başka preset seçilince arayüz oynatmayı kapatıp yerine **canlı** zinciri açıyor; menü bunu söylemiyor.
- Kural 6: bir denemenin Autopilot ve Vision commit'leri aynı adlı `tez-*` etiketini taşır. Kurulum yalnız Autopilot'un commit'ini gösteriyor; reponun birini güncelleyip öbürünü unutan bunu göremiyor.

## Gereksinimler

1. **Kayıtlar:** "Kayıttan oynat…" düğmesinin yanında "▾". Preset listesini açar; uçuştaki preset işaretlidir; seçilen preset'le kayıt oynatılır. "Kayıttan oynat…" bugünkü gibi uçuştaki preset'le açar.
2. **Oynatma sürerken Preset menüsü:** seçilen preset'le **aynı kayıt** yeniden açılır ve aynı kareye gider. Menü ve düğme kayıttan söz eder ("Kaydı bununla oynat"). Canlı zincire dönmek için önce "Oynatmayı bitir".
3. Kişisel preset dosya yoluyla, ortak olan adıyla verilir (canlı zincirdeki kural).
4. **Kurulum:** Autopilot'un satırının altında Vision'ın klasörü, dalı ve commit'i; onun altında etiket satırı:
   - iki repo da aynı `tez-*` etiketinde: yeşil;
   - ikisinin de son etiketi aynı, üstünde yeni commit var: gri bilgi, kaç commit;
   - son etiketleri farklı: sarı uyarı, hangisi hangisinde;
   - etiket yok ya da klasör git deposu değil: nedeni.
   "Yeniden denetle" bunu da yeniler. `git` ayrı süreçte çalışır, pencere beklemez; hiçbir şey değiştirilmez, ağa çıkılmaz.

**Eski taslaktan fark:** 02.12 taslağı (`arsiv/m20-eksikler-2`) her etiketi ayrı satırda yazıyordu. Bugün 9 ortak etiket var; hepsi "ikisi de başka commit'te" derdi. Onun yerine tek satırlık sonuç yazılır.

**Kapsam dışı:** "varsayılandan farklı" özeti; Takip modu kartında zaten var (`px4_params`). Zincirde değişiklik yok.
