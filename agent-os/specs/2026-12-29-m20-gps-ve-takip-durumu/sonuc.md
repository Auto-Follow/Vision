# Sonuç (29.12.2026)

İki gösterge Değerler'de, GPS satırı Durum'da. Penceresiz, gerçek PX4 ve Gazebo ile denendi
(`Follow/3_m06_Simulasyon/Deneme/2026-12-29-gps-ve-takip-durumu/canli.py`):

- **Canlı sim (72 sn):** GPS "10 uydu · 3D · HDOP 0,7". Takip durumu Hold'da "Kapalı", AUTO FOLLOW'da "TAKİP", yeniden Hold'da "Kapalı".
- **Gerçek kayıt (05.12 14:03):** üç anda gösterge, denemenin `px4.ulg` dosyasındaki durumla aynı: 2280,0 sn Kapalı, 2286,4 sn KAYIP_BEKLE,
  2323,5 sn TAKİP.

Yalnız testle denetlenenler: zayıf GPS (5 uydu, HDOP 3,1), GPS'siz PX4, kesilen GPS mesajı, gerçek uçuş kipi
(`scenario_gps_follow_real`, `scenario_gps_follow_sim`). Simde GPS hep iyidir.

**Kararlar:** motorlar durgunken "GPS konumu yok" turuncu, çalışırken kırmızıdır: masada, bina içinde GPS'in olmaması arıza değildir.
Uzun sözcükler (KAYIP_BEKLE) göstergede daha küçük yazılır.

**Denenmeyen:** gerçek GPS alıcısı ve gerçek telsiz.

**Testler:** 365, hepsi geçti.
