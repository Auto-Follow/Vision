"""The live shadow comparison of the cheap slots (the open blocks design §5.4, second point; spec
§24b): option B of Hedefi seç, Pikselden yön or Gecikme / gürültü works on every frame with the
very same input as option A (the block in the slot); B's output never goes to PX4, only into the
status: the two outputs of the last frame, their difference and the numbers of the last 30 s.
vz's golge_fark_deg (m10 on the true box) is the special case of Pikselden yön.

    hedef_secici   B chooses from the same boxes; its direction comes from its own copy of A's
                   direction block (built from the same section: a block that keeps a state never
                   sees B's box, r3 D8); A's direction when B chose A's box
    pikselden_yon  B finds a direction for the same chosen box
    bozucu         B's own queue (gecikme_ms, her) gets the same decisions as a copy of A's

A is the block in the slot now (r3 D7): when A's block or its settings change while the comparison
runs, the name of A follows and the window starts again (the numbers are always the A of now);
the disturber's copy of A takes A's new setting.

B never holds A (spec §24b, r3 O2): it is built in a thread (a .py file is first tried in a
process of its own, spec requirement 9), and on every frame it works only after A's decision has
gone to Gecikme / gürültü and the sender. A user's .py file as B runs in a process of its own
(_BSureci): the loop hands it the input and takes its answer without waiting; a frame that comes
while B still works on the one before is not given to B (counted: b_skipped); a B that does not
answer within B_YANIT_S is closed. The built-in kinds (en_guvenli, govde_dogrultusu, sim_gercek_yon,
the disturber) take well under 1 ms and run in the loop, after A's decision. A failing B is None
in that frame and counted; it never touches A. Insanı bul's live B (a second detector process) is
for later.
"""

import collections
import multiprocessing as mp
import os
import signal
import statistics
import threading
import time
from multiprocessing.connection import Connection
from types import SimpleNamespace
from typing import Any

from vision.zincir.bozucu import Bozucu
from vision.zincir.metrikler import gercek_yon, iou, yuzdelik
from vision.zincir.preset import blok_bolumu, kimlik
from vision.zincir.sozlesmeler import Kare, Kutu, Yon, aci_deg

YUVALAR = ("hedef_secici", "pikselden_yon", "bozucu")
PENCERE_S = 30.0  # [s, the source's clock]
B_BASLAMA_S = 20.0  # [s, wall] a B process is ready (Python, the chain's modules, the file) within
B_YANIT_S = 1.0  # [s, wall] a B process answers a frame within this, else it is closed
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


def a_kimligi(zincir: Any, yuva: str) -> tuple[str, Any]:
    """(name, section) of A, the block in the slot now: the name for the status, the section (with
    the live settings) to see that A has changed."""
    if yuva == "bozucu":
        b = zincir.bozucu
        return f"gecikme {b.gecikme_ms:g} ms, her {b.her}", (b.gecikme_ms, b.her)
    blok = zincir.secici if yuva == "hedef_secici" else zincir.yon_blogu
    bolum = blok_bolumu(yuva, blok)
    ayarlar = bolum.get("ayarlar") or {}
    ek = f" ({', '.join(f'{ad} {deger:g}' for ad, deger in ayarlar.items())})" if ayarlar else ""
    return f"{blok.ad}{ek}", bolum


# --- a user's .py file as B: in a process of its own (r3 O2) ------------------------------------


def _b_cocuk(yuva: str, bolum: dict[str, Any], ayar: dict[str, Any], uc: Connection) -> None:
    """The loop of the B process: (no, input) in, (no, output, error, ms) out. Hedefi seç's input
    is (boxes, B's box of the frame before) as 5-tuples and its output the number of the box it
    chose (or None); Pikselden yön's input is the chosen box and its output the direction."""
    signal.signal(signal.SIGINT, signal.SIG_IGN)  # Ctrl+C reaches the terminal's every process:
    # the chain decides when this one stops (SIGTERM, as multiprocessing's exit sends, ends it)
    try:
        os.nice(5)  # below the chain, Gazebo and PX4 when the CPU is short
    except OSError:
        pass
    try:
        blok = blok_kur(SimpleNamespace(ayar=ayar, kutu_dinleyici=None), yuva, bolum)
    except BaseException as hata:  # the reason goes back to the chain
        uc.send(("hata", f"{type(hata).__name__}: {hata}"))
        return
    uc.send(("hazir", None))
    while True:
        try:
            istek = uc.recv()
        except (EOFError, OSError):  # the chain has gone
            return
        if istek is None:
            return
        no, girdi = istek
        t0 = time.perf_counter()
        cikti, hata = None, None
        try:
            if yuva == "hedef_secici":
                kutular = [Kutu(*k) for k in girdi[0]]
                onceki = None if girdi[1] is None else Kutu(*girdi[1])
                secilen = blok.sec(kutular, onceki)
                cikti = None if secilen is None else kutular.index(secilen)
            else:
                cikti = blok.yon(Kutu(*girdi))
        except Exception as e:  # B's error is B's business: None in this frame
            hata = f"{type(e).__name__}: {e}"
        uc.send((no, cikti, hata, (time.perf_counter() - t0) * 1000.0))


class _BSureci:
    """The chain's side of a B process: one frame at a time, never waited for."""

    def __init__(self, yuva: str, bolum: dict[str, Any], kamera_profili: str) -> None:
        baglam = mp.get_context("spawn")
        self._uc, cocuk_ucu = baglam.Pipe()
        self.surec = baglam.Process(
            target=_b_cocuk,
            args=(yuva, dict(bolum), {"kamera_profili": kamera_profili}, cocuk_ucu),
            name="canli_b",
            daemon=True,
        )
        self.surec.start()
        cocuk_ucu.close()
        self.bekleyen: tuple[int, float] | None = None  # (frame, wall time) of the one in work
        self._kapat_kilidi = threading.Lock()  # kapat() may come from a thread and the chain
        self._kapandi = False
        try:
            if not self._uc.poll(B_BASLAMA_S):
                raise ValueError(f"B'nin süreci {B_BASLAMA_S:g} sn içinde hazır olmadı")
            durum, neden = self._uc.recv()
        except (EOFError, OSError):
            durum, neden = "hata", f"B'nin süreci kapandı (çıkış kodu {self.surec.exitcode})"
        except ValueError:
            self.kapat()
            raise
        if durum != "hazir":
            self.kapat()
            raise ValueError(neden)

    def gonder(self, no: int, girdi: Any) -> None:
        """The input of a frame (only when B is not working on one); OSError if B has died."""
        self._uc.send((no, girdi))
        self.bekleyen = (no, time.monotonic())

    def al(self) -> tuple[int, Any, str | None, float] | None:
        """The answer of the frame in work if it has come (no wait); EOFError / OSError if B has
        died."""
        if self.bekleyen is None or not self._uc.poll():
            return None
        cevap = self._uc.recv()
        self.bekleyen = None
        return cevap

    def takildi(self) -> bool:
        return self.bekleyen is not None and time.monotonic() - self.bekleyen[1] > B_YANIT_S

    def kapat(self) -> None:
        """Ends the process (once): asked to stop; one that is still working (or hangs) is
        killed."""
        with self._kapat_kilidi:
            if self._kapandi:
                return
            self._kapandi = True
            try:
                self._uc.send(None)
            except OSError:
                pass
            self.surec.join(0.05)
            if self.surec.is_alive():
                self.surec.kill()
                self.surec.join(1.0)
            self._uc.close()

    def arkada_kapat(self) -> None:
        """kapat() in a thread: the loop that stops B never waits for its process."""
        threading.Thread(target=self.kapat, name="canli_b_kapat", daemon=True).start()


class CanliKarsilastirma:
    """One live comparison of a slot of a running chain (dongu.Zincir)."""

    tur = "canli"

    def __init__(self, yuva: str, a: str, b: str) -> None:
        self.yuva, self.a, self.b = yuva, a, b
        self.tanim = f"{yuva} {a} ↔ {b} (canlı, shadow)"
        self.blok: Any = None  # B, once built (a _BSureci for a .py file)
        self.durum_adi = "sinaniyor"
        self.mesaj: str | None = None
        self._bildirildi = False
        self._kilit = threading.Lock()  # building B (a thread) vs stopping it (the loop)
        self._kayitlar: collections.deque[dict[str, Any]] = collections.deque()
        self._gonderimler: collections.deque[tuple[str, float, float]] = collections.deque()
        self._son: dict[str, Any] | None = None
        self._b_onceki: Kutu | None = None
        self._isteki: dict[str, Any] | None = None  # A's side of the frame B works on (a process)
        self._yon_kopyasi: Any = None  # Hedefi seç: B's own copy of A's direction block
        self._a_yon: dict[str, Any] | None = None  # which block it is a copy of
        self.hatali = 0
        self.atlanan = 0  # frames B did not take: it still worked on the one before
        self.a_bozucu: Bozucu | None = None
        self._a_bolumu: Any = None  # A's section (live settings too) the window is of
        self._not: str | None = None  # a Turkish line for the terminal (bakim), once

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
        a_adi, a_bolumu = a_kimligi(zincir, yuva)
        b_adi = b if isinstance(b, str) else "verilen bölüm"
        yeni = cls(yuva, a_adi, b_adi)
        yeni._a_bolumu = a_bolumu
        if yuva == "bozucu":
            yeni.a_bozucu = Bozucu(zincir.bozucu.gecikme_ms, zincir.bozucu.her)
        threading.Thread(
            target=yeni._hazirla, args=(zincir, bolum), name="canli_karsilastirma", daemon=True
        ).start()
        return yeni

    def _hazirla(self, zincir: Any, bolum: dict[str, Any]) -> None:
        from vision.zincir.blok_dosyasi import dene

        try:
            if self.yuva == "hedef_secici":  # B's own direction block: a copy of A's (D8)
                a_yon = blok_bolumu("pikselden_yon", zincir.yon_blogu)
                self._yon_kopyasi = blok_kur(zincir, "pikselden_yon", a_yon)
                self._a_yon = kimlik(a_yon)
            if self.yuva == "bozucu":
                blok: Any = Bozucu(bolum.get("gecikme_ms", 0), bolum.get("her", 1))
            elif bolum.get("tur") == "dosya":  # tried with the section's AYARLAR, as the chain
                durum, neden, _ = dene(
                    self.yuva,
                    bolum["yol"],
                    zincir.kamera,
                    zincir.blok_deneme_s,
                    bolum.get("ayarlar"),
                )
                if durum != "HAZIR":
                    raise ValueError(neden)
                blok = _BSureci(self.yuva, bolum, zincir.ayar["kamera_profili"])
            else:
                blok = blok_kur(zincir, self.yuva, bolum)
        except Exception as hata:  # B cannot be used: A goes on untouched
            self.durum_adi, self.mesaj = "hata", f"B kullanılamıyor: {hata}"
            return
        with self._kilit:
            self.blok = blok
            if self.durum_adi == "sinaniyor":
                self.durum_adi = "calisiyor"
                return
        if isinstance(blok, _BSureci):  # stopped while it was being built
            blok.kapat()

    # --- every frame, after A's decision has gone on ------------------------------------------

    def kare(
        self,
        zincir: Any,
        kare: Kare,
        kutular: list[Kutu],
        secilen: Kutu | None,
        yon: Yon | None,
        karar: str,
    ) -> None:
        """B on the frame's input (called by the loop after A's decision: spec §24b, r3 O2)."""
        if self.durum_adi != "calisiyor":
            return
        self._a_izle(zincir)
        if self.yuva == "hedef_secici" and not self._yon_izle(zincir):
            return
        if self.yuva == "bozucu":
            if karar in ("gonder", "yok"):
                self.a_bozucu.ekle(kare.t_cekim, kare.t_cekim)
                self.blok.ekle(kare.t_cekim, kare.t_cekim)
                self.gonderim_bak(zincir.kaynak.simdi())  # due now: the age A's own has
            return
        a = {"kare": kare, "kutular": list(kutular), "secilen": secilen, "yon": yon}
        if isinstance(self.blok, _BSureci):
            self._surecle(zincir, a)
            return
        t0 = time.perf_counter()
        b_sec, b_yon, hata = None, None, None
        try:
            if self.yuva == "hedef_secici":
                b_sec = self.blok.sec(list(kutular), self._b_onceki)
                b_yon = self._secilenin_yonu(zincir, a, b_sec)
            elif secilen is not None:
                from vision.zincir.dongu import yon_cagir

                b_yon = yon_cagir(self.blok, secilen, kare)
        except Exception as e:  # B's error is B's business
            hata = f"{type(e).__name__}: {e}"
        self._kaydet(zincir, a, b_sec, b_yon, hata, (time.perf_counter() - t0) * 1000.0)

    def _surecle(self, zincir: Any, a: dict[str, Any]) -> None:
        """A B process: its answer of the frame before (if it has come), then this frame's input
        if it is free; else this frame is not B's (b_skipped). Never waits."""
        b: _BSureci = self.blok
        try:
            cevap = b.al()
            if cevap is not None and self._isteki is not None:
                _, cikti, hata, ms = cevap
                once = self._isteki
                b_sec, b_yon = None, None
                if hata is None and self.yuva == "hedef_secici":
                    b_sec = None if cikti is None else once["kutular"][cikti]
                    try:
                        b_yon = self._secilenin_yonu(zincir, once, b_sec)
                    except Exception as e:  # the direction of B's box: as an error of B
                        hata = f"{type(e).__name__}: {e}"
                elif hata is None:
                    b_yon = cikti
                self._isteki = None
                self._kaydet(zincir, once, b_sec, b_yon, hata, ms)
            if b.bekleyen is not None:
                self.atlanan += 1
                if b.takildi():
                    self._b_bitti(
                        f"B {B_YANIT_S:g} sn içinde cevap vermedi (takıldı mı?): durduruldu; A "
                        "etkilenmedi"
                    )
                return
            no = a["kare"].kare_no
            if self.yuva == "hedef_secici":
                onceki = None if self._b_onceki is None else self._b_onceki.demet()
                b.gonder(no, ([k.demet() for k in a["kutular"]], onceki))
            elif a["secilen"] is not None:
                b.gonder(no, a["secilen"].demet())
            else:  # no box chosen by A: nothing to give B in this frame
                self._kaydet(zincir, a, None, None, None, 0.0)
                return
            self._isteki = a
        except (EOFError, OSError) as hata:  # the process has died
            self._b_bitti(f"B'nin süreci kapandı ({type(hata).__name__}): A etkilenmedi")

    def _b_bitti(self, mesaj: str) -> None:
        """B cannot go on: its process closed, the reason in the status; A goes on."""
        self.durum_adi, self.mesaj = "hata", mesaj
        if isinstance(self.blok, _BSureci):
            self.blok.arkada_kapat()

    def _a_izle(self, zincir: Any) -> None:
        """A is the block in the slot now (r3 D7): when it or its settings have changed, the name
        follows, the window starts again and the disturber's copy of A takes A's setting."""
        ad, bolum = a_kimligi(zincir, self.yuva)
        if bolum == self._a_bolumu:
            return
        eski, self.a, self._a_bolumu = self.a, ad, bolum
        self.tanim = f"{self.yuva} {self.a} ↔ {self.b} (canlı, shadow)"
        self.sifirla()
        if self.a_bozucu is not None:
            self.a_bozucu.ayarla(zincir.bozucu.gecikme_ms, zincir.bozucu.her)
        self._not = f"A değişti ({eski} → {ad}): son 30 s'nin penceresi yeniden başladı"

    def _yon_izle(self, zincir: Any) -> bool:
        """Hedefi seç: B's direction copy follows A's direction block. Its AYARLAR values are taken
        over; another block in A's slot stops the comparison (the copy is of the old block)."""
        a_yon = blok_bolumu("pikselden_yon", zincir.yon_blogu)
        if kimlik(a_yon) != self._a_yon:
            self._b_bitti(
                f"A'nın Pikselden yön bloğu değişti ({zincir.yon_blogu.ad}): B'nin yönü eski "
                "bloğun kopyasıyla bulunuyordu; canlı karşılaştırma durdu, yeniden başlat"
            )
            return False
        ayarlar = a_yon.get("ayarlar")
        if ayarlar and getattr(self._yon_kopyasi, "ayarlar", None) != ayarlar:
            self._yon_kopyasi.ayarlar = dict(ayarlar)  # a live AYARLAR value of A's block
        return True

    def _secilenin_yonu(self, zincir: Any, a: dict[str, Any], b_sec: Kutu | None) -> Yon | None:
        """The direction of the box B chose (Hedefi seç): A's own when it is A's box, else from B's
        copy of A's direction block (never A's object: r3 D8)."""
        if b_sec is None:
            return None
        self._b_onceki = b_sec
        if b_sec == a["secilen"]:
            return a["yon"]
        from vision.zincir.dongu import yon_cagir

        return yon_cagir(self._yon_kopyasi, b_sec, a["kare"])

    def _kaydet(
        self,
        zincir: Any,
        a: dict[str, Any],
        b_sec: Kutu | None,
        b_yon: Yon | None,
        hata: str | None,
        ms: float,
    ) -> None:
        """One compared frame into the window."""
        kare, yon, secilen, kutular = a["kare"], a["yon"], a["secilen"], a["kutular"]
        if hata is not None:
            self.hatali += 1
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
        """A jump in a playback: the windows, B's last box and the queues are forgotten (an answer
        B still owes is not counted)."""
        self._kayitlar.clear()
        self._gonderimler.clear()
        self._son, self._b_onceki, self._isteki = None, None, None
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
            b_skipped=self.atlanan,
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
        """Between frames: a B process that hangs is closed; once, when B is ready or failed, a
        Turkish line."""
        b = self.blok
        if self.durum_adi == "calisiyor" and isinstance(b, _BSureci) and b.takildi():
            self._b_bitti(
                f"B {B_YANIT_S:g} sn içinde cevap vermedi (takıldı mı?): durduruldu; A etkilenmedi"
            )
        if self._not is not None:
            satir, self._not = self._not, None
            return f"Canlı karşılaştırma: {satir}"
        if self._bildirildi or self.durum_adi == "sinaniyor":
            return None
        self._bildirildi = True
        if self.durum_adi == "calisiyor":
            return f"Canlı karşılaştırma çalışıyor: {self.tanim}"
        return f"Canlı karşılaştırma: {self.mesaj}"

    def durdur(self) -> None:
        """Stops the comparison (a request of the loop: B's process closes in a thread)."""
        with self._kilit:
            self.durum_adi = "durduruldu"
        if isinstance(self.blok, _BSureci):
            self.blok.arkada_kapat()

    def kapat(self) -> None:
        """The chain closes: B's process is ended before the chain goes (no process left)."""
        with self._kilit:
            self.durum_adi = "durduruldu"
        if isinstance(self.blok, _BSureci):
            self.blok.kapat()
