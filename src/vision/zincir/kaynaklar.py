"""The frame sources of the Vision chain: the camera of the simulation (gz), the camera of the Pi
(picamera2) and a recorded video (OpenCV). Every source hands on only the newest frame (older ones
are dropped and counted), except a video with her_kare: true, which gives every frame in order
(to compare two detectors on the same frames, m08).

Every source has its own clock, the one its frame times are on (assumption; to be updated when
m03/m05 are written): gz the simulation's clock (/world/<dunya>/clock), picamera2 time.monotonic
(that SensorTimestamp is on the same clock is checked on the Pi, m23), a video its own time.

The blocking reads (camera, file) run in threads or in gz-transport's callbacks: they never stop
the main loop (companion standard). gz.transport13 and picamera2 are imported only here and only
when that source is chosen (neither is there in CI).
"""

import csv
import logging
import os
import queue
import threading
import time
from collections.abc import Callable, MutableMapping
from pathlib import Path
from typing import Any

import numpy as np

from vision.zincir.sozlesmeler import Kare

_log = logging.getLogger(__name__)

KameraBilgisi = tuple[int, int, float, float, float, float]  # W, H [px], fx, fy, cx, cy [px]
SAAT_BAKISI_S = 0.5  # [s] how often gz's clock topic is looked at (whether the world publishes it)


class KaynakError(RuntimeError):
    """A source that cannot be opened; the message is Turkish."""


# --- gz (simulation) ----------------------------------------------------------------------------

_gz_dugumu: Any = None

# gz-transport (ZeroMQ) keeps up to 1000 messages a connection by default, at the sender (SNDHWM)
# and at the receiver (RCVHWM). A 1920x1080 frame is 6.2 MB, so one subscriber that fell behind
# took 13 GiB in about a minute (ram_0612, 06.12). 50 messages: 1.7 s of the 30 Hz camera, at
# most ~310 MB a connection; further behind, the oldest frames are lost (the chain takes the newest
# anyway). gz-transport reads them when the first Node() of the process is made.
GZ_KUYRUK_SINIRI = 50  # [messages]
GZ_KUYRUK_DEGISKENLERI = ("GZ_TRANSPORT_SNDHWM", "GZ_TRANSPORT_RCVHWM")


def gz_kuyruklarini_sinirla(ortam: MutableMapping[str, str] = os.environ) -> None:
    """GZ_KUYRUK_SINIRI for each variable the user has not set (or set empty); a set value stays."""
    for ad in GZ_KUYRUK_DEGISKENLERI:
        if not ortam.get(ad):
            ortam[ad] = str(GZ_KUYRUK_SINIRI)


def gz_dugumu() -> Any:
    """The one gz-transport node of this process (the source, the clock and the perfect box)."""
    global _gz_dugumu
    if _gz_dugumu is None:
        gz_kuyruklarini_sinirla()
        from gz.transport13 import Node

        _gz_dugumu = Node()
    return _gz_dugumu


def gz_kullanildi() -> bool:
    """Whether a gz-transport node was made (the process then ends with os._exit: gz-transport's
    threads may still call back while Python shuts down)."""
    return _gz_dugumu is not None


class SimSaati:
    """The time of the simulation as Gazebo's clock last told it [s]. The topic is listened to only
    while the world publishes it (the rule of sim-yon, Adım 33): a listener before PX4 has started
    Gazebo makes PX4 take the world for running and wait for it in vain."""

    def __init__(self, dugum: Any, konu: str) -> None:
        from gz.msgs10.clock_pb2 import Clock

        self._dugum, self._konu, self._clock = dugum, konu, Clock
        self.t: float | None = None
        self._dinleniyor = False

    def _saat(self, mesaj: Any) -> None:
        self.t = mesaj.sim.sec + mesaj.sim.nsec * 1e-9

    def bak(self) -> None:
        """Starts or stops listening as the world opens or closes."""
        yayinlayan, _ = self._dugum.topic_info(self._konu)
        if yayinlayan and not self._dinleniyor:
            self._dinleniyor = bool(self._dugum.subscribe(self._clock, self._konu, self._saat))
        elif self._dinleniyor and not yayinlayan:
            self._dugum.unsubscribe(self._konu)
            self._dinleniyor = False
            self.t = None

    def kapat(self) -> None:
        if self._dinleniyor:
            self._dugum.unsubscribe(self._konu)
            self._dinleniyor = False


class GzKaynagi:
    """The camera of the drone in Gazebo: the raw image messages (subscribe_raw: not parsed in the
    callback), only the newest kept; parsed in the main loop, its pixels made an array only when
    the detector needs them. t_cekim is the stamp of the image (the simulation's clock)."""

    sim_saati = True  # the clock starts again when the simulation is started again

    def __init__(self, ayar: dict[str, Any]) -> None:
        adlar = {"dunya": ayar["dunya"], "dron": ayar["dron"]}
        self.goruntu_konusu = ayar["goruntu_konusu"].format(**adlar)
        self.bilgi_konusu = ayar["bilgi_konusu"].format(**adlar)
        self.saat_konusu = ayar["saat_konusu"].format(**adlar)
        self._kilit = threading.Lock()
        self._yeni = threading.Event()
        self._en_yeni: tuple[int, bytes, float] | None = None  # (number, raw message, wall time)
        self._son_no = 0
        self.gelen = 0
        self.atlanan = 0
        self.bicim_hatasi = 0
        self.kamera_bilgisi: KameraBilgisi | None = None
        self._saat: SimSaati | None = None
        self._son_bakis = -1e9

    def ac(self) -> None:
        from gz.msgs10.camera_info_pb2 import CameraInfo
        from gz.transport13 import SubscribeOptions

        dugum = gz_dugumu()
        if not dugum.subscribe_raw(
            self.goruntu_konusu, self._kare_geldi, "gz.msgs.Image", SubscribeOptions()
        ):
            raise KaynakError(f"Gazebo kamerasına abone olunamadı: {self.goruntu_konusu}")
        dugum.subscribe(CameraInfo, self.bilgi_konusu, self._bilgi_geldi)
        self._saat = SimSaati(dugum, self.saat_konusu)
        self.bak()

    def _kare_geldi(self, veri: bytes, _bilgi: Any) -> None:
        with self._kilit:
            self.gelen += 1
            self._en_yeni = (self.gelen, veri, time.monotonic())
        self._yeni.set()

    def _bilgi_geldi(self, mesaj: Any) -> None:
        """Every camera_info: a sim opened again with the other camera size (KAMERA_BOYUTU) while
        the chain runs tells it here, and the chain takes that camera's profile (dongu)."""
        k = mesaj.intrinsics.k
        self.kamera_bilgisi = (mesaj.width, mesaj.height, k[0], k[4], k[2], k[5])

    def al(self, bekle_s: float, resim_gerekli: bool) -> Kare | None:
        """The newest frame newer than the last one handed on, waiting at most bekle_s."""
        from gz.msgs10.image_pb2 import RGB_INT8, Image

        self._yeni.wait(bekle_s)
        with self._kilit:
            self._yeni.clear()
            en_yeni = self._en_yeni
        if en_yeni is None or en_yeni[0] <= self._son_no:
            return None
        no, ham, t_gelis = en_yeni
        atlanan = no - self._son_no - 1 if self._son_no else 0
        self._son_no = no
        self.atlanan += atlanan
        mesaj = Image.FromString(ham)
        if mesaj.pixel_format_type != RGB_INT8:
            self.bicim_hatasi += 1
            if self.bicim_hatasi == 1:
                _log.warning("beklenmeyen piksel biçimi %s: kare atlandı", mesaj.pixel_format_type)
            return None
        resim = None
        if resim_gerekli:
            resim = np.frombuffer(mesaj.data, np.uint8).reshape(mesaj.height, mesaj.width, 3)
        return Kare(
            t_cekim=mesaj.header.stamp.sec + mesaj.header.stamp.nsec * 1e-9,
            kare_no=no,
            genislik=mesaj.width,
            yukseklik=mesaj.height,
            resim=resim,
            atlanan=atlanan,
            t_duvar_gelis=t_gelis,
        )

    def simdi(self) -> float | None:
        """The simulation's clock now [s]; None until Gazebo has told it."""
        return None if self._saat is None else self._saat.t

    def bak(self) -> None:
        """Called by the main loop often: looks at the clock topic every SAAT_BAKISI_S."""
        if self._saat is not None and time.monotonic() - self._son_bakis >= SAAT_BAKISI_S:
            self._son_bakis = time.monotonic()
            self._saat.bak()

    def bitti(self) -> bool:
        return False

    def sayaclar(self) -> dict[str, int]:
        return {"gelen": self.gelen, "atlanan": self.atlanan, "bicim_hatasi": self.bicim_hatasi}

    def kapat(self) -> None:
        dugum = gz_dugumu()
        for konu in (self.goruntu_konusu, self.bilgi_konusu):
            dugum.unsubscribe(konu)
        if self._saat is not None:
            self._saat.kapat()


# --- picamera2 (Pi) ------------------------------------------------------------------------------


class Picamera2Kaynagi:
    """The camera of the Pi through picamera2 (apt package; not in CI): a thread takes the frames,
    only the newest is kept. NOT TRIED ON THE PI (m23): the order of the colours of "RGB888" in
    memory and the clock of SensorTimestamp are profile values / assumptions until then."""

    def __init__(self, ayar: dict[str, Any]) -> None:
        self.genislik, self.yukseklik = int(ayar["genislik"]), int(ayar["yukseklik"])
        self.kare_hizi = float(ayar["kare_hizi"])
        self.bgr = ayar["renk_sirasi"] == "BGR"
        self._kilit = threading.Lock()
        self._yeni = threading.Event()
        self._dur = threading.Event()
        self._en_yeni: Kare | None = None
        self._son_no = 0
        self.gelen = 0
        self.atlanan = 0
        self.okuma_hatasi = 0
        self.kamera_bilgisi: KameraBilgisi | None = None
        self._kamera: Any = None
        self._is: threading.Thread | None = None

    def ac(self) -> None:
        from picamera2 import Picamera2

        self._kamera = Picamera2()
        ayar = self._kamera.create_video_configuration(
            main={"size": (self.genislik, self.yukseklik), "format": "RGB888"},
            controls={"FrameRate": self.kare_hizi},
        )
        self._kamera.configure(ayar)
        self._kamera.start()
        self._is = threading.Thread(target=self._oku, name="picamera2", daemon=True)
        self._is.start()

    def _oku(self) -> None:
        while not self._dur.is_set():
            try:
                istek = self._kamera.capture_request()
                try:
                    dizi = istek.make_array("main")
                    ust_veri = istek.get_metadata()
                finally:
                    istek.release()
            except Exception:  # a failed read: counted, logged once, the loop goes on
                self.okuma_hatasi += 1
                if self.okuma_hatasi == 1:
                    _log.exception("Pi kamerasından kare okunamadı")
                time.sleep(0.05)
                continue
            resim = np.ascontiguousarray(dizi[:, :, ::-1] if self.bgr else dizi)
            resim.flags.writeable = False
            with self._kilit:
                self.gelen += 1
                self._en_yeni = Kare(
                    t_cekim=ust_veri["SensorTimestamp"] * 1e-9,  # [ns] -> [s]
                    kare_no=self.gelen,
                    genislik=resim.shape[1],
                    yukseklik=resim.shape[0],
                    resim=resim,
                    t_duvar_gelis=time.monotonic(),
                )
            self._yeni.set()

    def al(self, bekle_s: float, resim_gerekli: bool) -> Kare | None:
        """The newest frame newer than the last one handed on, waiting at most bekle_s."""
        self._yeni.wait(bekle_s)
        with self._kilit:
            self._yeni.clear()
            kare = self._en_yeni
        if kare is None or kare.kare_no <= self._son_no:
            return None
        atlanan = kare.kare_no - self._son_no - 1 if self._son_no else 0
        self._son_no = kare.kare_no
        self.atlanan += atlanan
        return Kare(
            t_cekim=kare.t_cekim,
            kare_no=kare.kare_no,
            genislik=kare.genislik,
            yukseklik=kare.yukseklik,
            resim=kare.resim,
            atlanan=atlanan,
            t_duvar_gelis=kare.t_duvar_gelis,
        )

    def simdi(self) -> float:
        return time.monotonic()

    def bak(self) -> None:
        pass

    def bitti(self) -> bool:
        return False

    def sayaclar(self) -> dict[str, int]:
        return {"gelen": self.gelen, "atlanan": self.atlanan, "okuma_hatasi": self.okuma_hatasi}

    def kapat(self) -> None:
        self._dur.set()
        if self._is is not None:
            self._is.join(2.0)
        if self._kamera is not None:
            self._kamera.stop()
            self._kamera.close()


# --- video (recorded) -------------------------------------------------------------------------


def _kare_zamanlari(video: Path) -> dict[int, tuple[float, bool]] | None:
    """kamera_kareler.csv next to the video (the format of step 4): number of the frame in the
    video -> (sim time of its picture [s], whether it repeats the frame before it)."""
    yol = video.parent / "kamera_kareler.csv"
    if not yol.is_file():
        return None
    zamanlar = {}
    with yol.open(newline="", encoding="utf-8") as f:
        for satir in csv.DictReader(f):
            zamanlar[int(satir["kare_no"])] = (float(satir["t_sim"]), satir.get("kopya") == "1")
    return zamanlar


class VideoKaynagi:
    """A recorded video: in real time (only the newest frame, as from a camera) or, with her_kare,
    every frame in order as fast as the detector takes them. Times from kamera_kareler.csv when it
    is next to the video, else number / frame rate; repeated frames (kopya = 1) are skipped."""

    def __init__(self, ayar: dict[str, Any]) -> None:
        self.dosya = Path(ayar["dosya"])
        self.her_kare = bool(ayar["her_kare"])
        self.kare_hizi: float | None = ayar.get("kare_hizi")
        self._kuyruk: queue.Queue[Kare | None] = queue.Queue(maxsize=1)
        self._kilit = threading.Lock()
        self._yeni = threading.Event()
        self._dur = threading.Event()
        self._son_bitti = threading.Event()
        self._en_yeni: Kare | None = None
        self._son_no = 0
        self.gelen = 0
        self.atlanan = 0
        self.kamera_bilgisi: KameraBilgisi | None = None
        self._saat_ref: tuple[float, float] | None = None  # (video time, wall time) of the clock
        self._is: threading.Thread | None = None

    def ac(self) -> None:
        import cv2

        okuyucu = cv2.VideoCapture(str(self.dosya))
        if not okuyucu.isOpened():
            raise KaynakError(f"video açılamadı: {self.dosya}")
        hiz = self.kare_hizi or okuyucu.get(cv2.CAP_PROP_FPS) or 30.0
        zamanlar = _kare_zamanlari(self.dosya)
        self._is = threading.Thread(
            target=self._oku, args=(okuyucu, float(hiz), zamanlar), name="video", daemon=True
        )
        self._is.start()

    def _oku(
        self, okuyucu: Any, hiz: float, zamanlar: dict[int, tuple[float, bool]] | None
    ) -> None:
        import cv2

        i, atlanan, t0, duvar0 = -1, 0, None, None
        try:
            while not self._dur.is_set():
                tamam, bgr = okuyucu.read()
                if not tamam:
                    break
                i += 1
                t, kopya = zamanlar.get(i, (i / hiz, False)) if zamanlar else (i / hiz, False)
                if kopya:
                    atlanan += 1
                    continue
                resim = cv2.cvtColor(bgr, cv2.COLOR_BGR2RGB)
                resim.flags.writeable = False
                kare = Kare(t, i + 1, resim.shape[1], resim.shape[0], resim, atlanan, 0.0)
                atlanan = 0
                if self.her_kare:
                    self._sirayla_ver(kare)
                    continue
                if t0 is None:
                    t0, duvar0 = t, time.monotonic()
                    self._saat_ref = (t0, duvar0)
                bekle = duvar0 + (t - t0) - time.monotonic()
                if bekle > 0 and self._dur.wait(bekle):
                    break
                with self._kilit:
                    self._en_yeni = kare
                self._yeni.set()
        finally:
            okuyucu.release()
            self._son_bitti.set()
            self._yeni.set()

    def _sirayla_ver(self, kare: Kare) -> None:
        while not self._dur.is_set():
            try:
                self._kuyruk.put(kare, timeout=0.1)
                return
            except queue.Full:
                continue

    def al(self, bekle_s: float, resim_gerekli: bool) -> Kare | None:
        """her_kare: the next frame in order; else the newest frame newer than the last one."""
        if self.her_kare:
            try:
                kare = self._kuyruk.get(timeout=bekle_s)
            except queue.Empty:
                return None
            self._saat_ref = (kare.t_cekim, time.monotonic())
        else:
            self._yeni.wait(bekle_s)
            with self._kilit:
                self._yeni.clear()
                kare = self._en_yeni
            if kare is None or kare.kare_no <= self._son_no:
                return None
            kare = Kare(
                kare.t_cekim,
                kare.kare_no,
                kare.genislik,
                kare.yukseklik,
                kare.resim,
                self._dusen(kare.kare_no),  # repeated and dropped frames
                0.0,
            )
        self._son_no = kare.kare_no
        self.gelen += 1
        self.atlanan += kare.atlanan
        return Kare(
            kare.t_cekim,
            kare.kare_no,
            kare.genislik,
            kare.yukseklik,
            kare.resim,
            kare.atlanan,
            time.monotonic(),
        )

    def _dusen(self, kare_no: int) -> int:
        """Frames of the video between the last one handed on and this one, in real time."""
        return max(0, kare_no - self._son_no - 1)

    def simdi(self) -> float | None:
        """The video's time now: it runs on from the last frame handed on (her_kare) or from the
        first frame (real time)."""
        if self._saat_ref is None:
            return None
        t, duvar = self._saat_ref
        return t + (time.monotonic() - duvar)

    def bak(self) -> None:
        pass

    def bitti(self) -> bool:
        """The whole video has been handed on."""
        if not self._son_bitti.is_set():
            return False
        return self._kuyruk.empty() if self.her_kare else self._son_no >= self._son_kare_no()

    def _son_kare_no(self) -> int:
        with self._kilit:
            return self._en_yeni.kare_no if self._en_yeni is not None else 0

    def sayaclar(self) -> dict[str, int]:
        return {"gelen": self.gelen, "atlanan": self.atlanan}

    def kapat(self) -> None:
        self._dur.set()
        if self._is is not None:
            self._is.join(2.0)


def _kayittan(ayar: dict[str, Any]) -> Any:
    """The playback of a trial folder (kayittan.py; spec §20)."""
    from vision.zincir.kayittan import KayittanKaynagi

    return KayittanKaynagi(ayar)


KAYNAKLAR: dict[str, Callable[[dict[str, Any]], Any]] = {
    "gz": GzKaynagi,
    "picamera2": Picamera2Kaynagi,
    "video": VideoKaynagi,
    "kayittan": _kayittan,
}


def kaynak_kur(ayar: dict[str, Any]) -> Any:
    """The frame source of the settings (a name -> class table: no simulation branch in code)."""
    return KAYNAKLAR[ayar["tur"]](ayar)
