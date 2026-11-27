# Başlangıç fikri: m12 — Vision zinciri ve AF_LOS gönderici

Yol haritası maddesi: **m12** ("Hedef vektörünün Pixhawk'a gönderilmesi"). Dal `ozellik/m12-vision-zinciri`, PR
başlığı `[M12] Vision zinciri ve AF_LOS gönderici`. Kapsam kararı ve m08/m11 ile ilişkisi:
`karar.md` (bu klasörde; taslakta Follow'daki `vision_zinciri_spec/` klasörünün kökündeydi, Vision'a alınırken buraya
kopyalandı).

## Fikrin kaynağı (aynen)

Hüseyin'in 23.11.2026 toplantısı (Ahmet'in aktardığı sözler, `Follow/devir.md` bölüm 000):

> Yusuf Ortatepenin yazması gereken kod kısımlarını projeye ekle ve yaz, model, pikselden yön falan. [...] Mimarideki,
> stackdek, diyagramdaki, döngüdeki her bir kısmı bir blok olarak düşün [...] Bu blokları istediğim zaman
> alternatifleriyle değiştirebiliyorum gibi düşün. Mesela sim-yön bloğunu akıştan çıkarıp onun yerine ortatepenin kod
> dosyasını atıp simülasyonu kullanmaya devam etmek. [...] Bu arada yapacağımız arayüz genel arayüz olacak, istersem
> gerçek uçuşta istersem simülasyon için kullanabilmeliyim.

## Kısa tanım

Vision reposunda, laptop'ta (simde) ve Raspberry Pi 5'te (gerçek uçuşta) aynı kodla çalışan tek bir program: **Vision
zinciri**. Kameradan kareyi alır, insanı bulur, takip edilecek kişiyi seçer, pikselden gövde eksenindeki yönü
hesaplar ve PX4'e `AF_LOS` mesajı olarak gönderir. Zincirin her halkası bir **bloktur** ve tarif dosyasından seçilir:
yerleşik seçenek, kullanıcının `.py` dosyası ya da (m08'de) model dosyası. Simde ile gerçek uçuş arasında yalnız
**profil** değişir (`sim` | `pi`).

Bu spec zincirin ev sahibidir: sözleşmeler, tarif, profiller, kare kaynakları, simin **kusursuz kutusu**, Yusuf
Ortatepe'nin m10 pikselden yön işlevi, gönderici, gölge/etkin kip, durum yayını, canlı ayar kanalı ve kayıt. Model
algılayıcıları m08'de, kilitli hedef seçici ve hedef kaybı kuralı m11'de gelir.

İlk hedef, tasarım belgesinin yapım sırası 3. adımının ilk cümlesi: **kusursuz kutu + Ortatepe'nin yönü ile `sim-yon`'un
sonucunu tekrar etmek**, sonra `sim-yon`'un yerine geçip Yusuf Kurt'un AUTO FOLLOW modunu uçurmak.

## Dayanaklar

- Tasarım: `Follow/m06_Bloklar_ve_Arayuz_Tasarimi.pdf` Bölüm 2 (bloklar), 3 (takas, tarif, gölge kipi, güvenlik),
  5.1 (pikselden yön), 7 (kayıt), 10 (kodun yeri, sorular), 11 (yapım sırası).
- Kararlar: `Follow/3_m06_Simulasyon/Bloklar_Arastirmasi/kararlar.md` K1, K3, K5, K8, K9.
- Prototip: `Bloklar_Arastirmasi/p1_prototip/` (`zincir.py`, `bloklar.py`, `algilayici.py`, `tarifler/`).
- Kayıt prototipi: `Bloklar_Arastirmasi/k1_kayit_prototip/rapor.md`.
- Araştırma: `Bloklar_Arastirmasi/a1_bloklar/rapor.md` §4, `a2_algilama/rapor.md` §4, `v1_dogrulama/rapor.md`.
