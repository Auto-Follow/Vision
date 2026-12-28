# Durum'da eksik uyarılar (öneri Ö6)

**Madde:** m20 · **Tarih:** 29.12.2026 · **Onay:** Ahmet, 29.12

## Amaç

Kayıt eksik kalıyorsa bunu yalnız Kayıt kartını açan görüyor. İkinci bir kayıt ya da ikinci bir Vision zinciri açılınca arayüz hiçbir şey
demiyor.

## Yapılacaklar

1. **Kaydın kendi uyarıları Durum'da da yazar.** `sim_kayit` mesajındaki `warnings` (video gelmiyor, PX4 ULog yazmıyor ya da büyümüyor, ground
   truth yazılmıyor, kaydedici kapandı, iki sim karıştı) Durum'un Kayıt satırında turuncu görünür. "sim yavaş" ve disk uyarısı alınmaz:
   Durum'da kendi satırları var.
2. **İki kayıt** 5 saniyeden uzun birlikte çalışırsa Kayıt satırı söyler. Zincir hangi kayda yazacağını `aktif` bağlantısından bulur; ikinci kayıt
   bağlantıyı kendine çevirir, birincinin `algilama.csv`'si yarım kalır (`kayit.py`).
3. **İki Vision zinciri** 5 saniyeden uzun birlikte çalışırsa Hedef bilgisi satırı söyler. İkisi de aynı porta durum yollar, kartlar karışır;
   ayar kanalını yalnız ilk açılan alır (`dongu.py:512`).

5 saniye: preset değişirken eski zincir kapanıp yenisi açılır, o an ikisi birlikte görünebilir.

## Kapsam dışı

Arayüz ikinci programı kendisi durdurmaz; `sim_kayit` ve zincir değişmez.
