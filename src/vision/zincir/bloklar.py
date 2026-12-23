"""The built-in blocks of m12 and the wrappers of the team's own block files:

    detector        KusursuzKutu: the perfect box of the simulation (sim-kutu of m06), no pixels
    target selector EnGuvenli: the most confident box, no lock (sim-yon's behaviour; m11 brings the
                    locked one) | DosyaSecici: a user's sec(kutular, onceki)
    pixel->direction OrtatepeM10Yon: Yusuf Ortatepe's m10 functions, called as they are |
                    DosyaYon: a user's piksel_to_yon(u, v, kamera)

The perfect box topic (assumption, set by m06; to be updated when m03/m05 are written):
/model/insan/kutu, gz.msgs.Float_V, header.stamp = the stamp of the camera frame, data =
[u_min, v_min, u_max, v_max, gorunen] [px, not cut to the picture; share 0..1] or [] when (a part
of) the person is behind the camera. With the true direction of the sim (the m06 contract of the
open blocks, spec §16) the data has 8 numbers: [..., gorunen, los_x, los_y, los_z]; the first five
are the same, so every reader here reads at least five.
"""

import collections
import logging
import math
import threading
import time
from collections.abc import Callable
from pathlib import Path
from typing import Any

from vision.zincir.blok_dosyasi import ayarlari_kur, ayarli_cagri, baslik_oku, islev_al
from vision.zincir.sozlesmeler import Kare, Kutu, Yon, blok_adi, sha256_dosya, yon_denetle

_log = logging.getLogger(__name__)

TAZE_S = 2.0  # [s, wall] a box message within this: the ground truth comes (status v2)
ESLESME_S = (
    0.001  # [s] a box belongs to a frame when their stamps differ by at most this (frames: 33 ms)
)


class KutuDinleyici:
    """The perfect boxes of the simulation, kept by the stamp of their frame (the last 4 s)."""

    def __init__(self, en_cok: int = 120) -> None:
        self._kosul = threading.Condition()
        self._kutular: collections.deque[tuple[float, list[float]]] = collections.deque(
            maxlen=en_cok
        )
        self.gelen = 0
        self.konu: str | None = None
        self.son_gelis: float | None = None  # [s, wall] the last message
        self.son_yonlu: float | None = None  # [s, wall] the last message with the true direction

    def ekle(self, t: float, veri: list[float]) -> None:
        """A box message: stamp [s] and data (5 numbers or empty)."""
        with self._kosul:
            if self._kutular and t < self._kutular[-1][0] - 1.0:
                self._kutular.clear()  # the simulation was started again
            self._kutular.append((t, list(veri)))
            self.gelen += 1
            self.son_gelis = time.monotonic()
            if len(veri) >= 8:
                self.son_yonlu = self.son_gelis
            self._kosul.notify_all()

    def ileridekileri_unut(self, t: float) -> None:
        """Forgets the boxes more than 1 s later than t [s]: those of a simulation that was closed
        (the one started again has published none yet, so ekle has not cleared them)."""
        with self._kosul:
            kalan = [k for k in self._kutular if k[0] <= t + 1.0]
            self._kutular.clear()
            self._kutular.extend(kalan)

    def taze_mi(self) -> bool:
        """Whether box messages come (one within TAZE_S)."""
        return self.son_gelis is not None and time.monotonic() - self.son_gelis <= TAZE_S

    def yonlu_mu(self) -> bool:
        """Whether they carry the true direction (one with 8 numbers within TAZE_S)."""
        return self.son_yonlu is not None and time.monotonic() - self.son_yonlu <= TAZE_S

    def _mesaj_geldi(self, mesaj: Any) -> None:
        self.ekle(mesaj.header.stamp.sec + mesaj.header.stamp.nsec * 1e-9, list(mesaj.data))

    def abone_ol(self, konu: str) -> None:
        """Listens to the box topic of the simulation (gz-transport)."""
        from gz.msgs10.float_v_pb2 import Float_V

        from vision.zincir.kaynaklar import gz_dugumu

        gz_dugumu().subscribe(Float_V, konu, self._mesaj_geldi)
        self.konu = konu

    def kapat(self) -> None:
        if self.konu is not None:
            from vision.zincir.kaynaklar import gz_dugumu

            gz_dugumu().unsubscribe(self.konu)
            self.konu = None

    def _bul(self, t: float) -> list[float] | None:
        for t_kutu, veri in reversed(self._kutular):
            if abs(t_kutu - t) <= ESLESME_S:
                return veri
        return None

    def bekle(self, t: float, sure_s: float) -> list[float] | None:
        """The box of the frame taken at t, waiting for it at most sure_s (wall clock); None if it
        has not come."""
        with self._kosul:
            sonuc: list[list[float] | None] = [None]

            def var() -> bool:
                sonuc[0] = self._bul(t)
                return sonuc[0] is not None

            self._kosul.wait_for(var, timeout=sure_s)
            return sonuc[0]


def kutu_kirp(veri: list[float], genislik: int, yukseklik: int) -> Kutu | None:
    """The perfect box cut to the picture, confidence 1; None when less than 1 px is left."""
    u0, v0 = max(0.0, veri[0]), max(0.0, veri[1])
    u1, v1 = min(float(genislik), veri[2]), min(float(yukseklik), veri[3])
    if not all(math.isfinite(x) for x in (u0, v0, u1, v1)) or u1 - u0 < 1.0 or v1 - v0 < 1.0:
        return None
    return Kutu(u0, v0, u1, v1, 1.0)


class KusursuzKutu:
    """The perfect box detector (simulation only): the true box of the person in this frame, cut to
    the picture, if at least gorunen_esigi of the person is in the picture (sim-yon's rule)."""

    ad = "kusursuz_kutu"
    tur = "kusursuz_kutu"
    kare_gerekli = False

    def __init__(self, dinleyici: KutuDinleyici, gorunen_esigi: float, bekleme_s: float) -> None:
        self.dinleyici = dinleyici
        self.gorunen_esigi = gorunen_esigi  # live setting (vision_ayar gorunen)
        self.bekleme_s = bekleme_s
        self.kutu_gelmedi = 0  # frames whose box did not come within bekleme_s

    def algila(self, kare: Kare) -> list[Kutu]:
        """[the box] or []: no person, too little of them visible, or the box did not come."""
        veri = self.dinleyici.bekle(kare.t_cekim, self.bekleme_s)
        if veri is None:
            self.kutu_gelmedi += 1
            return []
        if len(veri) < 5 or veri[4] < self.gorunen_esigi:  # 5 or 8 numbers (spec §16)
            return []
        kutu = kutu_kirp(veri, kare.genislik, kare.yukseklik)
        return [] if kutu is None else [kutu]


class EnGuvenli:
    """The most confident box, no lock, no tolerance ("no target" in a frame without boxes)."""

    ad = "en_guvenli"
    tur = "en_guvenli"

    def sec(self, kutular: list[Kutu], onceki: Kutu | None) -> Kutu | None:
        return max(kutular, key=lambda k: k.guven, default=None)


def dosya_kimligi(yol: str) -> tuple[str, str]:
    """(full sha256, "<file>@<first 12 of it>") of a block file, hashed once (spec §30: the
    preset's state and the record carry the full one)."""
    sha = sha256_dosya(yol)
    return sha, f"{Path(yol).name}@{sha[:12]}"


class DosyaSecici:
    """A user's target selector file: sec(kutular, onceki) with boxes as 5-tuples; it must give back
    one of them or None. ayarlar: the AYARLAR values of a preset (else the file's defaults)."""

    def __init__(self, yol: str, ayarlar: dict[str, Any] | None = None) -> None:
        self.baslik = baslik_oku(yol)  # YAZAN, NE_YAPAR, AYARLAR (spec §14)
        self.ayarlar = ayarlari_kur(self.baslik, ayarlar, yol)  # now (live: the setting channel)
        self._sec: Callable[..., Any] = islev_al(yol, "hedef_secici")  # type: ignore[assignment]
        self.sha256, self.ad = dosya_kimligi(yol)
        self.tur = "dosya"
        self.dosya = yol

    def sec(self, kutular: list[Kutu], onceki: Kutu | None) -> Kutu | None:
        demetler = [k.demet() for k in kutular]
        secilen = self._sec(
            list(demetler),
            None if onceki is None else onceki.demet(),
            **ayarli_cagri(self.baslik, self.ayarlar),
        )
        if secilen is None:
            return None
        try:
            return kutular[demetler.index(tuple(float(x) for x in secilen))]
        except (TypeError, ValueError):
            raise ValueError(
                f"sec() verilen kutulardan birini ya da None döndürmeli, verilen: {secilen!r}"
            ) from None


def kamera_sozlugu(kamera_profili: str) -> dict[str, float]:
    """The camera values a user's direction block gets (spec requirement 6), from m10's profile:
    fx, fy, cx, cy, genislik, yukseklik [px], egim_deg [deg, down positive]."""
    from vision.kamera_modeli import kamera_modeli_yukle

    model = kamera_modeli_yukle(kamera_profili)
    ic = model.ic
    return {
        "fx": ic.fx,
        "fy": ic.fy,
        "cx": ic.cx,
        "cy": ic.cy,
        "genislik": ic.genislik,
        "yukseklik": ic.yukseklik,
        "egim_deg": -math.degrees(model.montaj.pitch),  # m10: pitch < 0 looks down
    }


KAMERA_FARKI_PX = 0.5  # [px] camera_info and the camera profile are the same within this
KameraBilgisi = tuple[int, int, float, float, float, float]  # W, H [px], fx, fy, cx, cy [px]


def kamera_farki(kamera: dict[str, float], bilgi: KameraBilgisi) -> float | None:
    """The largest difference [px] of fx, fy, cx, cy between a camera profile (kamera_sozlugu) and
    the camera of the frames (W, H, fx, fy, cx, cy: camera_info, a record's card); None when the
    picture sizes differ."""
    g, y, fx, fy, cx, cy = bilgi
    if (int(g), int(y)) != (int(kamera["genislik"]), int(kamera["yukseklik"])):
        return None
    return max(
        abs(fx - kamera["fx"]),
        abs(fy - kamera["fy"]),
        abs(cx - kamera["cx"]),
        abs(cy - kamera["cy"]),
    )


def kamera_profili_sec(profiller: list[str], bilgi: KameraBilgisi) -> str | None:
    """The first of the camera profiles whose camera is that of the frames (the same picture size,
    fx, fy, cx, cy within KAMERA_FARKI_PX); None when none is. The simulation's camera is chosen
    when it opens (1920x1080, or 2304x1296 with KAMERA_BOYUTU; records of before 05.12:
    2304x1296), and m10's direction is right only with the profile of that camera."""
    for yol in profiller:
        fark = kamera_farki(kamera_sozlugu(yol), bilgi)
        if fark is not None and fark < KAMERA_FARKI_PX:
            return yol
    return None


class OrtatepeM10Yon:
    """Yusuf Ortatepe's m10 (Vision, src/vision/gorus_dogrultusu.py): bbox_merkezi and
    pikselden_govde_dogrultusu with the camera profile, called as they are (not copied, not
    changed). The attitude of the drone is not used (m10's choice (a))."""

    def __init__(self, kamera_profili: str) -> None:
        from vision.gorus_dogrultusu import bbox_merkezi, pikselden_govde_dogrultusu
        from vision.kamera_modeli import kamera_modeli_yukle

        self._merkez, self._yon = bbox_merkezi, pikselden_govde_dogrultusu
        self.model = kamera_modeli_yukle(kamera_profili)
        self.kamera = kamera_sozlugu(kamera_profili)
        self.ad = f"govde_dogrultusu+{blok_adi(kamera_profili)}"
        self.tur = "govde_dogrultusu"
        self.dosya = kamera_profili  # m10's code itself is in the Vision commit

    def yon(self, kutu: Kutu) -> Yon | None:
        """Body FRD unit direction to the middle of the box; None when m10 finds no solution."""
        u, v = self._merkez([kutu.u0, kutu.v0, kutu.u1, kutu.v1])
        d = self._yon(self.model, u, v)
        return None if d is None else yon_denetle(d)


class DosyaYon:
    """A user's pixel to direction file: piksel_to_yon(u, v, kamera) at the middle of the box.
    ayarlar: the AYARLAR values of a preset (else the file's defaults)."""

    def __init__(
        self, yol: str, kamera: dict[str, float], ayarlar: dict[str, Any] | None = None
    ) -> None:
        self.baslik = baslik_oku(yol)  # YAZAN, NE_YAPAR, AYARLAR (spec §14)
        self.ayarlar = ayarlari_kur(self.baslik, ayarlar, yol)
        self._f: Callable[..., Any] = islev_al(yol, "pikselden_yon")  # type: ignore[assignment]
        self.kamera = dict(kamera)
        self.sha256, self.ad = dosya_kimligi(yol)
        self.tur = "dosya"
        self.dosya = yol

    def yon(self, kutu: Kutu) -> Yon | None:
        u, v = kutu.orta
        d = self._f(u, v, dict(self.kamera), **ayarli_cagri(self.baslik, self.ayarlar))
        return None if d is None else yon_denetle(d)


class SimGercekYon:
    """The true direction of the simulation (simulation only; the open blocks, spec §16): not
    worked out from the box but the direction m06 publishes with the perfect box of the frame
    (numbers 6-8 of the message: los_x, los_y, los_z, camera -> middle of the person, body FRD;
    the contract in the spec's "Varsayımlar"). The direction source of the ground truth preset
    and the "alone" test. Without the direction in the message (m06 publishes 5 numbers) or
    without the frame's message, the frame says nothing and veri_yok tells why."""

    ad = "sim_gercek_yon"
    tur = "sim_gercek_yon"
    kare_ister = True  # the loop gives the frame: the message is found by its stamp

    def __init__(self, dinleyici: KutuDinleyici, bekleme_s: float) -> None:
        self.dinleyici = dinleyici
        self.bekleme_s = bekleme_s
        self.veri_yok: str | None = None  # the Turkish reason of the last frame without data
        self.yonsuz = 0  # frames without the true direction

    def yon(self, kutu: Kutu, kare: Kare) -> Yon | None:
        """The true direction of the frame (normalized: the message is float32), or None."""
        veri = self.dinleyici.bekle(kare.t_cekim, self.bekleme_s)
        if veri is None or len(veri) < 8:
            self.yonsuz += 1
            self.veri_yok = (
                "bu karenin ground truth mesajı gelmedi (sim_kutu_paylas açık mı?)"
                if veri is None
                else "simin gerçek yönü gelmiyor (sim_kutu_paylas 8 değer yayınlamalı)"
            )
            return None
        self.veri_yok = None
        return yon_denetle(veri[5:8])


def sure_ms(baslangic: float) -> float:
    """Milliseconds since a time.perf_counter() value."""
    return (time.perf_counter() - baslangic) * 1000.0
