"""Example block file with a mistake no check can see: the tilt of the camera is forgotten. It loads
and gives finite unit vectors, and is 35 degrees wrong: what the shadow kip is for (the prototype
caught it there; the chain's golge_fark_deg warns above 1 degree, K1).
Try it on a running chain in the shadow: vision_ayar yon ornek_bloklar/yon_egimsiz.py
"""

import math

YAZAN = "Ahmet Kazal (m12 örneği)"
NE_YAPAR = (
    "Kameranın 35° eğimini unutur: sınamayı geçer ama yönü 35° yanlış verir. Shadow mode'da "
    "denenmesi gereken bloğun örneği (K1 uyarısı 1°'nin üstünde)."
)


def piksel_to_yon(u: float, v: float, kamera: dict) -> tuple[float, float, float]:
    """Body FRD unit direction of the pixel, as if the camera looked straight forward."""
    x, y, z = 1.0, (u - kamera["cx"]) / kamera["fx"], (v - kamera["cy"]) / kamera["fy"]
    n = math.sqrt(x * x + y * y + z * z)
    return x / n, y / n, z / n
