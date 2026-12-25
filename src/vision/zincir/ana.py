"""The command vision_zinciri: runs the Vision chain of a trial recipe.

    vision_zinciri                       the recipes in git, your own, and how to use the command
    vision_zinciri <tarif>               a recipe of config/tarifler/ by its name, or a YAML path
    vision_zinciri <tarif> --etkin       starts in the active kip (AF_LOS is sent to PX4)
    vision_zinciri <deneme klasörü>      plays a flown trial again (spec §20-§23): the trial's
                                         preset, nothing to PX4; --oynatma kare,
                                         --slot slot=secenek, --duraklat

Only three things can be given on the command line for a recipe (everything else is in the
recipe): --etkin, --profil sim|pi and --kayit <klasör>; a playback takes --oynatma, --slot and
--duraklat besides (never --etkin). Exit codes: 0 done, 1 the run failed, 2 the recipe or the trial
cannot be used. Without an installed entry point: ``python -m vision.zincir <tarif>`` from src/.
"""

import argparse
import contextlib
import datetime
import logging
import os
import signal
import sys
from pathlib import Path
from typing import Any

from vision.algilama import ModelError
from vision.algilama.model_denetimi import on_denetim
from vision.zincir.algilayici_sureci import MODEL_TURLERI, AlgilayiciError, SurecAlgilayici
from vision.zincir.blok_dosyasi import dene
from vision.zincir.bloklar import (
    DosyaSecici,
    DosyaYon,
    EnGuvenli,
    GovdeDogrultusuYon,
    GroundTruthKutu,
    KutuDinleyici,
    SimGercekYon,
    kamera_sozlugu,
)
from vision.zincir.dongu import Zincir
from vision.zincir.golge import GolgeKarsilastirma
from vision.zincir.kayit import Kayit, KayitError, varsayilan_klasor, vision_commiti
from vision.zincir.kayittan import deneme_mi, gercek_kur, oynatma_ayari
from vision.zincir.kaynaklar import KaynakError, gz_kullanildi, kaynak_kur
from vision.zincir.preset import sha256_uyarilari
from vision.zincir.sablon import kisa_yol
from vision.zincir.secenek_adi import eski_ad
from vision.zincir.sozlesmeler import sha256_dosya
from vision.zincir.tarif import (
    ESKI_TARIF_ADLARI,
    KENDI_TARIF_KLASORU,
    KomutSatiri,
    TarifError,
    ayar_kur,
    depo_koku,
    kendi_tarif_listesi,
    kendi_tarif_yollari,
    tarif_aciklamalari,
    tarif_bul,
    tarif_listesi,
)

KOMUT = "vision_zinciri"
_log = logging.getLogger(__name__)


# --- building the chain: name -> class tables (no simulation branch in the code) -------------


def _kusursuz_kutu(ayar: dict[str, Any], dinleyici: KutuDinleyici | None) -> GroundTruthKutu:
    if dinleyici is None:
        raise TarifError("ground truth kutusu yalnız simde var (profilde topic yok)")
    return GroundTruthKutu(
        dinleyici, ayar["algilayici"]["gorunen_esigi"], ayar["kusursuz_kutu"]["bekleme_ms"] / 1000
    )


def _surec_algilayici(ayar: dict[str, Any], dinleyici: KutuDinleyici | None) -> Any:
    """A detector in a process of its own: a user's file (m12) or a model file (m08). It is ready
    (loaded and tried on a grey frame) when this returns."""
    kamera = kamera_sozlugu(ayar["kamera_profili"])
    boyut = (int(kamera["yukseklik"]), int(kamera["genislik"]))
    alg = ayar["algilayici"]
    if alg["tur"] in MODEL_TURLERI:  # the check of "Model yükle" also for the recipe's model
        try:
            tur = on_denetim(alg["model"], ayar["profil"], ayar.get("izinli_algilayicilar"))
        except ModelError as hata:
            raise TarifError(f"algılayıcının modeli kullanılamıyor: {hata}") from hata
        if tur != alg["tur"]:
            raise TarifError(
                f"preset'te algılayıcı '{alg['tur']}', model dosyası '{tur}' ister "
                f"({Path(alg['model']).name})"
            )
    try:
        algilayici = SurecAlgilayici(alg, boyut)
    except AlgilayiciError as hata:
        raise TarifError(str(hata)) from hata
    print(f"Algılayıcı hazır: {algilayici.ad} (ilk çağrı {algilayici.ilk_ms:.0f} ms)", flush=True)
    return algilayici


def bloklari_dene(ayar: dict[str, Any]) -> None:
    """The recipe's own .py blocks, tried in a process of their own before the chain starts."""
    kamera = kamera_sozlugu(ayar["kamera_profili"])
    for bolum in ("algilayici", "hedef_secici", "pikselden_yon"):
        blok = ayar[bolum]
        if blok["tur"] != "dosya":
            continue
        durum, neden, sure = dene(
            bolum, blok["yol"], kamera, blok.get("deneme_s", 10.0), blok.get("ayarlar")
        )
        print(
            f"Blok denemesi {bolum} ({Path(blok['yol']).name}): {durum} ({sure:.2f} sn)", flush=True
        )
        if durum != "HAZIR":
            raise TarifError(f"{bolum} bloğu kullanılamıyor: {neden}")


ALGILAYICILAR = {
    "kusursuz_kutu": _kusursuz_kutu,
    "dosya": _surec_algilayici,
    "opencv_onnx": _surec_algilayici,
    "ultralytics_pt": _surec_algilayici,
}
SECICILER = {
    "en_guvenli": lambda ayar: EnGuvenli(),
    "dosya": lambda ayar: DosyaSecici(
        ayar["hedef_secici"]["yol"], ayar["hedef_secici"].get("ayarlar")
    ),
}


def _sim_gercek_yon(ayar: dict[str, Any], dinleyici: KutuDinleyici | None) -> SimGercekYon:
    if dinleyici is None:
        raise TarifError("ground truth yönü yalnız simde var (profilde topic yok)")
    return SimGercekYon(dinleyici, ayar["kusursuz_kutu"]["bekleme_ms"] / 1000)


YONLER = {
    "govde_dogrultusu": lambda ayar, dinleyici: GovdeDogrultusuYon(ayar["kamera_profili"]),
    "sim_gercek_yon": _sim_gercek_yon,
    "dosya": lambda ayar, dinleyici: DosyaYon(
        ayar["pikselden_yon"]["yol"],
        kamera_sozlugu(ayar["kamera_profili"]),
        ayar["pikselden_yon"].get("ayarlar"),
    ),
}


# The ground truth of a source kind that brings its own (a playback: the record's file, spec §21);
# the others listen to the perfect box topic of the profile, if it has one.
DINLEYICILER = {"kayittan": gercek_kur}


def dinleyici_kur(ayar: dict[str, Any]) -> Any:
    kur = DINLEYICILER.get(ayar["kare_kaynagi"]["tur"])
    if kur is not None:
        return kur(ayar)
    return None if ayar["kusursuz_kutu"] is None else KutuDinleyici()


def zincir_kur(ayar: dict[str, Any]) -> Zincir:
    """The blocks of the settings, not yet started (the sources open in calistir)."""
    dinleyici = dinleyici_kur(ayar)
    bloklari_dene(ayar)
    kaynak = kaynak_kur(ayar["kare_kaynagi"])
    try:
        algilayici = ALGILAYICILAR[ayar["algilayici"]["tur"]](ayar, dinleyici)
        secici = SECICILER[ayar["hedef_secici"]["tur"]](ayar)
        yon_blogu = YONLER[ayar["pikselden_yon"]["tur"]](ayar, dinleyici)
    except TarifError:
        raise
    except (ImportError, OSError, ValueError) as hata:
        raise TarifError(f"blok kurulamadı: {hata}") from hata
    zincir = Zincir(ayar, kaynak, algilayici, secici, yon_blogu)
    zincir.kutu_dinleyici = dinleyici
    if dinleyici is not None:  # a perfect box topic in the profile: the shadow comparison
        golge = ayar["golge"]
        zincir.golge = GolgeKarsilastirma(
            dinleyici,
            GovdeDogrultusuYon(ayar["kamera_profili"]),
            golge["uyari_deg"],
            golge["pencere_s"],
            golge["en_az"],
            ayar["kusursuz_kutu"]["bekleme_ms"] / 1000,
        )

    def kayit_kur(klasor: str | None) -> Kayit:
        yol = Path(klasor) if klasor else varsayilan_klasor(ayar["kayit"]["kok"], ayar["ad"])
        return Kayit(yol, tarif_kaydi(ayar, zincir))

    zincir.kayit_kur = kayit_kur
    return zincir


def blok_bilgisi(zincir: Zincir) -> dict[str, dict[str, str]]:
    """The blocks of a chain with the full sha256 of their files (for tarif.yaml)."""
    bilgi = {}
    for ad, blok in (
        ("algilayici", zincir.algilayici),
        ("hedef_secici", zincir.secici),
        ("pikselden_yon", zincir.yon_blogu),
    ):
        bilgi[ad] = {"ad": blok.ad}
        dosya = getattr(blok, "dosya", None)
        if dosya is not None:
            bilgi[ad].update(dosya=str(dosya), sha256=sha256_dosya(dosya))
    return bilgi


def tarif_kaydi(ayar: dict[str, Any], zincir: Zincir) -> dict[str, Any]:
    """What goes into tarif.yaml of the record folder."""
    return {
        "tarif": {k: v for k, v in ayar.items() if k != "dosyalar"},
        "dosyalar": ayar["dosyalar"],
        "bloklar": blok_bilgisi(zincir),
        "vision_commit": vision_commiti(depo_koku()),
        "baslangic_duvar": datetime.datetime.now().isoformat(timespec="seconds"),
        "baslangic_kaynak_saati": zincir.kaynak.simdi(),
    }


def kayit_ac(ayar: dict[str, Any], zincir: Zincir) -> Kayit:
    """The record of the run: the folder given (--kayit) or a new one under the profile's root."""
    klasor = ayar["kayit"]["klasor"]
    yol = Path(klasor) if klasor else varsayilan_klasor(ayar["kayit"]["kok"], ayar["ad"])
    return Kayit(yol, tarif_kaydi(ayar, zincir))


def calistir(ayar: dict[str, Any]) -> int:
    """Runs the chain until Ctrl+C / kill -TERM (or the end of a video); returns the exit code."""
    zincir = zincir_kur(ayar)
    # Ctrl+C stops the chain also when a shell script started it in the background (which makes
    # Python ignore SIGINT); kill -TERM stops it the same way.
    signal.signal(signal.SIGINT, signal.default_int_handler)
    signal.signal(signal.SIGTERM, signal.default_int_handler)
    try:
        if zincir.kutu_dinleyici is not None:
            zincir.kutu_dinleyici.abone_ol((ayar["kusursuz_kutu"] or {}).get("konu"))
        zincir.kaynak.ac()
        zincir.kayit = kayit_ac(ayar, zincir)
        zincir.yuz_ac()
        print(
            f"Bloklar: algılayıcı {zincir.algilayici.ad}; hedef seçici {zincir.secici.ad}; "
            f"pikselden yön {zincir.yon_blogu.ad}",
            flush=True,
        )
        print(f"Kayıt: {zincir.kayit.klasor}", flush=True)
        zincir.olay("zincir başladı", f"preset {ayar['ad']}, profil {ayar['profil']}")
        for uyari in sha256_uyarilari(ayar, zincir):  # a warning, not a refusal (spec §30)
            print(f"UYARI: {uyari}", flush=True)
            zincir.olay("blok dosyası değişmiş", uyari)
        if zincir.yok_bekletme_s:
            print(
                f'Deneme: "hedef yok" ancak insan {zincir.yok_bekletme_s:g} sn bulunamayınca gider',
                flush=True,
            )
        if zincir.istenen_kip == "golge":
            print("Shadow mode: PX4'e hiçbir şey gönderilmez; yalnız durum ve kayıt.", flush=True)
        zincir.baslat()
        print("Durdurmak için Ctrl+C.", flush=True)
        zincir.calistir()
    except KeyboardInterrupt:
        pass
    except (KaynakError, KayitError) as hata:
        print(f"HATA: {hata}", file=sys.stderr, flush=True)
        return 1
    finally:
        # a second Ctrl+C or kill must not break the closing of the records
        signal.signal(signal.SIGINT, signal.SIG_IGN)
        signal.signal(signal.SIGTERM, signal.SIG_IGN)
        zincir.kapat()
        with contextlib.suppress(OSError):  # the log is on a full disk
            print(f"\n{zincir.ozet()}", flush=True)
            if zincir.kayit is not None:
                print(f"Kayıt klasörü: {zincir.kayit.klasor}", flush=True)
    return 0


def _ayristirici() -> argparse.ArgumentParser:
    ayristirici = argparse.ArgumentParser(
        prog=KOMUT,
        description="Vision zinciri: deneme tarifindeki blokları çalıştırır (m12).",
    )
    ayristirici.add_argument(
        "tarif", nargs="?", help="preset'in adı (config/tarifler/) ya da YAML yolu"
    )
    ayristirici.add_argument(
        "--etkin", action="store_true", help="active mode'da başla: AF_LOS gönderilir"
    )
    ayristirici.add_argument("--profil", help="tarifteki profilin yerine (sim | pi)")
    ayristirici.add_argument("--kayit", help="kaydın yazılacağı klasör")
    oynatma = ayristirici.add_argument_group("kayıttan oynatma (bir deneme klasörüyle)")
    bicim = oynatma.add_argument(
        "--oynatma",
        choices=("gercek", "kare"),
        help="gercek: gerçek zaman hızında (varsayılan); kare: kare kare",
    )
    slot = oynatma.add_argument(
        "--slot",
        action="append",
        metavar="SLOT=SECENEK",
        help="bir slotu değiştir (ör. algilayici=v02_onnx); birden çok kez verilebilir",
    )
    eski_ad(oynatma, "--hiz", bicim)
    eski_ad(oynatma, "--yuva", slot)
    oynatma.add_argument("--duraklat", action="store_true", help="ilk karede duraklatılmış başla")
    oynatma.add_argument(
        "--taban", help="denemenin preset'i yerine bu preset'le aç (ör. coco_onnx: yön m10)"
    )
    return ayristirici


def _yuva_degisiklikleri(degerler: list[str] | None) -> dict[str, str]:
    """--slot slot=option, ... -> {slot: option}; TarifError (Turkish) for a malformed one."""
    sonuc = {}
    for deger in degerler or []:
        slot, esit, secenek = deger.partition("=")
        if not esit or not slot or not secenek:
            raise TarifError(f"--slot <slot>=<seçenek> biçiminde olmalı, verilen: {deger!r}")
        sonuc[slot.strip()] = secenek.strip()
    return sonuc


def _oynatma_ayari(argumanlar: argparse.Namespace) -> dict[str, Any]:
    """The settings of a playback of the trial folder given as the recipe (spec §20-§22)."""
    if argumanlar.etkin:
        raise TarifError("kayıttan oynatmada --etkin yok: PX4'e hiçbir şey gönderilmez")
    ayar = oynatma_ayari(
        argumanlar.tarif,
        hiz=argumanlar.oynatma or "gercek",
        degisiklikler=_yuva_degisiklikleri(argumanlar.slot),
        duraklat=argumanlar.duraklat,
        kayit=argumanlar.kayit,
        profil=argumanlar.profil,
        taban=argumanlar.taban,
    )
    bilgi = ayar["oynatma"]
    print(f"Kayıttan oynatma: {argumanlar.tarif}", flush=True)
    print(f"Preset {bilgi['preset']}: {bilgi['preset_kaynagi']}", flush=True)
    for slot, secenek in bilgi["degisen"].items():
        print(f"Değişen slot: {slot} → {secenek}", flush=True)
    for not_ in bilgi["notlar"]:
        print(f"Not: {not_}", flush=True)
    return ayar


def kullanim() -> str:
    """The recipes (presets) with their one-line aciklama and one line of usage, in Turkish: git's
    ("ortak"), then the user's own ("kişisel", spec §31)."""
    from vision.zincir.preset import preset_listesi

    aciklamalar = tarif_aciklamalari()
    kendi = [p for p in preset_listesi() if p["kaynak"] == "kendi"]
    genislik = max((len(ad) for ad in [*aciklamalar, *(p["ad"] for p in kendi)]), default=0)
    satirlar = [f"  {ad:<{genislik}}  {aciklama}".rstrip() for ad, aciklama in aciklamalar.items()]
    if kendi:
        satirlar.append(
            f"Kişisel preset'ler ({KENDI_TARIF_KLASORU}/): " + ", ".join(p["ad"] for p in kendi)
        )
        for p in kendi:
            gizli = " (gizli: ortak olan aynı adlı açılır; bu, dosya yoluyla)" if p["gizli"] else ""
            satirlar.append(f"  {p['ad']:<{genislik}}  {p['aciklama']}{gizli}".rstrip())
    return "\n".join(
        [
            f"Preset'ler: {', '.join(tarif_listesi()) or '(yok)'}   (ortak: repoda)",
            *satirlar,
            f"Kullanım: {KOMUT} <preset>   (active mode için sonuna --etkin)",
        ]
    )


def ad_cakismasi(ad: str) -> str | None:
    """A warning when a name opens git's preset but the user has one of that name too (spec §31:
    git comes first); None otherwise."""
    if "/" in ad or ad.endswith((".yaml", ".yml")) or ad not in tarif_listesi():
        return None
    kendi = kendi_tarif_yollari().get(ad)
    if kendi is None:
        return None
    yol = kisa_yol(kendi)
    return (
        f"'{ad}' adında kişisel bir preset de var ({yol}): ortak olan açılıyor; "
        f"kişisel olanı açmak için: {KOMUT} {yol}"
    )


def eski_ad_notu(ad: str) -> str | None:
    """What to say when a name opens git's preset by its old name; None otherwise."""
    yeni = ESKI_TARIF_ADLARI.get(ad)
    if yeni is None or ad in kendi_tarif_listesi():
        return None
    return f"'{ad}' preset'inin yeni adı: {yeni}"


def _ozet(ayar: dict[str, Any]) -> str:
    """What the chain will run, in two lines."""
    bloklar = " → ".join(
        ayar[bolum]["tur"]
        for bolum in ("kare_kaynagi", "algilayici", "hedef_secici", "pikselden_yon")
    )
    kip = (
        "active mode (AF_LOS gönderilir)"
        if ayar["kip"] == "etkin"
        else "shadow mode (PX4'e bir şey gönderilmez)"
    )
    return f"Preset {ayar['ad']} ({ayar['profil']} profili): {bloklar}\n{kip[0].upper()}{kip[1:]}"


def main(argv: list[str] | None = None) -> int:
    """The command vision_zinciri; returns the exit code."""
    argumanlar = _ayristirici().parse_args(argv)
    # the warnings of the blocks and of the links, in Turkish, as plain lines on the terminal
    logging.basicConfig(level=logging.WARNING, format="UYARI: %(message)s")
    try:
        if argumanlar.tarif is None:
            print(kullanim(), flush=True)
            return 0
        if deneme_mi(argumanlar.tarif):
            ayar = _oynatma_ayari(argumanlar)
        elif argumanlar.oynatma or argumanlar.slot or argumanlar.duraklat or argumanlar.taban:
            raise TarifError(
                "--oynatma, --slot, --duraklat ve --taban yalnız kayıttan oynatmada "
                "(deneme klasörüyle)"
            )
        else:
            uyari = ad_cakismasi(argumanlar.tarif)
            if uyari is not None:
                print(f"UYARI: {uyari}", flush=True)
            not_ = eski_ad_notu(argumanlar.tarif)
            if not_ is not None:
                print(f"Not: {not_}", flush=True)
            ayar = ayar_kur(
                tarif_bul(argumanlar.tarif),
                KomutSatiri(
                    etkin=argumanlar.etkin, profil=argumanlar.profil, kayit=argumanlar.kayit
                ),
            )
        print(_ozet(ayar), flush=True)
        kod = calistir(ayar)
    except TarifError as hata:
        print(f"HATA: {hata}", file=sys.stderr, flush=True)
        return 2
    if gz_kullanildi():
        # gz-transport's threads may still call back while Python shuts down ("terminate called
        # without an active exception"): end the process here, everything is closed and written
        sys.stdout.flush()
        sys.stderr.flush()
        os._exit(kod)
    return kod


if __name__ == "__main__":
    sys.exit(main())
