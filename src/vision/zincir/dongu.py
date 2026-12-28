"""The main loop of the Vision chain: frame source -> detector -> target selector -> pixel to
direction -> decision, one frame at a time (only the newest frame; the order of the blocks of
planning/visuals/01-uc-katman-bloklar.png).

The decision of a frame (karar), as sim-yon decides (m11 brings the tolerance of a lost target):
    gonder   a direction was found: sent with "target" (data[5] = 1)
    yok      no box (or a failed frame): the last valid direction with "no target" (data[5] = 0)
    bekle    a box but no direction for it, or the clock not known yet: this frame says nothing;
             with gonderici.yok_bekletme_s (a trial, off unless the preset has it) also a frame
             without a box so soon after the last direction, instead of "yok"
    durdu    the blocks failed for HATA_SURESI_S without a break: nothing is sent until a block
             or the kip is chosen again (spec requirement 9)
    atla     left out by the disturber's "her N"
    eski     older than gonderici.en_eski_s when it was due: not sent
    denetim  failed a check before sending: not sent
In the shadow kip (golge) nothing goes to PX4 (in the simulation MAVLink is not even opened: sim-yon
holds 14540); the decisions get the counter the messages would have, so that the records of the
shadow and of sim-yon can be put side by side.

Shadow -> active (spec requirement 7): the port must be free (one sender on 14540), PX4's heartbeat
must come within mavlink.kalp_atisi_bekle_s, then the chain is silent for mavlink.susma_s more
(the follow mode forgets the old counter after 0.5 s of silence) and starts its counter at 1. Active
-> shadow: sending stops, the link closes.
"""

import contextlib
import logging
import math
import threading
import time
from collections.abc import Callable
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

from vision.algilama import ModelError
from vision.algilama.model_denetimi import on_denetim
from vision.algilama.yolo_cikti import guven_denetle
from vision.zincir.algilayici_sureci import (
    MODEL_TURLERI,
    VARSAYILAN_GUVEN,
    AlgilayiciError,
    SurecAlgilayici,
)
from vision.zincir.blok_dosyasi import dene, hata_metni
from vision.zincir.bloklar import (
    KAMERA_FARKI_PX,
    DosyaSecici,
    DosyaYon,
    GovdeDogrultusuYon,
    kamera_farki,
    kamera_profili_sec,
    kamera_sozlugu,
    sure_ms,
)
from vision.zincir.bozucu import Bozucu
from vision.zincir.durum import DurumYayini, durum_paketi
from vision.zincir.gonderici import BaglantiError, GolgeGonderici, GonderimError, MavlinkGonderici
from vision.zincir.kayit import KayitError, af_los_satiri, algilama_satiri, yazma_nedeni
from vision.zincir.komut import KomutError, KomutKanali
from vision.zincir.metrikler import GORUNUR_PAY, KareKaydi, Metrikler
from vision.zincir.preset import CANLI_ALANLAR, PresetDurumu, bolumler, kimlik
from vision.zincir.slotlar import AYAR_SINIRLARI, HATA_ONEKLERI, SLOTLAR, Hiz
from vision.zincir.sozlesmeler import Kare, Kutu, Yon, kutu_denetle
from vision.zincir.tarif import TUR_VARSAYILAN

_log = logging.getLogger(__name__)

HATA_SURESI_S = 1.0  # [s, the source's clock] failed frames without a break -> sending stops
EKRAN_ARALIGI_S = 1.0  # [s, wall] one line on the terminal
BEKLEME_SATIRI_S = 5.0  # [s, wall] "PX4 bekleniyor" while the start waits for PX4
SAAT_GERI_S = 2.0  # [s] a frame this much before the newest one: perhaps another simulation ...
SAAT_GERI_KARE = 3  # ... and this many in a row: it was started again (one alone is an old frame)
DURUM_ARALIGI_S = 1.0  # [s, wall] the status while no frame comes
KILIT_MESAJI = "Motorlar çalışıyor ya da durum bilinmiyor: değişiklik yapılmaz"
OYNATMA_PX4 = "kayıttan oynatmada PX4'e hiçbir şey gönderilmez; shadow mode'da kalındı"
OYNATMA_ISTEKLERI = ("play", "pause", "seek", "speed")  # spec §23 (bt's names)
# requests that do not change what runs (spec §30): answered also under the swap lock (pi)
DEGISTIRMEYEN_ISTEKLER = ("template", "presets", "save", "save_as")
HIZ_METINLERI = {
    "gercek": "gerçek zaman hızında (yetişilemeyen kareler atlanır)",
    "kare": "kare kare (her kare işlenir; sonuç her seferinde aynı)",
}
DURUM_METINLERI = {"oynuyor": "oynuyor", "duraklatildi": "duraklatıldı", "bitti": "bitti"}
BLOK_ADLARI = {
    "hedef_secici": "hedef seçici",
    "pikselden_yon": "pikselden yön",
    "algilayici": "algılayıcı",
}
BLOK_OZNITELIKLERI = {
    "hedef_secici": "secici",
    "pikselden_yon": "yon_blogu",
    "algilayici": "algilayici",
}
# the answer of a request: (accepted, Turkish message[, extra fields of the answer])
Cevap = Callable[..., object]


@dataclass
class KareSonucu:
    """What the chain made of one frame (for the record, the status and the sender)."""

    kare: Kare
    kutular: list[Kutu]
    secilen: Kutu | None
    yon: Yon  # the direction a message would carry: this frame's, else the last valid one
    hedef_var: bool
    karar: str
    hata: str = ""
    t_bitti: float | None = None  # [s, source clock] when the blocks were done
    t_duvar_bitti: float = 0.0
    yas_ms: float = math.nan
    seq: int | None = None
    sureler: dict[str, float] = field(default_factory=dict)
    yon_bu: Yon | None = None  # this frame's own direction (None: none in this frame)
    hata_yuva: str | None = None  # the slot whose block failed in this frame (spec §12)


def yon_cagir(blok: Any, kutu: Kutu, kare: Kare) -> Yon | None:
    """A direction block's answer for a box; a block that needs the frame itself (kare_ister:
    the true direction of the sim, spec §16) gets it too."""
    if getattr(blok, "kare_ister", False):
        return blok.yon(kutu, kare)
    return blok.yon(kutu)


def _blok_hatasi(hata: Exception, blok: Any) -> str:
    """A block's error in words, with the line of the user's file when the block is one."""
    return hata_metni(hata, getattr(blok, "dosya", None))


def sayi(x: float, basamak: int = 1) -> str:
    """A number for the Turkish terminal: decimal comma."""
    return f"{x:.{basamak}f}".replace(".", ",")


def yon_acilari(yon: Yon) -> tuple[float, float]:
    """(to the right, down) [deg] of a body FRD direction."""
    sag = math.degrees(math.atan2(yon[1], yon[0]))
    asagi = math.degrees(math.atan2(yon[2], math.hypot(yon[0], yon[1])))
    return sag, asagi


def yon_metni(yon: Yon) -> str:
    """ "0,0° sağda, 35,0° aşağıda" """
    sag, asagi = yon_acilari(yon)
    return (
        f"{sayi(abs(sag))}° {'sağda' if sag >= 0 else 'solda'}, "
        f"{sayi(abs(asagi))}° {'aşağıda' if asagi >= 0 else 'yukarıda'}"
    )


class Zincir:
    """One run of the chain. adim() takes and works one frame; calistir() loops until Ctrl+C or
    until the source has ended (a video)."""

    def __init__(
        self,
        ayar: dict[str, Any],
        kaynak: Any,
        algilayici: Any,
        secici: Any,
        yon_blogu: Any,
        yaz: Callable[[str], object] = print,
        kayit: Any = None,
        gonderici_kur: Callable[[], MavlinkGonderici] | None = None,
        kayit_kur: Callable[[str | None], Any] | None = None,
    ) -> None:
        self.ayar = ayar
        self.kaynak, self.algilayici = kaynak, algilayici
        self.secici, self.yon_blogu = secici, yon_blogu
        self._yaz = yaz
        self.kayit = kayit
        self.kayit_kur = kayit_kur  # a new record in a folder (None: a new default one), Ö1
        self.golge: Any = None  # the shadow comparison: with a perfect box topic only (sim)
        self.durum_yayini: DurumYayini | None = None
        self.komut_kanali: KomutKanali | None = None
        self.son_olay: str | None = None
        # the recipe's own blocks ("yerlesik" of a blok request) and a block swap under way
        self.yerlesik = {
            "algilayici": algilayici,
            "hedef_secici": secici,
            "pikselden_yon": yon_blogu,
        }
        self.blok_deneme_s = 10.0  # [s] the time limit of the check of a block file
        self._blok_isi: dict[str, Any] | None = None
        self.son_takas: dict[str, Any] | None = None  # the last model swap (m08): time, frames
        self._son_durum = time.monotonic()  # idle status packets from 1 s on
        # the chain always starts in the shadow; baslat() asks for the active kip
        self.kip = "golge"
        self.istenen_kip = ayar["kip"]
        mav = ayar["mavlink"]
        en_eski = ayar["gonderici"]["en_eski_s"]
        self.yok_bekletme_s = float(ayar["gonderici"].get("yok_bekletme_s", 0.0))
        self._son_yon_t: float | None = None  # [s] the last frame with a direction
        self._gonderici_kur = gonderici_kur or (
            lambda: MavlinkGonderici(mav["baglanti"], mav["baud"], en_eski)
        )
        self.golge_gonderici = GolgeGonderici(en_eski)
        self.gonderici: GolgeGonderici = self.golge_gonderici  # the sender in use
        self.mavlink: MavlinkGonderici | None = None  # the open link (active, or listening: pi)
        self.gecis: dict[str, Any] | None = None  # shadow -> active under way
        self.bozucu = Bozucu(ayar["bozucu"]["gecikme_ms"], ayar["bozucu"]["her"])
        self.kamera = kamera_sozlugu(ayar["kamera_profili"])
        self.kamera_ayni: bool | None = None  # camera_info vs the camera profile; None: unknown
        self._denetlenen_kamera: tuple | None = None  # the source's camera last checked
        self.son_yon: Yon = (1.0, 0.0, 0.0)  # sent with "no target" until a target is seen
        self.onceki: Kutu | None = None
        self.hata_baslangic: float | None = None  # [s] first failed frame of the current run
        self.durdu = False
        self.son: KareSonucu | None = None
        self.son_gonderim: KareSonucu | None = None
        self.sayaclar = {
            "islenen": 0,
            "gonderilen": 0,
            "hata": 0,
            "eski": 0,
            "denetim": 0,
            "atla": 0,
            "saat_yok": 0,
            "yonsuz": 0,
        }
        self._ekran = time.monotonic()
        self._ekran_islenen = 0
        self.kutu_dinleyici: Any = None  # the perfect box listener of the profile (sim), if any
        self.hizlar = {slot: Hiz() for slot in SLOTLAR}  # the rate of every slot (status v2)
        self.metrikler = Metrikler()  # the live metrics of the last 30 s (spec §15)
        # a playback of a trial folder (spec §20-§23): nothing ever goes to PX4
        self.oynatma = bool(getattr(kaynak, "oynatma", False))
        self._sicrama_no = 0
        # a simulation started again: the newest frame time so far [s], the frames before it
        self._en_ileri_t: float | None = None
        self._geri_kare = 0
        self._bitti_yazildi = False
        self._kuyruk_yazildi = False  # the disturber's queue written at the record's end (D3)
        self.karsilastirma: Any = None  # a comparison: on a record (a process) or live (§24)
        # the preset it runs and its slots at the start: "changed?" (spec §29)
        self.preset = PresetDurumu.kur(self)

    # --- one frame ------------------------------------------------------------------------------

    def adim(self, bekle_s: float = 0.005) -> KareSonucu | None:
        """The periodic work, then the newest frame (if one came within bekle_s) through it."""
        self.bakim()
        kare = self.kaynak.al(bekle_s, self.algilayici.kare_gerekli)
        if kare is None:
            return None
        self._kamera_bak()  # camera_info may come with the frame: it gets its camera's values
        sicrama = getattr(self.kaynak, "sicrama_no", 0)
        if sicrama != self._sicrama_no:
            self._sicrama_no = sicrama
            self._sicrama_sonrasi(kare)
        eski_t = self._en_ileri_t
        if self._sim_yeniden_basladi_mi(kare.t_cekim):
            self._sim_yeniden_basladi(kare, eski_t)
        return self.kare_isle(kare)

    def _gecmisi_unut(self) -> None:
        """Nothing of the frames before carries on: the disturber's queue, the shadow sender's last
        frame, the windows, the last box and direction, the failed frames."""
        self.bozucu.bosalt()
        self.golge_gonderici.son_t = None
        self.metrikler = Metrikler()
        self.onceki, self.son_yon = None, (1.0, 0.0, 0.0)
        self._son_yon_t = None
        self.hata_baslangic = None
        if self.golge is not None:
            self.golge.sifirla()
        if getattr(self.karsilastirma, "tur", None) == "canli":
            self.karsilastirma.sifirla()

    def _sicrama_sonrasi(self, kare: Kare) -> None:
        """After a jump in a playback nothing of the frames before it carries on (spec §20)."""
        self._gecmisi_unut()
        self._bitti_yazildi = self._kuyruk_yazildi = False
        self.olay("kayıtta atlama", f"kare {kare.kare_no - 1}, t {kare.t_cekim:.3f} sn")

    def _sim_yeniden_basladi_mi(self, t: float) -> bool:
        """Whether the frame taken at t [s] shows that the simulation was started again: several
        frames in a row long before the newest one. Never for a camera (its clock cannot go back);
        until then the old frames are refused as any old frame."""
        if not getattr(self.kaynak, "sim_saati", False):
            return False
        if self._en_ileri_t is None or t >= self._en_ileri_t - SAAT_GERI_S:
            self._en_ileri_t = t if self._en_ileri_t is None else max(t, self._en_ileri_t)
            self._geri_kare = 0
            return False
        self._geri_kare += 1
        if self._geri_kare < SAAT_GERI_KARE:
            return False
        self._en_ileri_t, self._geri_kare = t, 0
        return True

    def _sim_yeniden_basladi(self, kare: Kare, eski_t: float | None) -> None:
        """A new simulation (with a new PX4, perhaps another camera): the old one is forgotten and
        the chain is in the shadow, as at its own start; the active kip must be chosen again. The
        camera is checked again with the new simulation's camera_info, even if it is the same."""
        self._gecmisi_unut()
        if self.kutu_dinleyici is not None:
            self.kutu_dinleyici.ileridekileri_unut(kare.t_cekim)
        self.kamera_ayni = self.kaynak.kamera_bilgisi = self._denetlenen_kamera = None
        mesaj = (
            f"sim saati {sayi(eski_t or 0.0)} sn'den {sayi(kare.t_cekim)} sn'ye döndü; önceki "
            "simin "
            "kareleri ve bekleyen kararları unutuldu"
        )
        gecis, etkindi = self.gecis, self.kip == "etkin"
        self._golgeye_don()
        if etkindi:
            mesaj += (
                "; active mode kapandı, shadow mode'dayız: PX4'e göndermek için active mode'u "
                "yeniden seç"
            )
        self.yaz(f"Sim yeniden başladı: {mesaj}")
        self.olay("sim yeniden başladı", mesaj)
        if gecis is not None:
            gecis["cevapla"](
                False, "sim yeniden başladı; shadow mode'da kalındı: active mode'u yeniden seç"
            )

    def _bloklar(self, kare: Kare) -> tuple[list[Kutu], Kutu | None, Yon | None, str, dict]:
        """The three blocks on one frame. A failed block: no boxes in this frame, the reason."""
        kutular: list[Kutu] = []
        secilen: Kutu | None = None
        yon: Yon | None = None
        sureler = {"algila_ms": 0.0, "sec_ms": 0.0, "yon_ms": 0.0}
        t0 = time.perf_counter()
        try:
            kutular = [
                kutu_denetle(k, kare.genislik, kare.yukseklik) for k in self.algilayici.algila(kare)
            ]
        except Exception as hata:  # a user's block failing is "no boxes" in this frame
            sureler["algila_ms"] = sure_ms(t0)
            return [], None, None, f"algılayıcı: {hata_metni(hata)}", sureler
        sureler["algila_ms"] = sure_ms(t0)
        t0 = time.perf_counter()
        try:
            secilen = self.secici.sec(list(kutular), self.onceki)
            if secilen is not None and secilen not in kutular:
                raise ValueError("seçici verilen kutulardan birini ya da None döndürmeli")
        except Exception as hata:
            sureler["sec_ms"] = sure_ms(t0)
            return kutular, None, None, f"hedef seçici: {_blok_hatasi(hata, self.secici)}", sureler
        sureler["sec_ms"] = sure_ms(t0)
        if secilen is not None:
            t0 = time.perf_counter()
            try:
                yon = yon_cagir(self.yon_blogu, secilen, kare)
            except Exception as hata:
                sureler["yon_ms"] = sure_ms(t0)
                neden = f"pikselden yön: {_blok_hatasi(hata, self.yon_blogu)}"
                return kutular, None, None, neden, sureler
            sureler["yon_ms"] = sure_ms(t0)
        return kutular, secilen, yon, "", sureler

    def kare_isle(self, kare: Kare) -> KareSonucu:
        """One frame through the blocks and the decision."""
        t_al = self.kaynak.simdi()  # the clock when the frame is taken from the source
        kutular, secilen, yon, hata, sureler = self._bloklar(kare)
        self.sayaclar["islenen"] += 1
        hata_yuva = HATA_ONEKLERI.get(hata.split(":", 1)[0]) if hata else None
        self._hizlar_ekle(hata_yuva, yon)
        if hata:
            self.sayaclar["hata"] += 1
            if self.sayaclar["hata"] == 1 or self.sayaclar["hata"] % 100 == 0:
                _log.warning("hatalı kare (%d. kez): %s", self.sayaclar["hata"], hata)
            if self.hata_baslangic is None:
                self.hata_baslangic = kare.t_cekim
            if kare.t_cekim - self.hata_baslangic >= HATA_SURESI_S and not self.durdu:
                self.durdu = True
                self.yaz(
                    f"HATA: bloklar {sayi(HATA_SURESI_S)} sn boyunca hata verdi: gönderim durdu "
                    f"({hata}). Yeniden başlamak için bloğu değiştir ya da active mode'u "
                    "yeniden seç."
                )
        else:
            self.hata_baslangic = None
        if secilen is not None:
            self.onceki = secilen
        simdi = self.kaynak.simdi()
        if yon is not None:
            self.son_yon, self._son_yon_t = yon, kare.t_cekim
        if self.durdu:
            karar = "durdu"
        elif simdi is None:
            karar = "bekle"
            self.sayaclar["saat_yok"] += 1
        elif yon is not None:
            karar = "gonder"
        elif secilen is not None:
            karar = "bekle"  # a box without a direction: this frame says nothing
            self.sayaclar["yonsuz"] += 1
        elif self._son_yon_t is not None and kare.t_cekim - self._son_yon_t < self.yok_bekletme_s:
            karar = "bekle"  # a short gap: silence, which the follow mode bridges by itself
        else:
            karar = "yok"
        if self.golge is not None:
            olay = self.golge.ekle(kare.t_cekim, self.golge.fark(kare, yon))
            if olay is not None:
                self.yaz(olay)
                self.olay(
                    "shadow mode uyarısı" if self.golge.uyari else "shadow mode uyarısı bitti", olay
                )
        sonuc = KareSonucu(
            kare=kare,
            kutular=kutular,
            secilen=secilen,
            yon=self.son_yon,
            hedef_var=karar == "gonder",
            karar=karar,
            hata=hata,
            t_bitti=simdi,
            t_duvar_bitti=time.monotonic(),
            yas_ms=math.nan if simdi is None else 1000.0 * (simdi - kare.t_cekim),
            sureler=sureler,
            yon_bu=yon,
            hata_yuva=hata_yuva,
        )
        self.son = sonuc
        self._kayda(lambda kayit: kayit.satir("algilama", algilama_satiri(sonuc)))
        kayit = self._metrik_kaydi(sonuc, t_al)
        if karar in ("gonder", "yok") and self.bozucu.ekle(kare.t_cekim, sonuc):
            self.hizlar["bozucu"].ekle()
            self._gonderimler()
        else:
            if karar in ("gonder", "yok"):
                sonuc.karar = kayit.karar = "atla"
                self.sayaclar["atla"] += 1
            self._af_los_yaz(sonuc, False, None)
        # a live comparison's B only after A's decision has gone on: B never holds it (§24b)
        if getattr(self.karsilastirma, "tur", None) == "canli":
            self.karsilastirma.kare(self, kare, kutular, secilen, yon, karar)
        self._durum_gonder()
        return sonuc

    def _metrik_kaydi(self, s: KareSonucu, t_al: float | None) -> KareKaydi:
        """The frame into the window of the live metrics, with its ground truth (spec §15)."""
        kare = s.kare
        gercek = self._gercek(kare)
        kayit = KareKaydi(
            t=kare.t_cekim,
            kutular=[k.demet() for k in s.kutular],
            secilen=None if s.secilen is None else s.secilen.demet(),
            hedef_var=s.hedef_var,
            yon=s.yon_bu,
            gercek=gercek,
            karar=s.karar,
            atlanan=kare.atlanan,
            latency_ms=None if t_al is None else 1000.0 * (t_al - kare.t_cekim),
            algila_ms=None if s.hata_yuva == "algilayici" else s.sureler.get("algila_ms"),
            yon_ms=s.sureler.get("yon_ms") if s.secilen is not None else None,
            yalniz_yon=self._yalniz_yon(gercek, kare),
            genislik=kare.genislik,
            yukseklik=kare.yukseklik,
        )
        self.metrikler.kare_ekle(kayit)
        return kayit

    def _gercek(self, kare: Kare) -> list[float] | None:
        """The ground truth message of the frame (5 or 8 numbers, [] behind the camera); None
        without one. Waits for it only while the messages come (no wait with the topic off)."""
        d = self.kutu_dinleyici
        if d is None:
            return None
        bekleme = (self.ayar.get("kusursuz_kutu") or {}).get("bekleme_ms", 50) / 1000
        return d.bekle(kare.t_cekim, bekleme if d.taze_mi() else 0.0)

    def _yalniz_yon(self, gercek: list[float] | None, kare: Kare) -> Yon | None:
        """The direction block alone: its answer for the middle of the true box (only with the
        true direction to compare with, the person visible and the middle in the picture)."""
        if gercek is None or len(gercek) < 8 or gercek[4] < GORUNUR_PAY:
            return None
        u0, v0, u1, v1 = gercek[:4]
        u, v = (u0 + u1) / 2, (v0 + v1) / 2
        if not (0 <= u <= kare.genislik and 0 <= v <= kare.yukseklik) or u1 - u0 < 1 or v1 - v0 < 1:
            return None
        try:
            return yon_cagir(self.yon_blogu, Kutu(u0, v0, u1, v1, 1.0), kare)
        except Exception:  # the block's error is the frame's own business, not the metric's
            return None

    def _hizlar_ekle(self, hata_yuva: str | None, yon: Yon | None) -> None:
        """The slots that gave something in this frame (their rates, status v2)."""
        self.hizlar["kare_kaynagi"].ekle()
        if hata_yuva != "algilayici":
            self.hizlar["algilayici"].ekle()
            if hata_yuva != "hedef_secici":
                self.hizlar["hedef_secici"].ekle()
        if yon is not None:
            self.hizlar["pikselden_yon"].ekle()

    def model_karti(self) -> dict[str, Any] | None:
        """The model card of the detector in use (m08 requirement 9): its classes, person class and
        network input, with the scale and the grey border of the last frame in that input; None for
        a detector that is not a model."""
        from vision.algilama.yolo_cikti import letterbox_olcegi

        kart = getattr(self.algilayici, "kart", None)
        if not isinstance(kart, dict):
            return None
        kart = dict(kart)
        siniflar = kart.get("classes")
        if isinstance(siniflar, list):
            kart["classes"] = [str(ad)[:32] for ad in siniflar[:100]]
        giris = kart.get("input")
        kart.setdefault("scale", None)
        kart.setdefault("offset", None)
        if giris and self.son is not None:
            olcek = letterbox_olcegi(self.son.kare.genislik, self.son.kare.yukseklik, tuple(giris))
            kart["scale"], kart["offset"] = round(olcek.r, 4), [olcek.sol, olcek.ust]
        return kart

    # --- the face of the interface: status and requests ------------------------------------------

    def yuz_ac(self) -> None:
        """Opens the status (UDP 5610) and the setting channel (UDP 5611) of the profile."""
        self.durum_yayini = DurumYayini(self.ayar["durum"]["adresler"])
        try:
            self.komut_kanali = KomutKanali(self.ayar["komut"]["adres"])
        except KomutError as hata:
            self.yaz(f"HATA: {hata}; zincir ayar kanalı olmadan çalışıyor")
            self.olay("ayar kanalı açılamadı", str(hata))

    def ayarlar(self) -> dict[str, Any]:
        """The settings now (the answers of the channel, the status)."""
        return {
            "kip": self.kip,
            "gecis": None if self.gecis is None else self.gecis["durum"],
            "gecikme_ms": self.bozucu.gecikme_ms,
            "her": self.bozucu.her,
            "gorunen_esigi": getattr(self.algilayici, "gorunen_esigi", None),
            "guven": getattr(self.algilayici, "guven", None),
            "model": self._model_bilgisi(),
            "son_takas": self.son_takas,
            "en_eski_s": self.golge_gonderici.en_eski_s,
            "bloklar": {
                "algilayici": self.algilayici.ad,
                "hedef_secici": self.secici.ad,
                "pikselden_yon": self.yon_blogu.ad,
            },
            "kayit": None if self.kayit is None else str(self.kayit.klasor),
            "oynatma": self.kaynak.oynatma_durumu() if self.oynatma else None,
            "preset": self.preset.durum(bolumler(self)),
        }

    def _model_bilgisi(self) -> dict[str, Any] | None:
        """The model file in use (m08): its name, file and full sha256; None for other kinds."""
        a = self.algilayici
        if getattr(a, "tur", None) not in MODEL_TURLERI:
            return None
        return {"ad": a.ad, "dosya": str(a.dosya), "sha256": getattr(a, "sha256", None)}

    def _durum_gonder(self) -> None:
        if self.durum_yayini is not None:
            self.durum_yayini.gonder(durum_paketi(self))
            self._son_durum = time.monotonic()

    def _istekler(self) -> None:
        if self.komut_kanali is None:
            return
        kanal = self.komut_kanali
        for istek, neden, gonderen in kanal.oku():

            def cevap(
                tamam: bool,
                mesaj: str,
                ek: dict[str, Any] | None = None,
                istek: Any = istek,
                gonderen: Any = gonderen,
            ) -> None:
                yanit = {"tamam": tamam, "mesaj": mesaj, "ayarlar": self.ayarlar(), **(ek or {})}
                if isinstance(istek, dict) and "no" in istek:
                    yanit["no"] = istek["no"]
                kanal.cevapla(gonderen, yanit)

            if istek is None:
                cevap(False, neden)
            else:
                self.istek_isle(istek, cevap)

    def _kilitli(self) -> bool:
        """The swap lock of the profile (pi): PX4 armed, or its state not known."""
        if self.ayar["takas_kilidi"] != "arm":
            return False
        mav = self.mavlink
        return mav is None or not mav.px4_bagli or mav.armed is not False

    def istek_isle(self, istek: dict[str, Any], cevap: Cevap) -> None:
        """One request of the setting channel, at the frame boundary; the answer to cevap."""
        komut = istek["komut"]

        def cevapla(tamam: bool, mesaj: str, ek: dict[str, Any] | None = None) -> None:
            if komut != "durum":
                self.olay(f"{komut} {'kabul' if tamam else 'ret'}", mesaj)
            if ek:
                cevap(tamam, mesaj, ek)
            else:
                cevap(tamam, mesaj)

        if komut == "durum":
            cevapla(True, "zincir çalışıyor")
            return
        if (
            self._kilitli()
            and komut not in DEGISTIRMEYEN_ISTEKLER
            and not (komut == "kip" and istek.get("kip") == "golge")
            and not (komut == "compare" and istek.get("dur"))
        ):
            cevapla(False, KILIT_MESAJI)
            return
        if komut == "ayar":
            self._ayar_iste(istek.get("ad"), istek.get("deger"), cevapla, istek.get("yuva"))
        elif komut == "kip":
            kip = istek.get("kip")
            if kip not in ("golge", "etkin"):
                cevapla(False, "istenen 'golge' (shadow mode) ya da 'etkin' (active mode) olmalı")
            else:
                self.kip_iste(kip, cevap=cevap)  # kip_iste writes its own event
        elif komut == "blok":
            self._blok_iste(istek.get("blok"), istek.get("yol"), cevapla)
        elif komut == "kayit":
            self._kayit_degistir(istek.get("klasor"), cevapla)
        elif komut == "model":
            self._model_iste(istek.get("yol"), istek.get("sinif"), cevapla)
        elif komut in OYNATMA_ISTEKLERI:
            self._oynatma_iste(komut, istek, cevapla)
        elif komut == "compare":
            self._karsilastir_iste(istek, cevapla)
        elif komut == "template":
            self._sablon_iste(istek, cevapla)
        elif komut in ("save", "save_as"):
            self._kaydet_iste(komut, istek, cevapla)
        elif komut == "revert":
            self._geri_al_iste(cevapla)
        elif komut == "presets":
            from vision.zincir.preset import preset_listesi

            liste = preset_listesi()
            kendi = sum(1 for p in liste if p["kaynak"] == "kendi")
            mesaj = f"{len(liste) - kendi} preset ortak (repoda), {kendi} kişisel"
            cevapla(True, mesaj, {"presetler": liste})
        else:
            cevapla(
                False,
                f"bilinmeyen istek: {komut!r} (durum, ayar, kip, blok, kayit, model, play, pause, "
                "seek, speed, compare, template, save, save_as, revert, presets)",
            )

    def _sablon_iste(self, istek: dict[str, Any], cevapla: Cevap) -> None:
        """template (spec §28): the template of a slot copied into ~/auto-follow-bloklar/ (never
        over a file); the answer has the copy's path and its card. The chain itself does not
        change: the copy is put in with a blok request."""
        from vision.zincir.sablon import SablonError, kopya_mesaji, sablon_kopyala

        ad = istek.get("ad")
        if ad is not None and not isinstance(ad, str):
            cevapla(False, f"ad bir metin olmalı, verilen: {ad!r}")
            return
        try:
            sonuc = sablon_kopyala(istek.get("yuva"), ad)
        except SablonError as hata:
            cevapla(False, str(hata), {"oneri": hata.oneri} if hata.oneri else None)
            return
        cevapla(True, kopya_mesaji(sonuc), {k: sonuc[k] for k in ("yol", "yuva", "kart")})

    # --- the preset: Farklı kaydet, Kaydet, Geri al (spec §30) -----------------------------------

    def _kaydet_iste(self, komut: str, istek: dict[str, Any], cevapla: Cevap) -> None:
        """save_as: the slots now as the user's own preset <ad> (never over a file without
        ustune_yaz: true); save: over the user's own preset in use only (never over git's). The
        chain's preset is then the saved one: Geri al comes back here."""
        from vision.zincir.preset import (
            PresetError,
            ad_denetle,
            degismis_hatasi,
            kaydet_nedeni,
            kendi_klasoru,
            preset_yaz,
        )
        from vision.zincir.sablon import kisa_yol

        p = self.preset
        try:
            if komut == "save":
                neden = kaydet_nedeni(p.ad, p.kaynak, p.yol)
                if neden is not None:
                    cevapla(False, neden)
                    return
                if not p.satirlar(bolumler(self)):
                    cevapla(True, f"değişiklik yok: {kisa_yol(p.yol or '')} değiştirilmedi")
                    return
                ustune = istek.get("ustune_yaz", False)
                if not isinstance(ustune, bool):
                    raise PresetError(f"ustune_yaz true ya da false olmalı, verilen: {ustune!r}")
                degismis = p.degismis()  # changed by hand since: not written over silently
                if degismis is not None and not ustune:
                    raise degismis_hatasi(p, degismis)
                yol = Path(str(p.yol))
                # one opened from the folder of before is saved into today's: over nothing there
                yerinde = yol.resolve().parent == kendi_klasoru().resolve()
                sonuc = preset_yaz(self, yol.stem, ustune_yaz=ustune or yerinde, kaydet=True)
            else:
                ustune, aciklama = istek.get("ustune_yaz", False), istek.get("aciklama")
                if not isinstance(ustune, bool):
                    raise PresetError(f"ustune_yaz true ya da false olmalı, verilen: {ustune!r}")
                if aciklama is not None and not isinstance(aciklama, str):
                    raise PresetError(f"aciklama bir metin olmalı, verilen: {aciklama!r}")
                ad = ad_denetle(istek.get("ad"))
                sonuc = preset_yaz(self, ad, ustune_yaz=ustune, aciklama=aciklama)
        except PresetError as hata:
            cevapla(False, str(hata), hata.ek())
            return
        taban = self.preset
        self.preset = PresetDurumu(
            sonuc["ad"], "kendi", sonuc["yol"], bolumler(self), sonuc["veri"], sonuc["sha256"]
        )
        # the blocks now are the preset's own ("yerlesik" of a blok request, what Geri al takes)
        eski = self.yerlesik
        self.yerlesik = {y: getattr(self, oz) for y, oz in BLOK_OZNITELIKLERI.items()}
        for yuva, blok in eski.items():
            if blok is not self.yerlesik[yuva] and hasattr(blok, "kapat"):
                blok.kapat()  # a detector process nothing uses any more
        self.olay(
            "preset kaydedildi",
            f"{sonuc['yol']} sha256 {sonuc['sha256']}; taban {taban.ad} ({taban.kaynak})",
        )
        cevapla(
            True,
            f"preset kaydedildi: {kisa_yol(sonuc['yol'])} (açmak için: vision_zinciri "
            f"{sonuc['ad']})",
            {"yol": sonuc["yol"], "sha256": sonuc["sha256"]},
        )

    def _yerlesik_algilayici_var(self) -> bool:
        """Whether the preset's own detector object can be put back (a model swap closes it)."""
        yer = self.yerlesik["algilayici"]
        if getattr(yer, "_kapandi", False):
            return False
        surec = getattr(yer, "surec", None)
        if surec is not None and not surec.is_alive():
            return False
        ref = self.preset.bolumler["algilayici"]
        from vision.zincir.preset import blok_bolumu

        return kimlik(blok_bolumu("algilayici", yer)) == kimlik(ref)

    def _geri_al_iste(self, cevapla: Cevap) -> None:
        """revert: back to the preset chosen last (at the start, or saved last). A detector that a
        model swap closed is built again from the preset's section in a thread (the frames go on)
        and everything is taken back together at a frame boundary; else at once."""
        if self._blok_isi is not None:
            cevapla(False, "bir blok değişimi zaten sürüyor")
            return
        satirlar = self.preset.satirlar(bolumler(self))
        if not satirlar:
            cevapla(True, f"değişiklik yok: {self.preset.ad} zaten çalışıyor", {"geri_alinan": []})
            return
        if all(s["slot"] != "algilayici" for s in satirlar) or self._yerlesik_algilayici_var():
            self._geri_al(None, cevapla)
            return
        bolum = dict(self.preset.bolumler["algilayici"])
        boyut = (int(self.kamera["yukseklik"]), int(self.kamera["genislik"]))
        is_bilgisi: dict[str, Any] = {
            "blok": "algilayici", "cevapla": cevapla, "sonuc": None, "geri_al": True,
        }  # fmt: skip

        def calis() -> None:
            try:
                if bolum["tur"] not in (*MODEL_TURLERI, "dosya"):
                    raise ValueError(f"'{bolum['tur']}' yeniden kurulamaz")
                yeni = SurecAlgilayici(bolum, boyut)
            except Exception as hata:  # never leave the swap slot taken: nothing changes
                is_bilgisi["sonuc"] = (False, f"{type(hata).__name__}: {hata}", None)
                return
            is_bilgisi["sonuc"] = (True, "", yeni)

        self._blok_isi = is_bilgisi
        threading.Thread(target=calis, name="geri_al", daemon=True).start()

    def _geri_al(self, algilayici: Any, cevapla: Cevap) -> None:
        """Takes every changed slot back to the preset at this frame boundary; algilayici: the
        preset's detector built again (None: its own object is put back)."""
        ref = self.preset.bolumler
        satirlar = self.preset.satirlar(bolumler(self))
        if algilayici is not None:
            eski = self.yerlesik["algilayici"]
            self.yerlesik["algilayici"] = algilayici
            if eski is not self.algilayici and hasattr(eski, "kapat"):
                eski.kapat()
        for satir in satirlar:
            yuva, hedef = satir["slot"], ref[satir["slot"]]
            if yuva == "bozucu":
                self.bozucu.ayarla(gecikme_ms=hedef["gecikme_ms"], her=hedef["her"])
                continue
            blok = self.yerlesik[yuva]
            if isinstance(hedef.get("ayarlar"), dict) and isinstance(
                getattr(blok, "ayarlar", None), dict
            ):
                blok.ayarlar = dict(hedef["ayarlar"])  # the preset's AYARLAR values
            for ad in CANLI_ALANLAR:
                if ad != "ayarlar" and ad in hedef and hasattr(blok, ad):
                    setattr(blok, ad, hedef[ad])
            if blok is not getattr(self, BLOK_OZNITELIKLERI[yuva]):
                self._blok_tak(yuva, blok)
                self._blok_olayi(yuva, blok, yerlesik=True)
        geri = [{"slot": s["slot"], "ad": s["ad"], "tur": s["tur"]} for s in satirlar]
        metin = ", ".join(
            f"{s['ad']} ({'canlı' if s['tur'] == 'canli' else 'yeniden başladı'})" for s in geri
        )
        self.olay(
            "geri alındı",
            ", ".join(f"{s['slot']} ({s['tur']})" for s in geri)
            + f"; preset {self.preset.yol or self.preset.ad}",
        )
        cevapla(True, f"geri alındı (preset {self.preset.ad}): {metin}", {"geri_alinan": geri})

    def _oynatma_iste(self, komut: str, istek: dict[str, Any], cevapla: Cevap) -> None:
        """play, pause, seek, speed of a playback (spec §23); the answer carries its position."""
        if not self.oynatma:
            cevapla(False, f"kayıttan oynatma yok (kamera: {self.ayar['kare_kaynagi']['tur']})")
            return
        k = self.kaynak
        try:
            if komut == "play":
                k.oynat()
                mesaj = f"oynatılıyor ({HIZ_METINLERI[k.hiz]})"
            elif komut == "pause":
                k.duraklat()
                mesaj = f"duraklatıldı (kare {k.son_i})"
            elif komut == "seek":
                i = k.git(istek.get("kare_no"), istek.get("t"))
                mesaj = (
                    f"gidildi: kare {i} / {k.deneme.toplam}, t = {sayi(k.deneme.t_kare(i), 3)} sn"
                )
            else:
                k.hiz_sec(istek.get("hiz"))
                mesaj = HIZ_METINLERI[k.hiz]
        except ValueError as hata:
            cevapla(False, str(hata))
            return
        cevapla(True, mesaj, {"oynatma": k.oynatma_durumu()})

    def _karsilastir_iste(self, istek: dict[str, Any], cevapla: Cevap) -> None:
        """compare (spec §24, §24b): on a record (default; a process of its own) or live (the
        cheap slots, tur: canli); dur: true stops the one running."""
        from vision.zincir.karsilastir import KarsilastirmaSureci
        from vision.zincir.tarif import TarifError

        simdiki = self.karsilastirma
        suruyor = simdiki is not None and simdiki.suruyor
        if istek.get("dur"):
            if not suruyor:
                cevapla(False, "süren bir karşılaştırma yok")
                return
            simdiki.durdur()
            self.olay("karşılaştırma durduruldu", simdiki.tanim)
            cevapla(True, "karşılaştırma durduruldu", {"karsilastirma": simdiki.durum()})
            return
        tur = istek.get("tur", "kayittan")
        if tur == "canli" and suruyor and simdiki.tur == "canli" and istek.get("b") is None:
            simdiki.durdur()
            self.olay("karşılaştırma durduruldu", simdiki.tanim)
            cevapla(True, "canlı karşılaştırma durdu", {"karsilastirma": simdiki.durum()})
            return
        if suruyor:
            cevapla(False, "bir karşılaştırma zaten sürüyor (durdurmak için dur: true)")
            return
        try:
            if tur == "canli":
                from vision.zincir.canli_karsilastirma import CanliKarsilastirma

                yeni = CanliKarsilastirma.kur(self, istek.get("yuva"), istek.get("b"))
            elif tur == "kayittan":
                deneme = istek.get("deneme")
                if deneme is None and self.oynatma:
                    deneme = str(self.kaynak.deneme.klasor)
                if not isinstance(deneme, str):
                    raise ValueError("deneme klasörü gerekli (kayıttan oynatmada o anki deneme)")
                yeni = KarsilastirmaSureci.baslat(
                    deneme,
                    istek.get("yuva"),
                    istek.get("a"),
                    istek.get("b"),
                    istek.get("cikti"),
                    self.ayar["kayit"]["karsilastirma"],
                    istek.get("taban"),
                )
            else:
                raise ValueError("tur 'kayittan' ya da 'canli' olmalı")
        except (TarifError, ValueError, OSError) as hata:
            cevapla(False, str(hata))
            return
        self.karsilastirma = yeni
        self.yaz(f"Karşılaştırma başladı: {yeni.tanim}")
        self.olay("karşılaştırma başladı", yeni.tanim)
        cevapla(True, f"karşılaştırma başladı: {yeni.tanim}", {"karsilastirma": yeni.durum()})

    def _ayar_iste(self, ad: Any, deger: Any, cevapla: Cevap, yuva: Any = None) -> None:
        """A live setting: from the next frame on. With yuva (a slot) and a name that is not one
        of the slot's built-in settings: a setting of the AYARLAR of the block file in that slot."""
        if yuva is not None:
            if yuva not in SLOTLAR:
                cevapla(False, f"bilinmeyen slot: {yuva!r} ({', '.join(SLOTLAR)})")
                return
            if ad not in AYAR_SINIRLARI.get(yuva, {}):
                self._dosya_ayari_iste(yuva, ad, deger, cevapla)
                return
        try:
            if ad in ("gecikme_ms", "her"):
                if not self.ayar["bozucu_izni"]:
                    raise ValueError(f"bozucu '{self.ayar['profil']}' profilinde kapalı")
                self.bozucu.ayarla(**{ad: deger})
                metin = f"gecikme {deger:g} ms" if ad == "gecikme_ms" else f"her {deger}"
            elif ad == "gorunen_esigi":
                if not hasattr(self.algilayici, "gorunen_esigi"):
                    raise ValueError("görünen kısım eşiği yalnız ground truth kutusunda var")
                if isinstance(deger, bool) or not isinstance(deger, (int, float)):
                    raise ValueError("görünen kısım eşiği bir sayı olmalı")
                alt, ust = AYAR_SINIRLARI["algilayici"]["gorunen_esigi"]
                if not alt <= deger <= ust:
                    raise ValueError(
                        f"görünen kısım eşiği {sayi(alt, 2)} ile {ust:g} arasında olmalı"
                    )
                self.algilayici.gorunen_esigi = float(deger)
                metin = f"görünen {sayi(deger, 2)}"
            elif ad == "guven":
                eski = getattr(self.algilayici, "guven", None)
                if eski is None:
                    raise ValueError(
                        "confidence eşiği yalnız model algılayıcısında var "
                        "(opencv_onnx, ultralytics_pt)"
                    )
                yeni = guven_denetle(deger)
                self.algilayici.guven = yeni  # the next frame's boxes (the process is not touched)
                metin = f"confidence eşiği {sayi(yeni, 2)} (önceki {sayi(eski, 2)})"
            else:
                raise ValueError(f"bilinmeyen ayar: {ad!r} (gecikme_ms, her, gorunen_esigi, guven)")
        except (TypeError, ValueError) as hata:
            cevapla(False, str(hata))
            return
        cevapla(True, f"{metin} (sonraki kareden)")

    def _dosya_ayari_iste(self, yuva: str, ad: Any, deger: Any, cevapla: Cevap) -> None:
        """A setting of the AYARLAR of the block file in a slot (spec §14), within its limits."""
        blok = getattr(self, BLOK_OZNITELIKLERI[yuva]) if yuva in BLOK_OZNITELIKLERI else None
        baslik = getattr(blok, "baslik", None) or {}
        tanimlar = baslik.get("ayarlar") or {}
        adi = BLOK_ADLARI.get(yuva, yuva)
        if ad not in tanimlar:
            liste = f" (ayarlar: {', '.join(tanimlar)})" if tanimlar else ""
            cevapla(False, f"{adi} bloğunda {ad!r} ayarı yok{liste}")
            return
        tanim = tanimlar[ad]
        sayi_mi = isinstance(deger, (int, float)) and not isinstance(deger, bool)
        if not sayi_mi or not math.isfinite(deger):
            cevapla(False, f"{ad} bir sayı olmalı")
            return
        if not tanim["en_az"] <= deger <= tanim["en_cok"]:
            sinir = f"{tanim['en_az']:g} ile {tanim['en_cok']:g}".replace(".", ",")
            cevapla(False, f"{ad} {sinir} arasında olmalı")
            return
        blok.ayarlar[ad] = deger
        metin = f"{deger:g}".replace(".", ",")
        cevapla(True, f"{adi} {ad} {metin} (sonraki kareden)")

    def _blok_iste(self, blok: Any, yol: Any, cevapla: Cevap) -> None:
        """A block from a .py file (tried first in a process of its own, in a thread: the frames go
        on meanwhile; taken at the next frame boundary) or the recipe's own ("yerlesik")."""
        if blok not in BLOK_ADLARI:
            cevapla(False, "blok 'hedef_secici', 'pikselden_yon' ya da 'algilayici' olmalı")
            return
        if self._blok_isi is not None:
            cevapla(False, "bir blok değişimi zaten sürüyor")
            return
        if yol == "yerlesik":
            yeni = self.yerlesik[blok]
            self._blok_tak(blok, yeni)
            self._blok_olayi(blok, yeni, yerlesik=True)
            cevapla(True, f"{BLOK_ADLARI[blok]} {yeni.ad} (yerleşik)")
            return
        if not isinstance(yol, str) or not yol.endswith(".py"):
            cevapla(False, "yol bir .py dosyası ya da 'yerlesik' olmalı")
            return
        if not Path(yol).is_file():
            cevapla(False, f"{yol} dosyası yok")
            return
        is_bilgisi: dict[str, Any] = {"blok": blok, "cevapla": cevapla, "sonuc": None}

        def calis() -> None:
            durum, neden, sure = dene(blok, yol, self.kamera, self.blok_deneme_s)
            if durum != "HAZIR":
                is_bilgisi["sonuc"] = (False, neden, None)
                return
            try:
                yeni = self._blok_kur(blok, yol)
            except Exception as hata:  # it passed the check but cannot be built here
                is_bilgisi["sonuc"] = (False, f"{type(hata).__name__}: {hata}", None)
                return
            is_bilgisi["sonuc"] = (
                True,
                f"{BLOK_ADLARI[blok]} {yeni.ad} ({sayi(sure)} sn'de sınandı)",
                yeni,
            )

        self._blok_isi = is_bilgisi
        threading.Thread(target=calis, name="blok_denemesi", daemon=True).start()

    def _blok_kur(self, blok: str, yol: str) -> Any:
        if blok == "hedef_secici":
            return DosyaSecici(yol)
        if blok == "pikselden_yon":
            return DosyaYon(yol, self.kamera)
        boyut = (int(self.kamera["yukseklik"]), int(self.kamera["genislik"]))
        return SurecAlgilayici({"tur": "dosya", "yol": yol}, boyut)

    def _model_iste(self, yol: Any, sinif: Any, cevapla: Cevap) -> None:
        """m08 "Model yükle": a model file checked (model_denetimi), loaded and tried in a new
        detector process in a thread while the frames go on with the old model, then taken at a
        frame boundary (the old process closes). A refusal leaves the old model running."""
        if self._blok_isi is not None:
            cevapla(False, "bir blok değişimi zaten sürüyor")
            return
        if not isinstance(yol, str) or not yol:
            cevapla(False, "yol bir model dosyası olmalı (.onnx ya da .pt)")
            return
        if sinif is not None and (isinstance(sinif, bool) or not isinstance(sinif, int)):
            cevapla(False, f"sinif bir tam sayı olmalı, verilen: {sinif!r}")
            return
        try:
            tur = on_denetim(yol, self.ayar["profil"], self.ayar.get("izinli_algilayicilar"))
        except ModelError as hata:
            cevapla(False, str(hata))
            return
        ayar = self._model_ayari(tur, yol, sinif)
        boyut = (int(self.kamera["yukseklik"]), int(self.kamera["genislik"]))
        is_bilgisi: dict[str, Any] = {
            "blok": "algilayici",
            "cevapla": cevapla,
            "sonuc": None,
            "model": True,
            "t0": time.monotonic(),
            "sayaclar": self._takas_sayaclari(),
        }

        def calis() -> None:
            try:
                yeni = SurecAlgilayici(ayar, boyut)
            except AlgilayiciError as hata:
                ek = None if hata.siniflar is None else {"siniflar": hata.siniflar}
                is_bilgisi["sonuc"] = (False, str(hata), None, ek)
                return
            except Exception as hata:  # never leave the swap slot taken: the old model goes on
                is_bilgisi["sonuc"] = (False, f"{type(hata).__name__}: {hata}", None, None)
                return
            sure = time.monotonic() - is_bilgisi["t0"]
            mesaj = f"model {yeni.ad} ({sayi(sure)} sn'de yüklendi ve sınandı)"
            is_bilgisi["sonuc"] = (True, mesaj, yeni, None)

        self._blok_isi = is_bilgisi
        threading.Thread(target=calis, name="model_denemesi", daemon=True).start()

    def _model_ayari(self, tur: str, yol: str, sinif: int | None) -> dict[str, Any]:
        """The detector settings of a new model: the kind's defaults, the recipe's (or the model
        in use's) threads and time limit, the live threshold of the moment."""
        onceki = getattr(self.algilayici, "ayar", None) or {}
        tarifteki = self.ayar["algilayici"]
        ayar = dict(TUR_VARSAYILAN["algilayici"][tur])
        for kaynak in (tarifteki, onceki):
            if kaynak.get("tur") in MODEL_TURLERI:
                for alan in ("is_parcacigi", "baslama_s"):
                    if alan in kaynak:
                        ayar[alan] = kaynak[alan]
        guven = getattr(self.algilayici, "guven", None)
        ayar.update(
            tur=tur,
            model=yol,
            sinif=sinif,
            guven=VARSAYILAN_GUVEN if guven is None else guven,
        )
        return ayar

    def _takas_sayaclari(self) -> dict[str, int]:
        return {
            "islenen": self.sayaclar["islenen"],
            "hata": self.sayaclar["hata"],
            "atlanan": int(self.kaynak.sayaclar().get("atlanan", 0)),
        }

    def _model_tak(self, yeni: Any, isi: dict[str, Any]) -> None:
        """Puts a new model in at this frame boundary; the old model process closes (also the
        recipe's own: "yerlesik" is then the new model). The swap's time and frames: an event and
        the status (son_takas)."""
        eski = self.algilayici
        self.algilayici = yeni
        self.durdu, self.hata_baslangic = False, None
        if getattr(eski, "tur", None) in MODEL_TURLERI or isinstance(eski, SurecAlgilayici):
            if eski is self.yerlesik["algilayici"]:
                self.yerlesik["algilayici"] = yeni
            eski.kapat()
        once, simdi = isi["sayaclar"], self._takas_sayaclari()
        self.son_takas = {
            "model": yeni.ad,
            "sure_s": round(time.monotonic() - isi["t0"], 3),
            "islenen": simdi["islenen"] - once["islenen"],
            "atlanan": simdi["atlanan"] - once["atlanan"],
            "hatali": simdi["hata"] - once["hata"],
            "ilk_ms": round(float(getattr(yeni, "ilk_ms", 0.0)), 1),
        }
        t = self.son_takas
        self.olay(
            "model takası",
            f"{yeni.ad} sha256 {getattr(yeni, 'sha256', '?')}; {sayi(t['sure_s'], 2)} sn; bu "
            "sürede "
            f"{t['islenen']} kare eski modelle işlendi, {t['atlanan']} kare atlandı, "
            f"{t['hatali']} hatalı kare",
        )

    def _blok_bakimi(self) -> None:
        """Takes a block whose check has ended, at this frame boundary, and answers."""
        isi = self._blok_isi
        if isi is None or isi["sonuc"] is None:
            return
        self._blok_isi = None
        if isi.get("geri_al"):
            tamam, mesaj, yeni = isi["sonuc"]
            if tamam:
                self._geri_al(yeni, isi["cevapla"])
            else:
                isi["cevapla"](
                    False,
                    f"geri alınamadı: preset'in algılayıcısı kurulamadı ({mesaj}); bir şey "
                    "değişmedi",
                )
            return
        if isi.get("model"):
            tamam, mesaj, yeni, ek = isi["sonuc"]
            if tamam:
                self._model_tak(yeni, isi)
            if ek:
                isi["cevapla"](tamam, mesaj, ek)
            else:
                isi["cevapla"](tamam, mesaj)
            return
        tamam, mesaj, yeni = isi["sonuc"]
        if tamam:
            self._blok_tak(isi["blok"], yeni)
            self._blok_olayi(isi["blok"], yeni, yerlesik=False)
        isi["cevapla"](tamam, mesaj)

    def _blok_olayi(self, blok: str, yeni: Any, yerlesik: bool) -> None:
        """The event of a block put in: the slot, the file's full path and full sha256 (tasarim
        4.4: "blok, dosya, sha256"; spec §30), or the name of a built-in block."""
        dosya, sha = getattr(yeni, "dosya", None), getattr(yeni, "sha256", None)
        metin = f"{blok}: {dosya} sha256 {sha}" if dosya and sha else f"{blok}: {yeni.ad}"
        self.olay("blok takıldı", metin + (" (preset'in kendi bloğu)" if yerlesik else ""))

    def _blok_tak(self, blok: str, yeni: Any) -> None:
        """Puts a block in; a chain stopped for failing blocks sends again (spec requirement 9)."""
        oznitelik = BLOK_OZNITELIKLERI[blok]
        eski = getattr(self, oznitelik)
        setattr(self, oznitelik, yeni)
        if blok == "hedef_secici":
            self.onceki = None
        self.durdu, self.hata_baslangic = False, None
        if eski is not yeni and eski not in self.yerlesik.values() and hasattr(eski, "kapat"):
            eski.kapat()  # a detector process of an earlier file

    def _kayit_degistir(self, klasor: Any, cevapla: Cevap) -> None:
        """Ö1: the record goes on in another folder (the trial folder of step 4), without a
        restart; None: a new default folder."""
        if self.kayit_kur is None:
            cevapla(False, "bu zincirde kayıt klasörü değiştirilemez")
            return
        if klasor is not None and not isinstance(klasor, str):
            cevapla(False, "klasor bir yol ya da null olmalı")
            return
        try:
            yeni = self.kayit_kur(klasor)
        except (KayitError, OSError) as hata:
            simdiki = "kayıt yok" if self.kayit is None else "kayıt eski klasörde sürüyor"
            cevapla(False, f"{hata}; {simdiki}")
            return
        eski, t = self.kayit, self.kaynak.simdi()
        self._kayda(lambda kayit: kayit.olay(t, "kayıt klasörü değişti", f"yeni: {yeni.klasor}"))
        self._kayda(lambda kayit: kayit.kapat())
        self.kayit = yeni
        onceki = eski.klasor if eski else "-"
        self._kayda(lambda kayit: kayit.olay(t, "zincirin kaydı bu klasörde", f"önceki: {onceki}"))
        if self.kayit is None:
            cevapla(False, f"{yeni.klasor} klasörüne yazılamıyor; kayıt yok, zincir sürüyor")
            return
        self.yaz(f"Kayıt artık: {yeni.klasor}")
        cevapla(True, f"kayıt artık {yeni.klasor}")

    # --- sending --------------------------------------------------------------------------------

    def _gonderimler(self, simdi: float | None = None) -> None:
        """Sends (or, in the shadow, counts) the messages the disturber has made due by simdi [s,
        the source's clock; None: now]."""
        if simdi is None:
            simdi = self.kaynak.simdi()
        if getattr(self.karsilastirma, "tur", None) == "canli":
            self.karsilastirma.gonderim_bak(simdi)
        for sonuc in self.bozucu.hazir(simdi):
            sonuc.yas_ms = 1000.0 * (simdi - sonuc.kare.t_cekim)
            gonderici = self.gonderici
            try:
                sonuc.seq = gonderici.gonder(
                    sonuc.kare.t_cekim, sonuc.yon, sonuc.hedef_var, sonuc.yas_ms
                )
            except GonderimError as hata:
                sonuc.karar, sonuc.seq = hata.tur, None
                self.metrikler.ret_ekle(sonuc.kare.t_cekim, hata.tur)
                self.sayaclar[hata.tur] += 1
                if self.sayaclar[hata.tur] in (1, 10, 100) or self.sayaclar[hata.tur] % 1000 == 0:
                    _log.warning("gönderilmedi (%d. kez): %s", self.sayaclar[hata.tur], hata)
                self._af_los_yaz(sonuc, False, simdi)
                continue
            if gonderici.gercek:
                self.sayaclar["gonderilen"] += 1
            self.hizlar["gonderici"].ekle()
            self.metrikler.gonderim_ekle(sonuc.kare.t_cekim, sonuc.yas_ms, gonderici.gercek)
            self.son_gonderim = sonuc
            self._af_los_yaz(sonuc, gonderici.gercek, simdi)

    def kayit_sonu(self) -> None:
        """The end of a record (a playback): the decisions still waiting in Gecikme / gürültü go
        out at their own time, as they would have live (the clock goes on without frames; open
        loop): the last frames have their decisions. Once until the next jump."""
        if not self.oynatma or self._kuyruk_yazildi:
            return
        self._kuyruk_yazildi = True
        zamanlar = self.bozucu.zamanlar()
        for t in zamanlar:
            self._gonderimler(t)
        if zamanlar:
            self.olay(
                "kayıt sonu",
                f"Gecikme / gürültü'de bekleyen kararlar kendi zamanlarında yazıldı (son "
                f"{zamanlar[-1]:.3f} sn)",
            )

    def _af_los_yaz(self, sonuc: KareSonucu, gonderildi: bool, t_gonderim: float | None) -> None:
        t_duvar = time.monotonic() if t_gonderim is not None else None
        self._kayda(
            lambda kayit: kayit.satir(
                "af_los", af_los_satiri(sonuc, gonderildi, t_gonderim, t_duvar)
            )
        )

    # --- the kip --------------------------------------------------------------------------------

    def baslat(self) -> None:
        """At the start: the listening link of a profile that asks for it (pi), and the active kip
        if the recipe or --etkin asks for it (then PX4 is awaited without a time limit)."""
        if self.ayar["mavlink"]["golgede_dinle"] and not self.oynatma:
            self._baglanti_ac()
        if self.istenen_kip == "etkin":
            self.kip_iste("etkin", sinirsiz=True)

    def _baglanti_ac(self) -> str | None:
        """Opens the MAVLink link if it is not open; the Turkish reason when it cannot."""
        if self.mavlink is not None:
            return None
        if self.oynatma:  # spec §22: a playback never opens MAVLink
            return OYNATMA_PX4
        baglanti = self._gonderici_kur()
        try:
            baglanti.ac()
        except BaglantiError as hata:
            return str(hata)
        self.mavlink = baglanti
        return None

    def _baglanti_kapat(self) -> None:
        """Closes the link unless the profile listens in the shadow too."""
        if self.mavlink is not None and not self.ayar["mavlink"]["golgede_dinle"]:
            self.mavlink.kapat()
            self.mavlink = None

    def _golgeye_don(self) -> None:
        """The shadow kip now: a change under way is dropped, nothing goes to PX4 any more."""
        self.gecis = None
        if self.kip == "etkin":
            self.kip, self.gonderici = "golge", self.golge_gonderici
        self._baglanti_kapat()

    def kip_iste(self, kip: str, cevap: Cevap | None = None, sinirsiz: bool = False) -> None:
        """A request for a kip. The answer goes to cevap (and the terminal) when it is known: at
        once for the shadow and a refusal, after PX4's heartbeat and the silence for the active kip.
        Choosing a kip again lets a chain that stopped for failing blocks send again."""

        def cevapla(tamam: bool, mesaj: str) -> None:
            self.yaz(mesaj if tamam else f"HATA: {mesaj}")
            self.olay(f"kip {kip} {'kabul' if tamam else 'ret'}", mesaj)
            if cevap is not None:
                cevap(tamam, mesaj)

        self.durdu, self.hata_baslangic = False, None
        if kip == "golge":
            self._golgeye_don()
            cevapla(True, "Shadow mode: PX4'e hiçbir şey gönderilmez")
            return
        if self.oynatma:
            cevapla(False, OYNATMA_PX4)
            return
        if self.kip == "etkin":
            cevapla(True, "Zaten active mode'da: AF_LOS gönderiliyor")
            return
        if self.gecis is not None:
            cevapla(False, "active mode'a geçiş zaten sürüyor")
            return
        if self.kamera_ayni is False:
            cevapla(
                False,
                "kamera değerleri farklı: yanlış profil yanlış yön verir; shadow mode'da kalındı",
            )
            return
        neden = self._baglanti_ac()
        if neden is not None:
            cevapla(False, f"{neden}; shadow mode'da kalındı")
            return
        mav = self.ayar["mavlink"]
        self.gecis = {
            "durum": "baglaniyor",
            "son": None if sinirsiz else time.monotonic() + mav["kalp_atisi_bekle_s"],
            "cevapla": cevapla,
            "satir": time.monotonic(),
        }
        self.yaz(f"PX4 bekleniyor ({mav['baglanti']})...")

    def _gecis_bakimi(self) -> None:
        """Steps the shadow -> active change on (called between frames)."""
        g = self.gecis
        if g is None or self.mavlink is None:
            return
        mav = self.ayar["mavlink"]
        if g["durum"] == "baglaniyor":
            if self.mavlink.px4_bagli:
                g["durum"] = "susuyor"
                simdi = self.kaynak.simdi()
                g["saat"] = self.kaynak.simdi if simdi is not None else time.monotonic
                g["bitis"] = g["saat"]() + mav["susma_s"]
            elif g["son"] is not None and time.monotonic() > g["son"]:
                self.gecis = None
                self._baglanti_kapat()
                g["cevapla"](
                    False,
                    f"PX4'ten {mav['kalp_atisi_bekle_s']:g} sn içinde heartbeat gelmedi; shadow "
                    "mode'da kalındı",
                )
            elif time.monotonic() - g["satir"] >= BEKLEME_SATIRI_S:
                g["satir"] = time.monotonic()
                self.yaz(f"PX4 bekleniyor ({mav['baglanti']})...")
            return
        simdi = g["saat"]()
        if simdi is None or simdi < g["bitis"]:
            return
        self.gecis = None
        self.mavlink.seq, self.mavlink.son_t = 0, None  # the counter starts at 1
        self.kip, self.gonderici = "etkin", self.mavlink
        mesaj = "PX4 bulundu: AF_LOS gönderiliyor (active mode)"
        if self.golge is not None and self.golge.uyari:  # K1: the warning goes with the answer
            ortanca = self.golge.ortanca  # None: too few values in the window, the warning stays on
            mesaj += (
                "; UYARI: shadow mode'da yön farkı uyarısı sürüyor (pencerede yeterli değer yok)"
                if ortanca is None
                else f"; UYARI: shadow mode'da yön farkı medyanı {sayi(ortanca, 2)}°"
            )
        g["cevapla"](True, mesaj)

    def olay(self, olay: str, not_: str = "") -> None:
        """An event in olaylar.txt on the source's clock (and the status's son_olay)."""
        self.son_olay = f"{olay}: {not_}" if not_ else olay
        self._kayda(lambda kayit: kayit.olay(self.kaynak.simdi(), olay, not_))

    def yaz(self, metin: str) -> None:
        """A line on the terminal; a log on a full disk or a closed terminal stops nothing."""
        with contextlib.suppress(OSError):
            self._yaz(metin)

    def _kayda(self, islem: Callable[[Any], object]) -> None:
        """One write to the record. A record that cannot be written any more (disk full, folder
        deleted) is closed and said once; the chain and the AF_LOS go on without it."""
        kayit = self.kayit
        if kayit is None:
            return
        try:
            islem(kayit)
        except OSError as hata:
            self.kayit = None
            with contextlib.suppress(OSError):
                kayit.kapat()
            neden = f"{yazma_nedeni(hata)} ({kayit.klasor})"
            self.son_olay = f"kayıt yazılamıyor: {neden}"
            self.yaz(f"HATA: kayıt yazılamıyor: {neden}; kayıt durdu, zincir sürüyor")

    # --- periodic work --------------------------------------------------------------------------

    def bakim(self) -> None:
        """Between frames: the clock of the source, PX4's messages, the kip change, the delayed
        messages, the camera check, the terminal line."""
        self.kaynak.bak()
        if self.mavlink is not None:
            self.mavlink.oku()
        self._gecis_bakimi()
        self._blok_bakimi()
        self._istekler()
        self._gonderimler()
        if self.karsilastirma is not None:
            olay = self.karsilastirma.bakim()
            if olay is not None:
                self.yaz(olay)
                self.olay("karşılaştırma", olay)
        if self.oynatma:
            self.oynatma_sonu()
        if time.monotonic() - self._son_durum >= DURUM_ARALIGI_S:
            self._durum_gonder()
        self._kamera_bak()
        if time.monotonic() - self._ekran >= EKRAN_ARALIGI_S:
            self._ekran_satiri()

    def oynatma_sonu(self) -> None:
        """When the record has been played to its end, once (between frames, and after the last
        frame of a run that ends with it): the disturber's waiting decisions, a video shorter than
        its list, one line (the run waits for a request, or ends)."""
        if self.kaynak.durum != "bitti" or self._bitti_yazildi:
            return
        self._bitti_yazildi = True
        self.kayit_sonu()
        kisa = self.kaynak.kisa_video_notu()  # the video ended before its list
        if kisa is not None:
            self.yaz(f"UYARI: {kisa}")
        if self.kaynak.bitince == "bekle":
            self.yaz(
                f"Kayıt bitti ({self.kaynak.deneme.toplam} kare): baştan oynatmak ya da bir kareye "
                "gitmek için vision_ayar oynat / git; kapatmak için Ctrl+C."
            )
        self.olay(
            "kayıt bitti",
            f"{self.sayaclar['islenen']} kare işlendi" + (f"; {kisa}" if kisa else ""),
        )

    def _kamera_bak(self) -> None:
        """The camera check once the source tells its camera, and again whenever it tells another
        one (the sim opened again with the other size while the chain runs)."""
        bilgi = self.kaynak.kamera_bilgisi
        if bilgi is not None and bilgi != self._denetlenen_kamera:
            self._denetlenen_kamera = bilgi
            self._kamera_denetle(bilgi)

    def _kamera_denetle(self, bilgi: tuple[int, int, float, float, float, float]) -> None:
        """camera_info of the source vs the camera profile: the same picture size and fx, fy, cx,
        cy within KAMERA_FARKI_PX. Another camera of the profile's list (kamera_profilleri: the
        sim's 1920x1080 and 2304x1296) is taken first, if it is the source's. A wrong profile would
        give wrong directions: with FARKLI the active kip is not entered, and left at once."""
        g, y, fx, fy, cx, cy = bilgi
        once = kamera_farki(self.kamera, bilgi)
        if once is None or once >= KAMERA_FARKI_PX:
            yol = kamera_profili_sec(self.ayar.get("kamera_profilleri") or [], bilgi)
            if yol is not None and yol != self.ayar["kamera_profili"]:
                self._kamera_profili_degistir(yol, g, y)
        k = self.kamera
        fark = max(abs(fx - k["fx"]), abs(fy - k["fy"]), abs(cx - k["cx"]), abs(cy - k["cy"]))
        self.kamera_ayni = (g, y) == (k["genislik"], k["yukseklik"]) and fark < KAMERA_FARKI_PX
        self.olay(
            f"kamera {'aynı' if self.kamera_ayni else 'farklı'}", f"en büyük fark {fark:.3f} px"
        )
        self.yaz(
            "Kamera değerleri (kaynak ↔ kamera profili): "
            f"{'aynı' if self.kamera_ayni else 'farklı'} "
            f"(kaynak {g}×{y}, fx {sayi(fx, 3)}, cx {sayi(cx)}, cy {sayi(cy)}; "
            f"profil {k['genislik']}×{k['yukseklik']}; en büyük fark {sayi(fark, 3)} px)"
        )
        if self.kamera_ayni:
            return
        gecis, etkin = self.gecis, self.kip == "etkin"
        self._golgeye_don()
        neden = "kamera değerleri farklı: yanlış profil yanlış yön verir"
        if gecis is not None:
            gecis["cevapla"](False, f"{neden}; shadow mode'da kalındı")
        elif etkin:
            self.yaz(f"HATA: {neden}; shadow mode'a dönüldü, PX4'e yön gitmiyor")
            self.olay("shadow mode'a dönüldü", f"{neden}; PX4'e yön gitmiyor")

    def _kamera_profili_degistir(self, yol: str, g: int, y: int) -> None:
        """The frames come from another camera of the profile (kamera_profilleri): the camera
        values, m10's direction blocks (the slot's and the recipe's own, the shadow comparison's)
        and a user's direction file take that camera's profile, before the next frame."""
        eski = self.ayar["kamera_profili"]
        self.ayar["kamera_profili"] = yol
        self.kamera = kamera_sozlugu(yol)
        yeniler: dict[int, Any] = {}

        def yeni(blok: Any) -> Any:
            if isinstance(blok, GovdeDogrultusuYon):
                return yeniler.setdefault(id(blok), GovdeDogrultusuYon(yol))
            if isinstance(getattr(blok, "kamera", None), dict):
                blok.kamera = dict(self.kamera)  # DosyaYon: the camera values of every call
            return blok

        self.yon_blogu = yeni(self.yon_blogu)
        self.yerlesik["pikselden_yon"] = yeni(self.yerlesik["pikselden_yon"])
        if self.golge is not None:
            self.golge.m10 = yeni(self.golge.m10)
        metin = f"kaynağın kamerası {g}×{y}: {Path(yol).name} (önceki {Path(eski).name})"
        self.olay("kamera profili seçildi", metin)
        self.yaz(f"Kamera profili seçildi: {metin}")

    def _ekran_satiri(self) -> None:
        simdi = time.monotonic()
        islenen = self.sayaclar["islenen"] - self._ekran_islenen
        hiz = islenen / (simdi - self._ekran)
        self._ekran, self._ekran_islenen = simdi, self.sayaclar["islenen"]
        s = self.son
        if s is None:
            self.yaz("Kare bekleniyor (kamera çalışıyor mu, simülasyon açık mı?)")
            return
        hedef = "hedef var" if s.hedef_var else "hedef yok"
        if s.karar == "durdu":
            hedef = "DURDU"
        yas = "—" if math.isnan(s.yas_ms) else f"{s.yas_ms:.0f}"
        fark = ""
        if self.golge is not None and self.golge.son_fark is not None:
            fark = f"   fark {sayi(self.golge.son_fark, 2)}°"
        oynatma = ""
        if self.oynatma:
            k = self.kaynak
            oynatma = (
                f"kayıttan {k.son_i}/{k.deneme.toplam} ({DURUM_METINLERI[k.durum]}, "
                f"{'kare kare' if k.hiz == 'kare' else 'gerçek zaman'})   "
            )
        self.yaz(
            f"{oynatma}t = {sayi(s.kare.t_cekim):>7} sn   {hiz:2.0f} kare/s   "
            f"algılama {s.sureler.get('algila_ms', 0):3.0f} ms   kutu {len(s.kutular)}   {hedef}   "
            f"yön {yon_metni(s.yon)}   gecikme {yas} ms   "
            f"atlanan {self.kaynak.sayaclar().get('atlanan', 0)}{fark}"
            f"   {self._kip_metni()}"
        )

    def _kip_metni(self) -> str:
        if self.gecis is not None:
            return "PX4 bekleniyor"
        if self.kip == "etkin":
            return f"gönderilen {self.sayaclar['gonderilen']}"
        return f"shadow {self.golge_gonderici.seq}"

    # --- the run --------------------------------------------------------------------------------

    def calistir(self) -> None:
        """Loops until KeyboardInterrupt (Ctrl+C, kill -TERM: ana.py) or the end of the source."""
        while not self.kaynak.bitti():
            self.adim()
        if self.oynatma:
            self.oynatma_sonu()  # a record played to its end (bitince: cik)

    def kapat(self) -> None:
        """Closes the source, the box listener, the link and the records (every step even if one
        fails)."""
        if self.kayit is not None:
            self.olay("zincir durdu", self.ozet())
        if self.karsilastirma is not None:
            try:
                self.karsilastirma.kapat()  # a comparison's process does not outlive the chain
            except Exception:
                _log.exception("kapanışta hata")
        algilayicilar = {id(a): a for a in (self.algilayici, self.yerlesik["algilayici"])}
        adimlar = (
            *(getattr(a, "kapat", None) for a in algilayicilar.values()),
            self.kaynak.kapat,
            getattr(self.kutu_dinleyici, "kapat", None),
            getattr(self.mavlink, "kapat", None),
            lambda: self._kayda(lambda kayit: kayit.kapat()),
            getattr(self.durum_yayini, "kapat", None),
            getattr(self.komut_kanali, "kapat", None),
        )
        for kapat in adimlar:
            if kapat is None:
                continue
            try:
                kapat()
            except Exception:
                _log.exception("kapanışta hata")

    def ozet(self) -> str:
        """One Turkish line for the end of the run."""
        say = self.sayaclar
        return (
            f"Zincir durdu: {say['islenen']} kare işlendi, "
            f"{self.kaynak.sayaclar().get('atlanan', 0)} kare atlandı, "
            f"{say['gonderilen']} AF_LOS gönderildi, {say['hata']} hatalı kare, {say['eski']} eski."
        )
