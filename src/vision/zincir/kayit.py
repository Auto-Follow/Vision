"""The records of one run of the Vision chain, in a folder outside the repository (rule 9):

    tarif.yaml      the settings that ran (profile values in), the blocks with their full sha256,
                    the Vision commit, when it started (wall and source clock)
    algilama.csv    one row per frame
    af_los.csv      one row per decision (what was sent, or why not)
    olaylar.txt     events on the source's clock, kaynak "vision" (the trial folder's file of
                    step 4: opened to append, locked while a line is written, as every program
                    that adds to it)

The columns are those of the prototype and of the recording (m06) (assumption; settled by m17 when
the trial folder is set). A file of the chain that is there already is never overwritten.
"""

import contextlib
import csv
import datetime
import errno
import fcntl
import math
import re
import subprocess
import time
import unicodedata
from pathlib import Path
from typing import Any

import yaml

ALGILAMA_SUTUNLARI = [
    "kare_no", "t_kare", "t_bitti", "t_duvar_gelis", "t_duvar_bitti", "model_ms", "atlanan",
    "kutu_sayisi", "secilen", "guven", "u_min", "v_min", "u_max", "v_max", "kutular", "hata",
]  # fmt: skip
# kare_no (last: the readers that read the columns by name are not touched): the decision's frame,
# as algilama.csv's; frames with the same t_kare are told apart by it
AF_LOS_SUTUNLARI = [
    "seq", "t_kare", "t_gonderim", "t_duvar_gonderim", "los_x", "los_y", "los_z", "yas_ms",
    "hedef", "karar", "gonderildi", "duvar_gecikme_ms", "sec_ms", "yon_ms", "kare_no",
]  # fmt: skip
ZINCIR_DOSYALARI = ("tarif.yaml", "algilama.csv", "af_los.csv")
OLAYLAR = "olaylar.txt"
OLAY_SUTUNLARI = ["t_sim", "kaynak", "olay", "not"]
# The header of olaylar.txt as the recording of step 4 writes it (deney/m06-kayit)
OLAYLAR_BASLIGI = (
    "# olaylar.txt: denemede olanlar, sim saatiyle. Sütunlar sekmeyle ayrılır; satır ekleyen her "
    "program dosyayı\n"
    "# sonuna ekler: kilitler (flock) ve tek satır yazar.\n"
    "#   t_sim   [sn] sim saati (simde PX4'ün saati de budur: ULog, gercek_degerler.csv, kamera "
    "aynı eksende)\n"
    "#   kaynak  ulog = PX4'ün kaydı (kesin); kayit = kayıt komutu; gazebo = simdeki mesaj; "
    "vision = Vision zinciri;\n"
    "#           kopru = PX4 köprüsü (sim_px4_kopru)\n"
    "#   olay    ARM, DISARM, mod: <ad>, komut: <ad>, parametre: AD = değer, rota: ..., kayıt "
    "başladı / durdu\n"
    "#   not     ayrıntı; boş olabilir\n"
)
YAZMA_ARALIGI_S = 1.0  # [s, wall] the files are written to disk at least this often
_TURKCE = str.maketrans("çğıöşüÇĞİÖŞÜ", "cgiosuCGIOSU")


class KayitError(RuntimeError):
    """The record folder cannot be used; Turkish message."""


def yazma_nedeni(hata: OSError) -> str:
    """Why a record cannot be written, in Turkish."""
    if hata.errno in (errno.ENOSPC, errno.EDQUOT):
        return "disk dolu"
    if hata.errno in (errno.ENOENT, errno.ENOTDIR):
        return "kayıt klasörü silinmiş ya da taşınmış"
    return hata.strerror or str(hata)


def temiz_ad(ad: str) -> str:
    """A name as it goes into a folder name: plain Latin letters, digits, - and _."""
    metin = unicodedata.normalize("NFC", ad.strip()).translate(_TURKCE)
    return re.sub(r"[^A-Za-z0-9_-]+", "_", metin).strip("_") or "zincir"


def varsayilan_klasor(kok: str | Path, tarif_adi: str) -> Path:
    """A new folder <date>_<time>_<recipe> in kok (a second one of the same second gets _2 ...)."""
    kok = Path(kok)
    gov = f"{datetime.datetime.now():%Y-%m-%d_%H-%M-%S}_{temiz_ad(tarif_adi)}"
    no = 1
    while (kok / (gov if no == 1 else f"{gov}_{no}")).exists():
        no += 1
    return kok / (gov if no == 1 else f"{gov}_{no}")


def vision_commiti(depo: Path) -> str:
    """git describe --always --dirty of the repository; "bilinmiyor" without git."""
    try:
        cikti = subprocess.run(
            ["git", "-C", str(depo), "describe", "--always", "--dirty"],
            capture_output=True,
            text=True,
            timeout=5,
            check=True,
        )
    except (OSError, subprocess.SubprocessError):
        return "bilinmiyor"
    return cikti.stdout.strip() or "bilinmiyor"


def _sayi(x: float | None, basamak: int) -> str:
    return "" if x is None or (isinstance(x, float) and math.isnan(x)) else f"{x:.{basamak}f}"


def olay_satiri(t_sim: float | None, olay: str, not_: str = "") -> str:
    """One line of olaylar.txt (tabs and line ends in a text become spaces)."""

    def duz(metin: str) -> str:
        return re.sub(r"[\t\r\n]+", " ", metin).strip()

    t = "nan" if t_sim is None or math.isnan(t_sim) else f"{t_sim:.3f}"
    return f"{t}\tvision\t{duz(olay)}\t{duz(not_)}\n"


class Kayit:
    """The open record files of a run in one folder."""

    def __init__(self, klasor: str | Path, tarif_kaydi: dict[str, Any]) -> None:
        self.klasor = Path(klasor)
        try:
            self._ac(tarif_kaydi)
        except OSError as hata:  # no permission, a full disk
            raise KayitError(f"kayıt klasörü kullanılamıyor: {hata}") from hata

    def _ac(self, tarif_kaydi: dict[str, Any]) -> None:
        self.klasor.mkdir(parents=True, exist_ok=True)
        varolan = [ad for ad in ZINCIR_DOSYALARI if (self.klasor / ad).exists()]
        if varolan:
            raise KayitError(
                f"{self.klasor} içinde zincirin dosyası var ({', '.join(varolan)}): ezilmez"
            )
        try:
            with (self.klasor / "tarif.yaml").open("x", encoding="utf-8") as f:
                yaml.safe_dump(tarif_kaydi, f, allow_unicode=True, sort_keys=False)
            self._dosyalar = {}
            self._yazicilar = {}
            for ad, sutunlar in (("algilama", ALGILAMA_SUTUNLARI), ("af_los", AF_LOS_SUTUNLARI)):
                dosya = (self.klasor / f"{ad}.csv").open("x", newline="", encoding="utf-8")
                self._dosyalar[ad] = dosya
                self._yazicilar[ad] = csv.DictWriter(
                    dosya, fieldnames=sutunlar, lineterminator="\n"
                )
                self._yazicilar[ad].writeheader()
        except FileExistsError as hata:
            raise KayitError(f"{hata.filename} var: ezilmez") from hata
        self._son_yazma = time.monotonic()

    def satir(self, ad: str, satir: dict[str, Any]) -> None:
        """A row of algilama.csv or af_los.csv; the files go to disk at least every second."""
        self._yazicilar[ad].writerow(satir)
        if time.monotonic() - self._son_yazma >= YAZMA_ARALIGI_S:
            self.diske_yaz()

    def diske_yaz(self) -> None:
        """The rows to disk. OSError also when the folder is gone: the open files would go on
        taking rows that nobody can read."""
        self._son_yazma = time.monotonic()
        for dosya in self._dosyalar.values():
            dosya.flush()
        (self.klasor / "algilama.csv").stat()

    def olay(self, t_sim: float | None, olay: str, not_: str = "") -> None:
        """An event in olaylar.txt (made with its header when it is not there)."""
        with _kilitli(self.klasor / OLAYLAR) as dosya:
            if dosya.tell() == 0:
                dosya.write(OLAYLAR_BASLIGI + "\t".join(OLAY_SUTUNLARI) + "\n")
            dosya.write(olay_satiri(t_sim, olay, not_))

    def kapat(self) -> None:
        """Closes every file; then raises the first one's OSError (its last rows were lost)."""
        hatalar = []
        for dosya in self._dosyalar.values():
            try:
                dosya.close()
            except OSError as hata:
                hatalar.append(hata)
        if hatalar:
            raise hatalar[0]


@contextlib.contextmanager
def _kilitli(yol: Path) -> Any:
    with yol.open("a", encoding="utf-8") as dosya:
        fcntl.flock(dosya, fcntl.LOCK_EX)
        try:
            yield dosya
        finally:
            dosya.flush()
            fcntl.flock(dosya, fcntl.LOCK_UN)


def algilama_satiri(sonuc: Any) -> dict[str, Any]:
    """The row of algilama.csv for the result of a frame (dongu.KareSonucu)."""
    k = sonuc.kare
    secilen = sonuc.secilen
    i = sonuc.kutular.index(secilen) if secilen is not None else -1
    return {
        "kare_no": k.kare_no,
        "t_kare": _sayi(k.t_cekim, 4),
        "t_bitti": _sayi(sonuc.t_bitti, 4),
        "t_duvar_gelis": _sayi(k.t_duvar_gelis, 4),
        "t_duvar_bitti": _sayi(sonuc.t_duvar_bitti, 4),
        "model_ms": _sayi(sonuc.sureler.get("algila_ms"), 2),
        "atlanan": k.atlanan,
        "kutu_sayisi": len(sonuc.kutular),
        "secilen": i,
        "guven": _sayi(secilen.guven, 3) if secilen else "",
        "u_min": _sayi(secilen.u0, 1) if secilen else "",
        "v_min": _sayi(secilen.v0, 1) if secilen else "",
        "u_max": _sayi(secilen.u1, 1) if secilen else "",
        "v_max": _sayi(secilen.v1, 1) if secilen else "",
        "kutular": "|".join(
            f"{b.u0:.1f} {b.v0:.1f} {b.u1:.1f} {b.v1:.1f} {b.guven:.3f}" for b in sonuc.kutular
        ),
        "hata": sonuc.hata,
    }


def af_los_satiri(
    sonuc: Any, gonderildi: bool, t_gonderim: float | None, t_duvar_gonderim: float | None
) -> dict[str, Any]:
    """The row of af_los.csv for a decision (sent or not)."""
    duvar_gecikme = (
        None if t_duvar_gonderim is None else 1000.0 * (t_duvar_gonderim - sonuc.kare.t_duvar_gelis)
    )
    return {
        "seq": "" if sonuc.seq is None else sonuc.seq,
        "t_kare": _sayi(sonuc.kare.t_cekim, 4),
        "t_gonderim": _sayi(t_gonderim, 4),
        "t_duvar_gonderim": _sayi(t_duvar_gonderim, 4),
        "los_x": _sayi(sonuc.yon[0], 6),
        "los_y": _sayi(sonuc.yon[1], 6),
        "los_z": _sayi(sonuc.yon[2], 6),
        "yas_ms": _sayi(sonuc.yas_ms, 1),
        "hedef": int(sonuc.hedef_var),
        "karar": sonuc.karar,
        "gonderildi": int(gonderildi),
        "duvar_gecikme_ms": _sayi(duvar_gecikme, 1),
        "sec_ms": _sayi(sonuc.sureler.get("sec_ms"), 3),
        "yon_ms": _sayi(sonuc.sureler.get("yon_ms"), 3),
        "kare_no": sonuc.kare.kare_no,
    }
