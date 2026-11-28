"""A fake trial folder for the playback and comparison tests (m06's layout: kamera.mkv,
kamera_kareler.csv, gercek_degerler.csv, deneme.yaml): N frames at 10 FPS, small (1/8 of the
simulation's camera; the source makes them full size), the person a bright rectangle at the true
box. Frames GRI are drawn dim (a threshold detector misses them, the perfect box does not);
frames ARKADA have the person behind the camera (no box). Frame i was taken at T0 + i / 10 and
reached the recording 60 ms later (the stream's delay)."""

import csv
import math
from pathlib import Path

import cv2
import numpy as np
import yaml

T0 = 100.0
FPS = 10.0
N = 20
GECIKME_S = 0.060
OLCEK = 8  # the video is 1/8 of 2304 x 1296
GRI = (5, 6, 7)
ARKADA = (15, 16, 17)
KUTU = (1000.0, 300.0, 1400.0, 1000.0)  # [px] full size; it moves 8 px a frame to the right
KAMERA = {
    "genislik": 2304,
    "yukseklik": 1296,
    "fx": 1773.925048828125,
    "fy": 1773.9251518249512,
    "cx": 1152.0,
    "cy": 648.0,
}
ESIK_ALGILAYICI = '''import numpy as np


def algila(resim):
    """the bright pixels' bounding box (a threshold detector of the tests)"""
    m = resim[:, :, 0] > 160
    if not m.any():
        return []
    v, u = np.nonzero(m)
    return [(float(u.min()), float(v.min()), float(u.max() + 1), float(v.max() + 1), 0.9)]
'''


def kutu(i):
    u0, v0, u1, v1 = KUTU
    return (u0 + 8 * i, v0, u1 + 8 * i, v1)


def bolum(i):
    return "duz" if i < N // 2 else "donus"


def los(i):
    """A unit direction of frame i (any one: the tests compare with it)."""
    a = math.radians(30 + i)
    x, y, z = math.cos(a), 0.01 * i, math.sin(a)
    n = math.sqrt(x * x + y * y + z * z)
    return (x / n, y / n, z / n)


def sahte_deneme(kok, kart=None, n=N, video_boyutu="yayin", gecikme_kartta=True):
    """The folder; returns its path."""
    klasor = Path(kok) / "2026-11-28_02-11-31_sahte"
    klasor.mkdir(parents=True)
    g, y = KAMERA["genislik"] // OLCEK, KAMERA["yukseklik"] // OLCEK
    yazici = cv2.VideoWriter(
        str(klasor / "kamera.mkv"), cv2.VideoWriter_fourcc(*"FFV1"), FPS, (g, y)
    )
    assert yazici.isOpened()
    for i in range(n):
        resim = np.zeros((y, g, 3), np.uint8)
        if i not in ARKADA:
            u0, v0, u1, v1 = (int(round(c / OLCEK)) for c in kutu(i))
            resim[v0:v1, u0:u1] = 90 if i in GRI else 230
        yazici.write(resim)
    yazici.release()
    with (klasor / "kamera_kareler.csv").open("w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["kare_no", "t_sim", "t_duvar", "kopya"])
        for i in range(n):
            w.writerow([i, f"{T0 + i / FPS + GECIKME_S:.3f}", f"{1.8e9 + i / FPS:.3f}", 0])
    sutunlar = [
        "t", "person_x", "person_y", "person_yaw", "drone_x", "drone_y", "ground_distance",
        "los_x", "los_y", "los_z", "box_u_min", "box_v_min", "box_u_max", "box_v_max",
        "visible", "route", "section",
    ]  # fmt: skip
    with (klasor / "gercek_degerler.csv").open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=sutunlar, lineterminator="\n")
        w.writeheader()
        for j in range(int(n / FPS * 50) + 10):  # 50 rows a second, from T0 - 0.1 s
            t = T0 - 0.1 + j * 0.02
            i = min(max(int(round((t - T0) * FPS)), 0), n - 1)
            satir = {
                "t": f"{t:.3f}", "person_x": "13.0", "person_y": "0.0", "person_yaw": "0.0",
                "drone_x": "0.0", "drone_y": "0.0", "ground_distance": "13.0",
                "route": "" if t < T0 else "takip_testi", "section": "" if t < T0 else bolum(i),
            }  # fmt: skip
            x, yy, z = los(i)
            satir.update(los_x=f"{x:.5f}", los_y=f"{yy:.5f}", los_z=f"{z:.5f}")
            if i in ARKADA:
                satir.update(box_u_min="", box_v_min="", box_u_max="", box_v_max="", visible="")
            else:
                u0, v0, u1, v1 = kutu(i)
                satir.update(
                    box_u_min=u0, box_v_min=v0, box_u_max=u1, box_v_max=v1, visible="1.000"
                )
            w.writerow(satir)
    taban = {
        "deneme": {"ad": "sahte", "yer": "sim"},
        "bloklar": {"yon_kaynagi": {"ad": "sim_yon_paylas", "argumanlar": ["--dron", "x"]}},
        "sim": {"rota": "takip_testi", "kamera": dict(KAMERA)},
        "saat": {"yayin_gecikmesi_ms": 60.0} if gecikme_kartta else {},
        "kayitlar": {"ulog": ["px4.ulg"], "video": {"dosya": "kamera.mkv", "boyut": video_boyutu}},
    }
    for anahtar, deger in (kart or {}).items():
        taban[anahtar] = deger
    (klasor / "deneme.yaml").write_text(yaml.safe_dump(taban, allow_unicode=True))
    return klasor


def esik_algilayici(kok):
    """The threshold detector as a block file."""
    yol = Path(kok) / "esik_algilayici.py"
    yol.write_text(ESIK_ALGILAYICI)
    return yol
