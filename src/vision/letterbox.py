"""Letterbox: kameranın lores karesini en-boy oranını koruyarak kare model girişine yerleştirir.

Ölçek ``min(giris/w, giris/h)``'dir; kare gerekirse ``cv2.resize`` ile ölçeklenir ve
kalan alan ortalanmış sabit renkli dolguyla doldurulur. 640x360 lores karede ölçek 1'dir,
yani işlem yalnızca üstte ve altta 140 px dolgudur.

Geri dönüş (:meth:`LetterboxParametreleri.kaynaga_cevir`) model girişi pikselini kaynak
kare (lores) pikseline çevirir. Koordinatlar OpenCV görüntü düzlemindedir: orijin sol üst,
x sağa, y aşağı; kutu köşeleri sürekli koordinattır (``i`` numaralı piksel ``[i, i + 1)``
aralığını kaplar). Bu piksel kuralı ortak spec (madde 3, 4, 5) yazılana kadar bir
varsayımdır.

Saf modüldür: donanım, dosya veya global durum kullanmaz; yalnızca NumPy ve OpenCV.
"""

from dataclasses import dataclass

import cv2
import numpy as np

# Hailo Model Zoo YOLOv8 HEF girişi 640x640x3 UINT8'dir.
MODEL_GIRIS_BOYUTU: int = 640  # [piksel]


@dataclass(frozen=True)
class LetterboxParametreleri:
    """Bir letterbox işleminin geri dönüş için gereken parametreleri.

    Attributes:
        olcek: Spec'teki ölçek ``min(giris/w, giris/h)`` [model pikseli / kaynak pikseli].
        dolgu_x: Soldaki dolgu [model pikseli]; tek sayılı toplam dolguda küçük olan yarı.
        dolgu_y: Üstteki dolgu [model pikseli]; tek sayılı toplam dolguda küçük olan yarı.
        icerik_genislik, icerik_yukseklik: Ölçeklenmiş karenin model girişindeki boyutu
            [model pikseli]; ``round(w * olcek)``, ``round(h * olcek)``.
        kaynak_genislik, kaynak_yukseklik: Letterbox'a giren karenin gerçek boyutu
            [kaynak pikseli].
        giris_boyutu: Kare model girişinin kenarı [model pikseli].
    """

    olcek: float
    dolgu_x: int
    dolgu_y: int
    icerik_genislik: int
    icerik_yukseklik: int
    kaynak_genislik: int
    kaynak_yukseklik: int
    giris_boyutu: int

    @property
    def olcek_x(self) -> float:
        """Yatayda gerçekleşen ölçek; yuvarlama yüzünden ``olcek``'ten çok az farklı olabilir."""
        return self.icerik_genislik / self.kaynak_genislik

    @property
    def olcek_y(self) -> float:
        """Dikeyde gerçekleşen ölçek; yuvarlama yüzünden ``olcek``'ten çok az farklı olabilir."""
        return self.icerik_yukseklik / self.kaynak_yukseklik

    def kaynaga_cevir(self, x: np.ndarray, y: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
        """Model girişi pikselini (dolgu dahil) kaynak kare pikseline çevirir.

        Dolgu çıkarılır ve ölçeğe bölünür. ``cv2.resize`` kenar koordinatını
        ``x * icerik_genislik / kaynak_genislik`` ile taşıdığı için yuvarlanmış içerik
        boyutundan hesaplanan eksen ölçekleri kullanılır; yuvarlama olmayan boyutlarda
        (640x360, 1920x1080) bunlar ``olcek``'e eşittir. Kırpma yapılmaz: dolgudaki
        noktalar kaynak karenin dışına (negatif ya da boyuttan büyük) düşer.

        Args:
            x: Yatay koordinatlar [model pikseli].
            y: Dikey koordinatlar [model pikseli].

        Returns:
            ``(x, y)`` kaynak karede [kaynak pikseli], float64.
        """
        kaynak_x = (np.asarray(x, dtype=np.float64) - self.dolgu_x) / self.olcek_x
        kaynak_y = (np.asarray(y, dtype=np.float64) - self.dolgu_y) / self.olcek_y
        return kaynak_x, kaynak_y


def letterbox(
    kare: np.ndarray, dolgu_degeri: int, giris_boyutu: int = MODEL_GIRIS_BOYUTU
) -> tuple[np.ndarray, LetterboxParametreleri]:
    """Kareyi en-boy oranını koruyarak ``giris_boyutu`` x ``giris_boyutu`` girişe yerleştirir.

    Args:
        kare: HxWx3 UINT8 kare (lores akışı; kanal sırası değiştirilmez).
        dolgu_degeri: Dolgu pikselinin her kanaldaki değeri [0..255]; ayardaki
            ``tespit.letterbox_dolgu``.
        giris_boyutu: Kare model girişinin kenarı [piksel].

    Returns:
        ``(giris, parametreler)``. ``giris`` bitişik (C-contiguous) UINT8
        ``giris_boyutu x giris_boyutu x 3`` dizidir (HWC); Hailo'nun beklediği NHWC için
        toplu boyutu çağıran ekler (``giris[np.newaxis]``, kopyasız).

    Raises:
        ValueError: Kare HxWx3 UINT8 değilse, boyutu sıfırsa ya da dolgu değeri veya giriş
            boyutu geçersizse.
    """
    if kare.ndim != 3 or kare.shape[2] != 3 or kare.dtype != np.uint8:
        raise ValueError(
            f"letterbox: kare HxWx3 uint8 olmalı, verilen şekil {kare.shape}, tip {kare.dtype}"
        )
    kaynak_yukseklik, kaynak_genislik = kare.shape[:2]
    if kaynak_genislik == 0 or kaynak_yukseklik == 0:
        raise ValueError(f"letterbox: kare boş olamaz, verilen şekil {kare.shape}")
    if not 0 <= dolgu_degeri <= 255:
        raise ValueError(f"letterbox: dolgu değeri 0..255 olmalı, verilen: {dolgu_degeri}")
    if giris_boyutu <= 0:
        raise ValueError(f"letterbox: giriş boyutu pozitif olmalı, verilen: {giris_boyutu}")

    olcek = min(giris_boyutu / kaynak_genislik, giris_boyutu / kaynak_yukseklik)
    # Uzun kenar tam giris_boyutu olur; kısa kenar yuvarlanır ama girişi aşamaz.
    icerik_genislik = min(giris_boyutu, max(1, round(kaynak_genislik * olcek)))
    icerik_yukseklik = min(giris_boyutu, max(1, round(kaynak_yukseklik * olcek)))
    if (icerik_genislik, icerik_yukseklik) != (kaynak_genislik, kaynak_yukseklik):
        # INTER_LINEAR: Ultralytics YOLOv8 ön işlemesiyle aynı enterpolasyon.
        kare = cv2.resize(kare, (icerik_genislik, icerik_yukseklik), interpolation=cv2.INTER_LINEAR)

    toplam_dolgu_x = giris_boyutu - icerik_genislik
    toplam_dolgu_y = giris_boyutu - icerik_yukseklik
    dolgu_x = toplam_dolgu_x // 2
    dolgu_y = toplam_dolgu_y // 2
    giris = cv2.copyMakeBorder(
        kare,
        dolgu_y,
        toplam_dolgu_y - dolgu_y,
        dolgu_x,
        toplam_dolgu_x - dolgu_x,
        cv2.BORDER_CONSTANT,
        value=(dolgu_degeri, dolgu_degeri, dolgu_degeri),
    )
    parametreler = LetterboxParametreleri(
        olcek=olcek,
        dolgu_x=dolgu_x,
        dolgu_y=dolgu_y,
        icerik_genislik=icerik_genislik,
        icerik_yukseklik=icerik_yukseklik,
        kaynak_genislik=kaynak_genislik,
        kaynak_yukseklik=kaynak_yukseklik,
        giris_boyutu=giris_boyutu,
    )
    return giris, parametreler
