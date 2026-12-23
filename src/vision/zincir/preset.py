"""The state of the preset a chain runs (the open blocks design, tasarim 4.4 step 4 and 4.7; m12
spec §29-§31): which preset, where it comes from, whether the slots now differ from it and how
(tarif_farki's rows), and whether Kaydet may write it.

Where a preset comes from (kaynak) and its Turkish label (etiket):

    git     ortak              config/tarifler/ of the repository: the same on every machine
    kendi   kişisel            ~/auto-follow-kayitlar/tarifler/: the user's own (Farklı kaydet);
                               ~/auto_follow_kayitlar/tarifler/ is still read, never written
    dosya   dosya              another YAML file given by its path
    deneme  kayıttan oynatma   a playback's preset that is no file as it is (the card's slots, or a
                               preset with --slot changes)

The chain keeps the sections of its slots at the start (bolumler: the same shape as a preset
file's sections, so that Farklı kaydet writes them as they are) and compares them with the
sections now. "Changed" are the blocks of İnsanı bul, Hedefi seç and Pikselden yön (their option,
file, sha256 of the file, model) and their live settings (the visible share, the confidence
threshold, the AYARLAR values of a file), and Gecikme / gürültü. Not changed: the kip (a conscious
step of every run), the record folder, a playback's place and speed, a comparison running.
"""

import datetime
import hashlib
import os
import re
from pathlib import Path
from typing import Any

import yaml

from vision.zincir.tarif import (
    KENDI_TARIF_KLASORU,
    TURLER,
    TURLU_YOLLAR,
    TarifError,
    ayar_kur,
    depo_koku,
    dosya_oku,
    kendi_tarif_klasorleri,
    kendi_tarif_klasoru,
    kendi_tarif_listesi,
    kendi_tarif_yollari,
    tarif_klasoru,
    tarif_listesi,
)

KENDI_KLASORU = KENDI_TARIF_KLASORU  # the user's own presets; "~" at call time
KAYNAK_ETIKETLERI = {
    "git": "ortak",
    "kendi": "kişisel",
    "dosya": "dosya",
    "deneme": "kayıttan oynatma",
}
# the slots a run can change (Kamera and PX4'e gönder do not change while the chain runs)
DEGISEN_YUVALAR = ("algilayici", "hedef_secici", "pikselden_yon", "bozucu")
BLOK_YUVALARI = {"algilayici": "algilayici", "hedef_secici": "secici", "pikselden_yon": "yon_blogu"}
# the live settings of a section (the rest is the block itself: its kind, file, sha256, model)
CANLI_ALANLAR = ("gorunen_esigi", "guven", "ayarlar")


def kendi_klasoru() -> Path:
    """~/auto-follow-kayitlar/tarifler/ ("~" expanded now: the tests give a HOME of their own)."""
    return kendi_tarif_klasoru()


def kaynak_bul(yol: str | Path | None) -> str:
    """git | kendi | dosya of a preset file by its folder."""
    if yol is None:
        return "dosya"
    klasor = Path(yol).expanduser().resolve().parent
    if klasor == tarif_klasoru().resolve():
        return "git"
    if klasor in [k.resolve() for k in kendi_tarif_klasorleri()]:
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


def kimlik(bolum: dict[str, Any]) -> dict[str, Any]:
    """A section without its live settings: which block it is."""
    return {k: v for k, v in bolum.items() if k not in CANLI_ALANLAR}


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
            f"'{ad}' ortak bir preset (repoda): üstüne yazılmaz; Farklı kaydet ile "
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


def _sha256_yol(yol: str | Path) -> str | None:
    try:
        return hashlib.sha256(Path(yol).read_bytes()).hexdigest()
    except OSError:
        return None


class PresetDurumu:
    """The preset of a chain and its sections at the start; durum() gives the status's
    ayarlar.preset. The rows are worked out again only when the sections change (the status goes
    out 30 times a second); the catalogue is read once, at the first change.

    taban: the base preset's own keys as the chain opened it (its file then; a playback's base
    file, r3 D2): Farklı kaydet and Kaydet write them, never a later hand edit (r3 O5).
    dosya_sha256: the preset file's sha256 when it was opened or saved: Kaydet does not write over
    a file that has changed since (r3 O5)."""

    def __init__(
        self,
        ad: str,
        kaynak: str,
        yol: str | None,
        bolumleri: dict[str, dict[str, Any]],
        taban: dict[str, Any] | None = None,
        dosya_sha256: str | None = None,
    ) -> None:
        self.ad, self.kaynak, self.yol = ad, kaynak, yol
        self.bolumler = bolumleri
        self.taban, self.dosya_sha256 = taban, dosya_sha256
        self._katalog: dict[str, Any] | None = None
        self._son: tuple[dict[str, Any], dict[str, Any]] | None = None

    @classmethod
    def kur(cls, zincir: Any) -> "PresetDurumu":
        ayar = zincir.ayar
        ad, kaynak, yol = preset_kaynagi(ayar)
        dosyalar = ayar.get("dosyalar") or {}
        sha256 = None
        if yol is not None:  # taken before ayar_kur read it, else (a playback's file) now
            ayni = dosyalar.get("tarif") == yol and dosyalar.get("tarif_sha256")
            sha256 = dosyalar["tarif_sha256"] if ayni else _sha256_yol(yol)
        taban_yolu = yol or (ayar.get("oynatma") or {}).get("taban_yolu")
        taban = None
        if taban_yolu:
            try:
                taban = dosya_oku(Path(taban_yolu))
            except TarifError:
                pass  # the file is gone or broken: the run's own keys
        return cls(ad, kaynak, yol, bolumler(zincir), taban, sha256)

    def degismis(self) -> str | None:
        """None when the preset file is as it was opened or saved; else its time (ISO) or
        "silinmiş" (gone): it was changed by hand since (r3 O5)."""
        if self.yol is None or self.dosya_sha256 is None:
            return None
        if _sha256_yol(self.yol) == self.dosya_sha256:
            return None
        yol = Path(self.yol)
        return _zaman(yol) if yol.is_file() else "silinmiş"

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


# --- Farklı kaydet, Kaydet, the list (spec §30-§31) -----------------------------------------------

AD_DESENI = re.compile(r"[A-Za-z0-9][A-Za-z0-9_-]{0,39}")
# the top keys of a saved preset, in this order; the base file's other keys follow as they are
ILK_ANAHTARLAR = ("ad", "aciklama", "profil", "kip", "kare_kaynagi", *DEGISEN_YUVALAR, "gonderici")


class PresetError(ValueError):
    """A preset that cannot be saved; Turkish message. oneri: a free name to propose; var: the
    file exists (Farklı kaydet without ustune_yaz) and zaman its time; degismis: Kaydet's file has
    changed since the chain opened or saved it (r3 O5) and zaman its time."""

    def __init__(
        self,
        mesaj: str,
        oneri: str | None = None,
        var: bool = False,
        zaman: str | None = None,
        degismis: bool = False,
    ) -> None:
        super().__init__(mesaj)
        self.oneri, self.var, self.zaman, self.degismis = oneri, var, zaman, degismis

    def ek(self) -> dict[str, Any] | None:
        """The extra fields of a refusal's answer."""
        ek: dict[str, Any] = {}
        if self.oneri:
            ek["oneri"] = self.oneri
        if self.var:
            ek.update(var=True, zaman=self.zaman)
        if self.degismis:
            ek.update(degismis=True, zaman=self.zaman)
        return ek or None


def degismis_hatasi(durum: PresetDurumu, zaman: str) -> PresetError:
    """Kaydet's refusal for a preset file changed (by hand) since it was opened or saved."""
    from vision.zincir.sablon import kisa_yol

    return PresetError(
        f"{kisa_yol(durum.yol or '')} açıldıktan (ya da son kaydedildikten) sonra değişmiş "
        f"({zaman}; elle mi düzenlendi?): Kaydet onu ezmez. Dosyadaki hâli kullanmak için zinciri "
        f"yeniden aç (vision_zinciri {durum.ad}); zincirdeki hâli saklamak için Farklı kaydet "
        "(başka ad); dosyanın üstüne yine de yazmak için Kaydet'i ustune_yaz ile iste "
        "(vision_ayar kaydet ustune_yaz)",
        zaman=zaman,
        degismis=True,
    )


def _zaman(yol: Path) -> str:
    return datetime.datetime.fromtimestamp(yol.stat().st_mtime).isoformat(timespec="seconds")


def _bos_ad(gov: str) -> str:
    """The first free name of the user's presets: gov, gov_2, gov_3 ... (not a git name)."""
    alinmis = {a.lower() for a in (*tarif_listesi(), *kendi_tarif_listesi())}
    no = 1
    while (gov if no == 1 else f"{gov}_{no}").lower() in alinmis:
        no += 1
    return gov if no == 1 else f"{gov}_{no}"


def ad_denetle(ad: Any) -> str:
    """The name of a preset to save: letters, digits, _ and -; 1-40 long; starting with a letter or
    a digit; not the name of a git preset (in any case). PresetError (Turkish) with a free name."""
    from vision.zincir.sablon import duz_ad

    if not isinstance(ad, str) or not ad:
        raise PresetError(f"ad bir metin olmalı (harf, rakam, _ ve -), verilen: {ad!r}")
    gov = ad[:-5] if ad.endswith(".yaml") else ad
    if not AD_DESENI.fullmatch(gov):
        raise PresetError(
            "ad yalnız harf, rakam, _ ve - olabilir (1–40 harf, harf ya da rakamla başlar, Türkçe "
            f"harf yok): {ad!r}",
            _bos_ad(duz_ad(gov)[:40]),
        )
    git = {a.lower(): a for a in tarif_listesi()}
    if gov.lower() in git:
        raise PresetError(
            f"'{git[gov.lower()]}' ortak bir preset'in adı (repoda): başka bir ad seç",
            _bos_ad(f"{gov}_benim"[:40]),
        )
    return gov


def _sha256_bayt(veri: bytes) -> str:
    return hashlib.sha256(veri).hexdigest()


def _kisa_yollar(yuva: str, bolum: dict[str, Any]) -> dict[str, Any]:
    """A section with its paths written with "~" (a preset under the home folder)."""
    from vision.zincir.sablon import kisa_yol

    bolum = dict(bolum)
    for alan in TURLU_YOLLAR.get(yuva, ()):
        if isinstance(bolum.get(alan), str):
            bolum[alan] = kisa_yol(bolum[alan])
    return bolum


def _taban(durum: PresetDurumu, ayar: dict[str, Any]) -> dict[str, Any]:
    """The base preset's own keys as the chain opened it (its file as read then, not merged with
    the profile, not a later hand edit: r3 O5; a playback's base file: r3 D2); without one: the
    run's profile and the shadow kip."""
    if durum.taban is not None:
        return dict(durum.taban)
    return {"profil": ayar["profil"], "kip": "golge"}


def preset_verisi(zincir: Any, ad: str, aciklama: str | None, kaydet: bool) -> dict[str, Any]:
    """The preset file of the chain now: the base preset's keys as they are, the slots now (a
    block file with its AYARLAR values and its sha256), no camera slot of a playback."""
    durum = zincir.preset
    taban = _taban(durum, zincir.ayar)
    simdiki = bolumler(zincir)
    kopya = f"{durum.ad} preset'inin kopyası"
    if aciklama is None:
        if kaydet and isinstance(taban.get("aciklama"), str):
            aciklama = taban["aciklama"]
        else:
            degisen = "; ".join(f"{s['ad']} → {s['simdi']}" for s in durum.satirlar(simdiki))
            aciklama = f"{durum.ad} preset'inden: {degisen}" if degisen else kopya
    aciklama = " ".join(str(aciklama).split())[:200] or kopya
    veri: dict[str, Any] = {"ad": ad, "aciklama": aciklama}
    veri["profil"] = taban.get("profil") or zincir.ayar["profil"]
    veri["kip"] = taban.get("kip") or "golge"
    kaynak = taban.get("kare_kaynagi")
    if kaynak is not None and not (isinstance(kaynak, dict) and kaynak.get("tur") == "kayittan"):
        veri["kare_kaynagi"] = kaynak
    for yuva in DEGISEN_YUVALAR:
        veri[yuva] = _kisa_yollar(yuva, simdiki[yuva])
    for anahtar, deger in taban.items():
        if anahtar not in veri and anahtar != "kare_kaynagi":
            veri[anahtar] = deger  # gonderici, kusursuz_kutu, durum, komut ... as they are
    return {k: veri[k] for k in dict.fromkeys((*ILK_ANAHTARLAR, *veri)) if k in veri}


def _baslik(ad: str, durum: PresetDurumu, kaydet: bool) -> str:
    from vision.zincir.kayit import vision_commiti

    zaman = datetime.datetime.now().isoformat(sep=" ", timespec="seconds")
    nasil = "Kaydet" if kaydet else "Farklı kaydet"
    return (
        f"# Preset: {ad} — kişisel preset ({KENDI_KLASORU}/); açmak için: vision_zinciri {ad}\n"
        f"# Kaydeden: vision_zinciri ({nasil}), {zaman}; taban: {durum.ad} "
        f"({KAYNAK_ETIKETLERI[durum.kaynak]}); Vision commit {vision_commiti(depo_koku())}.\n"
        "# Elle değiştirilebilir; okuyucu git'teki preset'lerinkiyle aynı (m12 spec §30).\n"
    )


def preset_yaz(
    zincir: Any,
    ad: str,
    ustune_yaz: bool = False,
    aciklama: str | None = None,
    kaydet: bool = False,
) -> dict[str, Any]:
    """Writes the chain's preset now to ~/auto-follow-kayitlar/tarifler/<ad>.yaml: first under a
    temporary name, read back as vision_zinciri reads it (ayar_kur), then put in place (a new file
    only if it is still missing; over an existing one atomically, only with ustune_yaz). A file
    that fails the check is not left. {"yol", "sha256", "ad"}; PresetError (Turkish)."""
    klasor = kendi_klasoru()
    hedef = klasor / f"{ad}.yaml"
    if hedef.exists() and not ustune_yaz:
        raise PresetError(
            f"{KENDI_KLASORU}/{ad}.yaml zaten var ({_zaman(hedef)}): üstüne yazmak için "
            "ustune_yaz: true (vision_ayar farkli_kaydet <ad> ustune_yaz) ya da başka bir ad",
            _bos_ad(ad),
            var=True,
            zaman=_zaman(hedef),
        )
    durum = zincir.preset
    veri = preset_verisi(zincir, ad, aciklama, kaydet)
    metin = _baslik(ad, durum, kaydet) + yaml.safe_dump(
        veri, allow_unicode=True, sort_keys=False, default_flow_style=None, width=4096
    )
    bayt = metin.encode("utf-8")
    gecici = klasor / f".{ad}.yaml.yeni-{os.getpid()}"
    try:
        klasor.mkdir(parents=True, exist_ok=True)
        gecici.write_bytes(bayt)
        try:
            ayar_kur(gecici)  # the same reader as vision_zinciri <ad>
        except TarifError as hata:
            raise PresetError(f"kaydedilen preset denetimden geçmedi: {hata}") from hata
        if ustune_yaz:
            os.replace(gecici, hedef)  # atomic: a reader sees the old or the new file
        else:
            try:
                os.link(gecici, hedef)  # create only: two requests cannot overwrite each other
            except FileExistsError:
                raise PresetError(
                    f"{KENDI_KLASORU}/{ad}.yaml az önce yazıldı: üstüne yazılmadı",
                    _bos_ad(ad),
                    var=True,
                    zaman=_zaman(hedef),
                ) from None
    except OSError as hata:
        raise PresetError(f"preset yazılamadı ({KENDI_KLASORU}/{ad}.yaml): {hata}") from hata
    finally:
        gecici.unlink(missing_ok=True)
    return {"yol": str(hedef), "sha256": _sha256_bayt(bayt), "ad": ad, "veri": veri}


def preset_listesi() -> list[dict[str, Any]]:
    """The presets: git's ("ortak") then the user's own ("kişisel"), each by name. A user's
    preset with the name of a git one is "gizli": the name opens git's (spec §31)."""
    liste = []
    git = {ad: tarif_klasoru() / f"{ad}.yaml" for ad in tarif_listesi()}
    for kaynak, yollar in (("git", git), ("kendi", kendi_tarif_yollari())):
        for ad, yol in yollar.items():
            try:
                aciklama = dosya_oku(yol).get("aciklama", "")
            except TarifError as hata:
                aciklama = f"okunamadı: {hata}"[:200]
            liste.append(
                {
                    "ad": ad,
                    "kaynak": kaynak,
                    "etiket": KAYNAK_ETIKETLERI[kaynak],
                    "aciklama": aciklama,
                    "yol": str(yol),
                    "zaman": None if kaynak == "git" else _zaman(yol),
                    "gizli": kaynak == "kendi" and ad in git,
                }
            )
    return liste
