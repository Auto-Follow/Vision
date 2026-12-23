"""The six slots of the pipeline inside the Vision chain (the open blocks design, K12; spec §11)
and their part of the status message version 2 (spec §12):

    1 kare_kaynagi   Kamera              2 algilayici   İnsanı bul
    3 hedef_secici   Hedefi seç          4 pikselden_yon Pikselden yön
    5 bozucu         Gecikme / gürültü   6 gonderici    PX4'e gönder

A slot's id is the name of its recipe section (config/tarifler/), the same in the status, in the
block catalogue (config/bloklar/<slot>.yaml) and in the "blok" request. Slots 7 (Takip modu) and 8
(Dron) are PX4's side (m06's catalogue, the PX4 bridge).

The schema (assumption, H23: settled in m20's spec or in m03; to be updated when m03/m05 are
written) is in the spec's "Varsayımlar". Every slot has the keys of SLOT_ANAHTARLARI; the detector
slot has "model" too, a slot with a block file "file", the sender "mode".
"""

import collections
import math
import time
from typing import Any

from vision.algilama.yolo_cikti import GUVEN_ARALIGI
from vision.zincir.bozucu import GECIKME_ARALIGI, HER_ARALIGI
from vision.zincir.gonderici import af_los_verisi

SLOTLAR = ("kare_kaynagi", "algilayici", "hedef_secici", "pikselden_yon", "bozucu", "gonderici")
SLOT_ANAHTARLARI = (
    "slot", "option", "name", "status", "reason", "hz", "ms", "input", "output", "ayarlar",
    "metrikler", "gercek",
)  # fmt: skip
DURUMLAR = ("running", "warning", "no_data", "stopped", "off")
METRIK_PENCERESI_S = 30.0  # [s, the source's clock] the window of the live metrics
HIZ_PENCERESI_S = 2.0  # [s, wall] the window of a slot's rate
KARE_YOK_S = 1.0  # [s, wall] no frame for longer than this: the camera slot warns
NEDEN_UZUNLUGU = 200  # [characters] of a reason in the status
OYNATMA_DURUMLARI = {"oynuyor": "oynuyor", "duraklatildi": "duraklatıldı", "bitti": "kayıt bitti"}

# The options of the slots that have one built-in kind only (the others: the code's tables in
# ana.py and kaynaklar.py; the catalogue test compares them all).
TEK_SECENEK = {"bozucu": "gecikme_her", "gonderici": "af_los"}

# The live settings of the slots and their limits: the one table the setting channel checks with
# and the catalogue is compared with (spec §13).
GORUNEN_ARALIGI = (0.05, 1.0)  # the perfect box's visible share
EN_ESKI_ARALIGI = (0.01, 5.0)  # [s] the sender's oldest direction (recipe only)
AYAR_SINIRLARI: dict[str, dict[str, tuple[float, float]]] = {
    "algilayici": {"gorunen_esigi": GORUNEN_ARALIGI, "guven": GUVEN_ARALIGI},
    "bozucu": {"gecikme_ms": GECIKME_ARALIGI, "her": HER_ARALIGI},
    "gonderici": {"en_eski_s": EN_ESKI_ARALIGI},
}

# The Turkish word of the failed block in KareSonucu.hata -> its slot
HATA_ONEKLERI = {
    "algılayıcı": "algilayici",
    "hedef seçici": "hedef_secici",
    "pikselden yön": "pikselden_yon",
}


class Hiz:
    """How many times a second something happened, over the last HIZ_PENCERESI_S (wall clock)."""

    def __init__(self) -> None:
        self._anlar: collections.deque[float] = collections.deque()

    def ekle(self, an: float | None = None) -> None:
        self._anlar.append(time.monotonic() if an is None else an)

    def deger(self, an: float | None = None) -> float | None:
        """[1/s]; None when nothing happened in the window."""
        simdi = time.monotonic() if an is None else an
        while self._anlar and self._anlar[0] < simdi - HIZ_PENCERESI_S:
            self._anlar.popleft()
        if not self._anlar:
            return None
        return round(len(self._anlar) / HIZ_PENCERESI_S, 1)


def _yuvarla(x: float | None, basamak: int) -> float | None:
    if x is None or (isinstance(x, float) and not math.isfinite(x)):
        return None
    return round(x, basamak)


def _kutu(kutu: Any) -> list[float]:
    """A box as the status carries it (the same rounding as kutular)."""
    return [*(round(x, 1) for x in (kutu.u0, kutu.v0, kutu.u1, kutu.v1)), round(kutu.guven, 3)]


def _yon_ve_hedef(sonuc: Any) -> dict[str, Any]:
    """A frame's direction and whether it has a target (the disturber's in and out)."""
    return {"dir": [round(c, 6) for c in sonuc.yon], "target": bool(sonuc.hedef_var)}


def _kisa(metin: str | None) -> str | None:
    return None if not metin else metin[:NEDEN_UZUNLUGU]


def _secenek(blok: Any) -> str:
    """The option of a block: its kind (tur), else its name (a test's stand-in)."""
    return str(getattr(blok, "tur", None) or getattr(blok, "ad", "?"))


def _dosya_karti(blok: Any) -> dict[str, Any] | None:
    """The card of a block file (its header lines, spec §14), when the block is one."""
    baslik = getattr(blok, "baslik", None)
    if getattr(blok, "tur", None) != "dosya" or baslik is None:
        return None
    return {
        "path": str(getattr(blok, "dosya", "")),
        "author": baslik.get("yazan"),
        "what": _kisa(baslik.get("ne_yapar")),
        "sha256": getattr(blok, "sha256", None),  # full (spec §30: the record and the preset)
    }


def _dosya_ayarlari(blok: Any) -> dict[str, Any]:
    ayarlar = getattr(blok, "ayarlar", None)
    return dict(ayarlar) if isinstance(ayarlar, dict) else {}


def _slot(ad: str, option: str, name: str | None = None, **alanlar: Any) -> dict[str, Any]:
    slot: dict[str, Any] = {
        "slot": ad,
        "option": option,
        "name": name,
        "status": "running",
        "reason": None,
        "hz": None,
        "ms": None,
        "input": None,
        "output": None,
        "ayarlar": {},
        "metrikler": {"window_s": METRIK_PENCERESI_S, "frames": 0},
        "gercek": False,
    }
    slot.update(alanlar)
    return slot


def _durum(slot: dict[str, Any], status: str, reason: str | None) -> None:
    slot["status"], slot["reason"] = status, _kisa(reason)


def slotlar(zincir: Any) -> list[dict[str, Any]]:
    """The six slots of a chain (dongu.Zincir) after its last frame, in the pipeline's order."""
    s = zincir.son
    hiz = zincir.hizlar
    hatali = None if s is None else s.hata_yuva
    sureler = {} if s is None else s.sureler

    # 1 Kamera
    kamera = _slot(
        "kare_kaynagi", zincir.ayar["kare_kaynagi"]["tur"], hz=hiz["kare_kaynagi"].deger()
    )
    if s is not None:
        kamera["output"] = {
            "frame": s.kare.kare_no,
            "t": _yuvarla(s.kare.t_cekim, 4),
            "size": [s.kare.genislik, s.kare.yukseklik],
            "dropped": s.kare.atlanan,
        }
    oynatma = getattr(zincir, "oynatma", False)
    if oynatma:  # a playback: its state, no "no frame" warning while paused or at the end
        durum = zincir.kaynak.durum
        kamera["reason"] = f"kayıttan: {OYNATMA_DURUMLARI.get(durum, durum)}"
    if s is None:
        _durum(kamera, "warning", "kare bekleniyor (kamera çalışıyor mu, simülasyon açık mı?)")
    elif oynatma and zincir.kaynak.durum != "oynuyor":
        pass
    elif time.monotonic() - s.t_duvar_bitti > KARE_YOK_S:
        _durum(kamera, "warning", f"{KARE_YOK_S:g} sn'dir kare gelmiyor")
    elif zincir.kamera_ayni is False:
        _durum(kamera, "warning", "kamera değerleri farklı: yanlış profil yanlış yön verir")

    # 2 İnsanı bul
    alg = zincir.algilayici
    algilayici = _slot(
        "algilayici",
        _secenek(alg),
        getattr(alg, "ad", None),
        hz=hiz["algilayici"].deger(),
        ms=_yuvarla(sureler.get("algila_ms"), 2),
        model=zincir.model_karti(),
    )
    ayarlar = _dosya_ayarlari(alg)
    for ad in ("gorunen_esigi", "guven"):
        if getattr(alg, ad, None) is not None:
            ayarlar[ad] = getattr(alg, ad)
    algilayici["ayarlar"] = ayarlar
    if s is not None:
        algilayici["input"] = {"frame": s.kare.kare_no}
        algilayici["output"] = {"boxes": len(s.kutular)}

    # 3 Hedefi seç
    secici = _slot(
        "hedef_secici",
        _secenek(zincir.secici),
        getattr(zincir.secici, "ad", None),
        hz=hiz["hedef_secici"].deger(),
        ms=_yuvarla(sureler.get("sec_ms"), 3),
        ayarlar=_dosya_ayarlari(zincir.secici),
    )
    if s is not None and hatali != "algilayici":
        secici["input"] = {"boxes": len(s.kutular)}
        secici["output"] = {
            "selected": None if s.secilen is None else s.kutular.index(s.secilen),
            "box": None if s.secilen is None else _kutu(s.secilen),  # what goes on (blok_io)
        }

    # 4 Pikselden yön
    yb = zincir.yon_blogu
    yon = _slot(
        "pikselden_yon",
        _secenek(yb),
        getattr(yb, "ad", None),
        hz=hiz["pikselden_yon"].deger(),
        ms=_yuvarla(sureler.get("yon_ms"), 3),
        ayarlar=_dosya_ayarlari(yb),
    )
    if s is not None and s.secilen is not None:
        u, v = s.secilen.orta
        yon["input"] = {"uv": [round(u, 1), round(v, 1)]}
    if s is not None and s.yon_bu is not None:
        from vision.zincir.dongu import yon_acilari

        sag, asagi = yon_acilari(s.yon_bu)
        yon["output"] = {
            "dir": [round(c, 6) for c in s.yon_bu],
            "right_deg": round(sag, 3),
            "down_deg": round(asagi, 3),
        }
    veri_yok = getattr(yb, "veri_yok", None)
    if veri_yok:
        _durum(yon, "no_data", veri_yok)

    # 3 blocks: the failed one of the last frame warns; the one that stopped the sending is red
    for slot in (algilayici, secici, yon):
        if hatali == slot["slot"] and s is not None:
            _durum(slot, "stopped" if s.karar == "durdu" else "warning", s.hata)

    # 5 Gecikme / gürültü
    bz = zincir.bozucu
    bozucu = _slot(
        "bozucu",
        TEK_SECENEK["bozucu"],
        hz=hiz["bozucu"].deger(),
        ayarlar={"gecikme_ms": bz.gecikme_ms, "her": bz.her},
        output={"queued": bz.bekleyen},
    )
    # what goes in and what was let out last (blok_io): the value, not only its time
    if s is not None:
        bozucu["input"] = {"t": _yuvarla(s.kare.t_cekim, 4), **_yon_ve_hedef(s)}
    if bz.son is not None:
        bozucu["output"].update(_yon_ve_hedef(bz.son), t=_yuvarla(bz.son.kare.t_cekim, 4))
    if not zincir.ayar["bozucu_izni"]:
        _durum(bozucu, "off", f"'{zincir.ayar['profil']}' profilinde kapalı: yön olduğu gibi geçer")
    elif bz.gecikme_ms == 0 and bz.her == 1:
        _durum(bozucu, "off", "kapalı: yön olduğu gibi geçer")

    # 6 PX4'e gönder
    g = zincir.son_gonderim
    gonderici = _slot(
        "gonderici",
        TEK_SECENEK["gonderici"],
        hz=hiz["gonderici"].deger(),
        ayarlar={"en_eski_s": zincir.golge_gonderici.en_eski_s},
        mode="active" if zincir.kip == "etkin" else "shadow",
    )
    if s is not None:
        gonderici["input"] = {"target": s.hedef_var}
    if g is not None:
        gonderici["output"] = {
            "seq": g.seq,
            "age_ms": _yuvarla(g.yas_ms, 1),
            "target": 1 if g.hedef_var else 0,
            # the first six numbers of the AF_LOS itself (shadow mode: of the one not sent; blok_io)
            "data": [
                _yuvarla(x, 6) for x in af_los_verisi(g.yon, g.yas_ms, g.seq or 0, g.hedef_var)[:6]
            ],
        }
    if oynatma:
        from vision.zincir.kayittan import PX4_YOK

        _durum(gonderici, "off", PX4_YOK)
    elif s is not None and s.karar == "durdu":
        _durum(gonderici, "stopped", "bloklar 1 s boyunca hata verdi: gönderim durdu")
    elif zincir.gecis is not None:
        _durum(gonderici, "warning", f"active mode'a geçiş: {zincir.gecis['durum']}")

    hepsi = [kamera, algilayici, secici, yon, bozucu, gonderici]
    for slot in hepsi:
        dosya = _dosya_karti(
            {"algilayici": alg, "hedef_secici": zincir.secici, "pikselden_yon": yb}.get(
                slot["slot"]
            )
        )
        if dosya is not None:
            slot["file"] = dosya
    metrikler = getattr(zincir, "metrikler", None)
    if metrikler is not None:
        baglam = {"camera_same": zincir.kamera_ayni, "delay_ms": bz.gecikme_ms, "her": bz.her}
        for slot in hepsi:
            m, gercek = metrikler.slot(slot["slot"], **baglam)
            slot["metrikler"], slot["gercek"] = m, gercek
    gercek_var = gercek_durumu(zincir)
    if yon["reason"] is None and gercek_var["box"] and not gercek_var["direction"]:
        yon["reason"] = (
            "simin gerçek yönü gelmiyor (sim_kutu_paylas 8 değer yayınlamalı): yön metrikleri yok"
        )
    return hepsi


def gercek_durumu(zincir: Any) -> dict[str, bool]:
    """Whether the chain gets the ground truth now: the true box, the true direction (spec §12)."""
    d = zincir.kutu_dinleyici
    if d is None:
        return {"box": False, "direction": False}
    return {"box": d.taze_mi(), "direction": d.yonlu_mu()}
