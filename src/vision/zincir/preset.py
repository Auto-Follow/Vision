"""The state of the preset a chain runs (the open blocks design, tasarim 4.4 step 4 and 4.7; m12
spec §29-§31): which preset, where it comes from, whether the slots now differ from it and how
(tarif_farki's rows), and whether Kaydet may write it.

Where a preset comes from (kaynak) and its Turkish label (etiket):

    git     herkeste aynı      config/tarifler/ of the repository: the same on every machine
    kendi   senin              ~/auto_follow_kayitlar/tarifler/: the user's own (Farklı kaydet)
    dosya   dosya              another YAML file given by its path
    deneme  kayıttan oynatma   a playback's preset that is no file as it is (the card's slots, or a
                               preset with --yuva changes)

The chain keeps the sections of its slots at the start (bolumler: the same shape as a preset
file's sections, so that Farklı kaydet writes them as they are) and compares them with the
sections now. "Changed" are the blocks of İnsanı bul, Hedefi seç and Pikselden yön (their option,
file, sha256 of the file, model) and their live settings (the visible share, the confidence
threshold, the AYARLAR values of a file), and Gecikme / gürültü. Not changed: the kip (a conscious
step of every run), the record folder, a playback's place and speed, a comparison running.
"""

import os
from pathlib import Path
from typing import Any

from vision.zincir.tarif import TURLER, tarif_klasoru

KENDI_KLASORU = "~/auto_follow_kayitlar/tarifler"  # the user's own presets; "~" at call time
KAYNAK_ETIKETLERI = {
    "git": "herkeste aynı",
    "kendi": "senin",
    "dosya": "dosya",
    "deneme": "kayıttan oynatma",
}
# the slots a run can change (Kamera and PX4'e gönder do not change while the chain runs)
DEGISEN_YUVALAR = ("algilayici", "hedef_secici", "pikselden_yon", "bozucu")
BLOK_YUVALARI = {"algilayici": "algilayici", "hedef_secici": "secici", "pikselden_yon": "yon_blogu"}


def kendi_klasoru() -> Path:
    """~/auto_follow_kayitlar/tarifler/ ("~" expanded now: the tests give a HOME of their own)."""
    return Path(os.path.expanduser(KENDI_KLASORU))


def kaynak_bul(yol: str | Path | None) -> str:
    """git | kendi | dosya of a preset file by its folder."""
    if yol is None:
        return "dosya"
    klasor = Path(yol).expanduser().resolve().parent
    if klasor == tarif_klasoru().resolve():
        return "git"
    if klasor == kendi_klasoru().resolve():
        return "kendi"
    return "dosya"


def blok_bolumu(yuva: str, blok: Any) -> dict[str, Any]:
    """The recipe section of a block now: its kind, its file and the file's sha256, its live
    settings and (a detector process) the other fields of its kind it was built with."""
    tur = str(getattr(blok, "tur", None) or getattr(blok, "ad", "?"))
    bolum: dict[str, Any] = {"tur": tur}
    alanlar = TURLER[yuva].get(tur, {})
    kurulus = getattr(blok, "ayar", None)  # a detector process: the section it was built with
    if isinstance(kurulus, dict):
        bolum.update({k: v for k, v in kurulus.items() if k in alanlar})
    if tur == "dosya" and getattr(blok, "dosya", None):
        bolum["yol"] = str(blok.dosya)
    if "sha256" in alanlar and getattr(blok, "sha256", None):
        bolum["sha256"] = blok.sha256
    ayarlar = getattr(blok, "ayarlar", None)
    bolum.pop("ayarlar", None)
    if "ayarlar" in alanlar and ayarlar:
        bolum["ayarlar"] = dict(ayarlar)
    for ad in ("gorunen_esigi", "guven"):  # the live settings of the built-in detectors
        if ad in alanlar and getattr(blok, ad, None) is not None:
            bolum[ad] = getattr(blok, ad)
    return bolum


def bolumler(zincir: Any) -> dict[str, dict[str, Any]]:
    """The sections of the slots a run can change, now (dongu.Zincir)."""
    sonuc = {yuva: blok_bolumu(yuva, getattr(zincir, oz)) for yuva, oz in BLOK_YUVALARI.items()}
    sonuc["bozucu"] = {"gecikme_ms": zincir.bozucu.gecikme_ms, "her": zincir.bozucu.her}
    return sonuc


def preset_kaynagi(ayar: dict[str, Any]) -> tuple[str, str, str | None]:
    """(name, kaynak, file or None) of the preset of a run's settings."""
    oynatma = ayar.get("oynatma")
    if oynatma is not None:  # a playback: its preset's file only when nothing was changed
        yol = oynatma.get("preset_yolu")
        if oynatma.get("degisen") or not yol:
            return str(oynatma.get("preset") or ayar["ad"]), "deneme", None
        return str(oynatma.get("preset") or ayar["ad"]), kaynak_bul(yol), str(yol)
    yol = (ayar.get("dosyalar") or {}).get("tarif")
    return str(ayar.get("ad")), kaynak_bul(yol), None if yol is None else str(yol)


def kaydet_nedeni(ad: str, kaynak: str, yol: str | None) -> str | None:
    """Why Kaydet cannot write over this preset (Turkish); None for the user's own."""
    if kaynak == "git":
        return (
            f"'{ad}' git'teki bir preset (herkeste aynı): üstüne yazılmaz; Farklı kaydet ile "
            "kendi adınla kaydet"
        )
    if kaynak == "dosya":
        return (
            f"'{ad}' bir dosyadan açıldı ({yol}): Kaydet yalnız {KENDI_KLASORU}/ içindeki "
            "preset'lere yazar; Farklı kaydet ile kendi adınla kaydet"
        )
    if kaynak == "deneme":
        return (
            f"'{ad}' kayıttan oynatmanın preset'i, dosyası yok: Farklı kaydet ile kendi adınla "
            "kaydet"
        )
    return None


class PresetDurumu:
    """The preset of a chain and its sections at the start; durum() gives the status's
    ayarlar.preset. The rows are worked out again only when the sections change (the status goes
    out 30 times a second); the catalogue is read once, at the first change."""

    def __init__(
        self, ad: str, kaynak: str, yol: str | None, bolumleri: dict[str, dict[str, Any]]
    ) -> None:
        self.ad, self.kaynak, self.yol = ad, kaynak, yol
        self.bolumler = bolumleri
        self._katalog: dict[str, Any] | None = None
        self._son: tuple[dict[str, Any], dict[str, Any]] | None = None

    @classmethod
    def kur(cls, zincir: Any) -> "PresetDurumu":
        ad, kaynak, yol = preset_kaynagi(zincir.ayar)
        return cls(ad, kaynak, yol, bolumler(zincir))

    def satirlar(self, simdiki: dict[str, dict[str, Any]]) -> list[dict[str, Any]]:
        """The rows of the slots that differ from the preset: slot, ad (Turkish), once (the
        preset's), simdi (running), tur (how Geri al takes it back: canli | yeniden_baslar),
        degisen (the fields; "secenek" for another option)."""
        if simdiki == self.bolumler:
            return []
        from vision.zincir.katalog import katalog_oku
        from vision.zincir.tarif_farki import tarif_farki

        if self._katalog is None:
            self._katalog = katalog_oku()
        satirlar = []
        for satir in tarif_farki(self.bolumler, simdiki, self._katalog, DEGISEN_YUVALAR):
            if satir["tur"] == "ayni":
                continue
            satirlar.append(
                {
                    "slot": satir["slot"],
                    "ad": satir["ad"],
                    "once": satir["simdi"],
                    "simdi": satir["sonra"],
                    "tur": satir["tur"],
                    "degisen": satir["degisen"],
                }
            )
        return satirlar

    def durum(self, simdiki: dict[str, dict[str, Any]]) -> dict[str, Any]:
        """ayarlar.preset of the status and of every answer (spec "Varsayımlar")."""
        if self._son is not None and self._son[0] == simdiki:
            return self._son[1]
        degisen = self.satirlar(simdiki)
        neden = kaydet_nedeni(self.ad, self.kaynak, self.yol)
        if neden is None and not degisen:
            neden = "değişiklik yok"
        sonuc = {
            "ad": self.ad,
            "kaynak": self.kaynak,
            "etiket": KAYNAK_ETIKETLERI[self.kaynak],
            "yol": self.yol,
            "degisti": bool(degisen),
            "degisen": degisen,
            "kaydet": neden is None,
            "kaydet_neden": neden,
        }
        self._son = (simdiki, sonuc)
        return sonuc


def sha256_uyarilari(ayar: dict[str, Any], zincir: Any) -> list[str]:
    """Turkish warnings for the files whose sha256 is not the one the preset was saved with (the
    file was changed since): a warning, not a refusal (spec §30)."""
    from vision.zincir.sablon import kisa_yol

    uyarilar = []
    for yuva, oz in BLOK_YUVALARI.items():
        beklenen = (ayar.get(yuva) or {}).get("sha256")
        blok = getattr(zincir, oz)
        simdiki = getattr(blok, "sha256", None)
        if beklenen and simdiki and beklenen != simdiki:
            uyarilar.append(
                f"{yuva}: {kisa_yol(getattr(blok, 'dosya', '?'))} preset kaydedildiğinden beri "
                f"değişmiş (preset'te sha256 {beklenen[:12]}…, şimdi {simdiki[:12]}…): yine de "
                "kullanılıyor; kayıt gerçek sha256'yı yazar"
            )
    return uyarilar
