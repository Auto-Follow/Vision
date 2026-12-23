"""The live metrics of the Vision chain (the open blocks design, K12; spec §15): for every slot of
the pipeline, numbers of the last 30 s on the source's clock, against the ground truth of the
simulation when the chain has it (the perfect box topic of sim_kutu_paylas: the true box, the
share of the person in the picture and, by the m06 contract, the true direction).

The definitions are those of the offline measurement (the prototype's olcum/degerlendir.py, m08's
karar-ve-olcum.md), so that the live numbers and the ones from a record can be put side by side:

    visible frame   the share of the person in the picture (ground truth) is at least 0.5
    true box        the box of the ground truth cut to the picture
    found           some box of the frame has IoU >= 0.3 with the true box (IoU: the area of the
                    intersection / the area of the union of the two boxes, 0..1)
    false box       a box with IoU < 0.1 with the true box, or any box when there is no true box or
                    none of the person is in the picture
    direction error the angle between the direction of a frame said "target" and the true direction

Without ground truth (the Pi; the box topic off; no true direction) the numbers that need it are
None and the slot says gercek: false; the measurements (time, rate, confidence, delay) stay.
The live metrics watch a run; the official numbers come from a record afterwards (m06's sim_ozet,
m08's offline comparison).
"""

import math
import statistics
import time
from collections import deque
from dataclasses import dataclass
from typing import Any

from vision.zincir.sozlesmeler import Yon, aci_deg

PENCERE_S = 30.0  # [s, the source's clock]
HESAP_ARALIGI_S = 0.5  # [s, wall] the metrics are worked out again at most this often
GORUNUR_PAY = 0.5  # sim_yon_paylas' rule: at least half of the person in the picture
BULDU_IOU = 0.3
YANLIS_IOU = 0.1
G, Y = 1920, 1080  # [px] the simulation's frame by default (the chain gives each frame's own)

METRIK_ADLARI: dict[str, tuple[str, ...]] = {
    "kare_kaynagi": ("fps", "dropped", "latency_ms", "camera_same"),
    "algilayici": (
        "visible_frames", "recall", "false_alarm", "iou_median", "ms_median", "ms_p95",
        "confidence_median",
    ),
    "hedef_secici": ("selected", "right_person", "target_true"),
    "pikselden_yon": (
        "err_median_deg", "err_p95_deg", "err_max_deg", "alone_median_deg", "alone_p95_deg",
        "ms_median",
    ),
    "bozucu": ("delay_ms", "her", "age_median_ms", "age_p95_ms", "skipped_share"),
    "gonderici": ("msg_hz", "sent", "shadow", "refused", "old", "age_median_ms", "age_p95_ms"),
}  # fmt: skip

Kutu5 = tuple[float, float, float, float, float]


@dataclass
class KareKaydi:
    """What the window keeps of one frame.

    gercek: the ground truth message of the frame (5 or 8 numbers, [] when the person is behind
    the camera) or None when there is none for it. yalniz_yon: the direction block's answer for the
    middle of the true box ("alone"), or None.
    """

    t: float  # [s, the source's clock] when the frame was taken
    kutular: list[Kutu5]
    secilen: Kutu5 | None
    hedef_var: bool
    yon: Yon | None  # this frame's direction
    gercek: list[float] | None
    karar: str = "gonder"
    atlanan: int = 0
    latency_ms: float | None = None
    algila_ms: float | None = None
    yon_ms: float | None = None
    yalniz_yon: Yon | None = None
    genislik: int = G
    yukseklik: int = Y


def iou(a: tuple, b: tuple) -> float:
    """IoU of two boxes (u0, v0, u1, v1) [px]: intersection / union, 0..1 (the prototype's iou)."""
    iw = max(0.0, min(a[2], b[2]) - max(a[0], b[0]))
    ih = max(0.0, min(a[3], b[3]) - max(a[1], b[1]))
    kes = iw * ih
    bir = (a[2] - a[0]) * (a[3] - a[1]) + (b[2] - b[0]) * (b[3] - b[1]) - kes
    return kes / bir if bir > 0 else 0.0


def yuzdelik(x: list[float], p: float) -> float | None:
    """The prototype's percentile: the value at round(p / 100 * (n - 1)) of the sorted values."""
    if not x:
        return None
    s = sorted(x)
    return s[min(len(s) - 1, int(round(p / 100 * (len(s) - 1))))]


def _ortanca(x: list[float]) -> float | None:
    return statistics.median(x) if x else None


def _pay(pay: int, payda: int) -> float | None:
    return pay / payda if payda else None


def _yuvarla(x: Any, basamak: int = 4) -> Any:
    if isinstance(x, float):
        return round(x, basamak) if math.isfinite(x) else None
    return x


def dogru_kutu(gercek: list[float], genislik: int, yukseklik: int) -> tuple | None:
    """The true box cut to the picture, None when nothing of it is in the picture."""
    if len(gercek) < 5:
        return None
    u0, v0 = max(0.0, gercek[0]), max(0.0, gercek[1])
    u1, v1 = min(float(genislik), gercek[2]), min(float(yukseklik), gercek[3])
    return (u0, v0, u1, v1) if u1 > u0 and v1 > v0 else None


def gercek_yon(gercek: list[float] | None) -> Yon | None:
    """The true direction of the ground truth message (numbers 6-8, the m06 contract), if any."""
    if gercek is None or len(gercek) < 8:
        return None
    x, y, z = (float(c) for c in gercek[5:8])
    n = math.sqrt(x * x + y * y + z * z)
    return (x / n, y / n, z / n) if math.isfinite(n) and n > 0.5 else None


class Metrikler:
    """The window of the last PENCERE_S and the metrics worked out from it."""

    def __init__(self, pencere_s: float = PENCERE_S, aralik_s: float = HESAP_ARALIGI_S) -> None:
        self.pencere_s, self.aralik_s = pencere_s, aralik_s
        self.kareler: deque[KareKaydi] = deque()
        self.gonderimler: deque[tuple[float, float, bool]] = deque()  # (t, delay [ms], real)
        self.retler: deque[tuple[float, str]] = deque()  # (t, "denetim" | "eski")
        self.son_hesap = -math.inf  # [s, wall]
        self._sonuc: dict[str, tuple[dict[str, Any], bool]] = {}
        self._baglam: dict[str, Any] = {}

    # --- adding ---------------------------------------------------------------------------------

    def _temizle(self, t: float) -> None:
        if self.kareler and t < self.kareler[-1].t - 1.0:  # the clock went back: a new run
            self.kareler.clear()
            self.gonderimler.clear()
            self.retler.clear()
        alt = t - self.pencere_s
        for kuyruk in (self.kareler, self.gonderimler, self.retler):
            while kuyruk and _zaman(kuyruk[0]) < alt:
                kuyruk.popleft()

    def kare_ekle(self, kayit: KareKaydi) -> None:
        self._temizle(kayit.t)
        self.kareler.append(kayit)

    def gonderim_ekle(self, t: float, gecikme_ms: float, gercek: bool) -> None:
        """A message sent (gercek) or counted in the shadow, of the frame taken at t."""
        self.gonderimler.append((t, gecikme_ms, gercek))

    def ret_ekle(self, t: float, tur: str) -> None:
        """A direction the sender did not send: "denetim" (failed check) or "eski" (too old)."""
        self.retler.append((t, tur))

    # --- the numbers ----------------------------------------------------------------------------

    def slot(self, ad: str, **baglam: Any) -> tuple[dict[str, Any], bool]:
        """(the metrics of a slot, whether they are against the ground truth). baglam: values of
        the moment the window does not hold (camera_same, delay_ms, her). Worked out again at most
        every aralik_s (wall clock), or when baglam changes."""
        simdi = time.monotonic()
        if baglam and any(self._baglam.get(k) != v for k, v in baglam.items()):
            self._baglam.update(baglam)
            self.son_hesap = -math.inf
        if simdi - self.son_hesap >= self.aralik_s or ad not in self._sonuc:
            self._sonuc = self.hesapla()
            self.son_hesap = simdi
        metrik, gercek = self._sonuc[ad]
        return {k: _yuvarla(v) for k, v in metrik.items()}, gercek

    def hesapla(self) -> dict[str, tuple[dict[str, Any], bool]]:
        """Every slot's metrics now."""
        if self.kareler:
            self._temizle(self.kareler[-1].t)
        return {
            "kare_kaynagi": self._kamera(),
            "algilayici": self._algilayici(),
            "hedef_secici": self._secici(),
            "pikselden_yon": self._yon(),
            "bozucu": self._bozucu(),
            "gonderici": self._gonderici(),
        }

    def _bos(self, ad: str, kare: int) -> dict[str, Any]:
        return {"window_s": self.pencere_s, "frames": kare, **dict.fromkeys(METRIK_ADLARI[ad])}

    def _kamera(self) -> tuple[dict[str, Any], bool]:
        k = list(self.kareler)
        m = self._bos("kare_kaynagi", len(k))
        if len(k) >= 2 and k[-1].t > k[0].t:
            m["fps"] = (len(k) - 1) / (k[-1].t - k[0].t)
        m["dropped"] = sum(r.atlanan for r in k)
        m["latency_ms"] = _ortanca([r.latency_ms for r in k if r.latency_ms is not None])
        m["camera_same"] = self._baglam.get("camera_same")
        return m, m["camera_same"] is not None

    def _gercekli(self) -> list[tuple[KareKaydi, tuple | None, bool]]:
        """The frames with ground truth: (frame, true box, visible)."""
        sonuc = []
        for r in self.kareler:
            if r.gercek is None:
                continue
            gorunur = len(r.gercek) >= 5 and r.gercek[4] >= GORUNUR_PAY
            sonuc.append((r, dogru_kutu(r.gercek, r.genislik, r.yukseklik), gorunur))
        return sonuc

    def _algilayici(self) -> tuple[dict[str, Any], bool]:
        k = list(self.kareler)
        m = self._bos("algilayici", len(k))
        m["ms_median"] = _ortanca([r.algila_ms for r in k if r.algila_ms is not None])
        m["ms_p95"] = yuzdelik([r.algila_ms for r in k if r.algila_ms is not None], 95)
        m["confidence_median"] = _ortanca([r.secilen[4] for r in k if r.secilen is not None])
        gercekli = self._gercekli()
        if not gercekli:
            return m, False
        gorunur = bulunan = yanlis = 0
        iou_bulunan: list[float] = []
        for r, dk, gor in gercekli:
            en_iyi = max((iou(b[:4], dk) for b in r.kutular), default=0.0) if dk else 0.0
            if gor:
                gorunur += 1
                if en_iyi >= BULDU_IOU:
                    bulunan += 1
                    iou_bulunan.append(en_iyi)
            gorunen = r.gercek[4] if r.gercek and len(r.gercek) >= 5 else 0.0
            yanlis += any(
                dk is None or gorunen == 0 or iou(b[:4], dk) < YANLIS_IOU for b in r.kutular
            )
        m["visible_frames"] = gorunur
        m["recall"] = _pay(bulunan, gorunur)
        m["false_alarm"] = _pay(yanlis, len(gercekli))
        m["iou_median"] = _ortanca(iou_bulunan)
        return m, True

    def _secici(self) -> tuple[dict[str, Any], bool]:
        k = list(self.kareler)
        m = self._bos("hedef_secici", len(k))
        m["selected"] = sum(r.secilen is not None for r in k)
        secilenler = [(r, dk, gor) for r, dk, gor in self._gercekli() if r.secilen is not None]
        if not self._gercekli():
            return m, False
        dogru = sum(bool(dk) and iou(r.secilen[:4], dk) >= BULDU_IOU for r, dk, _ in secilenler)
        m["right_person"] = _pay(dogru, len(secilenler))
        m["target_true"] = _pay(sum(gor for _, _, gor in secilenler), len(secilenler))
        return m, True

    def _yon(self) -> tuple[dict[str, Any], bool]:
        k = list(self.kareler)
        m = self._bos("pikselden_yon", len(k))
        m["ms_median"] = _ortanca([r.yon_ms for r in k if r.yon_ms is not None and r.secilen])
        hata, yalniz = [], []
        yonlu = 0
        for r in k:
            dogru = gercek_yon(r.gercek)
            if dogru is None:
                continue
            yonlu += 1
            if r.hedef_var and r.yon is not None:
                hata.append(aci_deg(r.yon, dogru))
            if r.yalniz_yon is not None:
                yalniz.append(aci_deg(r.yalniz_yon, dogru))
        m["frames"] = yonlu
        if not yonlu:
            return m, False
        m["err_median_deg"] = _ortanca(hata)
        m["err_p95_deg"] = yuzdelik(hata, 95)
        m["err_max_deg"] = max(hata) if hata else None
        m["alone_median_deg"] = _ortanca(yalniz)
        m["alone_p95_deg"] = yuzdelik(yalniz, 95)
        return m, True

    def _alt(self) -> float:
        return self.kareler[-1].t - self.pencere_s if self.kareler else -math.inf

    def _bozucu(self) -> tuple[dict[str, Any], bool]:
        gonderim = [g for t, g, _ in self.gonderimler if t >= self._alt()]
        m = self._bos("bozucu", len(gonderim))
        m["delay_ms"] = self._baglam.get("delay_ms")
        m["her"] = self._baglam.get("her")
        m["age_median_ms"] = _ortanca(gonderim)
        m["age_p95_ms"] = yuzdelik(gonderim, 95)
        kararlar = [r.karar for r in self.kareler if r.karar in ("gonder", "yok", "atla")]
        m["skipped_share"] = _pay(kararlar.count("atla"), len(kararlar))
        return m, False

    def _gonderici(self) -> tuple[dict[str, Any], bool]:
        alt = self._alt()
        g = [x for x in self.gonderimler if x[0] >= alt]
        retler = [x for x in self.retler if x[0] >= alt]
        m = self._bos("gonderici", len(g))
        if len(g) >= 2 and g[-1][0] > g[0][0]:
            m["msg_hz"] = (len(g) - 1) / (g[-1][0] - g[0][0])
        m["sent"] = sum(gercek for _, _, gercek in g)
        m["shadow"] = sum(not gercek for _, _, gercek in g)
        m["refused"] = sum(tur == "denetim" for _, tur in retler)
        m["old"] = sum(tur == "eski" for _, tur in retler)
        m["age_median_ms"] = _ortanca([d for _, d, _ in g])
        m["age_p95_ms"] = yuzdelik([d for _, d, _ in g], 95)
        return m, False


def _zaman(oge: Any) -> float:
    return oge.t if isinstance(oge, KareKaydi) else oge[0]
