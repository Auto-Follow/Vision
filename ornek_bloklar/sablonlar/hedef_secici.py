"""Hedefi seç şablonu: kendi seçici bloğunu buradan başlat (m12, açık bloklar §4.8).

Zincir her karede sec(kutular, onceki, ayarlar=...) çağırır.

Girdi
  kutular  İnsanı bul'un bu karedeki kutuları: (u0, v0, u1, v1, confidence) demetlerinin listesi.
           u0, v0 sol üst köşe, u1, v1 sağ alt köşe [piksel, tam çözünürlük, u sağa, v aşağı];
           confidence 0–1. Boş olabilir.
  onceki   bir önceki karede seçtiğin kutu (aynı biçimde) ya da None (ilk kare ya da hedef yoktu)
  ayarlar  AYARLAR'daki ayarların şimdiki değerleri (arayüzde kaydırıcı; canlı değişir)
Çıktı
  kutular'dan biri (aynı demet; değiştirme) ya da None: "bu karede hedef yok".

Bu hâliyle: confidence'ı en_az_guven'den düşük kutulara bakmaz; önceki karede bir kutu seçildiyse
ortası ona en yakın kutuyu, seçilmediyse confidence'ı en yüksek kutuyu seçer.
Değiştir: seçme kuralını kendi yönteminle; YAZAN ve NE_YAPAR satırlarını da.
Tak: vision_ayar secici ~/auto_follow_bloklar/secici_benim.py (önce ayrı süreçte sınanır).
"""

YAZAN = "adını yaz"
NE_YAPAR = "Şablon: önceki karede seçilene en yakın kutu; önceki yoksa confidence'ı en yüksek kutu."
# Her ayar arayüzde bir kaydırıcı olur: varsayılan, en az, en çok, adım
AYARLAR = {"en_az_guven": {"varsayilan": 0.25, "en_az": 0.0, "en_cok": 1.0, "adim": 0.05}}


def _orta(kutu: tuple) -> tuple[float, float]:
    """Kutunun ortası (u, v) [piksel]."""
    return (kutu[0] + kutu[2]) / 2, (kutu[1] + kutu[3]) / 2


def sec(kutular: list, onceki: tuple | None, ayarlar: dict) -> tuple | None:
    """Takip edilecek kutu ya da None."""
    # 1. Yeterince emin olunan kutular
    uygun = [k for k in kutular if k[4] >= ayarlar["en_az_guven"]]
    if not uygun:
        return None
    # 2. Önceki yoksa confidence'ı en yüksek kutu
    if onceki is None:
        return max(uygun, key=lambda k: k[4])
    # 3. Önceki varsa ortası ona en yakın kutu (aynı kişide kalmak için)
    ou, ov = _orta(onceki)
    return min(uygun, key=lambda k: (_orta(k)[0] - ou) ** 2 + (_orta(k)[1] - ov) ** 2)
