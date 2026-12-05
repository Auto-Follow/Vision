"""İnsanı bul şablonu: kendi algılayıcı bloğunu buradan başlat (m12, açık bloklar §4.8).

Zincir her karede algila(resim, ayarlar=...) çağırır; dosya ayrı bir süreçte çalışır (çökerse zincir
sürer), her kare için en çok 5 sn.

Girdi
  resim    kamera karesi: numpy dizisi, yükseklik × genişlik × 3, uint8, RGB (simde 1080 × 1920);
           salt okunur (değiştirmek gerekirse resim.copy())
  ayarlar  AYARLAR'daki ayarların şimdiki değerleri (arayüzde kaydırıcı; canlı değişir)
Çıktı
  kutu listesi [(u0, v0, u1, v1, confidence), ...]: u0, v0 sol üst, u1, v1 sağ alt köşe [piksel,
  tam çözünürlük, u sağa, v aşağı]; en az 1 piksel en ve boy, resmin içinde; confidence 0–1;
  confidence'a göre büyükten küçüğe. İnsan yoksa [].

Bu hâliyle bir model DEĞİL: zeminden belirgin biçimde koyu olan piksellerin hepsini tek kutuya
alır (resmin 1/4'ünde çalışır, kutuyu tam çözünürlüğe büyütür). Gölgeleri de insan sanar.
Değiştir: algila'nın içini kendi yönteminle (bir model kullanacaksan onu dosyanın başında bir kez
yükle, her karede değil); YAZAN ve NE_YAPAR satırlarını da.
Tak: vision_ayar algilayici ~/auto_follow_bloklar/algilayici_benim.py (önce ayrı süreçte sınanır).
"""

import numpy as np

YAZAN = "adını yaz"
NE_YAPAR = "Şablon (model değil): zeminden koyu piksellerin hepsini tek kutuya alır."
# Her ayar arayüzde bir kaydırıcı olur: varsayılan, en az, en çok, adım
AYARLAR = {
    "koyuluk": {"varsayilan": 60.0, "en_az": 10.0, "en_cok": 200.0, "adim": 5.0},
    "en_az_piksel": {"varsayilan": 50.0, "en_az": 1.0, "en_cok": 5000.0, "adim": 10.0},
}
KUCULTME = 4  # resmin her 4 pikselinden biri: 16 kat daha az iş


def algila(resim: np.ndarray, ayarlar: dict) -> list[tuple[float, float, float, float, float]]:
    """Bu karedeki insan kutuları (bu şablonda en çok bir kutu)."""
    # 1. Küçük, gri resim (her pikselin üç renginin ortalaması)
    gri = resim[::KUCULTME, ::KUCULTME].mean(axis=2)
    # 2. Zemin: resmin ortanca parlaklığı; ondan "koyuluk" kadar koyu pikseller
    koyu = gri < np.median(gri) - ayarlar["koyuluk"]
    if koyu.sum() < ayarlar["en_az_piksel"]:
        return []
    # 3. Koyu piksellerin hepsini içine alan kutu, tam çözünürlükte
    satirlar = np.flatnonzero(koyu.any(axis=1))
    sutunlar = np.flatnonzero(koyu.any(axis=0))
    yukseklik, genislik = resim.shape[:2]
    u0, u1 = sutunlar[0] * KUCULTME, min((sutunlar[-1] + 1) * KUCULTME, genislik)
    v0, v1 = satirlar[0] * KUCULTME, min((satirlar[-1] + 1) * KUCULTME, yukseklik)
    return [(float(u0), float(v0), float(u1), float(v1), 1.0)]
