# Sonuç (29.12.2026)

Durum'a üç uyarı eklendi. Penceresiz, gerçek sim, gerçek `sim_kayit` ve gerçek Vision zinciriyle denendi
(`Follow/3_m06_Simulasyon/Deneme/2026-12-29-uyari-eksikleri/canli.py`):

- **Kayıt eksik:** videosu gelmeyen kayıtta "video yayını gelmiyor: 5 sn'dir yeni kare yok". Tek ve sağlam kayıtta satır yeşil kaldı.
- **İki kayıt:** terminalden ikinci `sim_kayit` açılınca, 5 saniye sonra.
- **İki Vision zinciri:** terminalden ikinci zincir açılınca, 5 saniye sonra; biri durunca uyarı kalktı.

**Denemede öğrenilen:** arayüzdeki Kayıt düğmesi çalışan bütün `sim_kayit`'leri durdurur. Davranış değişmedi, uyarı metni artık bunu söylüyor.

**Yalnız testle denetlenen:** preset değişirken kısa süre iki zincir görünmesi uyarı çıkarmıyor (`scenario_two_programs`).

**Testler:** 368, hepsi geçti.
