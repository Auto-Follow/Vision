"""The live shadow comparison of the cheap slots (the open blocks design §5.4, second point; spec
§24b): option B of Hedefi seç, Pikselden yön or Gecikme / gürültü works on every frame with the
very same input as option A (the block in the slot); B's output never goes to PX4, only into the
status: the two outputs of the last frame, their difference and the numbers of the last 30 s.
vz's golge_fark_deg (m10 on the true box) is the special case of Pikselden yön.

    hedef_secici   B chooses from the same boxes; its direction comes from A's direction block
    pikselden_yon  B finds a direction for the same chosen box
    bozucu         B's own queue (gecikme_ms, her) gets the same decisions as a copy of A's

B is built in a thread (a .py file is first tried in a process of its own, spec requirement 9),
so the loop (and AF_LOS in the active kip) never waits for it. A failing B is None in that frame
and counted; it never touches A. Insanı bul's live B (a second detector process) is for later.
"""

import collections
import statistics
import threading
import time
from typing import Any

from vision.zincir.bozucu import Bozucu
from vision.zincir.metrikler import gercek_yon, iou, yuzdelik
from vision.zincir.sozlesmeler import Kare, Kutu, Yon, aci_deg

YUVALAR = ("hedef_secici", "pikselden_yon", "bozucu")
PENCERE_S = 30.0  # [s, the source's clock]
SONRA = (
    "İnsanı bul'un canlı karşılaştırması sonraki adımda (ikinci algılayıcı süreci); kayıttan "
    "karşılaştır: compare algilayici <A> <B>"
)


def _yuvarla(x: Any, basamak: int = 4) -> Any:
    if isinstance(x, float):
        return round(x, basamak)
    if isinstance(x, (list, tuple)):
        return [_yuvarla(v, basamak) for v in x]
    return x


def _ortanca(x: list[float]) -> float | None:
    return statistics.median(x) if x else None


def blok_kur(zincir: Any, yuva: str, bolum: dict[str, Any]) -> Any:
    """The block of a section of Hedefi seç or Pikselden yön built the way the chain builds the
    block of that section (ana's tables): a file block with the section's AYARLAR values (a value
    out of the file's limits: a Turkish ValueError, as in the chain)."""
    from vision.zincir import ana

    ayar = {**zincir.ayar, yuva: bolum}
    tur = bolum.get("tur")
    if yuva == "hedef_secici":
        if tur not in ana.SECICILER:
            raise ValueError(f"hedef seçici türü {tur!r} bilinmiyor")
        return ana.SECICILER[tur](ayar)
    if tur not in ana.YONLER:
        raise ValueError(f"pikselden yön türü {tur!r} bilinmiyor")
    return ana.YONLER[tur](ayar, zincir.kutu_dinleyici)


class CanliKarsilastirma:
    """One live comparison of a slot of a running chain (dongu.Zincir)."""

    tur = "canli"

    def __init__(self, yuva: str, a: str, b: str) -> None:
        self.yuva, self.a, self.b = yuva, a, b
        self.tanim = f"{yuva} {a} ↔ {b} (canlı, shadow)"
        self.blok: Any = None  # B, once built
        self.durum_adi = "sinaniyor"
        self.mesaj: str | None = None
        self._bildirildi = False
        self._kayitlar: collections.deque[dict[str, Any]] = collections.deque()
        self._gonderimler: collections.deque[tuple[str, float, float]] = collections.deque()
        self._son: dict[str, Any] | None = None
        self._b_onceki: Kutu | None = None
        self.hatali = 0
        self.a_bozucu: Bozucu | None = None

    # --- building B ----------------------------------------------------------------------------

    @classmethod
    def kur(cls, zincir: Any, yuva: Any, b: Any) -> "CanliKarsilastirma":
        """Checks the request at once (Turkish ValueError); B is built in a thread."""
        from vision.zincir.kayittan import secenek_coz

        if yuva == "algilayici":
            raise ValueError(SONRA)
        if yuva not in YUVALAR:
            raise ValueError(f"canlı karşılaştırılabilen slotlar: {', '.join(YUVALAR)}")
        if b is None:
            raise ValueError("B seçeneği gerekli")
        bolum = secenek_coz(yuva, b)
        if yuva == "bozucu" and not zincir.ayar["bozucu_izni"]:
            raise ValueError(f"bozucu '{zincir.ayar['profil']}' profilinde kapalı")
        a_adi = {
            "hedef_secici": lambda: zincir.secici.ad,
            "pikselden_yon": lambda: zincir.yon_blogu.ad,
            "bozucu": lambda: f"gecikme {zincir.bozucu.gecikme_ms:g} ms, her {zincir.bozucu.her}",
        }[yuva]()
        b_adi = b if isinstance(b, str) else "verilen bölüm"
        yeni = cls(yuva, a_adi, b_adi)
        if yuva == "bozucu":
            yeni.a_bozucu = Bozucu(zincir.bozucu.gecikme_ms, zincir.bozucu.her)
        threading.Thread(
            target=yeni._hazirla, args=(zincir, bolum), name="canli_karsilastirma", daemon=True
        ).start()
        return yeni

    def _hazirla(self, zincir: Any, bolum: dict[str, Any]) -> None:
        from vision.zincir.blok_dosyasi import dene

        try:
            if self.yuva == "bozucu":
                blok: Any = Bozucu(bolum.get("gecikme_ms", 0), bolum.get("her", 1))
            else:
                if bolum.get("tur") == "dosya":  # tried with the section's AYARLAR, as the chain
                    durum, neden, _ = dene(
                        self.yuva,
                        bolum["yol"],
                        zincir.kamera,
                        zincir.blok_deneme_s,
                        bolum.get("ayarlar"),
                    )
                    if durum != "HAZIR":
                        raise ValueError(neden)
                blok = blok_kur(zincir, self.yuva, bolum)
        except Exception as hata:  # B cannot be used: A goes on untouched
            self.durum_adi, self.mesaj = "hata", f"B kullanılamıyor: {hata}"
            return
        self.blok = blok
        if self.durum_adi == "sinaniyor":
            self.durum_adi = "calisiyor"

    # --- every frame ---------------------------------------------------------------------------

    def kare(
        self,
        zincir: Any,
        kare: Kare,
        kutular: list[Kutu],
        secilen: Kutu | None,
        yon: Yon | None,
        karar: str,
    ) -> None:
        """B on the frame's input (called by the loop after A's blocks)."""
        if self.durum_adi != "calisiyor":
            return
        if self.yuva == "bozucu":
            if karar in ("gonder", "yok"):
                self.a_bozucu.ekle(kare.t_cekim, kare.t_cekim)
                self.blok.ekle(kare.t_cekim, kare.t_cekim)
            return
        t0 = time.perf_counter()
        b_sec, b_yon, hata = None, None, None
        try:
            if self.yuva == "hedef_secici":
                b_sec = self.blok.sec(list(kutular), self._b_onceki)
                if b_sec is not None:
                    self._b_onceki = b_sec
                    from vision.zincir.dongu import yon_cagir

                    b_yon = yon_cagir(zincir.yon_blogu, b_sec, kare)
            elif secilen is not None:
                from vision.zincir.dongu import yon_cagir

                b_yon = yon_cagir(self.blok, secilen, kare)
        except Exception as e:  # B's error is B's business
            hata = f"{type(e).__name__}: {e}"
            self.hatali += 1
        ms = (time.perf_counter() - t0) * 1000.0
        dogru = None
        if zincir.kutu_dinleyici is not None:
            dogru = gercek_yon(zincir.kutu_dinleyici.bekle(kare.t_cekim, 0.0))
        kayit: dict[str, Any] = {
            "t": kare.t_cekim,
            "ms": ms,
            "a": None if yon is None else list(yon),
            "b": None if b_yon is None else list(b_yon),
            "fark_deg": aci_deg(yon, b_yon) if yon is not None and b_yon is not None else None,
            "a_err": aci_deg(yon, dogru) if yon is not None and dogru is not None else None,
            "b_err": aci_deg(b_yon, dogru) if b_yon is not None and dogru is not None else None,
            "hata": hata,
        }
        if self.yuva == "hedef_secici":
            kayit["ayni"] = b_sec == secilen
            kayit["iou"] = (
                iou(secilen.demet()[:4], b_sec.demet()[:4])
                if secilen is not None and b_sec is not None
                else None
            )
            kayit["a_kutu"] = None if secilen is None else kutular.index(secilen)
            kayit["b_kutu"] = None if b_sec is None else kutular.index(b_sec)
        self._son = kayit
        self._kayitlar.append(kayit)
        self._temizle(kare.t_cekim)

    def gonderim_bak(self, simdi: float | None) -> None:
        """The disturber's two queues: what is due now (called where A's is)."""
        if self.yuva != "bozucu" or self.durum_adi != "calisiyor" or simdi is None:
            return
        for etiket, bozucu in (("a", self.a_bozucu), ("b", self.blok)):
            for t in bozucu.hazir(simdi):
                self._gonderimler.append((etiket, t, 1000.0 * (simdi - t)))
        if self._gonderimler:
            self._temizle(self._gonderimler[-1][1])

    def _temizle(self, t: float) -> None:
        alt = t - PENCERE_S
        while self._kayitlar and not alt <= self._kayitlar[0]["t"] <= t + 1.0:
            self._kayitlar.popleft()
        while self._gonderimler and not alt <= self._gonderimler[0][1] <= t + 1.0:
            self._gonderimler.popleft()

    def sifirla(self) -> None:
        """A jump in a playback: the windows, B's last box and the queues are forgotten."""
        self._kayitlar.clear()
        self._gonderimler.clear()
        self._son, self._b_onceki = None, None
        for bozucu in (self.a_bozucu, self.blok if self.yuva == "bozucu" else None):
            if bozucu is not None:
                bozucu.bosalt()

    # --- the status ----------------------------------------------------------------------------

    def metrikler(self) -> dict[str, Any]:
        k = list(self._kayitlar)
        m: dict[str, Any] = {"window_s": PENCERE_S, "frames": len(k)}
        if self.yuva == "bozucu":
            a = {t: g for e, t, g in self._gonderimler if e == "a"}
            b = {t: g for e, t, g in self._gonderimler if e == "b"}
            m.update(
                frames=len(set(a) | set(b)),
                a_sent=len(a),
                b_sent=len(b),
                common=len(set(a) & set(b)),
                a_age_median_ms=_ortanca(list(a.values())),
                b_age_median_ms=_ortanca(list(b.values())),
            )
            return {ad: _yuvarla(v, 2) for ad, v in m.items()}
        farklar = [x["fark_deg"] for x in k if x["fark_deg"] is not None]
        m.update(
            fark_median_deg=_ortanca(farklar),
            fark_p95_deg=yuzdelik(farklar, 95),
            fark_max_deg=max(farklar) if farklar else None,
            a_err_median_deg=_ortanca([x["a_err"] for x in k if x["a_err"] is not None]),
            b_err_median_deg=_ortanca([x["b_err"] for x in k if x["b_err"] is not None]),
            b_ms_median=_ortanca([x["ms"] for x in k]),
            b_errors=sum(x["hata"] is not None for x in k),
        )
        if self.yuva == "hedef_secici":
            m["same_share"] = sum(x["ayni"] for x in k) / len(k) if k else None
            m["iou_median"] = _ortanca([x["iou"] for x in k if x["iou"] is not None])
        return {ad: _yuvarla(v) for ad, v in m.items()}

    def durum(self) -> dict[str, Any]:
        son = None
        if self._son is not None:
            son = {ad: _yuvarla(v, 6) for ad, v in self._son.items() if ad not in ("t", "ms")}
        return {
            "tur": "canli",
            "yuva": self.yuva,
            "a": self.a,
            "b": self.b,
            "durum": self.durum_adi,
            "mesaj": self.mesaj,
            "son": son,
            "metrikler": self.metrikler(),
        }

    @property
    def suruyor(self) -> bool:
        return self.durum_adi in ("sinaniyor", "calisiyor")

    def bakim(self) -> str | None:
        """Once, when B is ready or failed: a Turkish line."""
        if self._bildirildi or self.durum_adi == "sinaniyor":
            return None
        self._bildirildi = True
        if self.durum_adi == "calisiyor":
            return f"Canlı karşılaştırma çalışıyor: {self.tanim}"
        return f"Canlı karşılaştırma: {self.mesaj}"

    def durdur(self) -> None:
        self.durum_adi = "durduruldu"

    def kapat(self) -> None:
        self.durdur()
