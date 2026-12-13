"""The disturber of the Vision chain (trials only; the pi profile does not allow it): sim-yon's
--gecikme and --her. gecikme_ms holds every message back that long on the source's clock (its age
then includes the delay); her N passes one of every N decisions that would send something.
"""

import collections
from typing import Any

GECIKME_ARALIGI = (0.0, 1000.0)  # [ms]
HER_ARALIGI = (1, 30)


def bozucu_denetle(gecikme_ms: Any = None, her: Any = None) -> None:
    """ValueError with a Turkish reason for a value out of range (the live setting, vision_ayar)."""
    if gecikme_ms is not None:
        if isinstance(gecikme_ms, bool) or not isinstance(gecikme_ms, (int, float)):
            raise ValueError("gecikme bir sayı olmalı [ms]")
        if not GECIKME_ARALIGI[0] <= gecikme_ms <= GECIKME_ARALIGI[1]:
            raise ValueError("gecikme 0 ile 1000 ms arasında olmalı")
    if her is not None:
        if isinstance(her, bool) or not isinstance(her, int):
            raise ValueError("her bir tam sayı olmalı")
        if not HER_ARALIGI[0] <= her <= HER_ARALIGI[1]:
            raise ValueError("her 1 ile 30 arasında olmalı")


class Bozucu:
    """A queue of messages ordered by when they are due [s, the source's clock]."""

    def __init__(self, gecikme_ms: float = 0.0, her: int = 1) -> None:
        bozucu_denetle(gecikme_ms, her)
        self.gecikme_ms = float(gecikme_ms)
        self.her = int(her)
        self._kuyruk: collections.deque[tuple[float, Any]] = collections.deque()
        self._sayac = 0
        self.son: Any = None  # the last message let out (its card's output, blok_io)

    @property
    def bekleyen(self) -> int:
        """Messages waiting for their time."""
        return len(self._kuyruk)

    def ayarla(self, gecikme_ms: float | None = None, her: int | None = None) -> None:
        """A live change: from the next decision on. ValueError (Turkish) out of range."""
        bozucu_denetle(gecikme_ms, her)
        if gecikme_ms is not None:
            self.gecikme_ms = float(gecikme_ms)
        if her is not None:
            self.her = int(her)

    def ekle(self, t_cekim: float, mesaj: Any) -> bool:
        """A decision that would send: queued (True) or left out by her N (False)."""
        self._sayac += 1
        if self._sayac % self.her != 0:
            return False
        self._kuyruk.append((t_cekim + self.gecikme_ms / 1000.0, mesaj))
        return True

    def hazir(self, simdi: float | None) -> list[Any]:
        """The messages due by simdi, oldest first (none while the clock is not known)."""
        cikanlar = []
        while self._kuyruk and simdi is not None and self._kuyruk[0][0] <= simdi:
            cikanlar.append(self._kuyruk.popleft()[1])
        if cikanlar:
            self.son = cikanlar[-1]
        if self._kuyruk and simdi is not None and simdi < self._kuyruk[-1][0] - 60.0:
            self._kuyruk.clear()  # the clock went back by a lot: the simulation was started again
        return cikanlar

    def zamanlar(self) -> list[float]:
        """When the waiting messages are due [s, the source's clock], in order."""
        return sorted({t for t, _ in self._kuyruk})

    def bosalt(self) -> list[Any]:
        """Takes every waiting message out (when the kip changes: they are not sent)."""
        cikanlar = [m for _, m in self._kuyruk]
        self._kuyruk.clear()
        return cikanlar
