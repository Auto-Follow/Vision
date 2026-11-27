"""The live setting channel of the Vision chain: UDP JSON requests on the profile's address
(default 127.0.0.1:5611), the answer to the address the request came from. The chain reads the
requests between frames (they apply at the frame boundary); the answer of a request whose result
comes later (the active kip: PX4's heartbeat) is sent when it is known.

    request  {"komut": "<ad>", ...} with an optional "no" that the answer carries back
    answer   {"tamam": bool, "mesaj": "<Turkish>", "ayarlar": {...}, "no": ...}

The requests (assumption, H15: settled in m20's spec; spec requirement 8): durum; ayar {ad, deger};
kip {kip}; blok {blok, yol}; kayit {klasor} (Ö1).
"""

import json
import logging
import socket
import time
from typing import Any

from vision.zincir.tarif import adres_coz

_log = logging.getLogger(__name__)

EN_BUYUK_ISTEK = 65507  # [bytes] one UDP datagram


class KomutError(RuntimeError):
    """The channel cannot be opened; Turkish message."""


class KomutKanali:
    """The chain's side: a bound, non-blocking UDP socket."""

    def __init__(self, adres: str) -> None:
        self.adres = adres_coz(adres)
        self._soket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            self._soket.bind(self.adres)
        except OSError as hata:
            self._soket.close()
            raise KomutError(
                f"ayar kanalı açılamadı ({adres}): {hata}; başka bir zincir çalışıyor olabilir"
            ) from hata
        self._soket.setblocking(False)

    def oku(self) -> list[tuple[dict[str, Any] | None, str, tuple[str, int]]]:
        """The requests that have come: (request or None, the reason it is not one, sender)."""
        istekler = []
        while True:
            try:
                veri, gonderen = self._soket.recvfrom(EN_BUYUK_ISTEK)
            except (BlockingIOError, InterruptedError):
                break
            except OSError as hata:
                _log.warning("ayar kanalı okunamadı: %s", hata)
                break
            try:
                istek = json.loads(veri.decode())
            except (UnicodeDecodeError, json.JSONDecodeError):
                istekler.append((None, "istek JSON değil", gonderen))
                continue
            if not isinstance(istek, dict) or not isinstance(istek.get("komut"), str):
                istekler.append((None, 'istek {"komut": "<ad>", ...} biçiminde olmalı', gonderen))
                continue
            istekler.append((istek, "", gonderen))
        return istekler

    def cevapla(self, gonderen: tuple[str, int], cevap: dict[str, Any]) -> None:
        try:
            self._soket.sendto(json.dumps(cevap, ensure_ascii=False).encode(), gonderen)
        except OSError as hata:
            _log.warning("cevap gönderilemedi (%s:%d): %s", *gonderen, hata)

    def kapat(self) -> None:
        self._soket.close()


def istek_gonder(adres: str, istek: dict[str, Any], sure_s: float) -> dict[str, Any] | None:
    """The other side (vision_ayar, the interface, tests): sends a request and waits sure_s for its
    answer; None without one."""
    hedef = adres_coz(adres)
    soket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        soket.bind((hedef[0], 0))
        soket.sendto(json.dumps(istek, ensure_ascii=False).encode(), hedef)
        bitis = time.monotonic() + sure_s
        while True:
            kalan = bitis - time.monotonic()
            if kalan <= 0:
                return None
            soket.settimeout(kalan)
            try:
                veri, _ = soket.recvfrom(EN_BUYUK_ISTEK)
            except TimeoutError:
                return None
            except ConnectionRefusedError:
                time.sleep(min(0.1, max(kalan, 0)))  # nobody there yet: wait out the time
                continue
            cevap = json.loads(veri.decode())
            if istek.get("no") is None or cevap.get("no") == istek.get("no"):
                return cevap
    finally:
        soket.close()
