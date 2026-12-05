"""Pikselden yön şablonu: kendi yön bloğunu buradan başlat (m12, açık bloklar §4.8).

Zincir her karede seçilen kutunun ortası için piksel_to_yon(u, v, kamera, ayarlar=...) çağırır.

Girdi
  u, v     kutunun ortası [piksel], tam çözünürlükte (simde 1920 × 1080; KAMERA_BOYUTU ile açılan
           simde ve 05.12'den önceki kayıtlarda 2304 × 1296): u soldan sağa, v yukarıdan aşağı
  kamera   sözlük: fx, fy (odak uzaklığı) ve cx, cy (görüntünün ortası) [piksel], genislik,
           yukseklik [piksel], egim_deg (kameranın aşağı eğimi [derece], aşağı artı; simde 35)
  ayarlar  AYARLAR'daki ayarların şimdiki değerleri (arayüzde kaydırıcı; canlı değişir)
Çıktı
  (x, y, z): dronun gövde ekseninde (PX4 FRD) yön: x ileri, y sağa, z aşağı; uzunluğu 1 (zincir
  0,001'e kadar sapmayı düzeltir, fazlasını reddeder). Dronun kendi eğimi içinde değil, yalnız
  kameranın gövdeye göre eğimi. Çözüm yoksa None: o kare bir şey söylemez.

Bu hâliyle bozulmasız iğne deliği (pinhole) kamerası: simde Ortatepe'nin m10'uyla aynı yönü verir.
Değiştir: adımları kendi yönteminle; YAZAN ve NE_YAPAR satırlarını da.
Tak: vision_ayar yon ~/auto_follow_bloklar/yon_benim.py (önce ayrı süreçte sınanır).
"""

import math

YAZAN = "adını yaz"
NE_YAPAR = "Şablon: kutunun ortasındaki pikseli kameranın eğimiyle gövde yönüne çevirir."
# Her ayar arayüzde bir kaydırıcı olur: varsayılan, en az, en çok, adım
AYARLAR = {"egim_duzeltme_deg": {"varsayilan": 0.0, "en_az": -10.0, "en_cok": 10.0, "adim": 0.5}}


def piksel_to_yon(
    u: float, v: float, kamera: dict, ayarlar: dict
) -> tuple[float, float, float] | None:
    """Kutunun ortasındaki pikselden gövde ekseninde birim yön."""
    # 1. Piksel → kameranın bakışına göre sağa (xn) ve aşağı (yn) eğim (birimsiz)
    xn = (u - kamera["cx"]) / kamera["fx"]
    yn = (v - kamera["cy"]) / kamera["fy"]
    # 2. Kameranın aşağı eğimi [radyan] (kaydırıcıdaki düzeltmeyle)
    t = math.radians(kamera["egim_deg"] + ayarlar["egim_duzeltme_deg"])
    # 3. Kameranın eksenleri gövdede: bakış (cos t, 0, sin t), sağ (0, 1, 0),
    #    aşağı (-sin t, 0, cos t)
    x = math.cos(t) - yn * math.sin(t)
    y = xn
    z = math.sin(t) + yn * math.cos(t)
    # 4. Uzunluğu 1 yap
    n = math.sqrt(x * x + y * y + z * z)
    return x / n, y / n, z / n
