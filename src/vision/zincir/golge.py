"""The shadow comparison of the Vision chain (Ö2, the main session's decision of 27.11) and K1's
warning: in the simulation, whatever the detector and the direction block are, the chain compares
its direction of every frame with m10's direction of the true box (the perfect box topic of m06)
of the same frame.

    golge_fark_deg     the angle between the two [deg]; None when this frame has no direction of
                       the chain, its true box did not come, or the true box is not all inside the
                       picture (a box cut at an edge has its middle moved: the angle would not be
                       an error of the blocks)
    golge_ortanca_deg  the median of the values of the last pencere_s [s, the source's clock];
                       None with fewer than en_az values
    golge_uyari        the median above uyari_deg (K1: 1 deg; the prototype caught a block that
    forgot the
                       tilt of the camera by 35 deg in the shadow)

With the perfect box detector and m10 the angle is 0 by construction; it measures the error of
another detector or of another direction block.
"""

import collections
import statistics

from vision.zincir.bloklar import GovdeDogrultusuYon, KutuDinleyici
from vision.zincir.dongu import sayi
from vision.zincir.sozlesmeler import Kare, Kutu, Yon, aci_deg


class GolgeKarsilastirma:
    """The angle of every frame, the median of a window, the warning."""

    def __init__(
        self,
        dinleyici: KutuDinleyici,
        m10: GovdeDogrultusuYon,
        uyari_deg: float,
        pencere_s: float,
        en_az: int,
        bekleme_s: float,
    ) -> None:
        self.dinleyici, self.m10 = dinleyici, m10
        self.uyari_deg, self.pencere_s, self.en_az = uyari_deg, pencere_s, en_az
        self.bekleme_s = bekleme_s
        self._degerler: collections.deque[tuple[float, float]] = collections.deque()
        self.son_fark: float | None = None
        self.ortanca: float | None = None
        self.uyari = False

    def sifirla(self) -> None:
        """Forgets the window (a jump in a playback, spec §20; a simulation started again): the
        warning was about the forgotten values, so it ends too."""
        self._degerler.clear()
        self.son_fark, self.ortanca = None, None
        self.uyari = False

    def fark(self, kare: Kare, yon: Yon | None) -> float | None:
        """The angle between the chain's direction of this frame and m10's of its true box [deg]."""
        self.son_fark = None
        if yon is None:
            return None
        veri = self.dinleyici.bekle(kare.t_cekim, self.bekleme_s)
        if veri is None or len(veri) < 5:  # 5 or 8 numbers (spec §16)
            return None
        u0, v0, u1, v1 = veri[:4]
        if not (0.0 <= u0 and 0.0 <= v0 and u1 <= kare.genislik and v1 <= kare.yukseklik):
            return None
        if u1 - u0 < 1.0 or v1 - v0 < 1.0:
            return None
        dogru = self.m10.yon(Kutu(u0, v0, u1, v1, 1.0))
        if dogru is None:
            return None
        self.son_fark = aci_deg(yon, dogru)
        return self.son_fark

    def ekle(self, t: float, fark: float | None) -> str | None:
        """Adds the angle of a frame taken at t [s]; the Turkish text of an event when the warning
        starts or ends, else None."""
        if fark is not None:
            self._degerler.append((t, fark))
        while self._degerler and (
            self._degerler[0][0] < t - self.pencere_s or self._degerler[0][0] > t + 1.0
        ):
            self._degerler.popleft()  # out of the window (or the simulation was started again)
        if len(self._degerler) < self.en_az:
            self.ortanca = None
            return None  # too few values: the warning stays as it is
        self.ortanca = statistics.median(f for _, f in self._degerler)
        uyari = self.ortanca > self.uyari_deg
        if uyari == self.uyari:
            return None
        self.uyari = uyari
        if uyari:
            return (
                f"UYARI: shadow mode'da yön farkı medyanı {sayi(self.ortanca, 2)}° (son "
                f"{self.pencere_s:g} sn) {sayi(self.uyari_deg)}°'yi aştı: bu algılayıcı ya da yön "
                "bloğu active mode'a alınmadan önce denetlenmeli (K1)"
            )
        return (
            f"Shadow mode yön farkı medyanı yeniden {sayi(self.uyari_deg)}°'nin altında "
            f"({sayi(self.ortanca, 2)}°)"
        )
