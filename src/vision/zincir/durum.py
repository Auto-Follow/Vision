"""The status of the Vision chain as UDP JSON (the face the ground station interface m20 reads):
one packet for every frame worked, one a second while no frame comes, to every address of the
profile's list (default 127.0.0.1:5610).

The fields (assumption, H15: settled in m20's spec, then m05; to be updated when m03/m05 are
written): see durum_paketi. Version 2 (the open blocks, K12; H23): every field of version 1 with
the same meaning, and yuvalar (the six slots of the pipeline, slotlar.py) and gercek (the ground
truth the chain gets). Four field names are Turkish (Ahmet, 28.11): yuvalar, metrikler, gercek,
ayarlar; the others are English.
Directions are body FRD unit vectors, boxes [px], times [s] on the source's clock, durations [ms].
surum is raised when a field changes its meaning or fields every packet has are added. Two
fields only some runs carry do not raise it (Claude's decision, 28.11: the interface and
sim_kayit read version 2 and skip a field they do not know): oynatma (a playback of a trial
folder) and karsilastirma (a comparison running or done), spec §23 and "Varsayımlar".
"""

import json
import logging
import math
import socket
from typing import Any

from vision.zincir.slotlar import gercek_durumu, slotlar
from vision.zincir.tarif import adres_coz

_log = logging.getLogger(__name__)

SURUM = 2  # 2: yuvalar and gercek (spec §12)
EN_COK_KUTU = 20
EN_BUYUK_PAKET = 8192  # [bytes]


def _yuvarla(x: float | None, basamak: int) -> float | None:
    if x is None or (isinstance(x, float) and not math.isfinite(x)):
        return None
    return round(x, basamak)


def durum_paketi(zincir: Any) -> dict[str, Any]:
    """The status of a chain (dongu.Zincir) after its last frame."""
    s = zincir.son
    mav = zincir.mavlink
    paket: dict[str, Any] = {
        "surum": SURUM,
        "t_kare": None if s is None else _yuvarla(s.kare.t_cekim, 4),
        "kare_no": None if s is None else s.kare.kare_no,
        "profil": zincir.ayar["profil"],
        "tarif": zincir.ayar["ad"],
        "kip": zincir.kip,
        "gecis": None if zincir.gecis is None else zincir.gecis["durum"],
        "bloklar": {
            "kare_kaynagi": zincir.ayar["kare_kaynagi"]["tur"],
            "algilayici": zincir.algilayici.ad,
            "hedef_secici": zincir.secici.ad,
            "pikselden_yon": zincir.yon_blogu.ad,
        },
        "kutular": []
        if s is None
        else [
            [round(k.u0, 1), round(k.v0, 1), round(k.u1, 1), round(k.v1, 1), round(k.guven, 3)]
            for k in s.kutular[:EN_COK_KUTU]
        ],
        "secilen": None if s is None or s.secilen is None else s.kutular.index(s.secilen),
        "yon": None if s is None else [round(c, 6) for c in s.yon],
        "hedef_var": False if s is None else s.hedef_var,
        "karar": None if s is None else s.karar,
        "seq": None if zincir.son_gonderim is None else zincir.son_gonderim.seq,
        "yas_ms": None if s is None else _yuvarla(s.yas_ms, 1),
        "sureler": {} if s is None else {k: round(v, 3) for k, v in s.sureler.items()},
        "sayaclar": {**zincir.sayaclar, **zincir.kaynak.sayaclar()},
        "ayarlar": zincir.ayarlar(),
        "px4": {
            "bagli": bool(mav is not None and mav.px4_bagli),
            "armed": None if mav is None else mav.armed,
        },
        "kamera": {"ayni": zincir.kamera_ayni},
        "hata": (s.hata or None) if s is not None else None,
        "son_olay": zincir.son_olay,
        "kayit": None if zincir.kayit is None else str(zincir.kayit.klasor),
    }
    if zincir.golge is not None:
        golge = zincir.golge
        paket["golge_fark_deg"] = _yuvarla(golge.son_fark, 4)
        paket["golge_ortanca_deg"] = _yuvarla(golge.ortanca, 4)
        paket["golge_uyari"] = golge.uyari
    paket["gercek"] = gercek_durumu(zincir)
    paket["yuvalar"] = slotlar(zincir)
    if getattr(zincir, "oynatma", False):
        bilgi = zincir.ayar.get("oynatma") or {}
        paket["oynatma"] = {
            **zincir.kaynak.oynatma_durumu(),
            "preset": bilgi.get("preset"),
            "preset_kaynagi": bilgi.get("preset_kaynagi"),
            "degisen": bilgi.get("degisen", {}),
        }
    if getattr(zincir, "karsilastirma", None) is not None:
        paket["karsilastirma"] = zincir.karsilastirma.durum()
    return paket


def kirp(paket: dict[str, Any], adim: int) -> dict[str, Any]:
    """The packet made smaller by the first adim steps of the spec's order (§12): 1 the boxes to
    5, 2 the error to 200 characters, 3 the model's class list empty, 4 the slots' input and
    output empty."""
    paket = dict(paket)
    if adim >= 1:
        paket["kutular"] = paket.get("kutular", [])[:5]
    if adim >= 2:
        paket["hata"] = (paket.get("hata") or "")[:200] or None
    if adim >= 3:
        yeni = []
        for slot in paket.get("yuvalar", []):
            slot = dict(slot)
            if isinstance(slot.get("model"), dict):
                slot["model"] = {**slot["model"], "classes": []}
            if adim >= 4:
                slot["input"] = slot["output"] = None
            yeni.append(slot)
        paket["yuvalar"] = yeni
    return paket


class DurumYayini:
    """Sends the status packets (never blocks; a failed send is logged once)."""

    def __init__(self, adresler: list[str]) -> None:
        self.adresler = [adres_coz(a) for a in adresler]
        self._soket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self._soket.setblocking(False)
        self._hata_yazildi = False

    def gonder(self, paket: dict[str, Any]) -> None:
        veri = json.dumps(paket, ensure_ascii=False, separators=(",", ":")).encode()
        adim = 0
        while len(veri) > EN_BUYUK_PAKET and adim < 4:  # never above 8 KB (spec §12)
            adim += 1
            veri = json.dumps(kirp(paket, adim), ensure_ascii=False, separators=(",", ":"))
            veri = veri.encode()
        for adres in self.adresler:
            try:
                self._soket.sendto(veri, adres)
            except OSError as hata:
                if not self._hata_yazildi:
                    self._hata_yazildi = True
                    _log.warning("durum gönderilemedi (%s:%d): %s", *adres, hata)

    def kapat(self) -> None:
        self._soket.close()
