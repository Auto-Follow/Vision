"""Vision zinciri (m12) GG23: Farklı kaydet (save_as), Kaydet (save), Geri al (revert) and the
list of presets (presets; git's first, then the user's own), spec §30-§31. A HOME of the test's
own: nothing is written to the real ~/auto-follow-bloklar/ or ~/auto-follow-kayitlar/."""

import time

import pytest
import yaml

from vision.zincir import ana
from vision.zincir import ayar as ayar_komutu
from vision.zincir import preset as preset_modulu
from vision.zincir.algilayici_sureci import SurecAlgilayici
from vision.zincir.bloklar import DosyaSecici, EnGuvenli, OrtatepeM10Yon
from vision.zincir.dongu import KILIT_MESAJI, Zincir
from vision.zincir.preset import bolumler, preset_listesi
from vision.zincir.sablon import sablon_kopyala, sablon_yolu
from vision.zincir.sozlesmeler import Kare, Kutu, sha256_dosya
from vision.zincir.tarif import TarifError, ayar_kur, depo_koku, tarif_bul

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")
G, Y = 2304, 1296


@pytest.fixture
def ev(tmp_path, monkeypatch):
    ev = tmp_path / "ev"
    ev.mkdir()
    monkeypatch.setenv("HOME", str(ev))
    return ev


class Kaynak:
    kamera_bilgisi = None

    def __init__(self):
        self.no = 0

    def al(self, bekle_s, resim_gerekli):
        self.no += 1
        resim = None
        if resim_gerekli:
            import numpy as np

            resim = np.full((Y, G, 3), 150, np.uint8)
            resim[500:800, 1000:1100] = 30
        return Kare(10.0 + 0.1 * self.no, self.no, G, Y, resim=resim)

    def simdi(self):
        return 10.0 + 0.1 * self.no + 0.02

    def bak(self):
        pass

    def bitti(self):
        return False

    def sayaclar(self):
        return {}

    def kapat(self):
        pass


class Algilayici:
    """The perfect box's stand-in: one box, its visible share a live setting."""

    ad = "kusursuz_kutu"
    tur = "kusursuz_kutu"
    kare_gerekli = False

    def __init__(self, gorunen_esigi=0.5):
        self.gorunen_esigi = gorunen_esigi

    def algila(self, kare):
        return [Kutu(1000, 500, 1100, 800, 0.9)]


class Kayit:
    klasor = "/yok"

    def __init__(self):
        self.olaylar = []

    def olay(self, t, olay, not_=""):
        self.olaylar.append((olay, not_))

    def satir(self, *a):
        pass

    def kapat(self):
        pass


def _zincir(ayar=None, algilayici=None, secici=None, yon=None):
    ayar = ayar or ayar_kur(tarif_bul("ground_truth"))
    zincir = Zincir(
        ayar,
        Kaynak(),
        algilayici or Algilayici(),
        secici or EnGuvenli(),
        yon or OrtatepeM10Yon(SITL),
        yaz=lambda s: None,
    )
    zincir.kayit = Kayit()
    return zincir


def _iste(zincir, istek, sure_s=30.0):
    cevaplar = []
    zincir.istek_isle(
        istek, lambda tamam, mesaj, ek=None: cevaplar.append((tamam, mesaj, ek or {}))
    )
    son = time.monotonic() + sure_s
    while not cevaplar and time.monotonic() < son:
        zincir.adim()
    assert cevaplar, istek
    return cevaplar[0]


def _degistir(zincir, kopya):
    """Pikselden yön: the template's copy with 3 degrees; Gecikme / gürültü 80 ms."""
    assert _iste(zincir, {"komut": "blok", "blok": "pikselden_yon", "yol": kopya})[0]
    istek = {"komut": "ayar", "yuva": "pikselden_yon", "ad": "egim_duzeltme_deg", "deger": 3.0}
    assert _iste(zincir, istek)[0]
    assert _iste(zincir, {"komut": "ayar", "ad": "gecikme_ms", "deger": 80})[0]


def test_farkli_kaydet_dosyasi_ve_yeniden_acinca_ayni(ev):
    kopya = sablon_kopyala("pikselden_yon")["yol"]
    zincir = _zincir()
    try:
        _degistir(zincir, kopya)
        tamam, mesaj, ek = _iste(zincir, {"komut": "save_as", "ad": "yon_denemesi"})
        assert tamam, mesaj
        p = zincir.ayarlar()["preset"]
        simdiki = bolumler(zincir)
        yonler = [zincir.adim().yon for _ in range(3)]
        olay = [o for o in zincir.kayit.olaylar if o[0] == "preset kaydedildi"][0]
    finally:
        zincir.kapat()
    yol = ev / "auto-follow-kayitlar" / "tarifler" / "yon_denemesi.yaml"
    assert ek["yol"] == str(yol) and ek["sha256"] == sha256_dosya(yol)
    assert mesaj == (
        "preset kaydedildi: ~/auto-follow-kayitlar/tarifler/yon_denemesi.yaml "
        "(açmak için: vision_zinciri yon_denemesi)"
    )
    assert p["ad"] == "yon_denemesi" and p["kaynak"] == "kendi" and p["degisti"] is False
    assert olay[1] == f"{yol} sha256 {ek['sha256']}; taban ground_truth (git)"
    metin = yol.read_text(encoding="utf-8")
    assert metin.startswith("# Preset: yon_denemesi — kişisel preset (~/auto-follow-kayitlar")
    assert "taban: ground_truth (ortak); Vision commit " in metin
    veri = yaml.safe_load(metin)
    assert list(veri)[:4] == ["ad", "aciklama", "profil", "kip"]
    assert veri["ad"] == "yon_denemesi" and veri["profil"] == "sim" and veri["kip"] == "golge"
    assert veri["aciklama"].startswith(
        "ground_truth preset'inden: Pikselden yön → Kendi .py dosyam: yon_benim"
    )
    assert veri["pikselden_yon"] == {
        "tur": "dosya", "yol": "~/auto-follow-bloklar/yon_benim.py",
        "sha256": sha256_dosya(kopya), "ayarlar": {"egim_duzeltme_deg": 3.0},
    }  # fmt: skip
    assert veri["bozucu"] == {"gecikme_ms": 80.0, "her": 1}
    assert veri["gonderici"] == {"en_eski_s": 0.5} and "kare_kaynagi" not in veri
    # vision_zinciri yon_denemesi: the same blocks and settings, the same directions
    ayar = ayar_kur(tarif_bul("yon_denemesi"))
    assert ayar["dosyalar"]["tarif"] == str(yol)
    yeniden = _zincir(
        ayar,
        Algilayici(ayar["algilayici"]["gorunen_esigi"]),
        ana.SECICILER[ayar["hedef_secici"]["tur"]](ayar),
        ana.YONLER[ayar["pikselden_yon"]["tur"]](ayar, None),
    )
    try:
        assert bolumler(yeniden) == simdiki
        assert yeniden.ayarlar()["preset"]["degisti"] is False
        assert [yeniden.adim().yon for _ in range(3)] == yonler
    finally:
        yeniden.kapat()


def test_farkli_kaydet_ad_denetimi_ve_ustune_yazma(ev):
    zincir = _zincir()
    try:
        for ad, parca, oneri in (
            ("ground_truth", "ortak bir preset'in adı", "ground_truth_benim"),
            ("Ground_Truth", "ortak bir preset'in adı", "Ground_Truth_benim"),
            ("yön denemesi", "yalnız harf, rakam, _ ve -", "yon_denemesi"),
            ("_gizli", "harf ya da rakamla başlar", "gizli"),
            ("a" * 41, "1–40 harf", "a" * 40),
        ):
            tamam, mesaj, ek = _iste(zincir, {"komut": "save_as", "ad": ad})
            assert not tamam and parca in mesaj and ek["oneri"] == oneri, (ad, mesaj, ek)
        assert not _iste(zincir, {"komut": "save_as"})[0]
        assert not _iste(zincir, {"komut": "save_as", "ad": "x", "ustune_yaz": "evet"})[0]
        assert _iste(zincir, {"komut": "save_as", "ad": "benim", "aciklama": "ilk"})[0]
        yol = ev / "auto-follow-kayitlar" / "tarifler" / "benim.yaml"
        ilk = yol.read_bytes()
        tamam, mesaj, ek = _iste(zincir, {"komut": "save_as", "ad": "benim"})
        assert not tamam and "zaten var" in mesaj and "ustune_yaz: true" in mesaj
        assert ek["var"] is True and ek["zaman"] and ek["oneri"] == "benim_2"
        assert yol.read_bytes() == ilk  # untouched
        assert _iste(zincir, {"komut": "ayar", "ad": "gorunen_esigi", "deger": 0.7})[0]
        istek = {"komut": "save_as", "ad": "benim", "ustune_yaz": True}
        assert _iste(zincir, istek)[0]
    finally:
        zincir.kapat()
    assert yaml.safe_load(yol.read_text())["algilayici"]["gorunen_esigi"] == 0.7
    assert [p.name for p in yol.parent.iterdir()] == ["benim.yaml"]  # no temporary file left


def test_denetimden_gecmeyen_dosya_birakilmaz(ev, monkeypatch):
    def bozuk(yol):
        raise TarifError(f"{yol}: bozuk")

    monkeypatch.setattr(preset_modulu, "ayar_kur", bozuk)
    zincir = _zincir()
    try:
        tamam, mesaj, _ = _iste(zincir, {"komut": "save_as", "ad": "bozuk"})
    finally:
        zincir.kapat()
    assert not tamam and "denetimden geçmedi" in mesaj
    assert list((ev / "auto-follow-kayitlar" / "tarifler").iterdir()) == []


def test_kaydet_git_e_yazmaz_kendi_presetin_ustune_yazar(ev):
    zincir = _zincir()
    try:
        tamam, mesaj, _ = _iste(zincir, {"komut": "save"})
        assert not tamam and mesaj == (
            "'ground_truth' ortak bir preset (repoda): üstüne yazılmaz; Farklı kaydet ile "
            "kendi adınla kaydet"
        )
        assert _iste(zincir, {"komut": "save_as", "ad": "benim", "aciklama": "benim notum"})[0]
        yol = ev / "auto-follow-kayitlar" / "tarifler" / "benim.yaml"
        ilk, zaman = yol.read_bytes(), yol.stat().st_mtime_ns
        tamam, mesaj, _ = _iste(zincir, {"komut": "save"})
        assert tamam and mesaj.startswith("değişiklik yok")
        assert yol.read_bytes() == ilk and yol.stat().st_mtime_ns == zaman  # not touched
        assert _iste(zincir, {"komut": "ayar", "ad": "gorunen_esigi", "deger": 0.8})[0]
        assert zincir.ayarlar()["preset"]["kaydet"] is True
        tamam, mesaj, ek = _iste(zincir, {"komut": "save"})
        assert tamam and ek["yol"] == str(yol)
        assert zincir.ayarlar()["preset"]["degisti"] is False
    finally:
        zincir.kapat()
    veri = yaml.safe_load(yol.read_text())
    assert veri["algilayici"]["gorunen_esigi"] == 0.8 and veri["aciklama"] == "benim notum"
    assert "(Kaydet)" in yol.read_text().splitlines()[1]


def test_geri_al_blok_canli_ayar_ve_dosya_ayari(ev):
    kopya = sablon_kopyala("pikselden_yon")["yol"]
    secici = sablon_kopyala("hedef_secici")["yol"]
    zincir = _zincir(secici=DosyaSecici(secici))
    yerlesik_yon = zincir.yon_blogu
    try:
        tamam, mesaj, ek = _iste(zincir, {"komut": "revert"})
        assert tamam and mesaj == "değişiklik yok: ground_truth zaten çalışıyor"
        assert ek["geri_alinan"] == []
        _degistir(zincir, kopya)
        istek = {"komut": "ayar", "yuva": "hedef_secici", "ad": "en_az_guven", "deger": 0.6}
        assert _iste(zincir, istek)[0]
        tamam, mesaj, ek = _iste(zincir, {"komut": "revert"})
        p = zincir.ayarlar()["preset"]
        olay = [o for o in zincir.kayit.olaylar if o[0] == "geri alındı"][0]
    finally:
        zincir.kapat()
    assert tamam and ek["geri_alinan"] == [
        {"slot": "hedef_secici", "ad": "Hedefi seç", "tur": "canli"},
        {"slot": "pikselden_yon", "ad": "Pikselden yön", "tur": "yeniden_baslar"},
        {"slot": "bozucu", "ad": "Gecikme / gürültü", "tur": "canli"},
    ]
    assert mesaj == (
        "geri alındı (preset ground_truth): Hedefi seç (canlı), Pikselden yön (yeniden başladı), "
        "Gecikme / gürültü (canlı)"
    )
    assert zincir.yon_blogu is yerlesik_yon and zincir.bozucu.gecikme_ms == 0
    assert zincir.secici.ayarlar == {"en_az_guven": 0.25} and p["degisti"] is False
    assert olay[1].startswith("hedef_secici (canli), pikselden_yon (yeniden_baslar), bozucu")


def test_geri_al_kapanmis_algilayiciyi_yeniden_kurar(ev):
    benim = sablon_kopyala("algilayici")["yol"]
    baska = sablon_kopyala("algilayici", "baska")["yol"]
    alg = SurecAlgilayici({"tur": "dosya", "yol": benim, "baslama_s": 20.0}, (Y, G))
    zincir = _zincir(algilayici=alg)
    try:
        assert zincir.ayarlar()["preset"]["degisti"] is False
        # a model swap closes the preset's own detector process (m08) and takes its place
        yeni = SurecAlgilayici({"tur": "dosya", "yol": baska, "baslama_s": 20.0}, (Y, G))
        zincir._model_tak(yeni, {"t0": time.monotonic(), "sayaclar": zincir._takas_sayaclari()})
        assert not alg.surec.is_alive() and zincir.yerlesik["algilayici"] is yeni
        satir = zincir.ayarlar()["preset"]["degisen"][0]
        assert satir["slot"] == "algilayici" and satir["tur"] == "yeniden_baslar"
        tamam, mesaj, ek = _iste(zincir, {"komut": "revert"})
        assert tamam, mesaj
        geri = zincir.algilayici
        assert geri is not alg and geri.surec.is_alive() and geri.dosya == benim
        assert not yeni.surec.is_alive()  # the swapped-in one is closed
        assert zincir.ayarlar()["preset"]["degisti"] is False
        assert zincir.adim().kutular  # it works: the dark rectangle's box
    finally:
        zincir.kapat()


def test_geri_al_blok_degisimi_surerken_ve_kilitte_reddedilir(ev):
    ayar = ayar_kur(tarif_bul("ground_truth"))
    ayar["takas_kilidi"] = "arm"  # pi: no PX4 state known -> locked
    zincir = _zincir(ayar)
    try:
        tamam, mesaj, _ = _iste(zincir, {"komut": "revert"})
        assert not tamam and mesaj == KILIT_MESAJI
        assert _iste(zincir, {"komut": "save_as", "ad": "kilitte"})[0]  # changes nothing
        assert _iste(zincir, {"komut": "presets"})[0]
    finally:
        zincir.kapat()
    zincir = _zincir()
    try:
        zincir._blok_isi = {"sonuc": None}
        tamam, mesaj, _ = _iste(zincir, {"komut": "revert"})
        assert not tamam and "blok değişimi" in mesaj
        zincir._blok_isi = None
    finally:
        zincir.kapat()


def test_oynatmadan_kaydetmek_kamera_slotu_yazilmaz(ev):
    ayar = ayar_kur(tarif_bul("ground_truth"))
    ayar["oynatma"] = {"preset": "kayittaki", "preset_yolu": None, "degisen": {}}
    ayar["kare_kaynagi"] = {"tur": "kayittan", "klasor": "/deneme"}
    zincir = _zincir(ayar)
    try:
        assert _iste(zincir, {"komut": "save_as", "ad": "kayittan_benim"})[0]
    finally:
        zincir.kapat()
    yol = ev / "auto-follow-kayitlar" / "tarifler" / "kayittan_benim.yaml"
    veri = yaml.safe_load(yol.read_text())
    assert "kare_kaynagi" not in veri and veri["profil"] == "sim" and veri["kip"] == "golge"
    assert "taban: kayittaki (kayıttan oynatma)" in yol.read_text()
    assert ayar_kur(tarif_bul("kayittan_benim"))["kare_kaynagi"]["tur"] == "gz"  # the profile's


def test_preset_listesi_git_once_ve_gizli(ev, capsys):
    klasor = ev / "auto-follow-kayitlar" / "tarifler"
    klasor.mkdir(parents=True)
    ground_truth = tarif_bul("ground_truth").read_text(encoding="utf-8")
    (klasor / "ground_truth.yaml").write_text(ground_truth)  # a user's file with a git name
    (klasor / "benim.yaml").write_text(ground_truth.replace("ad: ground_truth", "ad: benim"))
    liste = preset_listesi()
    git = [p for p in liste if p["kaynak"] == "git"]
    kendi = [p for p in liste if p["kaynak"] == "kendi"]
    assert liste == git + kendi and [p["ad"] for p in kendi] == ["benim", "ground_truth"]
    assert {p["etiket"] for p in git} == {"ortak"} and git[0]["zaman"] is None
    assert kendi[0]["etiket"] == "kişisel" and kendi[0]["zaman"] and not kendi[0]["gizli"]
    assert kendi[1]["gizli"] is True
    assert tarif_bul("ground_truth") == depo_koku() / "config" / "tarifler" / "ground_truth.yaml"
    assert tarif_bul("benim") == klasor / "benim.yaml"  # the user's own by its name
    with pytest.raises(TarifError, match="kişisel preset'ler: benim, ground_truth"):
        tarif_bul("yok_boyle")
    uyari = ana.ad_cakismasi("ground_truth")
    assert "ortak olan açılıyor" in uyari
    assert "vision_zinciri ~/auto-follow-kayitlar/tarifler/ground_truth.yaml" in uyari
    assert ana.ad_cakismasi("benim") is None and ana.ad_cakismasi("ground_truth_gecikmeli") is None
    assert ana.main([]) == 0
    cikti = capsys.readouterr().out
    assert "Kişisel preset'ler (~/auto-follow-kayitlar/tarifler/): benim, ground_truth" in cikti
    assert "(gizli: ortak olan aynı adlı açılır; bu, dosya yoluyla)" in cikti
    zincir = _zincir()
    try:
        tamam, mesaj, ek = _iste(zincir, {"komut": "presets"})
    finally:
        zincir.kapat()
    assert tamam and ek["presetler"] == liste and mesaj.endswith("2 kişisel")


def test_vision_ayar_sozcukleri(ev, capsys):
    istek = ayar_komutu.istek_kur
    assert istek(["farkli_kaydet", "benim"]) == {"komut": "save_as", "ad": "benim"}
    assert istek(["farkli_kaydet", "benim", "ustune_yaz"]) == {
        "komut": "save_as", "ad": "benim", "ustune_yaz": True,
    }  # fmt: skip
    assert istek(["kaydet"]) == {"komut": "save"}
    assert istek(["kaydet", "ustune_yaz"]) == {"komut": "save", "ustune_yaz": True}  # r3 O5
    assert istek(["geri_al"]) == {"komut": "revert"}
    with pytest.raises(ValueError):
        istek(["farkli_kaydet", "benim", "evet"])
    t0 = time.monotonic()
    assert ayar_komutu.main(["presetler"], adres="127.0.0.1:9") == 0
    assert time.monotonic() - t0 < 2.0  # no chain asked
    cikti = capsys.readouterr().out
    assert "Ortak (repoda, config/tarifler/):" in cikti and "  ground_truth " in cikti
    assert "Kişisel (~/auto-follow-kayitlar/tarifler/): (yok)" in cikti
    metin = ayar_komutu.ayarlar_metni(
        {"kip": "golge", "preset": {"ad": "ground_truth", "etiket": "ortak", "degisen": [
            {"ad": "Pikselden yön"}, {"ad": "Gecikme / gürültü"}]}}
    )  # fmt: skip
    assert "  preset: ground_truth (ortak), değişti: Pikselden yön, Gecikme / gürültü" in metin
    assert sablon_yolu("pikselden_yon").is_file()


def _elle_degistir(yol):
    """The user edits the preset file by hand: the disturber and the description."""
    veri = yaml.safe_load(yol.read_text())
    veri["bozucu"] = {"gecikme_ms": 200.0, "her": 2}
    veri["aciklama"] = "elle: bozucu 200 ms, her 2"
    yol.write_text(yaml.safe_dump(veri, allow_unicode=True, sort_keys=False))
    return yol.read_bytes()


def test_kaydet_elle_degisen_dosyayi_ezmez(ev):
    """r3 O5 (GG25): Kaydet over the user's own preset that was changed by hand since the chain
    opened it (or saved it): refused, the file stays as the user wrote it; with ustune_yaz it is
    written, with the keys and description of the preset the chain runs."""
    zincir = _zincir()
    try:
        assert _iste(zincir, {"komut": "save_as", "ad": "elle", "aciklama": "ilk hâli"})[0]
    finally:
        zincir.kapat()
    yol = ev / "auto-follow-kayitlar" / "tarifler" / "elle.yaml"
    zincir = _zincir(ayar_kur(tarif_bul("elle")))  # opened from the file
    try:
        elle = _elle_degistir(yol)
        assert _iste(zincir, {"komut": "ayar", "ad": "gorunen_esigi", "deger": 0.7})[0]
        tamam, mesaj, ek = _iste(zincir, {"komut": "save"})
        assert not tamam and ek.get("degismis") is True and ek.get("zaman"), (mesaj, ek)
        assert "sonra değişmiş" in mesaj and "vision_ayar kaydet ustune_yaz" in mesaj
        assert yol.read_bytes() == elle  # the hand-written file is kept
        tamam, mesaj, ek = _iste(zincir, {"komut": "save", "ustune_yaz": True})
        assert tamam, mesaj
    finally:
        zincir.kapat()
    veri = yaml.safe_load(yol.read_text())
    assert veri["algilayici"]["gorunen_esigi"] == 0.7
    assert veri["bozucu"] == {"gecikme_ms": 0.0, "her": 1}  # the chain's, as it runs
    assert veri["aciklama"] == "ilk hâli"  # the description of what runs, not the hand-written


def test_oynatmadan_farkli_kaydet_tabanin_ust_anahtarlari_kalir(ev, tmp_path):
    """r3 D2 (GG25): Farklı kaydet from a playback with a slot changed (--slot) keeps the other
    top keys of the playback's base preset (gonderici, golge ...)."""
    from sahte_deneme import sahte_deneme

    from vision.zincir import ana
    from vision.zincir.kayittan import oynatma_ayari

    klasor = sahte_deneme(tmp_path / "d")
    taban = yaml.safe_load(tarif_bul("ground_truth").read_text())
    taban.update(ad="benim_taban", gonderici={"en_eski_s": 1.2}, golge={"uyari_deg": 3.0})
    taban_yolu = tmp_path / "benim_taban.yaml"
    taban_yolu.write_text(yaml.safe_dump(taban, allow_unicode=True, sort_keys=False))
    ayar = oynatma_ayari(
        klasor, degisiklikler={"bozucu": "ground_truth_gecikmeli"}, kayit=str(tmp_path / "kayit"),
        taban=str(taban_yolu),
    )  # fmt: skip
    zincir = ana.zincir_kur(ayar)
    try:
        assert zincir.preset.kaynak == "deneme"
        assert _iste(zincir, {"komut": "save_as", "ad": "kopyam"})[0]
    finally:
        zincir.kapat()
    yeniden = ayar_kur(ev / "auto-follow-kayitlar" / "tarifler" / "kopyam.yaml")
    assert yeniden["gonderici"]["en_eski_s"] == 1.2 and yeniden["golge"]["uyari_deg"] == 3.0
    assert yeniden["bozucu"] == {"gecikme_ms": 130.0, "her": 3}
    assert yeniden["kare_kaynagi"]["tur"] != "kayittan"  # no camera slot of a playback


def test_utf8_olmayan_preset_listeyi_dusurmez(ev, capsys):
    """A preset saved on Windows (cp1254): its line says why, the others are there."""
    klasor = ev / "auto-follow-kayitlar" / "tarifler"
    klasor.mkdir(parents=True, exist_ok=True)
    (klasor / "windows.yaml").write_bytes("ad: windows\naciklama: ığdır çşö\n".encode("cp1254"))
    satir = next(p for p in preset_listesi() if p["ad"] == "windows")
    assert "okunamadı" in satir["aciklama"] and "UTF-8" in satir["aciklama"]
    assert ayar_komutu.main(["presetler"]) == 0
    assert "windows" in capsys.readouterr().out


def test_eski_klasorden_acilan_preset_yeni_klasore_kaydedilir(ev):
    """Kaydet never writes into the folder of before, nor over another preset of that name."""
    eski = ev / "auto_follow_kayitlar" / "tarifler" / "benim.yaml"
    eski.parent.mkdir(parents=True)
    metin = tarif_bul("ground_truth").read_text(encoding="utf-8")
    eski.write_text(metin.replace("ad: ground_truth", "ad: benim"), encoding="utf-8")
    onceki = eski.read_bytes()
    yeni = ev / "auto-follow-kayitlar" / "tarifler" / "benim.yaml"
    zincir = _zincir(ayar_kur(tarif_bul("benim")))
    try:
        assert zincir.ayarlar()["preset"]["kaynak"] == "kendi"
        assert _iste(zincir, {"komut": "ayar", "ad": "gecikme_ms", "deger": 80})[0]
        yeni.parent.mkdir(parents=True)
        yeni.write_text("ad: benim\n", encoding="utf-8")  # another one, made meanwhile
        tamam, mesaj, ek = _iste(zincir, {"komut": "save"})
        assert not tamam and "zaten var" in mesaj and yeni.read_text() == "ad: benim\n"
        yeni.unlink()
        tamam, mesaj, ek = _iste(zincir, {"komut": "save"})
        assert tamam and ek["yol"] == str(yeni), mesaj
        assert zincir.ayarlar()["preset"]["yol"] == str(yeni)
    finally:
        zincir.kapat()
    assert eski.read_bytes() == onceki and tarif_bul("benim") == yeni
    assert ayar_kur(yeni)["bozucu"]["gecikme_ms"] == 80
