"""Karşılaştır on a record (the open blocks design §4.5 "blok karşılaştırması", §5.4; spec §24):
the same trial folder through the chain twice, frame by frame (every frame worked, the very same
frames), first with option A of one slot, then with option B; the other slots as in the trial's
preset. m8's offline comparison (cevrimdisi.sh: the recorded video through the chain with every
detector, then p1's degerlendir.py) was its first form; the numbers are the same
(kayit_metrikleri.py).

    vision_karsilastir <deneme klasörü> <slot> <A> <B> [--cikti-klasoru <klasör>]

The output folder (default: the profile's kayit.karsilastirma/<date>_<time>_<trial>_<slot>_<A>_<B>):
    a/, b/                   the two runs' records of the chain
    kareler.csv              one row per frame: ground truth and the two options' outputs
    metrikler.json           the numbers of both options (the route's time and every frame), by
                             section and by m8's groups
    b_kacirdi_a_buldu.csv    the frames B missed and A found (the interface's time line); and
    a_kacirdi_b_buldu.csv    the other way round
    ozet.txt                 a Turkish table
    ilerleme.json            how far it is (the chain that started it reads it: its status)

Only open loop: the frames of a record were taken with the direction the drone had on that flight;
"how would the drone have flown with B" needs a flight with B (design §4.5).
"""

import argparse
import csv
import datetime
import json
import logging
import math
import os
import signal
import subprocess
import sys
import time
from pathlib import Path
from typing import Any

from vision.zincir import kayit_metrikleri as km
from vision.zincir.kayit import temiz_ad
from vision.zincir.kayittan import DEGISEBILEN, deneme_oku, oynatma_ayari, secenek_coz
from vision.zincir.secenek_adi import eski_ad
from vision.zincir.tarif import TarifError, depo_yolu

KOMUT = "vision_karsilastir"
ILERLEME = "ilerleme.json"
GUNLUK = "karsilastir.log"
# the files of a comparison: a folder that has one of them holds a comparison (never written over)
KARSILASTIRMA_DOSYALARI = ("a", "b", "kareler.csv", "metrikler.json", ILERLEME)
ILERLEME_ARALIGI_S = 0.5  # [s, wall] the progress file is written at most this often
OZET_ALANLARI = ("visible_frames", "recall", "false_alarm", "iou_median", "err_median_deg")
YON_NEDENI = "uygulanmaz: yön slotu ground truth, algılayıcının kutusunu kullanmıyor"
_log = logging.getLogger(__name__)


def _secenek_adi(secenek: Any) -> str:
    return Path(secenek).stem if isinstance(secenek, str) else "bolum"


def varsayilan_cikti(kok: str, deneme: str, yuva: str, a: Any, b: Any) -> Path:
    ad = "_".join(temiz_ad(x) for x in (Path(deneme).name, yuva, _secenek_adi(a), _secenek_adi(b)))
    gov = f"{datetime.datetime.now():%Y-%m-%d_%H-%M-%S}_{ad}"
    kok_yolu = Path(depo_yolu(kok))
    no = 1
    while (kok_yolu / (gov if no == 1 else f"{gov}_{no}")).exists():
        no += 1
    return kok_yolu / (gov if no == 1 else f"{gov}_{no}")


def onceki_karsilastirma(klasor: Path, gunluk_da: bool = True) -> None:
    """TarifError (Turkish) when the folder holds (a part of) a comparison: its result is never
    written over nor shown as a new one (r3 O4). gunluk_da: the log too (the chain's side; the
    process itself finds the log the chain has just opened)."""
    adlar = (*KARSILASTIRMA_DOSYALARI, *((GUNLUK,) if gunluk_da else ()))
    var = [ad for ad in adlar if (klasor / ad).exists()]
    if var:
        raise TarifError(
            f"{klasor} içinde bir karşılaştırma var ({', '.join(var)}): ezilmez; başka bir klasör "
            "ver ya da cikti'yı boş bırak (yeni klasör açılır)"
        )


def taban_bilgisi(deneme: str, taban: str | None = None) -> dict[str, Any]:
    """{preset, kaynak}: the preset the other slots come from (spec §22; TarifError if unknown)."""
    bilgi = oynatma_ayari(deneme, taban=taban)["oynatma"]
    return {"preset": bilgi["preset"], "kaynak": bilgi["preset_kaynagi"]}


def denetle(deneme: str, yuva: Any, a: Any, b: Any, taban: str | None = None) -> None:
    """The request checked before anything runs (Turkish TarifError / DenemeError)."""
    deneme_oku(deneme)
    taban_bilgisi(deneme, taban)
    if yuva not in DEGISEBILEN:
        raise TarifError(
            f"karşılaştırılabilen slotlar: {', '.join(DEGISEBILEN)} (verilen: {yuva!r})"
        )
    for ad, secenek in (("A", a), ("B", b)):
        if secenek is None:
            raise TarifError(f"{ad} seçeneği gerekli")
        secenek_coz(yuva, secenek)


# --- the run (in the process of its own) --------------------------------------------------------


class Ilerleme:
    """ilerleme.json: what the comparison is doing, written whole each time (os.replace)."""

    def __init__(self, yol: Path | None, toplam: int, bilgi: dict[str, Any]) -> None:
        self.yol, self.toplam = yol, toplam
        self.bilgi = dict(bilgi)
        self.kare = 0
        self.evre = "a"
        self.t0 = time.monotonic()
        self._son = -math.inf

    def yaz(self, evre: str, durum: str = "calisiyor", **ek: Any) -> None:
        self.evre = evre
        gecen = time.monotonic() - self.t0
        kalan = None
        if self.kare and durum == "calisiyor":
            kalan = round(gecen / self.kare * (self.toplam - self.kare), 1)
        veri = {
            **self.bilgi,
            "pid": os.getpid(),  # whose file it is: the chain reads only its process's own
            "durum": durum,
            "evre": evre,
            "kare": self.kare,
            "toplam": self.toplam,
            "yuzde": round(100.0 * self.kare / self.toplam, 1) if self.toplam else None,
            "kalan_s": kalan,
            "gecen_s": round(gecen, 1),
            **ek,
        }
        self._son = time.monotonic()
        if self.yol is None:
            return
        gecici = self.yol.with_suffix(".tmp")
        gecici.write_text(json.dumps(veri, ensure_ascii=False), encoding="utf-8")
        os.replace(gecici, self.yol)

    def adim(self, evre: str) -> None:
        self.kare += 1
        if time.monotonic() - self._son >= ILERLEME_ARALIGI_S:
            self.yaz(evre)


def _bir_kosu(ayar: dict[str, Any], ilerleme: Ilerleme, evre: str) -> dict[str, Any]:
    """One run of the chain on the record, frame by frame, without status and setting channel."""
    from vision.zincir import ana

    zincir = ana.zincir_kur(ayar)
    try:
        zincir.kaynak.ac()
        zincir.kayit = ana.kayit_ac(ayar, zincir)
        zincir.olay("zincir başladı", f"karşılaştırma {evre}: {ayar['ad']}")
        while not zincir.kaynak.bitti():
            if zincir.adim(0.05) is not None:
                ilerleme.adim(evre)
        zincir.oynatma_sonu()  # the disturber's waiting decisions at their time (r3 D3), D5
    finally:
        zincir.kapat()
    return {"bloklar": ana.blok_bilgisi(zincir), "ozet": zincir.ozet()}


def kos(
    deneme: str,
    yuva: str,
    a: Any,
    b: Any,
    cikti: Path,
    ilerleme_yolu: Path | None = None,
    yaz: Any = print,
    taban: str | None = None,
) -> dict[str, Any]:
    """The whole comparison: two runs (only the slot changes; the others from the trial's preset or
    the base preset), then the metrics and the files. Returns metrikler.json."""
    d = deneme_oku(deneme)
    denetle(deneme, yuva, a, b, taban)
    cikti.mkdir(parents=True, exist_ok=True)
    onceki_karsilastirma(cikti, gunluk_da=False)
    kareler = sum(not k for k in d.kopyalar)
    bilgi = {
        "tur": "kayittan",
        "yuva": yuva,
        "a": _ad(a),
        "b": _ad(b),
        "taban": taban_bilgisi(deneme, taban),
        "klasor": str(cikti),
    }
    ilerleme = Ilerleme(ilerleme_yolu, 2 * kareler, bilgi)
    ilerleme.yaz("a")
    try:
        return _kos(d, yuva, a, b, cikti, ilerleme, yaz, taban)
    except Exception as hata:
        ilerleme.yaz(ilerleme.evre, "hata", mesaj=f"{type(hata).__name__}: {hata}")
        raise


def _kos(
    d: Any, yuva: str, a: Any, b: Any, cikti: Path, ilerleme: Ilerleme, yaz: Any, taban: Any
) -> dict[str, Any]:
    kareler = ilerleme.toplam // 2
    kosular = {}
    for etiket, secenek in (("a", a), ("b", b)):
        ayar = oynatma_ayari(
            d.klasor,
            hiz="kare",
            degisiklikler={yuva: secenek},
            bitince="cik",
            kayit=str(cikti / etiket),
            taban=taban,
        )
        yaz(
            f"Karşılaştırma {etiket.upper()}: {yuva} = {_ad(secenek)} ({kareler} kare; "
            f"öbür slotlar {ayar['oynatma']['preset']}: {ayar['oynatma']['preset_kaynagi']})"
        )
        t0 = time.monotonic()
        kosular[etiket] = _bir_kosu(ayar, ilerleme, etiket)
        kosular[etiket]["sure_s"] = round(time.monotonic() - t0, 1)
        kosular[etiket]["secenek"] = _ad(secenek)
        kosular[etiket]["yuvalar"] = {
            slot: ayar[slot]["tur"] for slot in ("algilayici", "hedef_secici", "pikselden_yon")
        }
        kosular[etiket]["taban"] = ilerleme.bilgi["taban"]
        yaz(f"  {kosular[etiket]['ozet']} ({kosular[etiket]['sure_s']} sn)")
    ilerleme.yaz("metrikler")
    sonuc = metrikleri_yaz(d.klasor, yuva, kosular, cikti)
    ilerleme.yaz("metrikler", "bitti", ozet=sonuc["ozet"])
    return sonuc


def _ad(secenek: Any) -> str:
    return secenek if isinstance(secenek, str) else json.dumps(secenek, ensure_ascii=False)


# --- the metrics and the files ---------------------------------------------------------------


def _buldu(k: dict[str, Any], yuva: str) -> bool:
    """Whether an option "found" the person in a visible frame: a box with IoU >= 0.3 for the
    detector; for the other slots a decision "target" on the right person."""
    if not k["gor"]:
        return False
    if yuva == "algilayici":
        return k["en_iyi"] >= km.BULDU_IOU
    return k["hedef"] and k["s_iou"] >= km.BULDU_IOU


def _s(x: Any, basamak: int = 4) -> Any:
    if x is None:
        return ""
    if isinstance(x, bool):
        return int(x)
    if isinstance(x, float):
        return "" if not math.isfinite(x) else round(x, basamak)
    return x


def _kare_satiri(a: dict[str, Any], b: dict[str, Any], yuva: str) -> dict[str, Any]:
    g = a["g"] or {}
    satir: dict[str, Any] = {
        "kare_no": a["kare_no"],
        "t": _s(a["t"]),
        "route": g.get("route", ""),
        "section": g.get("section", ""),
        "visible": _s(a["gorunen"], 3),
        "g_u0": "" if a["dk"] is None else _s(a["dk"][0], 1),
        "g_v0": "" if a["dk"] is None else _s(a["dk"][1], 1),
        "g_u1": "" if a["dk"] is None else _s(a["dk"][2], 1),
        "g_v1": "" if a["dk"] is None else _s(a["dk"][3], 1),
        "g_los_x": g.get("los_x", ""),
        "g_los_y": g.get("los_y", ""),
        "g_los_z": g.get("los_z", ""),
    }
    for on, k in (("a", a), ("b", b)):
        s = k["secilen"]
        satir.update(
            {
                f"{on}_kutu_sayisi": len(k["kutular"]),
                f"{on}_u0": "" if s is None else s[0],
                f"{on}_v0": "" if s is None else s[1],
                f"{on}_u1": "" if s is None else s[2],
                f"{on}_v1": "" if s is None else s[3],
                f"{on}_guven": _s(k["guven"], 3),
                f"{on}_iou": _s(k["en_iyi"]),
                f"{on}_buldu": int(_buldu(k, yuva)),
                f"{on}_yanlis": int(k["yanlis"] > 0),
                f"{on}_karar": k["karar"],
                f"{on}_hedef": int(k["hedef"]),
                f"{on}_yon_hata_deg": _s(k["yon_hata"]),
            }
        )
    return satir


def _csv_yaz(yol: Path, satirlar: list[dict[str, Any]], sutunlar: list[str]) -> None:
    with yol.open("x", newline="", encoding="utf-8") as f:
        yazici = csv.DictWriter(f, fieldnames=sutunlar, lineterminator="\n")
        yazici.writeheader()
        yazici.writerows(satirlar)


def _json_hazir(x: Any) -> Any:
    """NaN -> None for JSON."""
    if isinstance(x, float) and not math.isfinite(x):
        return None
    if isinstance(x, dict):
        return {k: _json_hazir(v) for k, v in x.items()}
    if isinstance(x, list):
        return [_json_hazir(v) for v in x]
    return x


def metrikleri_yaz(
    deneme: Path, yuva: str, kosular: dict[str, dict[str, Any]], cikti: Path
) -> dict[str, Any]:
    """kareler.csv, metrikler.json, the two lists of missed frames and ozet.txt of the runs in
    cikti/a and cikti/b."""
    d = deneme_oku(deneme)
    if d.gercek_yolu is None:
        raise TarifError(f"{deneme}: gercek_degerler.csv yok: metrikler hesaplanamaz")
    gercek = km.Gercek(d.gercek_yolu)
    k = d.kamera
    boyut = km.ESKI_KAMERA if k is None else (int(k["genislik"]), int(k["yukseklik"]))
    a = {k["kare_no"]: k for k in km.kare_sonuclari(cikti / "a", gercek, boyut)}
    b = {k["kare_no"]: k for k in km.kare_sonuclari(cikti / "b", gercek, boyut)}
    yon_nedeni = {}
    for etiket, x in (("a", a), ("b", b)):
        if kosular[etiket].get("yuvalar", {}).get("pikselden_yon") == "sim_gercek_yon":
            yon_nedeni[etiket] = YON_NEDENI  # spec §24: null, not 0
            for k in x.values():
                k["yon_hata"] = None
    ortak = sorted(set(a) & set(b))
    satirlar = [_kare_satiri(a[i], b[i], yuva) for i in ortak]
    if satirlar:
        _csv_yaz(cikti / "kareler.csv", satirlar, list(satirlar[0]))
    listeler = {}
    for ad, kacan, bulan in (("b_kacirdi_a_buldu", b, a), ("a_kacirdi_b_buldu", a, b)):
        liste = [
            {
                "kare_no": i,
                "t": _s(a[i]["t"]),
                "section": (a[i]["g"] or {}).get("section", ""),
                "a_iou": _s(a[i]["en_iyi"]),
                "b_iou": _s(b[i]["en_iyi"]),
            }
            for i in ortak
            if _buldu(bulan[i], yuva) and not _buldu(kacan[i], yuva) and a[i]["gor"]
        ]
        _csv_yaz(cikti / f"{ad}.csv", liste, ["kare_no", "t", "section", "a_iou", "b_iou"])
        listeler[ad] = len(liste)
    rota = (d.kart.get("sim") or {}).get("rota") if isinstance(d.kart.get("sim"), dict) else None
    metrikler = {
        etiket: {
            "secenek": kosular[etiket]["secenek"],
            "bloklar": kosular[etiket]["bloklar"],
            "yuvalar": kosular[etiket].get("yuvalar"),
            "sure_s": kosular[etiket]["sure_s"],
            "yon_neden": yon_nedeni.get(etiket),
            **km.kapsamlar([x[i] for i in ortak], gercek, rota),
        }
        for etiket, x in (("a", a), ("b", b))
    }
    kapsam = "rota" if "rota" in metrikler["a"] else "hepsi"
    ozet = {
        etiket: {alan: metrikler[etiket][kapsam].get(alan) for alan in OZET_ALANLARI}
        for etiket in ("a", "b")
    }
    ozet.update(listeler)
    ozet["kapsam"] = kapsam
    ozet["yon_neden"] = yon_nedeni.get("a") or yon_nedeni.get("b")
    sonuc = {
        "deneme": str(d.klasor),
        "yuva": yuva,
        "taban": kosular["a"].get("taban"),
        "kareler": len(ortak),
        "yayin_gecikmesi_ms": d.yayin_gecikmesi_ms,
        "olusturuldu": datetime.datetime.now().isoformat(timespec="seconds"),
        **metrikler,
        "ozet": ozet,
    }
    (cikti / "metrikler.json").write_text(
        json.dumps(_json_hazir(sonuc), ensure_ascii=False, indent=1), encoding="utf-8"
    )
    (cikti / "ozet.txt").write_text(ozet_metni(sonuc, kapsam), encoding="utf-8")
    return _json_hazir(sonuc)


def _yuzde(x: Any) -> str:
    return "—" if x is None else f"%{100 * x:.1f}".replace(".", ",")


def _sayi(x: Any, basamak: int = 2) -> str:
    if x is None or (isinstance(x, float) and not math.isfinite(x)):
        return "—"
    return f"{x:.{basamak}f}".replace(".", ",")


def ozet_metni(sonuc: dict[str, Any], kapsam: str) -> str:
    """The Turkish table of ozet.txt."""
    a, b = sonuc["a"][kapsam], sonuc["b"][kapsam]
    satirlar = [
        f"Karşılaştır: {sonuc['yuva']} · A {sonuc['a']['secenek']} ↔ B {sonuc['b']['secenek']}",
        f"Deneme: {sonuc['deneme']} ({sonuc['kareler']} kare, kare kare; kapsam: {kapsam})",
        f"Öbür slotlar: {(sonuc.get('taban') or {}).get('preset')} "
        f"({(sonuc.get('taban') or {}).get('kaynak')})",
        "",
        f"{'':30}{'A':>12}{'B':>12}",
    ]
    for ad, anahtar, bicim in (
        ("Görünür kare", "gorunur_kare", lambda x: str(x)),
        ("Bulma oranı (recall)", "recall", _yuzde),
        ("IoU ≥ 0,5 oranı", "algilama_orani_iou05", _yuzde),
        ("Yanlış alarm (kare payı)", "yanlis_alarm_kare_orani", _yuzde),
        ("IoU medyanı", "iou_median", _sayi),
        ("Görünürken 'hedef yok'", "yok_orani_gorunurken", _yuzde),
    ):
        satirlar.append(f"{ad:30}{bicim(a.get(anahtar)):>12}{bicim(b.get(anahtar)):>12}")
    for ad, anahtar in (("Yön hatası medyan °", "ortanca"), ("Yön hatası %95 sınırı °", "p95")):
        satirlar.append(
            f"{ad:30}{_sayi(a['yon_hatasi_derece'][anahtar]):>12}"
            f"{_sayi(b['yon_hatasi_derece'][anahtar]):>12}"
        )
    if sonuc["ozet"].get("yon_neden"):
        satirlar.append(f"  yön hatası {sonuc['ozet']['yon_neden']}")
    satirlar.append(
        f"{'Gönderilen karar':30}{a['gonderilen_karar']:>12}{b['gonderilen_karar']:>12}"
    )
    for ad, anahtar in (
        ("Karar gecikmesi medyan ms", "ortanca"),
        ("Karar gecikmesi %95 sınırı ms", "p95"),
    ):
        satirlar.append(
            f"{ad:30}{_sayi(a['karar_yasi_ms'][anahtar], 0):>12}"
            f"{_sayi(b['karar_yasi_ms'][anahtar], 0):>12}"
        )
    if sonuc["yuva"] == "bozucu":
        satirlar.append(
            "  açık döngü: kayıttaki uçuş değişmez; gecikme dronun uçuşunu değiştiremez, yalnız "
            "kararın gecikmesinde görünür (yön hatası her kararı kendi karesinin ground truth'uyla "
            "karşılaştırır)"
        )
    satirlar.append(
        f"{'Model ms medyan':30}{_sayi(a['model_ms']['ortanca'], 0):>12}"
        f"{_sayi(b['model_ms']['ortanca'], 0):>12}"
    )
    satirlar += ["", "Bölüm bölüm bulma oranı (görünür kare):"]
    bolumler = sorted(set(a["kirilim"]["bolum"]) | set(b["kirilim"]["bolum"]))
    for bolum in bolumler:
        x, y = a["kirilim"]["bolum"].get(bolum, {}), b["kirilim"]["bolum"].get(bolum, {})
        satirlar.append(
            f"  {bolum:26}{_yuzde(x.get('algilama_orani')):>12}"
            f"{_yuzde(y.get('algilama_orani')):>12}"
            f"   ({x.get('gorunur_kare', 0)} kare)"
        )
    ozet = sonuc["ozet"]
    satirlar += [
        "",
        f"B'nin kaçırıp A'nın bulduğu kare: {ozet['b_kacirdi_a_buldu']} (b_kacirdi_a_buldu.csv)",
        f"A'nın kaçırıp B'nin bulduğu kare: {ozet['a_kacirdi_b_buldu']} (a_kacirdi_b_buldu.csv)",
    ]
    return "\n".join(satirlar) + "\n"


# --- the chain's side: the comparison as a process of its own ------------------------------------


class KarsilastirmaSureci:
    """A comparison started by the chain (compare request): python -m vision.zincir.karsilastir
    in a process of its own; its progress from ilerleme.json, for the status."""

    tur = "kayittan"

    def __init__(self, surec: subprocess.Popen, cikti: Path, bilgi: dict[str, Any]) -> None:
        self.surec, self.klasor, self.bilgi = surec, cikti, bilgi
        self.tanim = f"{bilgi['yuva']} {bilgi['a']} ↔ {bilgi['b']} → {cikti}"
        self._son: dict[str, Any] = {**bilgi, "durum": "calisiyor", "evre": "a"}
        self._bitti_yazildi = False
        self._durduruldu = False

    @classmethod
    def baslat(
        cls, deneme: str, yuva: Any, a: Any, b: Any, cikti: Any, kok: str, taban: Any = None
    ) -> "KarsilastirmaSureci":
        if taban is not None and not isinstance(taban, str):
            raise TarifError("taban bir preset adı ya da YAML yolu olmalı")
        denetle(deneme, yuva, a, b, taban)
        # absolute: the status's folder is read by the interface from a folder of its own (r3 D1)
        yol = Path(cikti).expanduser().resolve() if isinstance(cikti, str) else None
        yol = yol or varsayilan_cikti(kok, deneme, yuva, a, b)
        onceki_karsilastirma(yol)  # before anything runs: no old result as the new one (r3 O4)
        yol.mkdir(parents=True, exist_ok=True)
        src = Path(__file__).resolve().parents[2]
        ortam = {
            **os.environ,
            "PYTHONPATH": os.pathsep.join([str(src), os.environ.get("PYTHONPATH", "")]),
        }
        # the process runs in the chain's folder: every relative path of the request (cikti,
        # deneme, taban, A / B and the paths in a section) means what it means to the chain
        # (r3 D1); -P keeps that folder out of sys.path (only src/ is imported from)
        komut = [
            sys.executable, "-P", "-m", "vision.zincir.karsilastir", str(deneme), yuva,
            _ad(a), _ad(b), "--cikti-klasoru", str(yol), *(["--taban", taban] if taban else []),
        ]  # fmt: skip
        try:
            gunluk = (yol / GUNLUK).open("x", encoding="utf-8")  # only if missing (two requests)
        except FileExistsError:
            raise TarifError(f"{yol} içinde bir karşılaştırma az önce başladı: ezilmez") from None
        try:
            surec = subprocess.Popen(komut, stdout=gunluk, stderr=subprocess.STDOUT, env=ortam)
        finally:
            gunluk.close()
        bilgi = {
            "tur": "kayittan",
            "yuva": yuva,
            "a": _ad(a),
            "b": _ad(b),
            "taban": taban_bilgisi(deneme, taban),
            "klasor": str(yol),
        }
        return cls(surec, yol, bilgi)

    @property
    def suruyor(self) -> bool:
        return self.surec.poll() is None

    def durum(self) -> dict[str, Any]:
        """The comparison's part of the status (spec "Varsayımlar")."""
        try:
            veri = json.loads((self.klasor / ILERLEME).read_text(encoding="utf-8"))
            if isinstance(veri, dict) and veri.get("pid") == self.surec.pid:  # its own (r3 O4)
                self._son = {k: v for k, v in veri.items() if k != "pid"}
        except (OSError, ValueError):
            pass
        son = dict(self._son)
        kod = self.surec.poll()
        if kod is not None and son.get("durum") == "calisiyor":
            son["durum"] = "durduruldu" if self._durduruldu else "hata"
            son["mesaj"] = None if self._durduruldu else f"süreç {kod} ile bitti (karsilastir.log)"
        son.setdefault("mesaj", None)
        son.setdefault("ozet", None)
        return son

    def bakim(self) -> str | None:
        """Once, when the process has ended: the Turkish line of its result."""
        if self._bitti_yazildi or self.suruyor:
            return None
        self._bitti_yazildi = True
        d = self.durum()
        if d.get("durum") == "bitti":
            o = d.get("ozet") or {}
            return (
                f"Karşılaştırma bitti: A recall {o.get('a', {}).get('recall')}, B recall "
                f"{o.get('b', {}).get('recall')}; B'nin kaçırıp A'nın bulduğu "
                f"{o.get('b_kacirdi_a_buldu')} kare. Klasör: {self.klasor}"
            )
        return f"Karşılaştırma {d.get('durum')}: {d.get('mesaj') or ''} ({self.klasor})"

    def durdur(self) -> None:
        if self.suruyor:
            self._durduruldu = True
            self.surec.terminate()

    def kapat(self) -> None:
        self.durdur()
        try:
            self.surec.wait(10)
        except subprocess.TimeoutExpired:
            self.surec.kill()
            self.surec.wait(5)


# --- the command ------------------------------------------------------------------------------


def main(argv: list[str] | None = None) -> int:
    """vision_karsilastir; 0 done, 1 it failed, 2 the request cannot be used."""
    ayristirici = argparse.ArgumentParser(
        prog=KOMUT, description="Karşılaştır: bir slotun iki seçeneği aynı kayıtta, kare kare."
    )
    ayristirici.add_argument("deneme", help="deneme klasörü (~/auto-follow-kayitlar/denemeler/...)")
    ayristirici.add_argument("yuva", help=f"slot: {', '.join(DEGISEBILEN)}")
    ayristirici.add_argument("a", help="A seçeneği (preset adı, yerleşik tür ya da dosya)")
    ayristirici.add_argument("b", help="B seçeneği")
    cikti = ayristirici.add_argument(
        "--cikti-klasoru", help="çıktı klasörü (varsayılan: kayit.karsilastirma)"
    )
    eski_ad(ayristirici, "--cikti", cikti)
    ayristirici.add_argument(
        "--taban", help="öbür slotlar bu preset'ten (varsayılan: denemenin preset'i)"
    )
    argumanlar = ayristirici.parse_args(argv)
    logging.basicConfig(level=logging.WARNING, format="UYARI: %(message)s")
    # kill -TERM (the chain's "dur") closes the runs as Ctrl+C does: no detector is left behind
    signal.signal(signal.SIGINT, signal.default_int_handler)
    signal.signal(signal.SIGTERM, signal.default_int_handler)
    try:
        from vision.zincir.tarif import VARSAYILAN

        cikti = (
            Path(argumanlar.cikti_klasoru).expanduser().resolve()
            if argumanlar.cikti_klasoru
            else varsayilan_cikti(
                VARSAYILAN["kayit"]["karsilastirma"],
                argumanlar.deneme,
                argumanlar.yuva,
                argumanlar.a,
                argumanlar.b,
            )
        )
        sonuc = kos(
            argumanlar.deneme,
            argumanlar.yuva,
            argumanlar.a,
            argumanlar.b,
            cikti,
            cikti / ILERLEME,
            taban=argumanlar.taban,
        )
    except TarifError as hata:
        print(f"HATA: {hata}", file=sys.stderr, flush=True)
        return 2
    except KeyboardInterrupt:
        print("Karşılaştırma durduruldu.", flush=True)
        return 1
    print(ozet_metni(sonuc, sonuc["ozet"]["kapsam"]), flush=True)
    print(f"Klasör: {cikti}", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
