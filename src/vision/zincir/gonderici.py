"""The AF_LOS sender of the Vision chain: the message the AUTO FOLLOW mode (m15) reads, in
the form of sim-yon (Autopilot tez/sim/yon_paylas.py), with the checks before sending (two-sided
validation, standard validation.md).

The message (assumption, H12: to be settled in m05; to be updated when m03/m05 are written):
MAVLink 2 DEBUG_FLOAT_ARRAY, name "AF_LOS", array_id 0; data[0..2] body FRD unit direction,
data[3] age [ms] = moment of sending - t_cekim (on the source's clock), data[4] counter 1, 2, 3 ...,
data[5] 1 target / 0 no target, the other 52 numbers 0; time_usec = t_cekim [us]; source system 1,
component 191 (onboard computer). The chain sends no HEARTBEAT of its own (as sim-yon).

The message format lives only in tthe module, so that m05 changes only this file.
"""

import logging
import math
import os
import socket
import time
from collections.abc import Callable
from typing import Any

from vision.zincir.sozlesmeler import YON_TOLERANSI, Yon

_log = logging.getLogger(__name__)

AD = b"AF_LOS"
DIZI_BOYU = 58  # numbers in a DEBUG_FLOAT_ARRAY; the follow mode reads the first six
SISTEM, BILESEN = 1, 191  # the Pi is a part of the drone: PX4's system number, "onboard computer"
KALP_ATISI_ESKI_S = 2.0  # [s, wall] a heartbeat older than this: "PX4 not connected"
YENIDEN_ACMA_S = (0.5, 1.0, 2.0, 4.0, 8.0)  # [s] waits between attempts to open a lost link again
MAV_TYPE_GCS = 6
MAV_MODE_FLAG_SAFETY_ARMED = 128


class GonderimError(ValueError):
    """A message not sent: tur is "eski" (too old) or "denetim" (failed check); Turkish reason."""

    def __init__(self, tur: str, neden: str) -> None:
        super().__init__(neden)
        self.tur = tur


class BaglantiError(RuntimeError):
    """The MAVLink link cannot be opened; Turkish message."""


def mavutil_al() -> Any:
    """pymavlink's mavutil with MAVLink 2 (data[] of DEBUG_FLOAT_ARRAY exists only in MAVLink 2):
    the environment variable is read when the dialect is set."""
    os.environ["MAVLINK20"] = "1"
    from pymavlink import mavutil

    if mavutil.mavlink.WIRE_PROTOCOL_VERSION != "2.0":
        mavutil.set_dialect(mavutil.current_dialect)
    return mavutil


def af_los_verisi(yon: Yon, yas_ms: float, seq: int, hedef: bool) -> list[float]:
    """data[] of AF_LOS: direction, age [ms], counter, target 1/0, then zeros."""
    return [*yon, yas_ms, float(seq), 1.0 if hedef else 0.0] + [0.0] * (DIZI_BOYU - 6)


def gonderim_denetle(
    yon: Yon, yas_ms: float, t_cekim: float, son_t: float | None, en_eski_s: float
) -> None:
    """The checks before sending (in the order of the follow mode's check_input): finite, unit
    length, a newer frame than the last one sent, not older than en_eski_s. Raises GonderimError."""
    if not all(math.isfinite(c) for c in (*yon, yas_ms, t_cekim)):
        raise GonderimError("denetim", f"sonlu olmayan değer: yön {yon}, gecikme {yas_ms}")
    if abs(math.sqrt(sum(c * c for c in yon)) - 1.0) >= YON_TOLERANSI:
        raise GonderimError("denetim", f"yönün uzunluğu 1 değil: {yon}")
    if son_t is not None and t_cekim <= son_t:
        raise GonderimError("denetim", f"aynı ya da daha eski kare (t = {t_cekim:.3f} sn)")
    if yas_ms > 1000.0 * en_eski_s:
        raise GonderimError("eski", f"gecikme {yas_ms:.0f} ms > {1000 * en_eski_s:.0f} ms")


class GolgeGonderici:
    """The shadow: every check of the real sender and the counter a message would have."""

    gercek = False

    def __init__(self, en_eski_s: float) -> None:
        self.en_eski_s = en_eski_s
        self.seq = 0
        self.son_t: float | None = None

    def gonder(self, t_cekim: float, yon: Yon, hedef: bool, yas_ms: float) -> int:
        """The counter of the message; raises GonderimError when a check fails."""
        gonderim_denetle(yon, yas_ms, t_cekim, self.son_t, self.en_eski_s)
        seq = self.seq + 1
        self._yolla(t_cekim, yon, hedef, yas_ms, seq)  # a failure uses up no counter
        self.seq, self.son_t = seq, t_cekim
        return seq

    def _yolla(self, t_cekim: float, yon: Yon, hedef: bool, yas_ms: float, seq: int) -> None:
        pass


def udp_kapisi_bos_mu(baglanti: str) -> bool:
    """For "udpin:host:port": whether the port can be bound (without SO_REUSEADDR, so that a sender
    like sim-yon that holds it, even with SO_REUSEADDR, makes this fail). Other links: True."""
    if not baglanti.startswith("udpin:"):
        return True
    _, makine, kapi = baglanti.split(":")
    deneme = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        deneme.bind((makine, int(kapi)))
    except OSError:
        return False
    finally:
        deneme.close()
    return True


class MavlinkGonderici(GolgeGonderici):
    """AF_LOS to PX4 over MAVLink (sim: UDP 14540; Pi: the serial line to TELEM2, assumption m04).
    oku() is called often: it reads PX4's messages (its heartbeat tells where to send over UDP, the
    armed state and that PX4 is there). A lost link is opened again with growing waits; the program
    never stops for it."""

    gercek = True

    def __init__(
        self,
        baglanti: str,
        baud: int,
        en_eski_s: float,
        baglanti_kur: Callable[..., Any] | None = None,
        saat: Callable[[], float] = time.monotonic,
    ) -> None:
        super().__init__(en_eski_s)
        self.baglanti, self.baud = baglanti, baud
        self._kur = baglanti_kur
        self._saat = saat
        self._link: Any = None
        self.son_kalp_atisi: float | None = None  # [s, wall]
        self.armed: bool | None = None
        self.gonderilen = 0
        self.kopma = 0
        self._deneme = 0
        self._sonraki_deneme = 0.0
        self.son_hata = ""

    def ac(self) -> None:
        """Opens the link; BaglantiError (Turkish) when the UDP port is taken or it cannot open."""
        if not udp_kapisi_bos_mu(self.baglanti):
            kapi = self.baglanti.rsplit(":", 1)[-1]
            raise BaglantiError(
                f"{kapi} kullanımda: sim_yon_paylas ya da başka bir gönderici çalışıyor; "
                "önce onu kapat"
            )
        try:
            self._ac()
        except (OSError, ValueError) as hata:
            raise BaglantiError(f"MAVLink bağlantısı açılamadı ({self.baglanti}): {hata}") from hata

    def _ac(self) -> None:
        kur = self._kur
        if kur is None:
            kur = mavutil_al().mavlink_connection
        self._link = kur(
            self.baglanti, baud=self.baud, source_system=SISTEM, source_component=BILESEN
        )

    @property
    def px4_bagli(self) -> bool:
        """A heartbeat of PX4 within KALP_ATISI_ESKI_S."""
        return (
            self.son_kalp_atisi is not None
            and self._saat() - self.son_kalp_atisi < KALP_ATISI_ESKI_S
        )

    def oku(self) -> None:
        """Reads what PX4 sent (never blocks); a lost link is opened again later."""
        if self._link is None:
            self._yeniden_ac()
            return
        try:
            while True:
                mesaj = self._link.recv_match(blocking=False)
                if mesaj is None:
                    break
                self._mesaj(mesaj)
        except (OSError, ValueError) as hata:
            self._koptu(hata)

    def _mesaj(self, mesaj: Any) -> None:
        if mesaj.get_type() != "HEARTBEAT" or mesaj.type == MAV_TYPE_GCS:
            return
        if mesaj.get_srcComponent() != 1:  # the autopilot's heartbeat only
            return
        self.son_kalp_atisi = self._saat()
        self.armed = bool(mesaj.base_mode & MAV_MODE_FLAG_SAFETY_ARMED)

    def _koptu(self, hata: Exception) -> None:
        self.kopma += 1
        self.son_hata = f"{type(hata).__name__}: {hata}"
        _log.warning("MAVLink bağlantısı koptu (%s): yeniden açılacak", self.son_hata)
        try:
            self._link.close()
        except (OSError, ValueError, AttributeError):
            pass
        self._link = None
        self.armed = None
        self._deneme = 0
        self._sonraki_deneme = self._saat() + YENIDEN_ACMA_S[0]

    def _yeniden_ac(self) -> None:
        if self._saat() < self._sonraki_deneme:
            return
        try:
            self._ac()
            _log.warning("MAVLink bağlantısı yeniden açıldı (%s)", self.baglanti)
        except (OSError, ValueError) as hata:
            self.son_hata = f"{type(hata).__name__}: {hata}"
            self._deneme += 1
            bekle = YENIDEN_ACMA_S[min(self._deneme, len(YENIDEN_ACMA_S) - 1)]
            self._sonraki_deneme = self._saat() + bekle

    def _yolla(self, t_cekim: float, yon: Yon, hedef: bool, yas_ms: float, seq: int) -> None:
        if self._link is None:
            raise GonderimError("denetim", "MAVLink bağlantısı yok (yeniden açılıyor)")
        try:
            self._link.mav.debug_float_array_send(
                int(t_cekim * 1e6), AD, 0, af_los_verisi(yon, yas_ms, seq, hedef)
            )
        except (OSError, ValueError) as hata:
            self._koptu(hata)
            raise GonderimError("denetim", f"gönderilemedi: {hata}") from hata
        self.gonderilen += 1

    def kapat(self) -> None:
        if self._link is not None:
            try:
                self._link.close()
            except (OSError, ValueError):
                pass
            self._link = None
