"""Tespit ayarları: YAML yükleme, komut satırı override'ı ve HEF sha256 doğrulaması."""

import argparse
import copy
import hashlib
import json
import shutil
from pathlib import Path

import pytest
import yaml

from vision.tespit_ayarlari import (
    HefHatasi,
    TespitAyarlari,
    argumanlari_ekle,
    ayarlar_sozlugu,
    ayarlari_argumanlardan_yukle,
    ayarlari_dogrula,
    ayarlari_yukle,
    hef_dogrula,
)

# Ayar dosyası test dosyasına göre bulunur (Vision reposu içinde kalır).
PI_AYARLARI = Path(__file__).resolve().parents[1] / "config" / "tespit" / "pi.yaml"
REPO = PI_AYARLARI.parents[2]
PI_PROFILI = REPO / "config" / "kamera" / "pi.yaml"

YOLOV8S_SHA256 = "69540ff855740371d229f4caca1ab908635a72fec55fdc1541e73f2fc17ec43b"
YOLOV8N_SHA256 = "eebaf6e491f8c182c095d2a2fd38d8fc6efbc55d595be1bbec75338f55751917"
ADRES_KOKU = "https://hailo-model-zoo.s3.eu-west-2.amazonaws.com/ModelZoo/Compiled/v2.18.0/hailo8"


@pytest.fixture
def ev(tmp_path, monkeypatch):
    """ "~" genişletmesinin gerçek ev klasörüne değil tmp_path'e gitmesini sağlar."""
    ev_klasoru = tmp_path / "ev"
    ev_klasoru.mkdir()
    monkeypatch.setenv("HOME", str(ev_klasoru))
    return ev_klasoru


def ham_ayarlar():
    with PI_AYARLARI.open(encoding="utf-8") as dosya:
        return yaml.safe_load(dosya)


def argumanlarla_yukle(argv):
    ayristirici = argparse.ArgumentParser()
    argumanlari_ekle(ayristirici)
    return ayarlari_argumanlardan_yukle(ayristirici.parse_args(["--ayar", str(PI_AYARLARI), *argv]))


def test_repodaki_pi_ayarlari_yuklenir_ve_yollar_genisletilir(ev):
    ayarlar = ayarlari_yukle(PI_AYARLARI)

    assert isinstance(ayarlar, TespitAyarlari)
    model = ayarlar.model.etkin_model()
    assert model.ad == "yolov8s"
    assert model.sha256 == YOLOV8S_SHA256
    assert model.yol == ev / "auto-follow-modeller/hailo-model-zoo-v2.18.0/hailo8/yolov8s.hef"
    assert model.adres == f"{ADRES_KOKU}/yolov8s.hef"
    assert ayarlar.model.modeller["yolov8n"].sha256 == YOLOV8N_SHA256
    assert (ayarlar.tespit.sinif, ayarlar.tespit.esik, ayarlar.tespit.letterbox_dolgu) == (
        0,
        0.4,
        114,
    )
    assert ayarlar.tespit.jsonl_klasoru == ev / "auto-follow-kayitlar" / "tespit"
    kamera = ayarlar.kamera
    assert (kamera.ana_genislik, kamera.ana_yukseklik) == (1920, 1080)
    assert (kamera.lores_genislik, kamera.lores_yukseklik) == (640, 360)
    assert (kamera.sensor_genislik, kamera.sensor_yukseklik) == (2304, 1296)
    assert (kamera.fps, kamera.lens_konumu, kamera.buffer_count) == (30.0, 0.0, 8)
    assert kamera.dondur_180 is False
    kayit = ayarlar.kayit
    assert kayit.etkin is True
    assert kayit.kok == ev / "kayitlar"
    assert (kayit.kalite, kayit.parca_suresi_s, kayit.en_az_bos_alan_mb) == (75, 60.0, 500)
    assert (kayit.durum_araligi_s, kayit.disk_kontrol_araligi_s) == (30.0, 5.0)
    assert (ayarlar.ekran.mod, ayarlar.ekran.soket) == ("otomatik", "wayland-0")
    assert (ayarlar.ekran.overlay_genislik, ayarlar.ekran.overlay_yukseklik) == (960, 540)
    # /usr/share/hailo-models/ kullanılmaz (spec madde 3).
    for tanim in ayarlar.model.modeller.values():
        assert not str(tanim.yol).startswith("/usr/share/hailo-models")


SIL = object()


@pytest.mark.parametrize(
    ("yol", "deger", "beklenen"),
    [
        (("kamera", "fps"), SIL, r"kamera\.fps eksik"),
        (("tespit", "esik"), "yuksek", r"tespit\.esik .*sayı olmalı.*'yuksek'"),
        (("tespit", "esik"), 1.5, r"tespit\.esik .*0 ile 1"),
        (("kayit", "etkin"), "evet", r"kayit\.etkin true veya false olmalı"),
        (("kamera", "buffer_count"), 8.5, r"kamera\.buffer_count tam sayı olmalı"),
        (("ekran", "mod"), "bazen", r"ekran\.mod .*otomatik"),
        (("ekran", "overlay_boyutu"), 3, r"ekran\.overlay_boyutu bilinmeyen anahtar"),
        (("model", "modeller", "yolov8n", "sha256"), "abc", r"model\.modeller\.yolov8n\.sha256"),
        (("model", "secili"), "yolov9", r"model\.secili 'yolov9' .*yolov8n.*yolov8s"),
        (("donusum",), SIL, r"donusum eksik"),
        (("donusum", "kamera_egimi_der"), SIL, r"donusum\.kamera_egimi_der eksik"),
        (("donusum", "egim"), 35, r"donusum\.egim bilinmeyen anahtar"),
        (("donusum", "kamera_profili"), None, r"donusum\.kamera_profili boş olmayan bir metin"),
    ],
)
def test_eksik_yanlis_tipli_ve_bilinmeyen_anahtar_alan_adini_soyler(ev, yol, deger, beklenen):
    veri = copy.deepcopy(ham_ayarlar())
    hedef = veri
    for parca in yol[:-1]:
        hedef = hedef[parca]
    if deger is SIL:
        del hedef[yol[-1]]
    else:
        hedef[yol[-1]] = deger

    with pytest.raises(ValueError, match=beklenen):
        ayarlari_dogrula(veri, kaynak="deneme.yaml")


def test_ayarla_ile_degisiklik_ayni_dogrulamadan_gecer(ev):
    ayarlar = ayarlari_yukle(
        PI_AYARLARI,
        [
            ("kamera.buffer_count", "10"),
            ("kamera.dondur_180", "true"),
            ("kayit.kok", "~/baska_kok"),
            ("model.modeller.yolov8s.yol", "/tmp/yolov8s_deneme.hef"),
        ],
    )
    assert ayarlar.kamera.buffer_count == 10
    assert ayarlar.kamera.dondur_180 is True
    assert ayarlar.kayit.kok == ev / "baska_kok"
    assert ayarlar.model.etkin_model().yol == Path("/tmp/yolov8s_deneme.hef")
    # Değiştirilmeyen alanlar dosyadaki değerinde kalır.
    assert ayarlar.tespit.esik == 0.4

    with pytest.raises(ValueError, match=r"komut satırı.*kamera\.buffer_count tam sayı"):
        ayarlari_yukle(PI_AYARLARI, [("kamera.buffer_count", "sekiz")])
    with pytest.raises(ValueError, match=r"tespit\.eşik bilinmeyen anahtar"):
        ayarlari_yukle(PI_AYARLARI, [("tespit.eşik", "0.5")])
    with pytest.raises(ValueError, match=r"--ayarla .*bolum\.anahtar=deger"):
        argumanlarla_yukle(["--ayarla", "tespit.esik"])
    with pytest.raises(ValueError, match=r"kamera bir bölüm"):
        argumanlarla_yukle(["--ayarla", "kamera=3"])


def test_kisa_bayraklar_dogru_alani_degistirir(ev):
    ayarlar = argumanlarla_yukle(
        ["--model", "yolov8n", "--esik", "0.55", "--ekran", "kapali", "--kayitsiz"]
    )
    assert ayarlar.model.secili == "yolov8n"
    assert ayarlar.model.etkin_model().sha256 == YOLOV8N_SHA256
    assert ayarlar.tespit.esik == 0.55
    assert ayarlar.ekran.mod == "kapali"
    assert ayarlar.kayit.etkin is False

    assert argumanlarla_yukle(["--ayarla", "kayit.etkin=false", "--kayit"]).kayit.etkin is True
    # Kısa bayraklar da aynı doğrulamadan geçer.
    with pytest.raises(ValueError, match=r"ekran\.mod"):
        argumanlarla_yukle(["--ekran", "tam_ekran"])
    with pytest.raises(ValueError, match=r"tespit\.esik"):
        argumanlarla_yukle(["--esik", "-0.1"])


def test_listede_olmayan_hef_sha256_olmadan_reddedilir(ev, tmp_path):
    yabanci = tmp_path / "baska_model.hef"
    with pytest.raises(ValueError, match=r"model\.hef .*listede olmayan.*--sha256"):
        argumanlarla_yukle(["--hef", str(yabanci)])

    ozel_sha = "ab" * 32
    model = argumanlarla_yukle(["--hef", str(yabanci), "--sha256", ozel_sha.upper()])
    etkin = model.model.etkin_model()
    assert (etkin.ad, etkin.yol, etkin.sha256, etkin.adres) == (
        "baska_model",
        yabanci,
        ozel_sha,
        None,
    )

    # Listedeki bir dosya verilirse o modelin sha256'sı ve adresi kullanılır.
    listedeki = "~/auto-follow-modeller/hailo-model-zoo-v2.18.0/hailo8/yolov8n.hef"
    etkin = argumanlarla_yukle(["--hef", listedeki]).model.etkin_model()
    assert (etkin.ad, etkin.sha256, etkin.adres) == (
        "yolov8n",
        YOLOV8N_SHA256,
        f"{ADRES_KOKU}/yolov8n.hef",
    )

    with pytest.raises(ValueError, match=r"model\.sha256 .*--hef"):
        argumanlarla_yukle(["--sha256", ozel_sha])


@pytest.mark.parametrize("durum", ["yok", "tutmuyor"])
def test_hef_hatasi_yol_sha256_adres_ve_komutlari_soyler(ev, tmp_path, durum):
    hef = tmp_path / "modeller" / "yolov8s.hef"
    if durum == "tutmuyor":
        hef.parent.mkdir()
        hef.write_bytes(b"sahte hef")
    ayarlar = ayarlari_yukle(PI_AYARLARI, [("model.modeller.yolov8s.yol", str(hef))])

    with pytest.raises(HefHatasi) as hata:
        hef_dogrula(ayarlar.model.etkin_model())

    mesaj = str(hata.value)
    assert str(hef) in mesaj
    assert YOLOV8S_SHA256 in mesaj
    if durum == "tutmuyor":
        assert hashlib.sha256(b"sahte hef").hexdigest() in mesaj
    else:
        assert "dosya yok" in mesaj
    assert f"{ADRES_KOKU}/yolov8s.hef" in mesaj
    assert f"wget -O {hef} {ADRES_KOKU}/yolov8s.hef" in mesaj
    assert f"sha256sum {hef}" in mesaj
    assert not isinstance(hata.value, ValueError)  # ana program 3'e, ayar hatasını 2'ye eşler


def test_hef_sha256_akisla_hesaplanir_ve_tutarsa_gecer(ev, tmp_path):
    icerik = bytes(range(256)) * 50  # parça boyutundan büyük, parça sınırına denk gelmeyen
    hef = tmp_path / "deneme.hef"
    hef.write_bytes(icerik)
    ayarlar = argumanlarla_yukle(
        ["--hef", str(hef), "--sha256", hashlib.sha256(icerik).hexdigest()]
    )

    hef_dogrula(ayarlar.model.etkin_model(), parca_boyutu=1000)


def test_etkin_ayarlar_json_sozlugune_cevrilir_ve_geri_yuklenir(ev):
    ayarlar = argumanlarla_yukle(["--model", "yolov8n", "--kayitsiz"])

    sozluk = ayarlar_sozlugu(ayarlar)
    metin = json.dumps(sozluk, ensure_ascii=False)

    geri = json.loads(metin)
    assert geri["model"]["secili"] == "yolov8n"
    assert geri["kayit"]["etkin"] is False
    assert geri["kayit"]["kok"] == str(ev / "kayitlar")
    assert geri["model"]["hef"] is None
    assert geri["donusum"] == {"kamera_profili": str(PI_PROFILI), "kamera_egimi_der": 35.0}
    # Çözülmüş profil yolu mutlak olduğu için geri yüklemede değişmez.
    assert ayarlari_dogrula(geri, kaynak="json") == ayarlar


def test_repodaki_ayarlarda_profil_yolu_ayar_klasorune_gore_mutlak_cozulur(
    ev, tmp_path, monkeypatch
):
    donusum = ayarlari_yukle(PI_AYARLARI).donusum

    assert donusum.kamera_profili == PI_PROFILI
    assert donusum.kamera_profili.is_absolute()
    assert ".." not in donusum.kamera_profili.parts
    assert donusum.kamera_egimi_der == 35.0
    assert isinstance(donusum.kamera_egimi_der, float)

    # Sonuç çalışma klasörüne (servisin WorkingDirectory'si, elle çalıştırma) bağlı değildir.
    monkeypatch.chdir(tmp_path)
    assert ayarlari_yukle(PI_AYARLARI).donusum.kamera_profili == PI_PROFILI
    # Ayar dosyası göreli yolla verildiğinde de sonuç mutlaktır.
    monkeypatch.chdir(REPO)
    assert ayarlari_yukle("config/tespit/pi.yaml").donusum.kamera_profili == PI_PROFILI


@pytest.mark.parametrize(
    ("metin", "kok", "beklenen_goreli"),
    [
        ("../kamera/sitl.yaml", "repo", "config/kamera/sitl.yaml"),
        # Repo kökünden düşünülerek yazılan yol da ayar klasörüne göre çözülür (kuralın bedeli).
        ("config/kamera/sitl.yaml", "repo", "config/tespit/config/kamera/sitl.yaml"),
        # Yol alanı YAML'den geçmez: "123" sayıya dönüşüp reddedilmez.
        ("123", "repo", "config/tespit/123"),
        ("~/profil.yaml", "ev", "profil.yaml"),
        ("{tmp}/profiller/ozel.yaml", "tmp", "profiller/ozel.yaml"),
    ],
)
def test_ayarla_ile_verilen_profil_yolu_ayni_kurala_uyar(
    ev, tmp_path, monkeypatch, metin, kok, beklenen_goreli
):
    koklar = {"repo": REPO, "ev": ev, "tmp": tmp_path}
    monkeypatch.chdir(tmp_path)  # çalışma klasörü sonucu etkilemez

    ayarlar = argumanlarla_yukle(
        ["--ayarla", f"donusum.kamera_profili={metin.format(tmp=tmp_path)}"]
    )

    assert ayarlar.donusum.kamera_profili == koklar[kok] / beklenen_goreli


def test_kopyalanan_ayar_dosyasinda_profil_kopyanin_klasorune_gore_cozulur(ev, tmp_path):
    # Profilin var olup olmadığına burada bakılmaz; o kontrol programın açılışındadır.
    kopya = tmp_path / "tasinan" / "tespit" / "pi.yaml"
    kopya.parent.mkdir(parents=True)
    shutil.copyfile(PI_AYARLARI, kopya)

    beklenen = tmp_path / "tasinan" / "kamera" / "pi.yaml"
    assert ayarlari_yukle(kopya).donusum.kamera_profili == beklenen
    degisik = ayarlari_yukle(kopya, [("donusum.kamera_profili", "ozel.yaml")])
    assert degisik.donusum.kamera_profili == kopya.parent / "ozel.yaml"

    # Dosya bağlamı olmayan ayarlari_dogrula göreli yolu çözmez.
    with kopya.open(encoding="utf-8") as dosya:
        dogrulanan = ayarlari_dogrula(yaml.safe_load(dosya))
    assert dogrulanan.donusum.kamera_profili == Path("../kamera/pi.yaml")


def test_sembolik_bagda_profil_yolu_cekirdegin_cozdugu_gibi_cozulur(ev, tmp_path):
    gercek = tmp_path / "gercek" / "tespit" / "pi.yaml"
    gercek.parent.mkdir(parents=True)
    shutil.copyfile(PI_AYARLARI, gercek)
    beklenen = tmp_path / "gercek" / "kamera" / "pi.yaml"

    # Klasör bağından sonra ".." bağın hedefinin üstüne çıkar; metin olarak silinseydi
    # (os.path.normpath) sonuç tmp_path/kamera/pi.yaml olurdu.
    klasor_bagi = tmp_path / "klasor_bagi"
    klasor_bagi.symlink_to(gercek.parent, target_is_directory=True)
    assert ayarlari_yukle(klasor_bagi / "pi.yaml").donusum.kamera_profili == beklenen

    # Ayar dosyası bir bağsa gerçek dosyanın klasörü esas alınır.
    dosya_bagi = tmp_path / "kisayol.yaml"
    dosya_bagi.symlink_to(gercek)
    assert ayarlari_yukle(dosya_bagi).donusum.kamera_profili == beklenen


@pytest.mark.parametrize(("metin", "beklenen"), [("0", 0.0), ("90", 90.0), ("37.5", 37.5)])
def test_kamera_egimi_kapali_araliktaki_degeri_kabul_eder(ev, metin, beklenen):
    ayarlar = argumanlarla_yukle(["--ayarla", f"donusum.kamera_egimi_der={metin}"])

    assert ayarlar.donusum.kamera_egimi_der == beklenen
    assert isinstance(ayarlar.donusum.kamera_egimi_der, float)


@pytest.mark.parametrize(
    ("metin", "sebep"),
    [
        ("-0.1", "0 ile 90 arasında"),
        ("90.1", "0 ile 90 arasında"),
        (".nan", "sonlu olmalı"),
        (".inf", "sonlu olmalı"),
        ("NaN", "sayı olmalı"),  # YAML 1.1'de noktasız NaN sayı değil metindir
        ("otuz", "sayı olmalı"),
        ("true", "sayı olmalı"),  # bool sayı sayılmaz
    ],
)
def test_gecersiz_kamera_egimi_alan_adiyla_reddedilir(ev, metin, sebep):
    with pytest.raises(ValueError, match=rf"donusum\.kamera_egimi_der {sebep}"):
        argumanlarla_yukle(["--ayarla", f"donusum.kamera_egimi_der={metin}"])
