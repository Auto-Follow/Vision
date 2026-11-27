"""The main loop of the Vision chain: frame source -> detector -> target selector -> pixel to
direction -> decision, one frame at a time (only the newest frame; the order of the blocks of
planning/visuals/01-uc-katman-bloklar.png).

The decision of a frame (karar), as sim-yon decides (m11 brings the tolerance of a lost target):
    gonder   a direction was found: sent with "target" (data[5] = 1)
    yok      no box (or a failed frame): the last valid direction with "no target" (data[5] = 0)
    bekle    a box but no direction for it, or the clock not known yet: this frame says nothing
    durdu    the blocks failed for HATA_SURESI_S without a break: nothing is sent until a block
             or the kip is chosen again (spec requirement 9)
In the shadow kip (golge) nothing goes to PX4; the decisions get the counter the messages would
have, so that the records of the shadow and of sim-yon can be put side by side.
"""

import logging
import math
import time
from collections.abc import Callable
from dataclasses import dataclass, field
from typing import Any

from vision.zincir.bloklar import kamera_sozlugu, sure_ms
from vision.zincir.sozlesmeler import Kare, Kutu, Yon, kutu_denetle

_log = logging.getLogger(__name__)

HATA_SURESI_S = 1.0  # [s, the source's clock] failed frames without a break -> sending stops
KAMERA_FARKI_PX = 0.5  # [px] camera_info and the camera profile are the same within this
EKRAN_ARALIGI_S = 1.0  # [s, wall] one line on the terminal


@dataclass
class KareSonucu:
    """What the chain made of one frame (for the record, the status and the sender)."""

    kare: Kare
    kutular: list[Kutu]
    secilen: Kutu | None
    yon: Yon  # the direction a message would carry: this frame's, else the last valid one
    hedef_var: bool
    karar: str
    hata: str = ""
    t_bitti: float | None = None  # [s, source clock] when the blocks were done
    t_duvar_bitti: float = 0.0
    yas_ms: float = math.nan
    seq: int | None = None
    sureler: dict[str, float] = field(default_factory=dict)


def sayi(x: float, basamak: int = 1) -> str:
    """A number for the Turkish terminal: decimal comma."""
    return f"{x:.{basamak}f}".replace(".", ",")


def yon_acilari(yon: Yon) -> tuple[float, float]:
    """(to the right, down) [deg] of a body FRD direction."""
    sag = math.degrees(math.atan2(yon[1], yon[0]))
    asagi = math.degrees(math.atan2(yon[2], math.hypot(yon[0], yon[1])))
    return sag, asagi


def yon_metni(yon: Yon) -> str:
    """ "0,0° sağda, 35,0° aşağıda" """
    sag, asagi = yon_acilari(yon)
    return (
        f"{sayi(abs(sag))}° {'sağda' if sag >= 0 else 'solda'}, "
        f"{sayi(abs(asagi))}° {'aşağıda' if asagi >= 0 else 'yukarıda'}"
    )


class Zincir:
    """One run of the chain. adim() takes and works one frame; calistir() loops until Ctrl+C or
    until the source has ended (a video)."""

    def __init__(
        self,
        ayar: dict[str, Any],
        kaynak: Any,
        algilayici: Any,
        secici: Any,
        yon_blogu: Any,
        yaz: Callable[[str], object] = print,
    ) -> None:
        self.ayar = ayar
        self.kaynak, self.algilayici = kaynak, algilayici
        self.secici, self.yon_blogu = secici, yon_blogu
        self.yaz = yaz
        self.kip = ayar["kip"]
        self.kamera = kamera_sozlugu(ayar["kamera_profili"])
        self.kamera_ayni: bool | None = None  # camera_info vs the camera profile; None: unknown
        self.son_yon: Yon = (1.0, 0.0, 0.0)  # sent with "no target" until a target is seen
        self.onceki: Kutu | None = None
        self.hata_baslangic: float | None = None  # [s] first failed frame of the current run
        self.durdu = False
        self.sanal_seq = 0
        self.son: KareSonucu | None = None
        self.sayaclar = {
            "islenen": 0,
            "gonderilen": 0,
            "hata": 0,
            "eski": 0,
            "saat_yok": 0,
            "yonsuz": 0,
        }
        self._ekran = time.monotonic()
        self._ekran_islenen = 0
        self.kutu_dinleyici: Any = None  # the perfect box listener of the profile (sim), if any

    # --- one frame ------------------------------------------------------------------------------

    def adim(self, bekle_s: float = 0.005) -> KareSonucu | None:
        """The periodic work, then the newest frame (if one came within bekle_s) through it."""
        self.bakim()
        kare = self.kaynak.al(bekle_s, self.algilayici.kare_gerekli)
        if kare is None:
            return None
        return self.kare_isle(kare)

    def _bloklar(self, kare: Kare) -> tuple[list[Kutu], Kutu | None, Yon | None, str, dict]:
        """The three blocks on one frame. A failed block: no boxes in this frame, the reason."""
        kutular: list[Kutu] = []
        secilen: Kutu | None = None
        yon: Yon | None = None
        sureler = {"algila_ms": 0.0, "sec_ms": 0.0, "yon_ms": 0.0}
        t0 = time.perf_counter()
        try:
            kutular = [
                kutu_denetle(k, kare.genislik, kare.yukseklik) for k in self.algilayici.algila(kare)
            ]
        except Exception as hata:  # a user's block failing is "no boxes" in this frame
            sureler["algila_ms"] = sure_ms(t0)
            return [], None, None, f"algılayıcı: {type(hata).__name__}: {hata}", sureler
        sureler["algila_ms"] = sure_ms(t0)
        t0 = time.perf_counter()
        try:
            secilen = self.secici.sec(list(kutular), self.onceki)
            if secilen is not None and secilen not in kutular:
                raise ValueError("seçici verilen kutulardan birini ya da None döndürmeli")
        except Exception as hata:
            sureler["sec_ms"] = sure_ms(t0)
            return kutular, None, None, f"hedef seçici: {type(hata).__name__}: {hata}", sureler
        sureler["sec_ms"] = sure_ms(t0)
        if secilen is not None:
            t0 = time.perf_counter()
            try:
                yon = self.yon_blogu.yon(secilen)
            except Exception as hata:
                sureler["yon_ms"] = sure_ms(t0)
                return kutular, None, None, f"pikselden yön: {type(hata).__name__}: {hata}", sureler
            sureler["yon_ms"] = sure_ms(t0)
        return kutular, secilen, yon, "", sureler

    def kare_isle(self, kare: Kare) -> KareSonucu:
        """One frame through the blocks and the decision."""
        kutular, secilen, yon, hata, sureler = self._bloklar(kare)
        self.sayaclar["islenen"] += 1
        if hata:
            self.sayaclar["hata"] += 1
            if self.sayaclar["hata"] == 1 or self.sayaclar["hata"] % 100 == 0:
                _log.warning("hatalı kare (%d. kez): %s", self.sayaclar["hata"], hata)
            if self.hata_baslangic is None:
                self.hata_baslangic = kare.t_cekim
            if kare.t_cekim - self.hata_baslangic >= HATA_SURESI_S and not self.durdu:
                self.durdu = True
                self.yaz(
                    f"HATA: bloklar {sayi(HATA_SURESI_S)} s boyunca hata verdi: gönderim durdu "
                    f"({hata}). Yeniden başlamak için bloğu değiştir ya da kipi yeniden seç."
                )
        else:
            self.hata_baslangic = None
        if secilen is not None:
            self.onceki = secilen
        simdi = self.kaynak.simdi()
        if yon is not None:
            self.son_yon = yon
        if self.durdu:
            karar = "durdu"
        elif simdi is None:
            karar = "bekle"
            self.sayaclar["saat_yok"] += 1
        elif yon is not None:
            karar = "gonder"
        elif secilen is not None:
            karar = "bekle"  # a box without a direction: this frame says nothing
            self.sayaclar["yonsuz"] += 1
        else:
            karar = "yok"
        sonuc = KareSonucu(
            kare=kare,
            kutular=kutular,
            secilen=secilen,
            yon=self.son_yon,
            hedef_var=karar == "gonder",
            karar=karar,
            hata=hata,
            t_bitti=simdi,
            t_duvar_bitti=time.monotonic(),
            yas_ms=math.nan if simdi is None else 1000.0 * (simdi - kare.t_cekim),
            sureler=sureler,
        )
        if karar in ("gonder", "yok"):
            self._gonder(sonuc)
        self.son = sonuc
        return sonuc

    def _gonder(self, sonuc: KareSonucu) -> None:
        """Shadow: the counter the message would have."""
        self.sanal_seq += 1
        sonuc.seq = self.sanal_seq

    # --- periodic work --------------------------------------------------------------------------

    def bakim(self) -> None:
        """Between frames: the clock of the source, the camera check, the terminal line."""
        self.kaynak.bak()
        if self.kamera_ayni is None and self.kaynak.kamera_bilgisi is not None:
            self._kamera_denetle(self.kaynak.kamera_bilgisi)
        if time.monotonic() - self._ekran >= EKRAN_ARALIGI_S:
            self._ekran_satiri()

    def _kamera_denetle(self, bilgi: tuple[int, int, float, float, float, float]) -> None:
        """camera_info of the source vs the camera profile: the same picture size and fx, fy, cx,
        cy within KAMERA_FARKI_PX. A wrong profile would give wrong directions: with FARKLI the
        active kip is not entered."""
        g, y, fx, fy, cx, cy = bilgi
        k = self.kamera
        fark = max(abs(fx - k["fx"]), abs(fy - k["fy"]), abs(cx - k["cx"]), abs(cy - k["cy"]))
        self.kamera_ayni = (g, y) == (k["genislik"], k["yukseklik"]) and fark < KAMERA_FARKI_PX
        self.yaz(
            "Kamera değerleri (kaynak ↔ kamera profili): "
            f"{'AYNI' if self.kamera_ayni else 'FARKLI'} "
            f"(kaynak {g}×{y}, fx {sayi(fx, 3)}, cx {sayi(cx)}, cy {sayi(cy)}; "
            f"profil {k['genislik']}×{k['yukseklik']}; en büyük fark {sayi(fark, 3)} px)"
        )

    def _ekran_satiri(self) -> None:
        simdi = time.monotonic()
        islenen = self.sayaclar["islenen"] - self._ekran_islenen
        hiz = islenen / (simdi - self._ekran)
        self._ekran, self._ekran_islenen = simdi, self.sayaclar["islenen"]
        s = self.son
        if s is None:
            self.yaz("Kare bekleniyor (kamera çalışıyor mu, simülasyon açık mı?)")
            return
        hedef = "hedef var" if s.hedef_var else "hedef YOK"
        if s.karar == "durdu":
            hedef = "DURDU"
        yas = "—" if math.isnan(s.yas_ms) else f"{s.yas_ms:.0f}"
        self.yaz(
            f"t = {sayi(s.kare.t_cekim):>7} s   {hiz:2.0f} kare/s   "
            f"algılama {s.sureler.get('algila_ms', 0):3.0f} ms   kutu {len(s.kutular)}   {hedef}   "
            f"yön {yon_metni(s.yon)}   yaş {yas} ms   "
            f"atlanan {self.kaynak.sayaclar().get('atlanan', 0)}"
            f"   {self._kip_metni()}"
        )

    def _kip_metni(self) -> str:
        return f"gölge {self.sanal_seq}"

    # --- the run --------------------------------------------------------------------------------

    def calistir(self) -> None:
        """Loops until KeyboardInterrupt (Ctrl+C, kill -TERM: ana.py) or the end of the source."""
        while not self.kaynak.bitti():
            self.adim()

    def kapat(self) -> None:
        """Closes the source and the box listener (every step even if one fails)."""
        for kapat in (self.kaynak.kapat, getattr(self.kutu_dinleyici, "kapat", None)):
            if kapat is None:
                continue
            try:
                kapat()
            except Exception:
                _log.exception("kapanışta hata")

    def ozet(self) -> str:
        """One Turkish line for the end of the run."""
        say = self.sayaclar
        return (
            f"Zincir durdu: {say['islenen']} kare işlendi, "
            f"{self.kaynak.sayaclar().get('atlanan', 0)} kare atlandı, "
            f"{say['gonderilen']} AF_LOS gönderildi, {say['hata']} hatalı kare, {say['eski']} eski."
        )
