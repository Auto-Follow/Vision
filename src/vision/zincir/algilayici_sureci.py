"""The detector blocks that need pixels run in a process of their own (kararlar K2; spec
requirement 9): the frame goes to it through shared memory (one slot, one copy), it answers with
the boxes. The main loop never runs a model or a user's detector file itself.

    in the child  nice +5 (below Gazebo and PX4 when the CPU is short), SIGINT and SIGTERM ignored
                  (Ctrl+C reaches every process of the terminal: the main process decides when this
                  one stops), the frame read-only, a warm-up on a grey frame before it is "ready"
    in the main   a time limit to start (baslama_s), one frame at a time (the newest: the source
                  drops the older ones), a time limit per frame; a dead child is a failed frame
                  (the 1 s rule of the loop then stops the sending)

The kinds of detector are built in kur(): "dosya" (a user's algila(resim) file, m12) and the
model kinds of m08: "opencv_onnx" (OpenCV DNN + ONNX, the default) and "ultralytics_pt" (Ultralytics
+ .pt, optional: imported only when chosen). A model kind decodes at the lowest threshold and the
main side keeps the boxes at or above its live threshold (guven; yolo_cikti explains why that is
the same as decoding at it): the threshold changes without touching the process.
"""

import multiprocessing as mp
import os
import signal
import time
from multiprocessing.connection import Connection
from multiprocessing.shared_memory import SharedMemory
from typing import Any

import numpy as np

from vision.algilama import ModelError
from vision.zincir.blok_dosyasi import (
    BlokError,
    ayarlari_kur,
    ayarli_cagri,
    baslik_oku,
    hata_metni,
    islev_al,
)
from vision.zincir.sozlesmeler import Kare, blok_adi, sha256_dosya

EN_BUYUK_KARE = 3840 * 2160 * 3  # [bytes] the shared frame slot
KARE_SURESI_S = 5.0  # [s, wall] an answer of the child for one frame at most this late


MODEL_TURLERI = ("opencv_onnx", "ultralytics_pt")
VARSAYILAN_GUVEN = 0.25  # Ultralytics' and the old sim's default


class AlgilayiciError(RuntimeError):
    """The detector process cannot start or has ended; Turkish message. siniflar (the
    classes to choose from when the class of a model is not clear), else None."""

    def __init__(self, mesaj: str, siniflar: list[str] | int | None = None) -> None:
        super().__init__(mesaj)
        self.siniflar = siniflar


class _DosyaAlgilayici:
    """A user's detector file in the child: algila(resim) with an RGB, read-only frame."""

    def __init__(self, ayar: dict[str, Any]) -> None:
        self._algila: Any = islev_al(ayar["yol"], "algilayici")
        self.ad = blok_adi(ayar["yol"])
        self.baslik = baslik_oku(ayar["yol"])
        self.ayarlar = ayarlari_kur(self.baslik, ayar.get("ayarlar"), ayar["yol"])

    def algila(self, resim: np.ndarray) -> list:
        kutular = self._algila(resim, **ayarli_cagri(self.baslik, self.ayarlar))
        return [tuple(float(x) for x in k) for k in kutular]


def _onnx(ayar: dict[str, Any]) -> Any:
    from vision.algilama.onnx_opencv import OnnxAlgilayici

    return OnnxAlgilayici(ayar)


def _pt(ayar: dict[str, Any]) -> Any:
    from vision.algilama.ultralytics_pt import UltralyticsAlgilayici  # torch only when chosen

    return UltralyticsAlgilayici(ayar)


TURLER = {"dosya": _DosyaAlgilayici, "opencv_onnx": _onnx, "ultralytics_pt": _pt}


def kur(ayar: dict[str, Any]) -> Any:
    """The detector of a kind (in the child process)."""
    return TURLER[ayar["tur"]](ayar)


def _cocuk(baglanti: Connection, bellek_adi: str, ayar: dict[str, Any], deneme: tuple) -> None:
    """The loop of the detector process."""
    dosya = ayar.get("yol") if ayar.get("tur") == "dosya" else None  # a user's file: its line
    os.nice(int(ayar.get("nice", 5)))
    signal.signal(signal.SIGINT, signal.SIG_IGN)
    signal.signal(signal.SIGTERM, signal.SIG_IGN)
    try:
        algilayici = kur(ayar)
        gri = np.full((*deneme, 3), 114, np.uint8)
        gri.flags.writeable = False
        t0 = time.perf_counter()
        algilayici.algila(gri)  # the first call is slow (m08 spec): not on a real frame
        ilk_ms = (time.perf_counter() - t0) * 1000
    except ModelError as hata:  # a model that cannot be used: its Turkish reason as it is
        baglanti.send(("hata_baslangic", str(hata), hata.siniflar))
        return
    except BaseException as hata:  # the reason goes back to the main process
        baglanti.send(("hata_baslangic", hata_metni(hata, dosya)))
        return
    bellek = SharedMemory(name=bellek_adi)
    kart = algilayici.kart() if hasattr(algilayici, "kart") else None  # m08: the model card
    baglanti.send(("hazir", algilayici.ad, ilk_ms, kart))
    try:
        while True:
            istek = baglanti.recv()
            if istek is None:
                break
            _, no, y, g, *ek = istek
            if ek and ek[0] is not None and hasattr(algilayici, "ayarlar"):
                algilayici.ayarlar = ek[0]  # a block file's AYARLAR, live (spec §14)
            kare = np.ndarray((y, g, 3), np.uint8, buffer=bellek.buf)
            kare.flags.writeable = False
            t0 = time.perf_counter()
            try:
                kutular = algilayici.algila(kare)
                baglanti.send(("sonuc", no, kutular, (time.perf_counter() - t0) * 1000))
            except Exception as hata:  # one bad frame is "no boxes", not the end
                neden = hata_metni(hata, dosya)
                baglanti.send(("hata", no, neden, (time.perf_counter() - t0) * 1000))
            del kare
    except (EOFError, OSError):
        pass
    finally:
        bellek.close()


class SurecAlgilayici:
    """The main process's side of a detector process (dongu.Zincir sees an ordinary detector)."""

    kare_gerekli = True

    def __init__(self, ayar: dict[str, Any], deneme_boyutu: tuple[int, int]) -> None:
        """ayar: the recipe's algilayici section; deneme_boyutu (H, W) [px]: the grey warm-up
        frame. Raises AlgilayiciError when the child does not get ready within baslama_s, and
        ValueError (Turkish) for a user's file whose header or the preset's AYARLAR values cannot be
        used (before any process starts)."""
        self.tur = ayar.get("tur")
        self.dosya = ayar.get("yol") or ayar.get("model")
        # a user's file: its header lines (read without running it) and its settings now (the
        # preset's AYARLAR values over the file's defaults, spec §30)
        self.baslik = baslik_oku(self.dosya) if self.tur == "dosya" else None
        self.ayarlar = ayarlari_kur(self.baslik, ayar.get("ayarlar"), self.dosya or "")
        self._bellek = SharedMemory(create=True, size=EN_BUYUK_KARE)
        baglam = mp.get_context("spawn")
        self._uc, cocuk_ucu = baglam.Pipe()
        self.surec = baglam.Process(
            target=_cocuk, args=(cocuk_ucu, self._bellek.name, dict(ayar), tuple(deneme_boyutu))
        )
        self.surec.daemon = True
        self.surec.start()
        cocuk_ucu.close()
        self.son_ms = 0.0
        self._bekleyen: int | None = None  # the frame the child is working on
        sure = float(ayar.get("baslama_s", 20.0))
        try:
            if not self._uc.poll(sure):
                raise AlgilayiciError(f"algılayıcı {sure:g} sn içinde başlamadı")
            cevap = self._uc.recv()
        except (EOFError, OSError):
            cevap = ("hata_baslangic", f"süreç çöktü (çıkış kodu {self.surec.exitcode})")
        except AlgilayiciError:
            self.kapat()
            raise
        if cevap[0] != "hazir":
            self.kapat()
            siniflar = cevap[2] if len(cevap) > 2 else None
            raise AlgilayiciError(f"algılayıcı başlamadı: {cevap[1]}", siniflar)
        self.ad, self.ilk_ms = cevap[1], cevap[2]
        # the model card of a model kind (classes, person class, input; m08 requirement 9)
        self.kart: dict[str, Any] | None = cevap[3] if len(cevap) > 3 else None
        self.ayar = dict(ayar)
        # the live threshold of a model kind (a user's file gives its own boxes: no threshold)
        self.guven: float | None = (
            float(ayar.get("guven") or VARSAYILAN_GUVEN) if self.tur in MODEL_TURLERI else None
        )
        # the full sha256 of a model or a user's file, once (the status, the events and the
        # preset's state carry it; spec §30)
        self.sha256 = sha256_dosya(self.dosya) if self.dosya else None

    def algila(self, kare: Kare) -> list:
        """The boxes of the frame from the child (checked by the loop). Raises AlgilayiciError when
        the child has ended or does not answer in time, BlokError for its error of this frame."""
        if kare.resim is None:
            raise AlgilayiciError("algılayıcı resim istiyor, kare resimsiz geldi")
        if not self.surec.is_alive():
            raise AlgilayiciError(f"algılayıcı süreci kapandı (çıkış kodu {self.surec.exitcode})")
        y, g = kare.resim.shape[:2]
        if y * g * 3 > EN_BUYUK_KARE:
            raise AlgilayiciError(f"kare paylaşılan bellekten büyük: {g}×{y}")
        bitis = time.monotonic() + KARE_SURESI_S
        if self._bekleyen is not None:
            self._cevap_bekle(bitis)  # an earlier frame's answer, too late: not this frame's boxes
        np.ndarray((y, g, 3), np.uint8, buffer=self._bellek.buf)[:] = kare.resim
        ayarlar = dict(self.ayarlar) if self.ayarlar else None
        try:
            self._uc.send(("kare", kare.kare_no, y, g, ayarlar))
        except OSError as hata:
            raise AlgilayiciError(self._kapandi_metni()) from hata
        self._bekleyen = kare.kare_no
        cevap = self._cevap_bekle(bitis)
        self.son_ms = cevap[3]
        if cevap[0] == "hata":
            raise BlokError(cevap[2])
        if self.guven is None:
            return cevap[2]
        return [k for k in cevap[2] if k[4] >= self.guven]

    def _cevap_bekle(self, bitis: float) -> tuple:
        """The child's answer to the frame it has, until bitis (time.monotonic())."""
        try:
            if not self._uc.poll(max(0.0, bitis - time.monotonic())):
                raise AlgilayiciError(f"algılayıcı {KARE_SURESI_S:g} sn içinde cevap vermedi")
            cevap = self._uc.recv()
        except (EOFError, OSError) as hata:
            raise AlgilayiciError(self._kapandi_metni()) from hata
        self._bekleyen = None
        return cevap

    def _kapandi_metni(self) -> str:
        return f"algılayıcı süreci kapandı (çıkış kodu {self.surec.exitcode})"

    def kapat(self) -> None:
        """Stops the child (5 s, then killed) and lets the shared memory go (once)."""
        if getattr(self, "_kapandi", False):
            return
        self._kapandi = True
        try:
            self._uc.send(None)
        except (OSError, ValueError):
            pass
        self.surec.join(5.0)
        if self.surec.is_alive():
            self.surec.kill()
            self.surec.join(1.0)
        self._uc.close()
        try:
            self._bellek.close()
            self._bellek.unlink()
        except FileNotFoundError:
            pass
