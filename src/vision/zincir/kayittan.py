"""Playback of a flown trial (the open blocks design §4.6, §5.5; spec §20-§22): the video of a
trial folder goes into the camera slot and the detection side runs again without flying.

    trial folder   m06's sim_kayit (k2, sk): kamera.mkv, kamera_kareler.csv, gercek_degerler.csv,
                   deneme.yaml, olaylar.txt, px4.ulg. Read only: the chain writes nothing there.
    frame time     t_kare = t_sim - the stream's delay (the card's saat.yayin_gecikmesi_ms; without
                   it 60 ms for the "yayin" video, k2's measurement, else 0): the sim time of the
                   picture, the axis of gercek_degerler.csv, olaylar.txt and px4.ulg
    two speeds     gercek: the video's clock runs with the wall clock, only the newest frame is
                   worked (as from a camera); kare: every frame in order, the source's clock stands
                   at the frame's own time (the same result on every run)
    ground truth   gercek_degerler.csv in the place of the perfect box topic: the row nearest to
                   the frame's time (at most 11 ms away), as the topic's 8 numbers

The PX4 side does not run in a playback (no PX4, no flight): the chain stays in the shadow and
never opens MAVLink; the follow mode and the drone are the record of that flight (px4.ulg).

The files and columns are those of m06's recording (assumption, spec "Varsayımlar"; to be
updated when m06 or m17 changes them).
"""

import bisect
import csv
import datetime
import json
import math
import threading
import time
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

import yaml

from vision.zincir.sozlesmeler import Kare
from vision.zincir.tarif import (
    TURLER,
    TarifError,
    dosya_oku,
    tarif_bul,
    tarif_listesi,
    yeni_tur,
)

VIDEO = "kamera.mkv"
KARELER = "kamera_kareler.csv"
GERCEK = "gercek_degerler.csv"
KART = "deneme.yaml"
YAYIN_GECIKMESI_MS = 60.0  # [ms] k2 27.11: the stream's sim time is this late (90 %: 48-68 ms)
ESLESME_S = 0.011  # [s] a ground truth row belongs to a frame at most this far (rows: 50 Hz)
HIZLAR = ("gercek", "kare")
BEKLEME_S = 0.1  # [s, wall] the reader looks at its requests at least this often
GERCEK_SUTUNLARI = ("box_u_min", "box_v_min", "box_u_max", "box_v_max", "visible")
YON_SUTUNLARI = ("los_x", "los_y", "los_z")
# the slots a playback or a comparison may change (the camera is the record, nothing is sent)
DEGISEBILEN = ("algilayici", "hedef_secici", "pikselden_yon", "bozucu")
MODEL_KLASORU = "~/auto-follow-modeller"  # H9's proposal; the git presets use it too
PX4_YOK = (
    "kayıttan oynatma: PX4'e hiçbir şey gönderilmez; Takip modu ve Dron o uçuşun kaydı (px4.ulg)"
)


class DenemeError(TarifError):
    """A trial folder that cannot be played; the message is Turkish."""


def _sayi(deger: Any) -> float | None:
    try:
        x = float(deger)
    except (TypeError, ValueError):
        return None
    return x if math.isfinite(x) else None


def _al(veri: Any, *yol: str) -> Any:
    for parca in yol:
        if not isinstance(veri, dict):
            return None
        veri = veri.get(parca)
    return veri


@dataclass
class Deneme:
    """A trial folder as the playback reads it."""

    klasor: Path
    kart: dict[str, Any]
    zamanlar: list[float]  # [s] t_sim of every frame of the video, by its number (0, 1, ...)
    kopyalar: list[bool]
    yayin_gecikmesi_ms: float
    gecikme_kaynagi: str  # kart | yayin_varsayilani | yok
    gercek_yolu: Path | None
    kamera: dict[str, float] | None  # the card's sim.kamera
    px4_kaydi: list[str] = field(default_factory=list)

    @property
    def ad(self) -> str:
        return self.klasor.name

    @property
    def video(self) -> Path:
        return self.klasor / VIDEO

    @property
    def toplam(self) -> int:
        return len(self.zamanlar)

    def t_kare(self, i: int) -> float:
        """The sim time of the picture of frame i [s] (the stream's delay taken off)."""
        return self.zamanlar[i] - self.yayin_gecikmesi_ms / 1000.0

    def en_yakin(self, t: float) -> int:
        """The frame (not a repeated one) whose t_kare is nearest to t."""
        kareler = [i for i in range(self.toplam) if not self.kopyalar[i]] or list(
            range(self.toplam)
        )
        zaman = [self.t_kare(i) for i in kareler]
        j = bisect.bisect_left(zaman, t)
        adaylar = [k for k in (j - 1, j) if 0 <= k < len(kareler)]
        return kareler[min(adaylar, key=lambda k: abs(zaman[k] - t))]


def deneme_mi(yol: str) -> bool:
    """Whether a command line argument is a trial folder (a folder with the video)."""
    klasor = Path(yol).expanduser()
    return klasor.is_dir() and (klasor / VIDEO).is_file()


def deneme_oku(klasor: str | Path) -> Deneme:
    """The trial folder: its frames' times, its card, the stream's delay. Raises DenemeError."""
    klasor = Path(klasor).expanduser().resolve()
    if not klasor.is_dir():
        raise DenemeError(f"deneme klasörü yok: {klasor}")
    for ad in (VIDEO, KARELER):
        if not (klasor / ad).is_file():
            raise DenemeError(f"{klasor}: {ad} yok (bir deneme klasörü değil mi?)")
    zamanlar, kopyalar = [], []
    try:
        with (klasor / KARELER).open(newline="", encoding="utf-8") as f:
            for no, satir in enumerate(csv.DictReader(f)):
                if int(satir["kare_no"]) != no:
                    raise DenemeError(f"{klasor / KARELER}: kare_no {no} beklenirdi")
                zamanlar.append(float(satir["t_sim"]))
                kopyalar.append(satir.get("kopya") == "1")
    except (KeyError, ValueError) as hata:
        raise DenemeError(f"{klasor / KARELER} okunamadı: {hata}") from hata
    if not zamanlar:
        raise DenemeError(f"{klasor / KARELER}: hiç kare yok")
    kart: dict[str, Any] = {}
    if (klasor / KART).is_file():
        try:
            kart = yaml.safe_load((klasor / KART).read_text(encoding="utf-8")) or {}
        except yaml.YAMLError as hata:
            raise DenemeError(f"{klasor / KART}: geçerli YAML değil: {hata}") from hata
    gecikme = _sayi(_al(kart, "saat", "yayin_gecikmesi_ms"))
    if gecikme is not None:
        kaynak = "kart"
    elif _al(kart, "kayitlar", "video", "boyut") == "yayin":
        gecikme, kaynak = YAYIN_GECIKMESI_MS, "yayin_varsayilani"
    else:
        gecikme, kaynak = 0.0, "yok"
    kamera = _al(kart, "sim", "kamera")
    alanlar = ("genislik", "yukseklik", "fx", "fy", "cx", "cy")
    if not (isinstance(kamera, dict) and all(_sayi(kamera.get(a)) is not None for a in alanlar)):
        kamera = None
    ulog = _al(kart, "kayitlar", "ulog")
    return Deneme(
        klasor=klasor,
        kart=kart if isinstance(kart, dict) else {},
        zamanlar=zamanlar,
        kopyalar=kopyalar,
        yayin_gecikmesi_ms=gecikme,
        gecikme_kaynagi=kaynak,
        gercek_yolu=klasor / GERCEK if (klasor / GERCEK).is_file() else None,
        kamera=None if kamera is None else {a: float(kamera[a]) for a in alanlar},
        px4_kaydi=[str(u) for u in ulog] if isinstance(ulog, list) else [],
    )


# --- the ground truth of the record ----------------------------------------------------------


class KayitGercek:
    """gercek_degerler.csv in the place of the perfect box topic (bloklar.KutuDinleyici's face):
    bekle(t) gives the row nearest to t (at most ESLESME_S away) as the topic's numbers
    [u_min, v_min, u_max, v_max, gorunen, los_x, los_y, los_z], [] without a box (a part of the
    person behind the camera), None without a row. Nothing is waited for: the file is all there."""

    def __init__(self, yol: Path) -> None:
        self.konu = str(yol)  # where the ground truth comes from (status, records)
        self.t: list[float] = []
        self.veriler: list[list[float]] = []
        self.satirlar: list[dict[str, str]] = []
        with yol.open(newline="", encoding="utf-8") as f:
            for satir in csv.DictReader(f):
                t = _sayi(satir.get("t"))
                if t is None:
                    continue
                self.t.append(t)
                self.satirlar.append(satir)
                self.veriler.append(self._veri(satir))
        self.gelen = len(self.t)
        self._yonlu = any(len(v) >= 8 for v in self.veriler)

    @staticmethod
    def _veri(satir: dict[str, str]) -> list[float]:
        kutu = [_sayi(satir.get(a)) for a in GERCEK_SUTUNLARI[:4]]
        if any(x is None for x in kutu):
            return []
        veri = [*kutu, _sayi(satir.get("visible")) or 0.0]
        yon = [_sayi(satir.get(a)) for a in YON_SUTUNLARI]
        if all(x is not None for x in yon):
            veri.extend(yon)  # type: ignore[arg-type]
        return veri  # type: ignore[return-value]

    def sira(self, t: float) -> int | None:
        """The row nearest to t, if it is at most ESLESME_S away."""
        if not self.t:
            return None
        i = bisect.bisect_left(self.t, t)
        adaylar = [j for j in (i - 1, i) if 0 <= j < len(self.t)]
        j = min(adaylar, key=lambda j: abs(self.t[j] - t))
        return j if abs(self.t[j] - t) <= ESLESME_S else None

    def bekle(self, t: float, sure_s: float = 0.0) -> list[float] | None:
        j = self.sira(t)
        return None if j is None else list(self.veriler[j])

    def bolum(self, t: float) -> tuple[str, str]:
        """(route, section) of the frame taken at t; "" outside the route."""
        j = self.sira(t)
        if j is None:
            return "", ""
        return self.satirlar[j].get("route", ""), self.satirlar[j].get("section", "")

    def taze_mi(self) -> bool:
        return self.gelen > 0

    def yonlu_mu(self) -> bool:
        return self._yonlu

    def abone_ol(self, konu: str | None = None) -> None:
        pass  # the file is read whole in __init__

    def kapat(self) -> None:
        pass


# --- the source ----------------------------------------------------------------------------


class KayittanKaynagi:
    """The frames of a trial folder (spec §20). A reader thread decodes the video; the chain's
    loop takes the frames with al() and steers with oynat / duraklat / git / hiz_sec (between
    frames, from the setting channel). OpenCV's capture is used only by the reader thread."""

    oynatma = True  # the chain: no PX4, the playback requests (dongu.Zincir)

    def __init__(self, ayar: dict[str, Any]) -> None:
        self.deneme = deneme_oku(ayar["klasor"])
        self.hiz = ayar["hiz"]
        self.bitince = ayar["bitince"]
        k = self.deneme.kamera
        self.kamera_bilgisi = (
            None
            if k is None
            else (int(k["genislik"]), int(k["yukseklik"]), k["fx"], k["fy"], k["cx"], k["cy"])
        )
        self._kosul = threading.Condition()
        self._oynuyor = not ayar["duraklat"]
        self._tek = bool(ayar["duraklat"])  # one frame is given even while paused (the first one)
        self._git: int | None = None  # a jump the reader has not made yet
        self._sonraki = 0  # the next frame the reader decodes
        self._konum = 0  # the frame the capture gives next (the reader thread's own)
        self._hazir: tuple[Kare, int] | None = None  # the frame waiting for the chain
        self._hazir_tek = False  # it is the one frame given while paused (after a jump)
        self._sonda = False  # the reader is past the last frame
        self._dur = False
        self._saat_ref: tuple[float, float] | None = None  # (video time, wall) of the real time
        self.son_i: int | None = None  # the number of the last frame handed on
        self.son_t: float | None = None
        self.sicrama_no = 0  # jumps so far
        self.gelen = 0
        self.atlanan = 0
        self.boyut_notu: str | None = None
        self.video_sonu: int | None = None  # frames in the video when it is shorter than its list
        self._is: threading.Thread | None = None

    # --- the reader --------------------------------------------------------------------------

    def ac(self) -> None:
        import cv2

        okuyucu = cv2.VideoCapture(str(self.deneme.video))
        if not okuyucu.isOpened():
            from vision.zincir.kaynaklar import KaynakError

            raise KaynakError(f"video açılamadı: {self.deneme.video}")
        self._is = threading.Thread(target=self._oku, args=(okuyucu,), name="kayittan", daemon=True)
        self._is.start()

    def _siradaki(self, okuyucu: Any) -> int | None:
        """Under the lock: makes a waiting jump, waits until a frame is due; its number, or None
        when the reader is to stop."""
        import cv2

        while True:
            if self._dur:
                return None
            if self._git is not None:
                hedef, self._git = self._git, None
                okuyucu.set(cv2.CAP_PROP_POS_FRAMES, hedef)  # frame exact (tried: 0.12 s)
                self._sonraki, self._hazir, self._sonda, self._konum = hedef, None, False, hedef
                self._tek, self._saat_ref = True, None
            if self._sonraki >= self.deneme.toplam:
                if not self._sonda:
                    self._sonda = True
                    self._kosul.notify_all()
            elif self._oynuyor or self._tek:
                if self._sonraki != self._konum:  # a frame given back on a pause: read it again
                    okuyucu.set(cv2.CAP_PROP_POS_FRAMES, self._sonraki)
                    self._konum = self._sonraki
                return self._sonraki
            self._kosul.wait(BEKLEME_S)

    def _oku(self, okuyucu: Any) -> None:
        try:
            while True:
                with self._kosul:
                    i = self._siradaki(okuyucu)
                    if i is None:
                        return
                tamam, bgr = okuyucu.read()
                self._konum = i + 1
                with self._kosul:
                    if self._git is not None or self._dur or self._sonraki != i:
                        continue  # a jump or a pause came while decoding: not wanted now
                    self._sonraki = i + 1
                    if not tamam:
                        self._sonraki = self.deneme.toplam  # the video is shorter than its list
                        self.video_sonu = i  # said in the status and on the terminal (r3 D5)
                        continue
                    if self.deneme.kopyalar[i]:
                        continue  # a repeated frame of the stream: not worked, counted
                kare = self._kare(bgr, i)
                with self._kosul:
                    self._ver(kare, i)
        finally:
            okuyucu.release()

    def _kare(self, bgr: Any, i: int) -> Kare:
        import cv2

        resim = cv2.cvtColor(bgr, cv2.COLOR_BGR2RGB)
        if self.kamera_bilgisi is not None and (resim.shape[1], resim.shape[0]) != tuple(
            self.kamera_bilgisi[:2]
        ):
            g, y = self.kamera_bilgisi[:2]
            if self.boyut_notu is None:
                self.boyut_notu = (
                    f"video {resim.shape[1]}×{resim.shape[0]}: kameranın boyuna ({g}×{y}) "
                    "büyütüldü (kutular ve ground truth kameranın tam çözünürlüğünde)"
                )
            resim = cv2.resize(resim, (g, y), interpolation=cv2.INTER_LINEAR)
        resim.flags.writeable = False
        return Kare(self.deneme.t_kare(i), i + 1, resim.shape[1], resim.shape[0], resim)

    def _ver(self, kare: Kare, i: int) -> None:
        """Under the lock: hands the frame on. At "gercek" it waits for its wall time and replaces
        a frame the chain has not taken (dropped); at "kare", and the one frame after a jump, it
        waits until the chain has taken the one before."""
        if self.hiz == "gercek" and not self._tek:
            if self._saat_ref is None:
                self._saat_ref = (kare.t_cekim, time.monotonic())
            t0, duvar0 = self._saat_ref
            while not self._dur and self._git is None and self._oynuyor and self.hiz == "gercek":
                kalan = duvar0 + (kare.t_cekim - t0) - time.monotonic()
                if kalan <= 0:
                    break
                self._kosul.wait(min(kalan, BEKLEME_S))
            if self._git is None and not self._dur and not self._oynuyor:
                self._sonraki = i  # paused while it waited: this frame comes again on play
                return
        while (
            (self.hiz == "kare" or self._tek)
            and self._hazir is not None
            and (self._oynuyor or self._tek)
            and not self._dur
            and self._git is None
        ):
            self._kosul.wait(BEKLEME_S)
        if self._git is not None or self._dur or self._sonraki != i + 1:
            return  # a jump, or a pause gave the frame before back: this one is not wanted now
        if not self._oynuyor and not self._tek:
            self._sonraki = i  # paused: this frame comes again on play
            return
        self._hazir, self._hazir_tek, self._tek = (kare, i), self._tek, False
        self._kosul.notify_all()

    # --- the chain's side --------------------------------------------------------------------

    def al(self, bekle_s: float, resim_gerekli: bool) -> Kare | None:
        """The frame waiting for the chain (at most bekle_s), with the frames dropped before it."""
        with self._kosul:
            if self._hazir is None:
                self._kosul.wait(bekle_s)
            if self._hazir is None:
                return None
            kare, i = self._hazir
            self._hazir = None
            self._kosul.notify_all()
            atlanan = 0 if self.son_i is None or i <= self.son_i else i - self.son_i - 1
            self.son_i, self.son_t = i, kare.t_cekim
            self.gelen += 1
            self.atlanan += atlanan
        return Kare(
            kare.t_cekim,
            kare.kare_no,
            kare.genislik,
            kare.yukseklik,
            kare.resim,
            atlanan,
            time.monotonic(),
        )

    def simdi(self) -> float | None:
        """The source's clock: at "gercek" while playing the video's clock run on with the wall
        clock; else the time of the last frame handed on (frame by frame: the same every run)."""
        ref = self._saat_ref
        if self.hiz == "gercek" and self._oynuyor and ref is not None:
            return ref[0] + (time.monotonic() - ref[1])
        return self.son_t

    def oynat(self) -> None:
        with self._kosul:
            if self._sonda and self._hazir is None:
                self._git, self.son_i = 0, None  # at the end: from the start
                self.sicrama_no += 1
            self._oynuyor, self._saat_ref = True, None
            self._kosul.notify_all()

    def duraklat(self) -> None:
        """Pauses after the frame being worked: a frame the chain has not taken yet goes back and
        comes again on play (not the one frame of a jump, which is shown while paused)."""
        with self._kosul:
            self._oynuyor = False
            if self._hazir is not None and not self._hazir_tek:
                self._sonraki, self._hazir, self._sonda = self._hazir[1], None, False
            self._kosul.notify_all()

    def git(self, kare_no: Any = None, t: Any = None) -> int:
        """Jumps to a frame by its number in the video (0, 1, ...) or to the frame nearest to a
        sim time t [s]; the number. ValueError (Turkish) out of the record."""
        d = self.deneme
        if kare_no is not None:
            if isinstance(kare_no, bool) or not isinstance(kare_no, int):
                raise ValueError(f"kare_no bir tam sayı olmalı, verilen: {kare_no!r}")
            if not 0 <= kare_no < d.toplam:
                raise ValueError(f"kare_no 0 ile {d.toplam - 1} arasında olmalı")
            hedef = kare_no
        elif t is not None:
            t = _sayi(t)
            if t is None:
                raise ValueError("t bir sayı olmalı (karenin sim zamanı, s)")
            ilk, son = d.t_kare(0), d.t_kare(d.toplam - 1)
            if not ilk - 0.5 <= t <= son + 0.5:
                raise ValueError(
                    f"t {ilk:.3f} ile {son:.3f} sn arasında olmalı (bu kaydın sim zamanı)"
                )
            hedef = d.en_yakin(t)
        else:
            raise ValueError("kare_no ya da t gerekli")
        with self._kosul:
            self._git, self._hazir, self._sonda = hedef, None, False
            self.son_i = None
            self.sicrama_no += 1
            self._kosul.notify_all()
        return hedef

    def hiz_sec(self, hiz: Any) -> None:
        if hiz not in HIZLAR:
            raise ValueError("hiz 'gercek' (gerçek zaman hızında) ya da 'kare' (kare kare) olmalı")
        with self._kosul:
            self.hiz, self._saat_ref = hiz, None
            self._kosul.notify_all()

    @property
    def durum(self) -> str:
        if self._sonda and self._hazir is None and self._git is None:
            return "bitti"
        return "oynuyor" if self._oynuyor else "duraklatildi"

    def oynatma_durumu(self) -> dict[str, Any]:
        """The playback's part of the status (spec "Varsayımlar")."""
        d = self.deneme
        return {
            "deneme": d.ad,
            "klasor": str(d.klasor),
            "durum": self.durum,
            "hiz": self.hiz,
            "kare_no": self.son_i,
            "toplam": d.toplam,
            "t": None if self.son_t is None else round(self.son_t, 4),
            "t_bas": round(d.t_kare(0), 4),
            "t_son": round(d.t_kare(d.toplam - 1), 4),
            "yayin_gecikmesi_ms": d.yayin_gecikmesi_ms,
            "gecikme_kaynagi": d.gecikme_kaynagi,
            "px4": "kayittan",
            "px4_kaydi": d.px4_kaydi,
            "gercek": d.gercek_yolu is not None,
            "atlanan": self.atlanan,
            "not": "; ".join(n for n in (self.boyut_notu, self.kisa_video_notu()) if n) or None,
        }

    def kisa_video_notu(self) -> str | None:
        """A Turkish line when the video has ended before its list of frames (r3 D5)."""
        if self.video_sonu is None:
            return None
        toplam = self.deneme.toplam
        return (
            f"video {self.video_sonu} karede bitti (listede {toplam} kare; son "
            f"{toplam - self.video_sonu} kare videoda yok)"
        )

    def bak(self) -> None:
        pass

    def bitti(self) -> bool:
        """The whole record has been handed on and the run is to end with it (bitince: cik)."""
        return self.bitince == "cik" and self.durum == "bitti"

    def sayaclar(self) -> dict[str, int]:
        return {"gelen": self.gelen, "atlanan": self.atlanan}

    def kapat(self) -> None:
        with self._kosul:
            self._dur = True
            self._kosul.notify_all()
        if self._is is not None:
            self._is.join(2.0)


# --- the settings of a playback ---------------------------------------------------------------


def _git_tarifi(ad: str) -> dict[str, Any] | None:
    """A git preset by its name (or a YAML path), read and checked; None if there is none."""
    try:
        return dosya_oku(tarif_bul(ad))
    except TarifError:
        return None


def _bugunku_ad(ad: str) -> str:
    """The name of the preset that ad (a name, an old name or a path) opens."""
    return tarif_bul(ad).stem


def _ucustaki_model(kart: dict[str, Any], ad: str) -> tuple[str, str, str | None]:
    """(file, its sha256, a Turkish note or None) of the model of the flight (r3 D4): the card's
    model file if it is the flight's (the card's model.sha256, else the slot name's @sha12), else
    the file of that name in the model folder that is; DenemeError (Turkish) when none is."""
    from vision.zincir.sozlesmeler import sha256_dosya

    model = _al(kart, "bloklar", "vision_zinciri", "model") or {}
    beklenen = model.get("sha256") if isinstance(model, dict) else None
    beklenen = beklenen if isinstance(beklenen, str) and len(beklenen) == 64 else None
    dosya_adi, _, sha12 = ad.partition("@")

    def ucustaki(sha: str) -> bool:
        if beklenen is not None:
            return sha == beklenen
        return not sha12 or sha.startswith(sha12)  # nothing to compare with: any file

    kartin = model.get("dosya") if isinstance(model, dict) else None
    sha_simdi = None
    if kartin and Path(str(kartin)).expanduser().is_file():
        yol = Path(str(kartin)).expanduser()
        sha_simdi = sha256_dosya(yol)
        if ucustaki(sha_simdi):
            return str(yol), sha_simdi, None
    adi = dosya_adi or (Path(str(kartin)).name if kartin else "")
    klasordeki = Path(MODEL_KLASORU).expanduser() / adi if adi else None
    if klasordeki is not None and klasordeki.is_file():
        sha = sha256_dosya(klasordeki)
        if ucustaki(sha):
            not_ = None
            if sha_simdi is not None:
                not_ = (
                    f"kartın model dosyası ({kartin}) uçuştan beri değişmiş; uçuştakiyle aynı "
                    f"dosya {MODEL_KLASORU}/{adi} kullanılıyor"
                )
            return str(klasordeki), sha, not_
    uc = (beklenen or sha12 or "?")[:12]
    simdi = f", dosyada {sha_simdi[:12]}…" if sha_simdi else ""
    raise DenemeError(
        f"kayıttaki model dosyası bulunamadı ya da uçuştan beri değişmiş ({ad or kartin}; uçuşta "
        f"sha256 {uc}…{simdi}): --slot algilayici=<seçenek> ile seç"
    )


def _yuvalardan(kart: dict[str, Any]) -> tuple[dict[str, Any], str] | None:
    """The preset of the card's slots (sk 51e: the options of the Vision status), if Vision ran."""
    yuvalar = _al(kart, "bloklar", "yuvalar")
    if not isinstance(yuvalar, dict):
        return None
    alg = yuvalar.get("algilayici") or {}
    if alg.get("option") in (None, "yok"):
        return None
    tarif: dict[str, Any] = {}
    notlar = []
    for slot in ("algilayici", "hedef_secici", "pikselden_yon"):
        bolum = yuvalar.get(slot) or {}
        secenek = yeni_tur(slot, bolum.get("option"))
        if secenek not in TURLER[slot]:
            raise DenemeError(
                f"kartta {slot} seçeneği {secenek!r}: oynatmada bilinmiyor; "
                f"--slot {slot}=<seçenek> ile seç"
            )
        veri: dict[str, Any] = {"tur": secenek}
        ayarlar = bolum.get("ayarlar") or {}
        for ad, deger in ayarlar.items():
            if ad in TURLER[slot][secenek]:
                veri[ad] = deger
        if secenek in ("opencv_onnx", "ultralytics_pt"):
            veri["model"], veri["sha256"], not_ = _ucustaki_model(
                kart, str(bolum.get("name") or "")
            )
            if not_:
                notlar.append(not_)
        if secenek == "dosya":
            raise DenemeError(
                f"kayıttaki {slot} bir .py dosyasıydı ({bolum.get('name')}): yolu kartta yok; "
                f"--slot {slot}=<dosya.py> ile seç"
            )
        tarif[slot] = veri
    bozucu = (yuvalar.get("bozucu") or {}).get("ayarlar") or {}
    tarif["bozucu"] = {
        "gecikme_ms": bozucu.get("gecikme_ms", 0),
        "her": bozucu.get("her", 1),
    }
    neden = "kartın yuvalar'ı (o uçuşta Vision zincirinin slotları)"
    return tarif, "; ".join([neden, *notlar])


# the arguments of sim_yon_paylas that change its decision (Autopilot tez/sim/yon_paylas.py) and
# their defaults there: the ground truth preset does the same with these values (spec §22 item 3)
SIM_YON_PAYLAS_ARGUMANLARI = {
    "--gecikme": ("gecikme_ms", float, 0.0),  # [ms] every message held back that long
    "--kare-araligi": ("her", int, 1),  # one message of every N frames
    "--her": ("her", int, 1),  # its name before 23.12.2026, in the cards of then
    "--gorunen": ("gorunen_esigi", float, 0.5),  # "target" when this share of the person is seen
}


def _sim_yon_paylas_argumanlari(argumanlar: Any) -> dict[str, Any]:
    """--gecikme, --kare-araligi and --gorunen of sim_yon_paylas' arguments in the card (`--x v` or
    `--x=v`, the last one counts, as argparse); sim_yon_paylas' defaults for the others."""
    degerler = {
        anahtar: varsayilan for anahtar, _, varsayilan in SIM_YON_PAYLAS_ARGUMANLARI.values()
    }
    liste = [str(a) for a in argumanlar] if isinstance(argumanlar, list) else []
    for i, arguman in enumerate(liste):
        bayrak, esit, deger = arguman.partition("=")
        if bayrak not in SIM_YON_PAYLAS_ARGUMANLARI or (not esit and i + 1 >= len(liste)):
            continue
        anahtar, tur, _ = SIM_YON_PAYLAS_ARGUMANLARI[bayrak]
        try:
            degerler[anahtar] = tur(deger if esit else liste[i + 1])
        except ValueError:
            pass  # sim_yon_paylas itself would have refused it: its default ran
    return degerler


def denemenin_preseti(deneme: Deneme, taban: str | None = None) -> tuple[dict[str, Any], str, str]:
    """(the recipe, its name, why) the playback opens with: the base preset given, else the
    trial's (spec §22's order)."""
    tarif, ad, neden, _ = _denemenin_preseti(deneme, taban)
    return tarif, ad, neden


def _denemenin_preseti(
    deneme: Deneme, taban: str | None
) -> tuple[dict[str, Any], str, str, str | None]:
    """denemenin_preseti and the preset's file (None: the preset is made from the card)."""
    if taban is not None:
        tarif = _git_tarifi(taban)
        if tarif is None:
            raise TarifError(
                f"taban preset {taban!r} yok: git'teki bir preset adı "
                f"({', '.join(tarif_listesi())}) ya da bir YAML yolu"
            )
        return tarif, _bugunku_ad(taban), f"verilen taban: {taban}", str(tarif_bul(taban))
    kart = deneme.kart
    ad = _al(kart, "bloklar", "vision_zinciri", "tarif")
    if isinstance(ad, str) and ad:
        tarif = _git_tarifi(ad)
        if tarif is not None:
            return tarif, _bugunku_ad(ad), f"kartın preset'i: {ad}", str(tarif_bul(ad))
    yuvalardan = _yuvalardan(kart)
    if yuvalardan is not None:
        temel = dict(_git_tarifi("ground_truth") or {})
        temel.update(yuvalardan[0])
        return temel, "kayittaki", yuvalardan[1], None
    tarif = dict(_git_tarifi("ground_truth") or {})
    yon_kaynagi = _al(kart, "bloklar", "yon_kaynagi") or {}
    if isinstance(yon_kaynagi, dict) and yon_kaynagi.get("ad") == "sim_yon_paylas":
        arg = _sim_yon_paylas_argumanlari(yon_kaynagi.get("argumanlar"))
        bozucu = {"gecikme_ms": arg["gecikme_ms"], "her": arg["her"]}
        algilayici = {**(tarif.get("algilayici") or {}), "gorunen_esigi": arg["gorunen_esigi"]}
        farklar = []  # from git's ground_truth.yaml (then the preset is no file as it is)
        if bozucu != tarif.get("bozucu"):
            farklar.append(f"gecikme {arg['gecikme_ms']:g} ms, her {arg['her']}")
        if algilayici != tarif.get("algilayici"):
            farklar.append(f"görünen kısım eşiği {arg['gorunen_esigi']:g}".replace(".", ","))
        tarif["bozucu"], tarif["algilayici"] = bozucu, algilayici
        neden = "kartta Vision zinciri yok; yön kaynağı sim_yon_paylas → ground truth preset'i"
        if farklar:
            neden += f", sim_yon_paylas'ın argümanlarıyla: {'; '.join(farklar)}"
        return tarif, "ground_truth", neden, None if farklar else str(tarif_bul("ground_truth"))
    yol = str(tarif_bul("ground_truth"))
    neden = "kartta Vision zinciri de yön kaynağı da yok → ground truth preset'i"
    return tarif, "ground_truth", neden, yol


def secenek_coz(slot: str, deger: Any) -> dict[str, Any]:
    """An option of a slot (spec §22): a git preset's name (that preset's section of the slot), a
    built-in kind of the slot, a file (.py / .onnx / .pt), "kapali" for the disturber, or a
    section already (a dict). Raises TarifError (Turkish)."""
    if slot not in DEGISEBILEN:
        raise TarifError(f"{slot!r} değiştirilemez; değişebilen slotlar: {', '.join(DEGISEBILEN)}")
    if isinstance(deger, str) and deger.startswith("{"):  # a section as JSON (a request's dict)
        try:
            deger = json.loads(deger)
        except ValueError as hata:
            raise TarifError(f"{slot} için seçenek geçerli JSON değil: {hata}") from hata
    if isinstance(deger, dict):
        return {**deger, "tur": yeni_tur(slot, deger["tur"])} if "tur" in deger else dict(deger)
    deger = yeni_tur(slot, deger)
    if not isinstance(deger, str) or not deger:
        raise TarifError(f"{slot} için seçenek bir ad ya da dosya olmalı, verilen: {deger!r}")
    if slot == "bozucu":
        if deger == "kapali":
            return {"gecikme_ms": 0, "her": 1}
    elif deger in TURLER[slot] and deger != "dosya":
        return {"tur": deger}
    else:
        uzanti = Path(deger).suffix
        dosya_turu = {".py": ("dosya", "yol"), ".onnx": ("opencv_onnx", "model")}
        dosya_turu[".pt"] = ("ultralytics_pt", "model")
        if uzanti in dosya_turu:
            tur, anahtar = dosya_turu[uzanti]
            if slot != "algilayici" and tur != "dosya":
                raise TarifError(f"{deger}: model dosyası yalnız algılayıcıya takılır")
            yol = Path(deger).expanduser()
            if not yol.is_file():
                raise TarifError(f"{deger} dosyası yok")
            return {"tur": tur, anahtar: str(yol.resolve())}
    tarif = _git_tarifi(deger)
    if tarif is None:
        yerlesik = [t for t in TURLER.get(slot, {}) if t != "dosya"]
        secenekler = ", ".join([*yerlesik, "kapali"] if slot == "bozucu" else yerlesik)
        raise TarifError(
            f"{slot} için {deger!r} bilinmiyor: bir preset adı ({', '.join(tarif_listesi())}), "
            f"{secenekler + ', ' if secenekler else ''}ya da bir dosya"
        )
    if slot == "bozucu":
        return dict(tarif.get("bozucu") or {"gecikme_ms": 0, "her": 1})
    if slot not in tarif:
        raise TarifError(f"'{deger}' preset'inde {slot} bölümü yok")
    return dict(tarif[slot])


def oynatma_ayari(
    klasor: str | Path,
    hiz: str = "gercek",
    degisiklikler: dict[str, Any] | None = None,
    bitince: str = "bekle",
    duraklat: bool = False,
    kayit: str | None = None,
    profil: str | None = None,
    taban: str | None = None,
) -> dict[str, Any]:
    """The settings of a playback of a trial folder: the trial's preset or the base preset given
    (spec §22), the camera slot "kayittan", only the given slots changed (no other slot changes by
    itself), always the shadow, MAVLink never opened, the status only to the first address.
    Raises TarifError / DenemeError (Turkish)."""
    from vision.zincir.kayit import varsayilan_klasor
    from vision.zincir.tarif import KomutSatiri, ayar_kur_veriden, veri_denetle

    deneme = deneme_oku(klasor)
    tarif, preset, neden, preset_yolu = _denemenin_preseti(deneme, taban)
    tarif = dict(tarif)
    notlar = []
    if tarif.get("kip") == "etkin":
        notlar.append("preset'in active mode'u yok sayıldı: kayıttan oynatmada PX4'e gönderilmez")
    degisen = {}
    for slot, deger in (degisiklikler or {}).items():
        tarif[slot] = secenek_coz(slot, deger)
        degisen[slot] = deger if isinstance(deger, str) else "verilen bölüm"
    tarif["kip"] = "golge"
    tarif["profil"] = profil or tarif.get("profil") or "sim"
    tarif["kare_kaynagi"] = {
        "tur": "kayittan",
        "klasor": str(deneme.klasor),
        "hiz": hiz,
        "bitince": bitince,
        "duraklat": duraklat,
    }
    tarif["ad"] = preset
    tarif.pop("aciklama", None)
    kaynak = deneme.klasor / KART
    ayar = ayar_kur_veriden(veri_denetle(tarif, kaynak), kaynak, KomutSatiri(profil=profil))
    gercek_isteyen = [
        slot
        for slot, tur in (("algilayici", "kusursuz_kutu"), ("pikselden_yon", "sim_gercek_yon"))
        if ayar[slot]["tur"] == tur
    ]
    if deneme.gercek_yolu is None and gercek_isteyen:
        raise DenemeError(
            f"denemede {GERCEK} yok: {', '.join(gercek_isteyen)} ground truth ister; "
            "--slot ile başka bir seçenek seç"
        )
    kamera_notu = _kaydin_kamerasi(ayar, deneme)
    if kamera_notu is not None:
        notlar.append(kamera_notu)
    ayar["mavlink"]["golgede_dinle"] = False  # a playback never opens MAVLink
    ayar["durum"]["adresler"] = ayar["durum"]["adresler"][:1]  # the interface only (spec §22)
    if kayit:
        ayar["kayit"]["klasor"] = str(Path(kayit).expanduser().resolve())
    else:
        ayar["kayit"]["klasor"] = str(
            varsayilan_klasor(ayar["kayit"]["kok"], f"kayittan_{deneme.ad}")
        )
    ayar["oynatma"] = {
        "deneme": str(deneme.klasor),
        "preset": preset,
        "preset_kaynagi": neden,
        "preset_yolu": preset_yolu,  # its file (None: made from the card); spec §29
        # the file the preset was made on (its other top keys go into Farklı kaydet, r3 D2): the
        # preset's file, else git's ground_truth.yaml (the card's slots, sim_yon_paylas' arguments)
        "taban_yolu": preset_yolu or str(tarif_bul("ground_truth")),
        "degisen": degisen,
        "notlar": notlar,
        "hazirlandi": datetime.datetime.now().isoformat(timespec="seconds"),
    }
    return ayar


def _kaydin_kamerasi(ayar: dict[str, Any], deneme: Deneme) -> str | None:
    """The camera profile of the record's camera (its card), from the profile's cameras
    (kamera_profilleri): a record of before 05.12 is 2304x1296, a new one 1920x1080 unless the sim
    was opened with KAMERA_BOYUTU. Its directions and metrics are then those of its own camera.
    Returns the note of the playback when the profile is not the default one (None otherwise; a
    record of an unknown camera keeps the default, and the chain says FARKLI)."""
    from vision.zincir.bloklar import kamera_profili_sec

    k = deneme.kamera
    if k is None:
        return None
    bilgi = (int(k["genislik"]), int(k["yukseklik"]), k["fx"], k["fy"], k["cx"], k["cy"])
    yol = kamera_profili_sec(ayar.get("kamera_profilleri") or [], bilgi)
    if yol is None or yol == ayar["kamera_profili"]:
        return None
    ayar["kamera_profili"] = yol
    return f"kaydın kamerası {bilgi[0]}×{bilgi[1]}: kamera profili {Path(yol).name}"


def gercek_kur(ayar: dict[str, Any]) -> KayitGercek | None:
    """The ground truth of the trial of a playback's settings (None without gercek_degerler.csv)."""
    yol = Path(ayar["kare_kaynagi"]["klasor"]) / GERCEK
    return KayitGercek(yol) if yol.is_file() else None
