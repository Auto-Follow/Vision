"""Example block file (pixel -> direction): a plain pinhole camera tilted down by egim_deg.

The contract (spec m12, requirement 3): piksel_to_yon(u, v, kamera) -> (x, y, z), body FRD
(forward, right, down), length 1; u, v [px] from the left / top edge; kamera has fx, fy, cx, cy,
genislik, yukseklik [px] and egim_deg [deg, down positive]. The same as m10 without distortion.
Try it on a running chain: vision_ayar yon ornek_bloklar/yon_pinhole.py
"""

import math

YAZAN = "Ahmet Kazal (m12 örneği)"
NE_YAPAR = (
    "Bozulmasız iğne deliği kamera: pikseli kameranın eğimiyle gövde yönüne çevirir (m10'un "
    "bozulmasız hâliyle aynı)."
)


def piksel_to_yon(u: float, v: float, kamera: dict) -> tuple[float, float, float]:
    """Body FRD unit direction of the pixel of a camera tilted down."""
    xn = (u - kamera["cx"]) / kamera["fx"]  # to the right of the optical axis
    yn = (v - kamera["cy"]) / kamera["fy"]  # below the optical axis
    t = math.radians(kamera.get("egim_deg", 35.0))
    # the camera's axes in the body: optical axis (cos t, 0, sin t), right (0, 1, 0),
    # down (-sin t, 0, cos t)
    x, y, z = math.cos(t) - yn * math.sin(t), xn, math.sin(t) + yn * math.cos(t)
    n = math.sqrt(x * x + y * y + z * z)
    return x / n, y / n, z / n
