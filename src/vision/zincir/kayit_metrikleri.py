"""The metrics of a run of the chain on a record, against the ground truth of the simulation
(gercek_degerler.csv): the offline measurement of the prototype (olcum/degerlendir.py) and m08 (the
"same frames" comparison of 27.11, cevrimdisi.sh), now in Vision so that "Karşılaştır" gives the
same numbers (spec §24). The definitions are those of the live metrics (metrikler.py):

    visible frame        the ground truth says at least 0.5 of the person is in the picture
    found (IoU >= x)     a box of the frame overlaps the true box (cut to the picture) by IoU >= x
    false box            a box with IoU < 0.1 to the true box (or any box when no part of the person
                         is in the picture)
    direction error      the angle between the direction of a decision "target" (karar gonder,
                         hedef 1) and the true direction of its frame
    scope "rota"         the frames while the person walks the route (the prototype and m08: between
    the first and
                         the last row of the route); "hepsi": every frame of the run

The truth row of a frame is the row nearest to its time, at most 11 ms away (the prototype's rule);
a frame without one counts only in the denominators the prototype gives it (processed frames, false
alarm share). One difference to the prototype: "no target while visible" counts the chain's decision
"yok" (the prototype's chain had no such word, so degerlendir.py took it for "bekle" and gave 0 for
the Vision chain).
"""

import bisect
import csv
import math
import statistics
from collections import Counter
from collections.abc import Iterable
from pathlib import Path
from typing import Any

# [px] the camera of a record that does not tell its own (they all are older than 05.12, when the
# sim's camera became 1920 x 1080): the true boxes are cut to the record's camera (kare_sonuclari)
ESKI_KAMERA = (2304, 1296)
ESLESME_S = 0.011
BULDU_IOU, BULDU5_IOU, YANLIS_IOU = 0.3, 0.5, 0.1
GORUNUR_PAY = 0.5
UZAKLIK_BANTLARI = (10, 15, 20, 25)  # [m] horizontal distance drone - person (m8's table)
KIRILIMLAR = ("bolum", "uzaklik_m", "gorunurluk", "bakis")


def csv_oku(yol: Path) -> list[dict[str, str]]:
    with yol.open(newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def iou(a: Iterable[float], b: Iterable[float]) -> float:
    a, b = tuple(a), tuple(b)
    iw = max(0.0, min(a[2], b[2]) - max(a[0], b[0]))
    ih = max(0.0, min(a[3], b[3]) - max(a[1], b[1]))
    kes = iw * ih
    bir = (a[2] - a[0]) * (a[3] - a[1]) + (b[2] - b[0]) * (b[3] - b[1]) - kes
    return kes / bir if bir > 0 else 0.0


def aci(a: Iterable[float], b: Iterable[float]) -> float:
    a, b = tuple(a), tuple(b)
    d = sum(x * y for x, y in zip(a, b, strict=True)) / math.hypot(*a) / math.hypot(*b)
    return math.degrees(math.acos(max(-1.0, min(1.0, d))))


def yuzdelik(x: list[float], p: float) -> float:
    """The prototype's percentile: the value at round(p / 100 * (n - 1)) of the sorted values."""
    if not x:
        return math.nan
    s = sorted(x)
    return s[min(len(s) - 1, int(round(p / 100 * (len(s) - 1))))]


def ozet_degerler(x: list[float]) -> dict[str, float]:
    return {
        "n": len(x),
        "ortanca": statistics.median(x) if x else math.nan,
        "ort": statistics.fmean(x) if x else math.nan,
        "p95": yuzdelik(x, 95),
        "en_cok": max(x) if x else math.nan,
    }


class Gercek:
    """The rows of gercek_degerler.csv by their time."""

    def __init__(self, yol: Path) -> None:
        self.satirlar = csv_oku(yol)
        self.t = [float(r["t"]) for r in self.satirlar]

    def satir(self, t: float) -> dict[str, str] | None:
        """The row nearest to t, at most ESLESME_S away."""
        if not self.t:
            return None
        i = bisect.bisect_left(self.t, t)
        j = min((k for k in (i - 1, i) if 0 <= k < len(self.t)), key=lambda k: abs(self.t[k] - t))
        return self.satirlar[j] if abs(self.t[j] - t) <= ESLESME_S else None

    def rota(self, ad: str | None = None) -> tuple[str, float, float] | None:
        """(name, first, last time) of the route (the given one, else the most walked one)."""
        adlar = Counter(r["route"] for r in self.satirlar if r.get("route"))
        if not adlar:
            return None
        ad = ad or adlar.most_common(1)[0][0]
        t = [float(r["t"]) for r in self.satirlar if r.get("route") == ad]
        return (ad, t[0], t[-1]) if t else None


def dogru_kutu(
    g: dict[str, str], boyut: tuple[int, int] = ESKI_KAMERA
) -> tuple[float, float, float, float] | None:
    """The true box cut to the picture of boyut (W, H) [px]; None without one."""
    if not g.get("box_u_min"):
        return None
    u0, v0, u1, v1 = (float(g[c]) for c in ("box_u_min", "box_v_min", "box_u_max", "box_v_max"))
    u0, u1, v0, v1 = max(0.0, u0), min(float(boyut[0]), u1), max(0.0, v0), min(float(boyut[1]), v1)
    return (u0, v0, u1, v1) if u1 > u0 and v1 > v0 else None


def anahtarlar(g: dict[str, str]) -> dict[str, str]:
    """The groups of a frame (m8's breakdown): route section, horizontal distance band, how much
    of the person is in the picture, from which side the camera sees the person."""
    try:
        d = float(g["ground_distance"])
        bant = next(
            (
                f"{a}-{b}"
                for a, b in zip((0, *UZAKLIK_BANTLARI), UZAKLIK_BANTLARI, strict=False)
                if d < b
            ),
            f">={UZAKLIK_BANTLARI[-1]}",
        )
    except (KeyError, ValueError):
        bant = "-"
    try:
        dx = float(g["person_x"]) - float(g["drone_x"])
        dy = float(g["person_y"]) - float(g["drone_y"])
        # 0: the person walks straight away from the camera, 180: towards it, 90: across
        goreli = abs((math.degrees(float(g["person_yaw"]) - math.atan2(dy, dx)) + 180) % 360 - 180)
        bakis = "yandan" if 30 <= goreli <= 150 else "onden_arkadan"
    except (KeyError, ValueError):
        bakis = "-"
    return {
        "bolum": g.get("section") or "-",
        "uzaklik_m": bant,
        "gorunurluk": "tam" if float(g.get("visible") or 0) >= 0.999 else "kismi",
        "bakis": bakis,
    }


def kutular_coz(metin: str) -> list[tuple[float, ...]]:
    return [tuple(float(x) for x in s.split()) for s in metin.split("|") if s]


def _yon(satir: dict[str, str]) -> tuple[float, float, float] | None:
    try:
        x, y, z = (float(satir[c]) for c in ("los_x", "los_y", "los_z"))
    except (KeyError, ValueError):
        return None
    return (x, y, z)


def kare_sonuclari(
    kosu: Path, gercek: Gercek, boyut: tuple[int, int] = ESKI_KAMERA
) -> list[dict[str, Any]]:
    """One row per frame of a run (algilama.csv), with its decision (af_los.csv: one row per
    frame, by the frame's kare_no; a record without that column by the frame's time) and its
    truth row. boyut (W, H) [px]: the camera of the record (its card)."""
    af_los = csv_oku(kosu / "af_los.csv")
    anahtar = "kare_no" if af_los and af_los[0].get("kare_no") else "t_kare"
    kararlar = {r[anahtar]: r for r in af_los}
    sonuc = []
    for r in csv_oku(kosu / "algilama.csv"):
        t = float(r["t_kare"])
        g = gercek.satir(t)
        kutular = kutular_coz(r["kutular"])
        dk = None if g is None else dogru_kutu(g, boyut)
        gorunen = 0.0 if g is None else float(g.get("visible") or 0)
        en_iyi = max((iou(b[:4], dk) for b in kutular), default=0.0) if dk else 0.0
        yanlis = [b for b in kutular if dk is None or gorunen == 0 or iou(b[:4], dk) < YANLIS_IOU]
        secilen = None
        if r["secilen"] != "-1":
            secilen = tuple(float(r[c]) for c in ("u_min", "v_min", "u_max", "v_max"))
        karar = kararlar.get(r[anahtar], {})
        hedef = karar.get("karar") == "gonder" and karar.get("hedef") == "1"
        gonderildi = karar.get("karar") in ("gonder", "yok") and bool(karar.get("t_gonderim"))
        yon = _yon(karar) if karar else None
        dogru_yon = None if g is None else _yon(g)
        sonuc.append(
            {
                "kare_no": int(r["kare_no"]) - 1,  # the video's number (the chain counts from 1)
                "t": t,
                "g": g,
                "gorunen": gorunen,
                "gor": g is not None and gorunen >= GORUNUR_PAY,
                "dk": dk,
                "kutular": kutular,
                "en_iyi": en_iyi,
                "yanlis": len(yanlis),
                "secilen": secilen,
                "guven": float(r["guven"]) if r["guven"] else None,
                "s_iou": iou(secilen, dk) if secilen and dk else 0.0,
                "model_ms": float(r["model_ms"]) if r["model_ms"] else None,
                "karar": karar.get("karar", ""),
                "hedef": hedef,
                "yon": yon,
                "yon_hata": aci(yon, dogru_yon) if hedef and yon and dogru_yon else None,
                # [ms] the age of the decision when it went (sent, or counted in the shadow)
                "yas_ms": _yas(karar) if gonderildi else None,
            }
        )
    return sonuc


def _yas(karar: dict[str, str]) -> float | None:
    try:
        x = float(karar.get("yas_ms") or "nan")
    except ValueError:
        return None
    return x if math.isfinite(x) else None


def _oran(pay: float, payda: float) -> float | None:
    return round(pay / payda, 4) if payda else None


def _hedef_yok(k: dict[str, Any]) -> bool:
    """A decision that sent "no target" (the chain's "yok"; "gonder" always has a target)."""
    return k["karar"] == "yok" or (k["karar"] == "gonder" and not k["hedef"])


def _kirilim(kareler: list[dict[str, Any]]) -> dict[str, Any]:
    """Per group: visible frames, share found (IoU >= 0.3), share of the visible frames said "no
    target", direction error median / p95 of the "target" decisions (the prototype's
    kirilim_topla)."""
    sonuc: dict[str, Any] = {}
    for alan in KIRILIMLAR:
        gruplar: dict[str, dict[str, Any]] = {}
        for k in kareler:
            if k["g"] is None:
                continue
            x = gruplar.setdefault(
                anahtarlar(k["g"])[alan],
                {"gorunur_kare": 0, "bulunan": 0, "hata": [], "yok": 0, "karar": 0},
            )
            if k["gor"]:
                x["gorunur_kare"] += 1
                x["bulunan"] += k["en_iyi"] >= BULDU_IOU
                if k["karar"]:
                    x["karar"] += 1
                    x["yok"] += _hedef_yok(k)
            if k["yon_hata"] is not None:
                x["hata"].append(k["yon_hata"])
        sonuc[alan] = {
            ad: {
                "gorunur_kare": x["gorunur_kare"],
                "algilama_orani": _oran(x["bulunan"], x["gorunur_kare"]),
                "yok_orani_gorunurken": _oran(x["yok"], x["karar"]),
                "yon_hatasi_ortanca": round(statistics.median(x["hata"]), 3) if x["hata"] else None,
                "yon_hatasi_p95": round(yuzdelik(x["hata"], 95), 3) if x["hata"] else None,
            }
            for ad, x in sorted(gruplar.items())
        }
    return sonuc


def ozet(kareler: list[dict[str, Any]], sure_s: float | None = None) -> dict[str, Any]:
    """The numbers of the prototype's degerlendir.py (same names) and of the live metrics (recall
    ...)."""
    eslesen = [k for k in kareler if k["g"] is not None]
    gorunur = [k for k in eslesen if k["gor"]]
    bulunan3 = [k for k in gorunur if k["en_iyi"] >= BULDU_IOU]
    bulunan5 = [k for k in gorunur if k["en_iyi"] >= BULDU5_IOU]
    iou_bulunan = [k["en_iyi"] for k in bulunan3]
    secilenler = [k for k in eslesen if k["secilen"] is not None]
    hatalar = [k["yon_hata"] for k in eslesen if k["yon_hata"] is not None]
    kararli = [k for k in gorunur if k["karar"]]
    yanlis_kare = sum(k["yanlis"] > 0 for k in eslesen)
    yanlis_kutu = sum(k["yanlis"] for k in eslesen)
    if sure_s is None and len(kareler) >= 2:
        sure_s = kareler[-1]["t"] - kareler[0]["t"]
    hata = ozet_degerler(hatalar)
    yaslar = [k["yas_ms"] for k in kareler if k.get("yas_ms") is not None]
    return {
        "islenen_kare": len(kareler),
        "eslesen_kare": len(eslesen),
        "kare_hz": round(len(kareler) / sure_s, 2) if sure_s else None,
        "model_ms": ozet_degerler([k["model_ms"] for k in kareler if k["model_ms"] is not None]),
        "gorunur_kare": len(gorunur),
        "algilama_orani_iou03": _oran(len(bulunan3), len(gorunur)),
        "algilama_orani_iou05": _oran(len(bulunan5), len(gorunur)),
        "kacirma_orani_iou03": None if not gorunur else round(1 - len(bulunan3) / len(gorunur), 4),
        "yanlis_alarm_kare_orani": _oran(yanlis_kare, len(kareler)),
        "yanlis_kutu_dakikada": round(60 * yanlis_kutu / sure_s, 2) if sure_s else None,
        "iou_bulunan": ozet_degerler(iou_bulunan),
        "secilen_kutu_insan_orani": _oran(
            sum(k["s_iou"] >= BULDU_IOU for k in secilenler), len(secilenler)
        ),
        "yon_hatasi_derece": hata,
        "yok_orani_gorunurken": _oran(sum(_hedef_yok(k) for k in kararli), len(kararli)),
        # what Gecikme / gürültü changes in an open loop: how many decisions went, how old
        "gonderilen_karar": len(yaslar),
        "karar_yasi_ms": ozet_degerler(yaslar),
        # the names of the live metrics (metrikler.py, the status), for the interface
        "visible_frames": len(gorunur),
        "recall": _oran(len(bulunan3), len(gorunur)),
        "false_alarm": _oran(yanlis_kare, len(eslesen)),
        "iou_median": round(statistics.median(iou_bulunan), 4) if iou_bulunan else None,
        "err_median_deg": round(hata["ortanca"], 4) if hatalar else None,
        "err_p95_deg": round(hata["p95"], 4) if hatalar else None,
        "kirilim": _kirilim(kareler),
    }


def kapsamlar(
    kareler: list[dict[str, Any]], gercek: Gercek, rota: str | None = None
) -> dict[str, Any]:
    """The numbers of the route's time (the prototype's and m08's scope) and of every frame."""
    sonuc: dict[str, Any] = {"hepsi": ozet(kareler)}
    r = gercek.rota(rota)
    if r is not None:
        ad, t0, t1 = r
        rotada = [k for k in kareler if t0 <= k["t"] <= t1]
        sonuc["rota"] = {"ad": ad, "t0": t0, "t1": t1, **ozet(rotada, t1 - t0)}
    return sonuc
